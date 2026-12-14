#pragma once

#include "FanCurvePolicy.h"

#include <chrono>
#include <deque>
#include <optional>

namespace ThermalDomain {

using ControlTime = std::chrono::steady_clock::time_point;

// 固件自动控制或读数不可用时，软件侧没有已知值；跨层边界也使用同一哨兵。
inline constexpr int kUnknownDuty = -1;
inline constexpr double kUnknownTemperature = -1.0;

struct DutyState {
  int duty = kUnknownDuty;
  double temperature = kUnknownTemperature;
  std::deque<double> samples;
  std::optional<ControlTime> lastWrite;
  std::optional<ControlTime> decreaseSince;
};

struct DutyDecision {
  std::optional<int> duty;
  bool emergency = false;
};

// 更新温度窗口和降速等待。实际写入成功后由调用者记录占空比和时间。
DutyDecision evaluateDuty(DutyState &state, const FanCurveLimits &limits,
                         const FanCurve &curve, double temperature,
                         ControlTime now);

}  // namespace ThermalDomain
