#pragma once

#include "FanCurvePolicy.h"

#include <chrono>
#include <deque>
#include <optional>

namespace ThermalDomain {

using ControlTime = std::chrono::steady_clock::time_point;

struct DutyState {
  int duty = -1;  // 固件自动控制时没有已知的软件占空比。
  double temperature = -1.0;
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
