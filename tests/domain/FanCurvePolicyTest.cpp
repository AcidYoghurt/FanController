#include "domain/FanCurvePolicy.h"

#include <cstdlib>
#include <iostream>

using namespace ThermalDomain;

int main() {
  const FanCurve reference{{35, 0}, {60, 50}, {100, 100}};
  FanCurveLimits limits;
  const auto curve = FanCurvePolicy::normalizeDefault(limits, reference);

  if (!FanCurvePolicy::validate(limits, curve) || curve.front().duty != 40 ||
      FanCurvePolicy::dutyForTemperature(curve, 47.5) != 45 ||
      FanCurvePolicy::dutyForTemperature(curve, 80.0) != 75 ||
      FanCurvePolicy::dutyForTemperature(curve, 101.0) != 100 ||
      FanCurvePolicy::dutyForTemperature({}, 50.0) != 100) {
    std::cerr << "Default curve normalization or interpolation failed\n";
    return EXIT_FAILURE;
  }

  if (!FanCurvePolicy::validate(limits, {{35, 40}, {85, 100}}) ||
      FanCurvePolicy::validate(limits, {{35, 40}, {90, 100}}) ||
      FanCurvePolicy::validate(limits, {{35, 39}, {100, 100}}) ||
      FanCurvePolicy::validate(limits, {{35, 40}, {35, 60}, {100, 100}}) ||
      FanCurvePolicy::validate(limits, {{35, 50}, {60, 45}, {100, 100}}) ||
      FanCurvePolicy::validate(limits, FanCurve(33))) {
    std::cerr << "Curve validation accepted unsafe points or rejected a safety endpoint\n";
    return EXIT_FAILURE;
  }

  limits.zeroRpmAllowed = true;
  if (FanCurvePolicy::normalizeDefault(limits, reference).front().duty != 0) {
    std::cerr << "Default zero-RPM point was not preserved\n";
    return EXIT_FAILURE;
  }
}
