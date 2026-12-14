#pragma once

#include <QObject>

// 覆盖控制模式、曲线安全与持久化行为。
class FanControllerTest final : public QObject {
  Q_OBJECT

private slots:
  void modeParsing();
  void modeNames();
  void defaultCurveIsSafe();
  void defaultCurveMatchesYamlReference();
  void createsAndKeepsDefaultCurveBackup();
  void rejectsUnsafeCurves();
  void fullSpeedToCustomCurveAppliesTargetImmediately();
  void sleepResumeReappliesSelectedMode();
  void isolatedTemperatureSpikeDoesNotJumpFanDuty();
  void movingAverageRequiresSustainedRiseButEmergencyIsImmediate();
  void isolatedCurveSafetySpikeDoesNotForceFullSpeed();
  void customCurveChangesAreSlewRateLimited();
  void persistsCurveAcrossRestart();
  void loadsLegacyCurveArray();
  void roundTripsMultiZoneCurveObject();
  void interpolatesCurve();
  void interpolatesEveryDefaultCurveSegment();
  void customCurveRuntimeStressCoversEverySegment();
};
