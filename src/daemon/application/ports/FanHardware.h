#pragma once

#include "domain/FanCurvePolicy.h"

#include <optional>
#include <string>
#include <vector>

namespace ThermalApplication {

struct ControlError {
  std::string code;
  std::string message;
};

using ControlResult = std::optional<ControlError>;

struct ControlZone {
  std::string id;
  ThermalDomain::FanCurveLimits limits;
  std::optional<double> temperature;
  bool automatic = false;
  bool fullSpeed = false;
  bool customCurve = false;
};

struct HardwareSnapshot {
  std::vector<ControlZone> zones;
  bool hasBackends = false;
  bool partialCapability = false;
};

class FanHardware {
public:
  virtual ~FanHardware() = default;

  // 返回由调用方持有的快照。只有探测会重建设备拓扑。
  [[nodiscard]] virtual HardwareSnapshot probe() = 0;
  [[nodiscard]] virtual HardwareSnapshot refresh() = 0;
  [[nodiscard]] virtual ControlResult setAutomatic(const std::string &zoneId) = 0;
  [[nodiscard]] virtual ControlResult setFullSpeed(const std::string &zoneId) = 0;
  [[nodiscard]] virtual ControlResult setDuty(const std::string &zoneId, int percent) = 0;
};

}  // namespace ThermalApplication
