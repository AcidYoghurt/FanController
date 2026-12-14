#pragma once

#include <QObject>

// 覆盖 Clevo 适配器与系统信息探测。
class PlatformDetectionTest final : public QObject {
  Q_OBJECT

private slots:
  void clevoAcpiResponseStopsAtFirstNull();
  void clevoPacksDutyForEveryEcFanSlot();
  void clevoPrefersPackageTemperatureOverHottestCore();
  void clevoFallsBackToHottestTemperatureWithoutPackageLabel();
  void clevoPrefersAmdTctlForFanControl();
  void clevoPublishesOnlyTheTwoPhysicalFans();
  void detectsSecureBootEfiVariable();
  void reportsNonEfiBootSeparately();
  void parsesMokEnrollmentStates();
  void secureBootRequiresKeyEnrollmentOnVerifiedClevoHardware();
};
