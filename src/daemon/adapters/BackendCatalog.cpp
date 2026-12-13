#include "BackendCatalog.h"

#include "adapters/backends/ClevoBackend.h"
#include "adapters/backends/HwmonBackend.h"
#include "adapters/backends/IdeaPadBackend.h"
#include "adapters/backends/MockBackend.h"
#include "adapters/backends/NvidiaBackend.h"
#include "adapters/backends/ThermalZoneBackend.h"
#include "adapters/backends/ThinkPadBackend.h"

#include <QSet>

#include <algorithm>

using ThermalApplication::ControlError;
using ThermalApplication::ControlResult;
using ThermalApplication::HardwareSnapshot;

namespace {
ControlResult convertResult(const Thermal::Result &result) {
  if (result.success)
    return {};
  return ControlError{result.code.toStdString(), result.message.toStdString()};
}
}  // namespace

BackendCatalog::BackendCatalog(bool mockMode) : m_mockMode(mockMode) {}

template <typename Backend>
void BackendCatalog::addIfAvailable() {
  auto backend = std::make_unique<Backend>();
  if (backend->probe())
    m_backends.push_back(std::move(backend));
}

void BackendCatalog::discover() {
  m_backends.clear();
  m_mockBackend = nullptr;
  if (m_mockMode) {
    auto backend = std::make_unique<MockBackend>();
    m_mockBackend = backend.get();
    static_cast<void>(backend->probe());
    m_backends.push_back(std::move(backend));
    return;
  }

  addIfAvailable<ClevoBackend>();
  addIfAvailable<ThinkPadBackend>();
  addIfAvailable<IdeaPadBackend>();
  addIfAvailable<HwmonBackend>();

  QSet<Thermal::DeviceKind> missingKinds{
      Thermal::DeviceKind::Cpu, Thermal::DeviceKind::Gpu};
  for (const auto &backend : m_backends)
    for (const auto &sensor : backend->sensors())
      missingKinds.remove(sensor.kind);
  if (!missingKinds.isEmpty()) {
    auto backend = std::make_unique<ThermalZoneBackend>(missingKinds);
    if (backend->probe())
      m_backends.push_back(std::move(backend));
  }
  addIfAvailable<NvidiaBackend>();
}

QList<Thermal::TemperatureSensor> BackendCatalog::sensors() const {
  QList<Thermal::TemperatureSensor> result;
  for (const auto &backend : m_backends)
    result.append(backend->sensors());
  return result;
}

QList<Thermal::FanDevice> BackendCatalog::fans() const {
  QList<Thermal::FanDevice> result;
  for (const auto &backend : m_backends)
    result.append(backend->fans());
  return result;
}

QList<Thermal::BackendInfo> BackendCatalog::backendInfo() const {
  QList<Thermal::BackendInfo> result;
  for (const auto &backend : m_backends)
    result.push_back(backend->info());
  return result;
}

HardwareSnapshot BackendCatalog::probe() {
  m_routes.clear();
  m_probedZones.clear();
  discover();
  for (const auto &backend : m_backends) {
    for (const auto &zone : backend->zones()) {
      m_routes.try_emplace(zone.id.toStdString(), backend.get());
      m_probedZones.push_back(zone);
    }
  }
  return snapshot();
}

HardwareSnapshot BackendCatalog::refresh() {
  for (const auto &backend : m_backends)
    backend->refresh();
  return snapshot();
}

HardwareSnapshot BackendCatalog::snapshot() {
  // 每次刷新重新绑定回退传感器，路由沿用探测时的设备拓扑。
  m_zones = m_probedZones;

  const auto allSensors = sensors();
  const auto allFans = fans();
  const auto controllable = std::ranges::count_if(
      allFans, [](const auto &fan) { return fan.controllable; });
  HardwareSnapshot result;
  result.hasBackends = !m_backends.empty();
  result.partialCapability = controllable > 0 && controllable < allFans.size();
  for (auto &zone : m_zones) {
    auto sensor = allSensors.cend();
    if (!zone.sensorId.isEmpty()) {
      sensor = std::ranges::find(allSensors, zone.sensorId,
                                 &Thermal::TemperatureSensor::id);
    } else {
      sensor = std::ranges::find_if(allSensors, [&zone](const auto &candidate) {
        return candidate.available && candidate.kind == zone.kind;
      });
      if (sensor == allSensors.cend())
        sensor = std::ranges::find_if(allSensors, [](const auto &candidate) {
          return candidate.available && candidate.kind == Thermal::DeviceKind::Cpu;
        });
      if (sensor != allSensors.cend())
        zone.sensorId = sensor->id;
      else
        zone.capabilities.customCurve = false;
    }

    std::optional<double> temperature;
    if (sensor != allSensors.cend() && sensor->available)
      temperature = sensor->temperature;
    result.zones.push_back({
        zone.id.toStdString(),
        {zone.minimumDuty, zone.maximumDuty, zone.minimumTemperature,
         zone.maximumTemperature, zone.safetyTemperature, zone.zeroRpmAllowed},
        temperature, zone.capabilities.automatic, zone.capabilities.fullSpeed,
        zone.capabilities.customCurve});
  }
  return result;
}

IFanBackend *BackendCatalog::backendForZone(const std::string &id) const {
  const auto found = m_routes.find(id);
  return found == m_routes.end() ? nullptr : found->second;
}

ControlResult BackendCatalog::setAutomatic(const std::string &zoneId) {
  if (auto *backend = backendForZone(zoneId))
    return convertResult(backend->setAutomatic(QString::fromStdString(zoneId)));
  return ControlError{"backend.zone-unknown", "Unknown fan zone."};
}

ControlResult BackendCatalog::setFullSpeed(const std::string &zoneId) {
  if (auto *backend = backendForZone(zoneId))
    return convertResult(backend->setFullSpeed(QString::fromStdString(zoneId)));
  return ControlError{"backend.zone-unknown", "Unknown fan zone."};
}

ControlResult BackendCatalog::setDuty(const std::string &zoneId, int percent) {
  if (auto *backend = backendForZone(zoneId))
    return convertResult(backend->setDuty(QString::fromStdString(zoneId), percent));
  return ControlError{"backend.zone-unknown", "Unknown fan zone."};
}

bool BackendCatalog::setMockSensorFailure(bool enabled) {
  if (!m_mockBackend)
    return false;
  m_mockBackend->setSensorFailure(enabled);
  return true;
}

bool BackendCatalog::setMockSensorTemperature(const QString &sensorId,
                                              double temperature) {
  return m_mockBackend && m_mockBackend->setSensorTemperature(sensorId, temperature);
}

bool BackendCatalog::setMockCommandFailure() {
  if (!m_mockBackend)
    return false;
  m_mockBackend->failNextCommand();
  return true;
}
