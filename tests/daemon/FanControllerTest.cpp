#include "FanControllerTest.h"

#include "FanControllerTestSupport.h"
#include "config/FanCurveConfig.h"
#include "config/JsonCurveRepository.h"
#include "control/FanController.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>
#include <QtMath>

#include <algorithm>

using FanControllerTestSupport::mockController;
using FanControllerTestSupport::testCurvePoint;

void FanControllerTest::modeParsing() {
  QCOMPARE(FanController::modeFromString(u"auto"), FanController::Mode::Automatic);
  QCOMPARE(FanController::modeFromString(u"FULL-SPEED"),
           FanController::Mode::FullSpeed);
  QCOMPARE(FanController::modeFromString(u"custom-curve"),
           FanController::Mode::CustomCurve);
  QCOMPARE(FanController::modeFromString(u"quiet"),
           FanController::Mode::Unknown);
}

void FanControllerTest::modeNames() {
  QCOMPARE(FanController::modeToString(FanController::Mode::Automatic),
           QStringLiteral("automatic"));
  QCOMPARE(FanController::modeToString(FanController::Mode::FullSpeed),
           QStringLiteral("full-speed"));
  QCOMPARE(FanController::modeToString(FanController::Mode::CustomCurve),
           QStringLiteral("custom-curve"));
}

void FanControllerTest::defaultCurveIsSafe() {
  QString error;
  QVERIFY2(
      FanController::validateCurve(FanController::defaultCurve(), &error),
      qPrintable(error));
}

void FanControllerTest::defaultCurveMatchesYamlReference() {
  const auto curve = FanCurveConfig::loadFile(
      QStringLiteral(LINUX_THERMAL_DEFAULT_CURVE_SOURCE_PATH));
  QCOMPARE(curve.size(), 10);
  QCOMPARE(curve.at(0).toMap().value(QStringLiteral("temperature")).toInt(), 35);
  QCOMPARE(curve.at(0).toMap().value(QStringLiteral("duty")).toInt(), 0);
  QCOMPARE(curve.at(1).toMap().value(QStringLiteral("temperature")).toInt(), 40);
  QCOMPARE(curve.at(1).toMap().value(QStringLiteral("duty")).toInt(), 30);
  QCOMPARE(curve.at(9).toMap().value(QStringLiteral("temperature")).toInt(), 100);
  QCOMPARE(curve.at(9).toMap().value(QStringLiteral("duty")).toInt(), 100);
}

void FanControllerTest::createsAndKeepsDefaultCurveBackup() {
  QTemporaryDir directory;
  QVERIFY(directory.isValid());
  const auto configPath = directory.filePath(QStringLiteral("default-fan-curve.yaml"));
  QFile source(QStringLiteral(LINUX_THERMAL_DEFAULT_CURVE_SOURCE_PATH));
  QVERIFY(source.open(QIODevice::ReadOnly));
  const auto original = source.readAll();
  source.close();

  QFile config(configPath);
  QVERIFY(config.open(QIODevice::WriteOnly));
  QCOMPARE(config.write(original), original.size());
  config.close();

  qputenv("LINUX_THERMAL_DEFAULT_CURVE_CONFIG", configPath.toUtf8());
  const auto backupPath =
      directory.filePath(QStringLiteral(".default-fan-curve.yaml.backup"));
  QVERIFY(!QFileInfo::exists(backupPath));
  QString error;
  const auto first = FanCurveConfig::loadDefault(&error);
  QVERIFY2(!first.isEmpty(), qPrintable(error));
  QVERIFY(QFileInfo::exists(backupPath));

  QVERIFY(config.open(QIODevice::WriteOnly | QIODevice::Truncate));
  const QByteArray edited(
      "curve:\n"
      "  points:\n"
      "    - temperature: 30\n"
      "      duty: 100\n");
  QCOMPARE(config.write(edited), edited.size());
  config.close();
  const auto second = FanCurveConfig::loadDefault(&error);
  QCOMPARE(second, first);
  qunsetenv("LINUX_THERMAL_DEFAULT_CURVE_CONFIG");
}

void FanControllerTest::rejectsUnsafeCurves() {
  auto lowDuty = FanController::defaultCurve();
  auto first = lowDuty.first().toMap();
  first.insert(QStringLiteral("duty"), 20);
  lowDuty[0] = first;
  QVERIFY(!FanController::validateCurve(lowDuty));

  auto decreasing = FanController::defaultCurve();
  auto second = decreasing.at(1).toMap();
  second.insert(QStringLiteral("duty"), 39);
  decreasing[1] = second;
  QVERIFY(!FanController::validateCurve(decreasing));

  auto noEmergency = FanController::defaultCurve();
  auto last = noEmergency.last().toMap();
  last.insert(QStringLiteral("duty"), 95);
  noEmergency[noEmergency.size() - 1] = last;
  QVERIFY(!FanController::validateCurve(noEmergency));
}

void FanControllerTest::fullSpeedToCustomCurveAppliesTargetImmediately() {
  auto controller = mockController();
  QString error;
  QVERIFY2(controller.initialize(&error), qPrintable(error));
  QVERIFY2(controller.setMode(FanController::Mode::FullSpeed, &error),
           qPrintable(error));

  auto status = controller.status();
  auto zones = status.value(QStringLiteral("zones")).toList();
  QVERIFY(!zones.isEmpty());
  QCOMPARE(zones.constFirst().toMap()
               .value(QStringLiteral("currentDuty"))
               .toInt(),
           100);

  QVERIFY2(controller.setMode(FanController::Mode::CustomCurve, &error),
           qPrintable(error));
  status = controller.status();
  zones = status.value(QStringLiteral("zones")).toList();
  const auto duty = zones.constFirst().toMap()
                        .value(QStringLiteral("currentDuty"))
                        .toInt();
  QVERIFY2(duty >= 0 && duty < 100,
           qPrintable(QStringLiteral("Expected immediate curve duty, got %1%")
                          .arg(duty)));
}

void FanControllerTest::sleepResumeReappliesSelectedMode() {
  auto controller = mockController();
  QString error;
  QVERIFY2(controller.initialize(&error), qPrintable(error));
  QVERIFY2(controller.setMode(FanController::Mode::FullSpeed, &error),
           qPrintable(error));
  controller.prepareForSleep(true);
  QCOMPARE(controller.mode(), FanController::Mode::FullSpeed);
  controller.prepareForSleep(false);
  QCOMPARE(controller.mode(), FanController::Mode::FullSpeed);
}

void FanControllerTest::isolatedTemperatureSpikeDoesNotJumpFanDuty() {
  auto controller = mockController();
  QString error;
  QVERIFY2(controller.initialize(&error), qPrintable(error));
  const QString sensorId = QStringLiteral("mock:cpu:package");
  QVERIFY(controller.setMockSensorTemperature(sensorId, 60.0));
  QVERIFY2(controller.setMode(FanController::Mode::CustomCurve, &error),
           qPrintable(error));

  const auto currentDuty = [&controller] {
    return FanControllerTestSupport::currentDutyForZone(
        controller, QStringLiteral("mock:cpu:zone"));
  };

  const int baselineDuty = currentDuty();
  QVERIFY(baselineDuty >= 0);
  QVERIFY(controller.setMockSensorTemperature(sensorId, 73.0));
  QCOMPARE(currentDuty(), baselineDuty);
  QVERIFY(controller.setMockSensorTemperature(sensorId, 60.0));
  QCOMPARE(currentDuty(), baselineDuty);
}

void FanControllerTest::movingAverageRequiresSustainedRiseButEmergencyIsImmediate() {
  auto controller = mockController();
  QString error;
  QVERIFY2(controller.initialize(&error), qPrintable(error));
  const QString sensorId = QStringLiteral("mock:cpu:package");
  QVERIFY(controller.setMockSensorTemperature(sensorId, 60.0));
  QVERIFY2(controller.setMode(FanController::Mode::CustomCurve, &error),
           qPrintable(error));

  const auto currentDuty = [&controller] {
    return FanControllerTestSupport::currentDutyForZone(
        controller, QStringLiteral("mock:cpu:zone"));
  };

  int previousDuty = currentDuty();
  for (int sample = 0; sample < 5; ++sample) {
    QTest::qWait(1050);
    QVERIFY(controller.setMockSensorTemperature(sensorId, 80.0));
    const int nextDuty = currentDuty();
    QVERIFY2(nextDuty <= previousDuty + 2,
             qPrintable(QStringLiteral("Averaged duty jumped from %1% to %2%")
                            .arg(previousDuty)
                            .arg(nextDuty)));
    previousDuty = nextDuty;
  }
  QVERIFY(previousDuty > 50);

  QVERIFY(controller.setMockSensorTemperature(sensorId, 95.0));
  QCOMPARE(currentDuty(), 100);
  QVERIFY(controller.status()
              .value(QStringLiteral("safetyOverride"))
              .toBool());
}

void FanControllerTest::isolatedCurveSafetySpikeDoesNotForceFullSpeed() {
  auto controller = mockController();
  QString error;
  QVERIFY2(controller.initialize(&error), qPrintable(error));
  const QString sensorId = QStringLiteral("mock:cpu:package");
  QVERIFY(controller.setMockSensorTemperature(sensorId, 60.0));
  QVERIFY2(controller.setMode(FanController::Mode::CustomCurve, &error),
           qPrintable(error));
  const int baseline = controller.status()
                           .value(QStringLiteral("zones"))
                           .toList()
                           .constFirst()
                           .toMap()
                           .value(QStringLiteral("currentDuty"))
                           .toInt();

  QVERIFY(controller.setMockSensorTemperature(sensorId, 89.0));
  QCOMPARE(controller.status()
               .value(QStringLiteral("zones"))
               .toList()
               .constFirst()
               .toMap()
               .value(QStringLiteral("currentDuty"))
               .toInt(),
           baseline);
  QVERIFY(!controller.status()
               .value(QStringLiteral("safetyOverride"))
               .toBool());
}

void FanControllerTest::customCurveChangesAreSlewRateLimited() {
  auto controller = mockController();
  QString error;
  QVERIFY2(controller.initialize(&error), qPrintable(error));
  const QString sensorId = QStringLiteral("mock:cpu:package");
  QVERIFY(controller.setMockSensorTemperature(sensorId, 60.0));
  QVERIFY2(controller.setMode(FanController::Mode::CustomCurve, &error),
           qPrintable(error));

  const auto currentDuty = [&controller] {
    return FanControllerTestSupport::currentDutyForZone(
        controller, QStringLiteral("mock:cpu:zone"));
  };
  const int baseline = currentDuty();
  const QVariantList highCurve{
      testCurvePoint(30, 80), testCurvePoint(84, 80),
      testCurvePoint(85, 100)};
  QVERIFY2(controller.setCurveForZone(QStringLiteral("mock:cpu:zone"),
                                      highCurve, &error),
           qPrintable(error));
  QCOMPARE(currentDuty(), baseline);

  int previousDuty = currentDuty();
  for (int sample = 0; sample < 4; ++sample) {
    QTest::qWait(1050);
    QVERIFY(controller.setMockSensorTemperature(sensorId, 60.0));
    const int nextDuty = currentDuty();
    QCOMPARE(nextDuty, previousDuty + 2);
    previousDuty = nextDuty;
  }
}

void FanControllerTest::persistsCurveAcrossRestart() {
  QTemporaryDir directory;
  QVERIFY(directory.isValid());
  const auto path = directory.filePath(QStringLiteral("curve.json"));

  auto savedCurve = FanController::defaultCurve();
  auto middle = savedCurve.at(4).toMap();
  middle.insert(QStringLiteral("duty"), 55);
  savedCurve[4] = middle;

  {
    auto controller = mockController(path);
    QString error;
    QVERIFY2(controller.initialize(&error), qPrintable(error));
    QVERIFY2(controller.setCurve(savedCurve, &error), qPrintable(error));
  }

  {
    auto controller = mockController(path);
    QString error;
    QVERIFY2(controller.initialize(&error), qPrintable(error));
    QCOMPARE(controller.curve(), savedCurve);
  }
}

void FanControllerTest::loadsLegacyCurveArray() {
  QTemporaryDir directory;
  QVERIFY(directory.isValid());
  const auto path = directory.filePath(QStringLiteral("legacy.json"));
  {
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray legacy = R"([{"temperature":35,"duty":49},{"temperature":100,"duty":100}])";
    QCOMPARE(file.write(legacy), legacy.size());
  }

  auto controller = mockController(path);
  QVERIFY(controller.initialize());
  QCOMPARE(controller.curve(),
           QVariantList({testCurvePoint(35, 49), testCurvePoint(100, 100)}));
}

void FanControllerTest::roundTripsMultiZoneCurveObject() {
  QTemporaryDir directory;
  QVERIFY(directory.isValid());
  const auto path = directory.filePath(QStringLiteral("zones.json"));
  JsonCurveRepository repository(path);
  const std::map<std::string, ThermalDomain::FanCurve> curves{
      {"cpu", {{35, 40}, {100, 100}}},
      {"gpu", {{40, 45}, {100, 100}}}};
  std::string error;
  QVERIFY2(repository.save(curves, &error), error.c_str());
  {
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QVERIFY(QJsonDocument::fromJson(file.readAll()).isObject());
  }

  std::map<std::string, ThermalDomain::FanCurve> reloaded;
  QVERIFY2(repository.load("cpu", &reloaded, &error), error.c_str());
  QCOMPARE(reloaded.size(), curves.size());
  QCOMPARE(reloaded.at("cpu").front().duty, 40);
  QCOMPARE(reloaded.at("gpu").front().duty, 45);
  QCOMPARE(reloaded.at("gpu").back().temperature, 100);
}

void FanControllerTest::interpolatesCurve() {
  const auto curve = FanController::defaultCurve();
  QCOMPARE(FanController::dutyForTemperature(curve, 35.0), 40);
  QCOMPARE(FanController::dutyForTemperature(curve, 45.0), 40);
  QCOMPARE(FanController::dutyForTemperature(curve, 50.0), 45);
  QCOMPARE(FanController::dutyForTemperature(curve, 70.0), 70);
  QCOMPARE(FanController::dutyForTemperature(curve, 85.0), 85);
  QCOMPARE(FanController::dutyForTemperature(curve, 95.0), 95);
}

void FanControllerTest::interpolatesEveryDefaultCurveSegment() {
  const auto curve = FanController::defaultCurve();
  QVERIFY(curve.size() >= 2);

  for (qsizetype index = 1; index < curve.size(); ++index) {
    const auto lower = curve.at(index - 1).toMap();
    const auto upper = curve.at(index).toMap();
    const int lowerTemperature =
        lower.value(QStringLiteral("temperature")).toInt();
    const int upperTemperature =
        upper.value(QStringLiteral("temperature")).toInt();
    const int lowerDuty = lower.value(QStringLiteral("duty")).toInt();
    const int upperDuty = upper.value(QStringLiteral("duty")).toInt();
    const double sampleTemperature =
        (lowerTemperature + upperTemperature) / 2.0;
    const int expectedDuty = qBound(
        40, qRound(lowerDuty + 0.5 * (upperDuty - lowerDuty)), 100);

    QCOMPARE(FanController::dutyForTemperature(curve, sampleTemperature),
             expectedDuty);
  }
}

void FanControllerTest::customCurveRuntimeStressCoversEverySegment() {
  QTemporaryDir directory;
  QVERIFY(directory.isValid());
  auto controller = mockController(
      directory.filePath(QStringLiteral("stress-curves.json")));
  QString error;
  QVERIFY2(controller.initialize(&error), qPrintable(error));

  const QString zoneId = QStringLiteral("mock:cpu:zone");
  const QString sensorId = QStringLiteral("mock:cpu:package");
  const QString fanId = QStringLiteral("mock:cpu:fan0");
  const QVariantList curve{
      testCurvePoint(35, 30), testCurvePoint(40, 35),
      testCurvePoint(45, 40), testCurvePoint(50, 45),
      testCurvePoint(55, 50), testCurvePoint(60, 55),
      testCurvePoint(65, 60), testCurvePoint(70, 70),
      testCurvePoint(75, 85), testCurvePoint(85, 100),
  };
  QVERIFY2(controller.setCurveForZone(zoneId, curve, &error),
           qPrintable(error));

  constexpr int SweepCount = 32;
  for (int sweep = 0; sweep < SweepCount; ++sweep) {
    for (qsizetype index = 1; index < curve.size(); ++index) {
      const auto lower = curve.at(index - 1).toMap();
      const auto upper = curve.at(index).toMap();
      const int lowerTemperature =
          lower.value(QStringLiteral("temperature")).toInt();
      const int upperTemperature =
          upper.value(QStringLiteral("temperature")).toInt();
      const int lowerDuty = lower.value(QStringLiteral("duty")).toInt();
      const int upperDuty = upper.value(QStringLiteral("duty")).toInt();
      const double sampleTemperature =
          (lowerTemperature + upperTemperature) / 2.0;
      const int expectedDuty =
          qRound(lowerDuty + 0.5 * (upperDuty - lowerDuty));

      QVERIFY2(controller.setMode(FanController::Mode::Automatic, &error),
               qPrintable(error));
      QVERIFY(controller.setMockSensorTemperature(sensorId,
                                                  sampleTemperature));
      QVERIFY2(controller.setMode(FanController::Mode::CustomCurve, &error),
               qPrintable(error));

      const auto status = controller.status();
      const auto zones = status.value(QStringLiteral("zones")).toList();
      const auto fans = status.value(QStringLiteral("fans")).toList();
      const auto zone = std::find_if(
          zones.cbegin(), zones.cend(), [&zoneId](const auto &value) {
            return value.toMap().value(QStringLiteral("zoneId")).toString() ==
                   zoneId;
          });
      const auto fan = std::find_if(
          fans.cbegin(), fans.cend(), [&fanId](const auto &value) {
            return value.toMap().value(QStringLiteral("fanId")).toString() ==
                   fanId;
          });
      QVERIFY(zone != zones.cend());
      QVERIFY(fan != fans.cend());
      QCOMPARE(zone->toMap().value(QStringLiteral("currentDuty")).toInt(),
               expectedDuty);
      QCOMPARE(fan->toMap().value(QStringLiteral("duty")).toInt(),
               expectedDuty);
      QCOMPARE(fan->toMap().value(QStringLiteral("rpm")).toInt(),
               700 + expectedDuty * 44);
    }
  }

  // The curve safety point is handled by the normal slew limiter. Only a
  // temperature within 5 C of the hardware maximum is an immediate
  // emergency override.
  QVERIFY(controller.setMockSensorTemperature(sensorId, 95.0));
  const auto status = controller.status();
  QVERIFY(status.value(QStringLiteral("safetyOverride")).toBool());
  const auto zones = status.value(QStringLiteral("zones")).toList();
  const auto cpuZone = std::find_if(
      zones.cbegin(), zones.cend(), [&zoneId](const auto &value) {
        return value.toMap().value(QStringLiteral("zoneId")).toString() ==
               zoneId;
      });
  QVERIFY(cpuZone != zones.cend());
  QCOMPARE(cpuZone->toMap().value(QStringLiteral("currentDuty")).toInt(),
           100);
}
