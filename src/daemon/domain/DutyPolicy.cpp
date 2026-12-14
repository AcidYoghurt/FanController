#include "DutyPolicy.h"

#include <algorithm>
#include <numeric>

namespace ThermalDomain {
namespace {
using namespace std::chrono_literals;

constexpr int kDutyStep = 2;
constexpr int kDutyHysteresis = 4;
constexpr int kEmergencyTemperatureMargin = 5;
constexpr int kSampleCount = 8;
// 遥测周期为一秒，预留调度容差以免提前回调使实际变化速率减半。
constexpr auto kWriteInterval = 900ms;
constexpr auto kDecreaseDelay = 5s;

double updateTemperature(DutyState &state, double temperature) {
  if (state.samples.empty()) {
    // 用完整的基线窗口启动，防止首个新样本在平均值中权重过高。
    state.samples.assign(kSampleCount, temperature);
  } else {
    state.samples.pop_front();
    state.samples.push_back(temperature);
  }
  return std::accumulate(state.samples.begin(), state.samples.end(), 0.0) /
         state.samples.size();
}

std::optional<int> limitDutyChange(DutyState &state, int requested,
                                   ControlTime now) {
  const int current = state.duty;
  const bool canWrite =
      !state.lastWrite || now - *state.lastWrite >= kWriteInterval;
  if (requested >= current + kDutyHysteresis) {
    state.decreaseSince = now;
    if (canWrite)
      return std::min(requested, current + kDutyStep);
  } else if (requested <= current - kDutyHysteresis) {
    if (!state.decreaseSince)
      state.decreaseSince = now;
    else if (canWrite && now - *state.decreaseSince >= kDecreaseDelay)
      return std::max(requested, current - kDutyStep);
  } else {
    state.decreaseSince = now;
  }
  return std::nullopt;
}
}  // namespace

DutyDecision evaluateDuty(DutyState &state, const FanCurveLimits &limits,
                         const FanCurve &curve, double temperature,
                         ControlTime now) {
  state.temperature = updateTemperature(state, temperature);
  // 原始温度逼近硬件上限时，立即满速，避免滤波和限速延迟保护。
  const int emergencyThreshold = std::max(
      limits.safetyTemperature, limits.maximumTemperature - kEmergencyTemperatureMargin);
  const bool emergency = temperature >= emergencyThreshold;
  const int requested = emergency || state.temperature >= limits.safetyTemperature
                            ? FanCurvePolicy::kFullDuty
                            : FanCurvePolicy::dutyForTemperature(
                                  curve, state.temperature, limits.minimumDuty);
  if (state.duty == kUnknownDuty)
    return {requested, emergency};
  if (emergency) {
    state.decreaseSince = now;
    return {state.duty == requested ? std::nullopt : std::optional(requested), true};
  }
  return {limitDutyChange(state, requested, now), false};
}
}  // namespace ThermalDomain
