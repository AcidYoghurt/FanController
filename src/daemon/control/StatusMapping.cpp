#include "StatusMapping.h"

#include "Constants.h"
#include "adapters/BackendCatalog.h"
#include "application/ports/SystemInfoSource.h"
#include "application/FanControl.h"
#include "control/CurveMapping.h"

#include <algorithm>

namespace {
using ThermalApplication::MokState;
using ThermalApplication::SecureBootState;

QString stateName(SecureBootState state) {
  switch (state) {
    case SecureBootState::Enabled: return QStringLiteral("enabled");
    case SecureBootState::Disabled: return QStringLiteral("disabled");
    case SecureBootState::Unsupported: return QStringLiteral("unsupported");
    case SecureBootState::Unknown: return QStringLiteral("unknown");
  }
  return QStringLiteral("unknown");
}

QString stateName(MokState state) {
  switch (state) {
    case MokState::Enrolled: return QStringLiteral("enrolled");
    case MokState::Pending: return QStringLiteral("pending");
    case MokState::NotEnrolled: return QStringLiteral("not-enrolled");
    case MokState::NotGenerated: return QStringLiteral("not-generated");
    case MokState::Unknown: return QStringLiteral("unknown");
  }
  return QStringLiteral("unknown");
}

QVariantMap secureBootMap(const ThermalApplication::SystemSnapshot &platform) {
  const bool enabled = platform.secureBoot == SecureBootState::Enabled;
  const bool known = platform.secureBoot != SecureBootState::Unknown;
  QString requirement = QStringLiteral("not-required");
  if (platform.clevoRelevant) {
    if (!known)
      requirement = QStringLiteral("unknown");
    else if (enabled && !platform.acpiCallAvailable)
      requirement = QStringLiteral("enroll-key");
  }
  return {{QStringLiteral("state"), stateName(platform.secureBoot)},
          {QStringLiteral("known"), known},
          {QStringLiteral("enabled"), enabled},
          {QStringLiteral("disabled"), platform.secureBoot == SecureBootState::Disabled},
          {QStringLiteral("requirement"), requirement},
          {QStringLiteral("clevoRelevant"), platform.clevoRelevant},
          {QStringLiteral("acpiCallAvailable"), platform.acpiCallAvailable},
          {QStringLiteral("mokState"), stateName(platform.mok)},
          {QStringLiteral("mokKnown"), platform.mok != MokState::Unknown},
          {QStringLiteral("mokEnrolled"), platform.mok == MokState::Enrolled}};
}

QVariantList sensorMaps(const BackendCatalog &catalog) {
  QVariantList maps;
  for (const auto &sensor : catalog.sensors())
    maps.push_back(Thermal::toMap(sensor));
  return maps;
}

QVariantList fanMaps(const BackendCatalog &catalog,
                     const ThermalApplication::FanControl &control) {
  QVariantList maps;
  const auto &zones = catalog.zones();
  for (auto fan : catalog.fans()) {
    const auto zone = std::ranges::find_if(zones, [&fan](const auto &candidate) {
      return candidate.targetFanIds.contains(fan.id);
    });
    if (zone != zones.end())
      if (const auto *runtime = control.runtime(zone->id.toStdString()))
        fan.duty = runtime->duty;
    maps.push_back(Thermal::toMap(fan));
  }
  return maps;
}

QVariantList zoneMaps(const BackendCatalog &catalog,
                      const ThermalApplication::FanControl &control) {
  QVariantList maps;
  for (const auto &zone : catalog.zones()) {
    const auto *runtime = control.runtime(zone.id.toStdString());
    auto map = Thermal::toMap(zone);
    map.insert(QStringLiteral("currentDuty"),
               runtime ? runtime->duty : ThermalDomain::kUnknownDuty);
    map.insert(QStringLiteral("controlTemperature"),
               runtime ? runtime->temperature : ThermalDomain::kUnknownTemperature);
    maps.push_back(map);
  }
  return maps;
}

QVariantList backendMaps(const BackendCatalog &catalog) {
  QVariantList maps;
  for (const auto &backend : catalog.backendInfo())
    maps.push_back(Thermal::toMap(backend));
  return maps;
}
}  // namespace

namespace StatusMapping {
QVariantList curveProfiles(const BackendCatalog &catalog,
                           const ThermalApplication::FanControl &control) {
  QVariantList profiles;
  for (const auto &zone : catalog.zones()) {
    const auto zoneId = zone.id.toStdString();
    auto profile = Thermal::toMap(zone);
    profile.insert(QStringLiteral("curveId"), zone.id + QStringLiteral(":curve"));
    profile.insert(QStringLiteral("points"), CurveMapping::toVariants(control.curve(zoneId)));
    profile.insert(QStringLiteral("revision"), control.revision(zoneId));
    profiles.push_back(profile);
  }
  return profiles;
}

QVariantMap status(const BackendCatalog &catalog,
                   const ThermalApplication::FanControl &control,
                   const ThermalApplication::SystemInfoSource &system, const QString &mode) {
  const auto platform = system.snapshot();
  const auto &error = control.lastError();
  const auto state = control.state();
  return {{QStringLiteral("version"), QString::fromLatin1(LinuxThermal::Constants::Version)},
          {QStringLiteral("systemVendor"), QString::fromStdString(platform.vendor)},
          {QStringLiteral("productName"), QString::fromStdString(platform.product)},
          {QStringLiteral("state"), QString::fromLatin1(state.data(), state.size())},
          {QStringLiteral("mode"), mode},
          {QStringLiteral("partialCapability"), control.partialCapability()},
          {QStringLiteral("secureBoot"), secureBootMap(platform)},
          {QStringLiteral("safetyOverride"), control.safetyOverride()},
          {QStringLiteral("sensors"), sensorMaps(catalog)},
          {QStringLiteral("fans"), fanMaps(catalog, control)},
          {QStringLiteral("zones"), zoneMaps(catalog, control)},
          {QStringLiteral("backends"), backendMaps(catalog)},
          {QStringLiteral("curveProfiles"), curveProfiles(catalog, control)},
          {QStringLiteral("lastErrorCode"), error ? QString::fromStdString(error->code) : QString()},
          {QStringLiteral("lastError"), error ? QString::fromStdString(error->message) : QString()}};
}
}  // namespace StatusMapping
