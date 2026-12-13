#pragma once

#include <QVariantList>
#include <QVariantMap>

class BackendCatalog;
namespace ThermalApplication {
class FanControl;
class SystemInfoSource;
}

namespace StatusMapping {
QVariantList curveProfiles(const BackendCatalog &catalog,
                           const ThermalApplication::FanControl &control);
QVariantMap status(const BackendCatalog &catalog,
                   const ThermalApplication::FanControl &control,
                   const ThermalApplication::SystemInfoSource &system, const QString &mode);
}  // namespace StatusMapping
