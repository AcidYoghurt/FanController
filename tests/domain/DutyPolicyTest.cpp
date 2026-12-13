#include "domain/DutyPolicy.h"

#include <chrono>
#include <cstdlib>
#include <iostream>

using namespace ThermalDomain;

int main() {
  const FanCurve curve{{35, 40}, {50, 45}, {70, 70}, {85, 100}};
  FanCurveLimits limits;
  DutyState state;
  const auto start = ControlTime{};

  const auto initial = evaluateDuty(state, limits, curve, 40.0, start);
  if (!initial.duty || *initial.duty != 42 || state.samples.size() != 8) {
    std::cerr << "Initial duty decision is incorrect\n";
    return EXIT_FAILURE;
  }

  const auto emergency = evaluateDuty(state, limits, curve, 100.0,
                                      start + std::chrono::seconds(1));
  if (!emergency.duty || *emergency.duty != 100 || !emergency.emergency) {
    std::cerr << "Emergency duty decision is not immediate\n";
    return EXIT_FAILURE;
  }

  state.duty = 100;
  state.lastWrite = start;
  const auto delayed = evaluateDuty(state, limits, curve, 35.0,
                                    start + std::chrono::seconds(1));
  if (delayed.duty) {
    std::cerr << "Duty decrease bypassed the slew interval\n";
    return EXIT_FAILURE;
  }
  const auto decreased = evaluateDuty(state, limits, curve, 35.0,
                                      start + std::chrono::seconds(6));
  if (!decreased.duty || *decreased.duty != 98) {
    std::cerr << "Duty decrease did not respect the delay and step\n";
    return EXIT_FAILURE;
  }
}
