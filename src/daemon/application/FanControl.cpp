#include "FanControl.h"

#include <algorithm>
#include <utility>

namespace ThermalApplication {
using ThermalDomain::ControlTime;
using ThermalDomain::DutyState;
using ThermalDomain::FanCurve;

FanControl::FanControl(FanHardware &hardware, CurveRepository &repository,
                       DefaultCurve defaultCurve)
    : m_hardware(hardware),
      m_curves(repository, std::move(defaultCurve)) {}

ControlResult FanControl::initialize() {
  m_state = kStateProbing;
  m_snapshot = m_hardware.probe();
  m_runtime.clear();
  if (const auto error = m_curves.load(m_snapshot.zones)) {
    m_state = kStateFatalError;
    return error;
  }
  for (const auto &zone : m_snapshot.zones)
    m_runtime.try_emplace(zone.id);

  if (!m_snapshot.hasBackends)
    m_state = kStateUnsupported;
  else if (m_snapshot.zones.empty() || m_snapshot.partialCapability)
    m_state = kStateDegraded;
  else
    m_state = kStateReady;

  if (!m_snapshot.zones.empty()) {
    if (const auto error = setMode(Mode::Automatic, {})) {
      m_state = kStateFatalError;
      return error;
    }
  }
  return {};
}

const ControlZone *FanControl::findZone(const std::string &zoneId) const {
  const auto found = std::ranges::find(m_snapshot.zones, zoneId, &ControlZone::id);
  return found == m_snapshot.zones.end() ? nullptr : &*found;
}

std::string FanControl::primaryZoneId() const {
  return m_snapshot.zones.empty() ? std::string{} : m_snapshot.zones.front().id;
}

const DutyState *FanControl::runtime(const std::string &zoneId) const {
  const auto found = m_runtime.find(zoneId);
  return found == m_runtime.end() ? nullptr : &found->second;
}

ControlResult FanControl::setCurve(const std::string &zoneId, FanCurve curve,
                                   ControlTime now) {
  const auto *zone = findZone(zoneId);
  if (!zone)
    return ControlError{"curve.zone-unknown", "Unknown fan zone."};
  return m_curves.update(*zone, std::move(curve), [this, now] {
    return m_mode == Mode::CustomCurve ? applyCustomControl(now) : ControlResult{};
  }, m_lastError);
}

ControlResult FanControl::resetCurve(const std::string &zoneId, ControlTime now) {
  const auto *zone = findZone(zoneId);
  if (!zone)
    return ControlError{"curve.zone-unknown", "Unknown fan zone."};
  auto curve = m_curves.defaultFor(*zone);
  if (curve.empty())
    return ControlError{"curve.default-unavailable",
                        "Unable to load .default-fan-curve.yaml.backup."};
  return setCurve(zoneId, std::move(curve), now);
}

ControlResult FanControl::setMode(Mode mode, ControlTime now) {
  if (mode == Mode::Unknown)
    return ControlError{"mode.unknown", "Unknown thermal-control mode."};
  if (mode == m_mode)
    return {};

  if (const auto error = applyMode(mode, now))
    return error;
  m_mode = mode;
  m_lastError.reset();
  return {};
}

ControlResult FanControl::applyMode(Mode mode, ControlTime now) {
  bool applicable = false;
  for (const auto &zone : m_snapshot.zones) {
    ControlResult error;
    if (mode == Mode::Automatic && zone.automatic) {
      error = m_hardware.setAutomatic(zone.id);
      if (!error)
        m_runtime[zone.id].duty = ThermalDomain::kUnknownDuty;
    } else if (mode == Mode::FullSpeed && zone.fullSpeed) {
      error = m_hardware.setFullSpeed(zone.id);
      if (!error)
        m_runtime[zone.id].duty = ThermalDomain::FanCurvePolicy::kFullDuty;
    } else if (mode == Mode::CustomCurve && zone.customCurve) {
      // 切换模式时直接应用曲线目标，避免沿用满速模式的降速等待。
      m_runtime[zone.id] = {};
    } else {
      continue;
    }
    if (error) {
      m_lastError = error;
      return error;
    }
    applicable = true;
  }
  if (!applicable) {
    m_lastError = ControlError{"mode.unsupported",
                               "No detected fan zone supports the requested mode."};
    return m_lastError;
  }
  if (mode == Mode::CustomCurve)
    return applyCustomControl(now);
  m_safetyOverride = false;
  return {};
}

bool FanControl::prepareForSleep(bool sleeping, ControlTime now) {
  if (m_preparingForSleep == sleeping)
    return false;

  m_preparingForSleep = sleeping;
  if (sleeping) {
    for (const auto &zone : m_snapshot.zones)
      if (zone.automatic)
        static_cast<void>(m_hardware.setAutomatic(zone.id));
    return false;
  }
  if (const auto error = applyMode(m_mode, now)) {
    m_lastError = ControlError{"resume.restore-failed", error->message};
    m_mode = Mode::Automatic;
  }
  return true;
}

void FanControl::refresh(ControlTime now) {
  m_snapshot = m_hardware.refresh();
  if (m_mode == Mode::CustomCurve) {
    if (const auto error = applyCustomControl(now))
      m_lastError = ControlError{"custom.apply-failed", error->message};
  }
}

ControlResult FanControl::applyCustomControl(ControlTime now) {
  bool applied = false;
  bool safetyOverride = false;
  for (const auto &zone : m_snapshot.zones) {
    if (!zone.customCurve)
      continue;
    if (const auto error = applyZoneCurve(zone, now, safetyOverride))
      return error;
    applied = true;
  }
  m_safetyOverride = safetyOverride;
  if (!applied)
    return ControlError{"custom.unsupported", "No fan zone supports custom curves."};
  return {};
}

ControlResult FanControl::applyZoneCurve(const ControlZone &zone, ControlTime now,
                                         bool &safetyOverride) {
  if (!zone.temperature) {
    safetyOverride = true;
    return applySafetyDuty(zone);
  }

  auto &runtime = m_runtime[zone.id];
  const auto decision = ThermalDomain::evaluateDuty(
      runtime, zone.limits, curve(zone.id), *zone.temperature, now);
  safetyOverride |= decision.emergency;
  if (!decision.duty)
    return {};

  if (const auto error = m_hardware.setDuty(zone.id, *decision.duty))
    return error;
  if (runtime.duty == ThermalDomain::kUnknownDuty)
    runtime.decreaseSince = now;
  runtime.duty = *decision.duty;
  runtime.lastWrite = now;
  return {};
}

ControlResult FanControl::applySafetyDuty(const ControlZone &zone) {
  const auto error = zone.fullSpeed ? m_hardware.setFullSpeed(zone.id)
                                   : m_hardware.setDuty(zone.id, zone.limits.maximumDuty);
  if (!error)
    m_runtime[zone.id].duty = ThermalDomain::FanCurvePolicy::kFullDuty;
  return error;
}

}  // namespace ThermalApplication
