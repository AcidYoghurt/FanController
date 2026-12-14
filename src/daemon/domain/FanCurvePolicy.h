#pragma once

#include <string>
#include <vector>

namespace ThermalDomain {

struct FanCurvePoint {
  int temperature = 0;
  int duty = 0;
};

using FanCurve = std::vector<FanCurvePoint>;

struct FanCurveLimits {
  int minimumDuty = 40;
  int maximumDuty = 100;
  int minimumTemperature = 30;
  int maximumTemperature = 100;
  int safetyTemperature = 85;
  bool zeroRpmAllowed = false;
};

namespace FanCurvePolicy {

// 满速占空比；硬件上限之外的策略统一使用该值表达"全力散热"。
inline constexpr int kFullDuty = 100;

// 按硬件能力边界归一化默认曲线，不依赖 Qt 或文件格式。
FanCurve normalizeDefault(const FanCurveLimits &limits,
                          const FanCurve &reference);
// 验证曲线点顺序、范围和安全终点，失败时返回领域错误文本。
bool validate(const FanCurveLimits &limits, const FanCurve &curve,
              std::string *error = nullptr);
// 根据温度插值占空比，并限制在调用方要求的最低值以上。
int dutyForTemperature(const FanCurve &curve, double temperature,
                       int minimumDuty = 40);

}  // namespace FanCurvePolicy
}  // namespace ThermalDomain
