#include "FanCurvePolicy.h"

#include <algorithm>
#include <cmath>

namespace ThermalDomain::FanCurvePolicy {
namespace {
constexpr std::size_t kMinimumPointCount = 2;
constexpr std::size_t kMaximumPointCount = 32;

bool invalid(std::string *error, const char *message) {
  if (error)
    *error = message;
  return false;
}
}  // namespace

FanCurve normalizeDefault(const FanCurveLimits &limits,
                          const FanCurve &reference) {
  FanCurve curve;
  curve.reserve(reference.size());
  for (const auto &point : reference) {
    const int minimumDuty =
        limits.zeroRpmAllowed && point.duty == 0 ? 0 : limits.minimumDuty;
    curve.push_back({
        std::clamp(point.temperature, limits.minimumTemperature,
                   limits.maximumTemperature),
        std::clamp(point.duty, minimumDuty, limits.maximumDuty)});
  }
  return curve;
}

bool validate(const FanCurveLimits &limits, const FanCurve &curve,
              std::string *error) {
  if (curve.size() < kMinimumPointCount || curve.size() > kMaximumPointCount)
    return invalid(error, "A fan curve must contain between two and 32 points.");

  for (std::size_t index = 0; index < curve.size(); ++index) {
    const auto &point = curve[index];
    if (point.temperature < limits.minimumTemperature ||
        point.temperature > limits.maximumTemperature ||
        point.duty < limits.minimumDuty || point.duty > limits.maximumDuty)
      return invalid(
          error, "Curve points must remain inside the zone safety limits.");
    // 温度必须严格递增，占空比不得回退；首个点没有前驱，跳过比较。
    if (index > 0) {
      const auto &previous = curve[index - 1];
      if (point.temperature <= previous.temperature || point.duty < previous.duty)
        return invalid(error, "Curve points must increase in order.");
    }
  }

  const auto &endpoint = curve.back();
  const bool validEndpoint = endpoint.temperature == limits.maximumTemperature ||
                             endpoint.temperature == limits.safetyTemperature;
  if (!validEndpoint || endpoint.duty != limits.maximumDuty)
    return invalid(error, "The curve endpoint must be fixed at the zone maximum "
                          "temperature and maximum duty.");
  return true;
}

int dutyForTemperature(const FanCurve &curve, double temperature,
                       int minimumDuty) {
  if (curve.empty())
    return kFullDuty;
  if (temperature <= curve.front().temperature)
    return std::clamp(curve.front().duty, minimumDuty, kFullDuty);
  for (std::size_t index = 1; index < curve.size(); ++index) {
    const auto &lower = curve[index - 1];
    const auto &upper = curve[index];
    if (temperature <= upper.temperature) {
      const double ratio = (temperature - lower.temperature) /
                           static_cast<double>(upper.temperature - lower.temperature);
      const auto duty = lower.duty + ratio * (upper.duty - lower.duty);
      return std::clamp(static_cast<int>(std::lround(duty)), minimumDuty,
                        kFullDuty);
    }
  }
  return kFullDuty;
}
}  // namespace ThermalDomain::FanCurvePolicy
