#include "FanCurves.h"

#include <utility>

namespace ThermalApplication {
using ThermalDomain::FanCurve;
namespace FanCurvePolicy = ThermalDomain::FanCurvePolicy;

FanCurves::FanCurves(CurveRepository &repository, DefaultCurve defaultCurve)
    : m_repository(repository), m_defaultCurve(std::move(defaultCurve)) {}

ControlResult FanCurves::load(const std::vector<ControlZone> &zones) {
  m_curves.clear();
  m_revisions.clear();
  if (zones.empty())
    return {};
  const auto reference = m_defaultCurve();
  for (const auto &zone : zones) {
    auto curve = FanCurvePolicy::normalizeDefault(zone.limits, reference);
    std::string message;
    if (!FanCurvePolicy::validate(zone.limits, curve, &message))
      return ControlError{"curve.default-invalid",
                          "Unable to load the default fan curve: " + message};

    m_curves.insert_or_assign(zone.id, std::move(curve));
    m_revisions.insert_or_assign(zone.id, kInitialRevision);
  }
  std::map<std::string, FanCurve> saved;
  if (m_repository.load(zones.front().id, &saved, nullptr)) {
    for (const auto &zone : zones) {
      const auto found = saved.find(zone.id);
      if (found != saved.end() &&
          FanCurvePolicy::validate(zone.limits, found->second))
        m_curves.insert_or_assign(zone.id, std::move(found->second));
    }
  }
  return {};
}

const FanCurve &FanCurves::curve(const std::string &zoneId) const {
  static const FanCurve empty;
  const auto found = m_curves.find(zoneId);
  return found == m_curves.end() ? empty : found->second;
}

int FanCurves::revision(const std::string &zoneId) const {
  const auto found = m_revisions.find(zoneId);
  return found == m_revisions.end() ? kInitialRevision : found->second;
}

FanCurve FanCurves::defaultFor(const ControlZone &zone) const {
  return FanCurvePolicy::normalizeDefault(zone.limits, m_defaultCurve());
}

ControlResult FanCurves::update(const ControlZone &zone, FanCurve curve,
                                const std::function<ControlResult()> &apply,
                                ControlResult &rollbackError) {
  std::string message;
  if (!FanCurvePolicy::validate(zone.limits, curve, &message))
    return ControlError{"curve.invalid", std::move(message)};

  const auto found = m_curves.find(zone.id);
  if (found == m_curves.end())
    return ControlError{"curve.zone-unknown", "Unknown fan zone."};
  auto &activeCurve = found->second;
  std::swap(activeCurve, curve);
  if (!m_repository.save(m_curves, &message)) {
    std::swap(activeCurve, curve);
    return ControlError{"curve.save-failed", std::move(message)};
  }
  if (const auto error = apply()) {
    std::swap(activeCurve, curve);
    if (!m_repository.save(m_curves, &message))
      rollbackError = ControlError{"curve.rollback-failed", std::move(message)};
    return error;
  }
  ++m_revisions.at(zone.id);
  return {};
}

}  // namespace ThermalApplication
