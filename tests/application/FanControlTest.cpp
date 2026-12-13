#include "application/FanControl.h"

#include <cstdlib>
#include <iostream>

namespace {
using namespace ThermalApplication;
using ThermalDomain::ControlTime;
using ThermalDomain::FanCurve;

constexpr auto kZone = "cpu";
const FanCurve kDefaultCurve{{35, 40}, {60, 55}, {100, 100}};
const FanCurve kEditedCurve{{35, 45}, {60, 60}, {100, 100}};

class FakeHardware final : public FanHardware {
public:
  HardwareSnapshot probe() override { return refresh(); }
  HardwareSnapshot refresh() override {
    return {{{kZone, {}, temperature, true, true, true}}, true, false};
  }
  ControlResult setAutomatic(const std::string &) override { return write(-1); }
  ControlResult setFullSpeed(const std::string &) override { return write(100); }
  ControlResult setDuty(const std::string &, int percent) override {
    return write(percent);
  }

  std::optional<double> temperature = 45.0;
  std::vector<int> writes;
  bool failNextWrite = false;

private:
  ControlResult write(int duty) {
    if (failNextWrite) {
      failNextWrite = false;
      return ControlError{"fixture.write-failed", "Device write failed"};
    }
    writes.push_back(duty);
    return {};
  }
};

class FakeRepository final : public CurveRepository {
public:
  bool load(const std::string &, std::map<std::string, FanCurve> *curves,
            std::string *) override {
    *curves = saved;
    return true;
  }
  bool save(const std::map<std::string, FanCurve> &curves,
            std::string *error) override {
    if (failSave) {
      *error = "Save failed";
      return false;
    }
    saved = curves;
    return true;
  }

  std::map<std::string, FanCurve> saved;
  bool failSave = false;
};

struct Fixture {
  FakeHardware hardware;
  FakeRepository repository;
  FanControl control{hardware, repository, [] { return kDefaultCurve; }};
  ControlTime now{};
};

bool controlsModesAndRestoresAutomatic() {
  Fixture test;
  if (test.control.initialize() || test.control.state() != "ready" ||
      test.control.setMode(Mode::FullSpeed, test.now) ||
      test.control.mode() != Mode::FullSpeed)
    return false;

  if (test.control.prepareForSleep(true, test.now) ||
      !test.control.prepareForSleep(false, test.now) ||
      test.control.setMode(Mode::Automatic, test.now))
    return false;

  return test.control.mode() == Mode::Automatic &&
         test.hardware.writes == std::vector{100, -1, 100, -1};
}

bool reportsFailedModeChange() {
  Fixture test;
  if (test.control.initialize())
    return false;

  test.hardware.failNextWrite = true;
  const auto failure = test.control.setMode(Mode::FullSpeed, test.now);
  return failure && failure->code == "fixture.write-failed" &&
         test.control.mode() == Mode::Automatic && test.hardware.writes.empty() &&
         test.control.runtime(kZone)->duty == -1;
}

bool failsSafeWhenTelemetryDisappearsOrOverheats() {
  Fixture test;
  if (test.control.initialize() || test.control.setMode(Mode::CustomCurve, test.now) ||
      test.hardware.writes != std::vector{46})
    return false;

  test.hardware.temperature = 95.0;
  test.control.refresh(test.now);
  if (!test.control.safetyOverride() || test.hardware.writes.back() != 100 ||
      test.hardware.writes.size() != 2)
    return false;

  test.hardware.temperature = std::nullopt;
  test.control.refresh(test.now);
  return test.control.safetyOverride() && test.hardware.writes.size() == 3 &&
         test.hardware.writes.back() == 100;
}

bool rollsBackCurveOnSaveOrHardwareFailure() {
  Fixture test;
  if (test.control.initialize() || test.control.setCurve(kZone, kEditedCurve, test.now) ||
      test.control.setMode(Mode::CustomCurve, test.now))
    return false;

  test.repository.failSave = true;
  const auto saveFailure = test.control.resetCurve(kZone, test.now);
  if (!saveFailure || saveFailure->code != "curve.save-failed" ||
      test.control.curve(kZone).front().duty != kEditedCurve.front().duty)
    return false;

  // 传感器故障保护即使在降速等待期也会尝试写入。
  test.repository.failSave = false;
  test.hardware.temperature = std::nullopt;
  test.control.refresh(test.now);
  test.hardware.failNextWrite = true;
  const auto commandFailure = test.control.resetCurve(kZone, test.now);
  return commandFailure && commandFailure->code == "fixture.write-failed" &&
         test.control.curve(kZone).front().duty == kEditedCurve.front().duty &&
         test.repository.saved.at(kZone).front().duty == kEditedCurve.front().duty &&
         test.control.revision(kZone) == 2;
}

bool loadsSavedCurveAndResetsToDefault() {
  Fixture test;
  test.repository.saved[kZone] = kEditedCurve;
  if (test.control.initialize() ||
      test.control.curve(kZone).front().duty != kEditedCurve.front().duty ||
      test.control.resetCurve(kZone, test.now))
    return false;
  return test.control.curve(kZone).front().duty == kDefaultCurve.front().duty &&
         test.repository.saved.at(kZone).front().duty == kDefaultCurve.front().duty;
}
}  // namespace

int main() {
  if (!controlsModesAndRestoresAutomatic()) {
    std::cerr << "Mode transitions or sleep recovery failed\n";
    return EXIT_FAILURE;
  }
  if (!reportsFailedModeChange()) {
    std::cerr << "Failed command changed mode or reported duty\n";
    return EXIT_FAILURE;
  }
  if (!failsSafeWhenTelemetryDisappearsOrOverheats()) {
    std::cerr << "Emergency control failed\n";
    return EXIT_FAILURE;
  }
  if (!rollsBackCurveOnSaveOrHardwareFailure()) {
    std::cerr << "Curve rollback failed\n";
    return EXIT_FAILURE;
  }
  if (!loadsSavedCurveAndResetsToDefault()) {
    std::cerr << "Curve load or reset failed\n";
    return EXIT_FAILURE;
  }
}
