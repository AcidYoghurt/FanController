#include "PlatformDetectionTest.h"

#include "FanControllerTestSupport.h"
#include "adapters/SystemInformation.h"
#include "adapters/backends/ClevoBackend.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

using FanControllerTestSupport::mockController;

void PlatformDetectionTest::clevoAcpiResponseStopsAtFirstNull() {
  QByteArray response("0x69\0alled", 10);
  QCOMPARE(ClevoBackend::normalizeAcpiResponse(response),
           QByteArray("0x69"));
  QCOMPARE(ClevoBackend::normalizeAcpiResponse(QByteArray(" 0x68\n")),
           QByteArray("0x68"));
  QCOMPARE(ClevoBackend::normalizeAcpiResponse(
               QByteArray("Error: AE_BAD_PARAMETER\0garbage", 31)),
           QByteArray("Error: AE_BAD_PARAMETER"));
}

void PlatformDetectionTest::clevoPacksDutyForEveryEcFanSlot() {
  QCOMPARE(ClevoBackend::packedDutyPayload(40), quint32(0x66666666));
  QCOMPARE(ClevoBackend::packedDutyPayload(50), quint32(0x80808080));
  QCOMPARE(ClevoBackend::packedDutyPayload(100), quint32(0xffffffff));
  QCOMPARE(ClevoBackend::unusedFanAutoMask(), quint32(0x0000000c));
}

void PlatformDetectionTest::clevoPrefersPackageTemperatureOverHottestCore() {
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const auto hwmon = root.filePath(QStringLiteral("hwmon0"));
  QVERIFY(QDir().mkpath(hwmon));
  const auto writeFile = [&hwmon](const QString &name,
                                  const QByteArray &contents) {
    QFile file(hwmon + u'/' + name);
    return file.open(QIODevice::WriteOnly) &&
           file.write(contents) == contents.size();
  };
  QVERIFY(writeFile(QStringLiteral("name"), "coretemp\n"));
  QVERIFY(writeFile(QStringLiteral("temp1_label"), "Package id 0\n"));
  QVERIFY(writeFile(QStringLiteral("temp1_input"), "60000\n"));
  QVERIFY(writeFile(QStringLiteral("temp2_label"), "Core 0\n"));
  QVERIFY(writeFile(QStringLiteral("temp2_input"), "73000\n"));

  QCOMPARE(ClevoBackend::cpuPackageTemperature(root.path()), 60.0);
}

void PlatformDetectionTest::clevoFallsBackToHottestTemperatureWithoutPackageLabel() {
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const auto hwmon = root.filePath(QStringLiteral("hwmon0"));
  QVERIFY(QDir().mkpath(hwmon));
  const auto writeFile = [&hwmon](const QString &name,
                                  const QByteArray &contents) {
    QFile file(hwmon + u'/' + name);
    return file.open(QIODevice::WriteOnly) &&
           file.write(contents) == contents.size();
  };
  QVERIFY(writeFile(QStringLiteral("name"), "coretemp\n"));
  QVERIFY(writeFile(QStringLiteral("temp1_label"), "Core 0\n"));
  QVERIFY(writeFile(QStringLiteral("temp1_input"), "61000\n"));
  QVERIFY(writeFile(QStringLiteral("temp2_label"), "Core 4\n"));
  QVERIFY(writeFile(QStringLiteral("temp2_input"), "73000\n"));

  QCOMPARE(ClevoBackend::cpuPackageTemperature(root.path()), 73.0);
}

void PlatformDetectionTest::clevoPrefersAmdTctlForFanControl() {
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const auto hwmon = root.filePath(QStringLiteral("hwmon0"));
  QVERIFY(QDir().mkpath(hwmon));
  const auto writeFile = [&hwmon](const QString &name,
                                  const QByteArray &contents) {
    QFile file(hwmon + u'/' + name);
    return file.open(QIODevice::WriteOnly) &&
           file.write(contents) == contents.size();
  };
  QVERIFY(writeFile(QStringLiteral("name"), "k10temp\n"));
  QVERIFY(writeFile(QStringLiteral("temp1_label"), "Tctl\n"));
  QVERIFY(writeFile(QStringLiteral("temp1_input"), "68000\n"));
  QVERIFY(writeFile(QStringLiteral("temp2_label"), "Tdie\n"));
  QVERIFY(writeFile(QStringLiteral("temp2_input"), "58000\n"));

  QCOMPARE(ClevoBackend::cpuPackageTemperature(root.path()), 68.0);
}

void PlatformDetectionTest::clevoPublishesOnlyTheTwoPhysicalFans() {
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const auto writeRpm = [&root](int index, int rpm) {
    const auto directory =
        root.filePath(QStringLiteral("INTC10A2:0%1").arg(index));
    if (!QDir().mkpath(directory))
      return false;
    QFile file(directory + QStringLiteral("/fan_speed_rpm"));
    const auto contents = QByteArray::number(rpm) + '\n';
    return file.open(QIODevice::WriteOnly) &&
           file.write(contents) == contents.size();
  };
  QVERIFY(writeRpm(0, 3100));
  QVERIFY(writeRpm(1, 2050));
  QVERIFY(writeRpm(2, 0));
  QVERIFY(writeRpm(3, 2050));

  const auto fans = ClevoBackend::verifiedFanDevices(root.path());
  QCOMPARE(fans.size(), 2);
  QCOMPARE(fans.at(0).displayName, QStringLiteral("CPU fan"));
  QCOMPARE(fans.at(0).rpm, 3100);
  QCOMPARE(fans.at(0).kind, Thermal::DeviceKind::Cpu);
  QCOMPARE(fans.at(1).displayName, QStringLiteral("GPU fan"));
  QCOMPARE(fans.at(1).rpm, 2050);
  QCOMPARE(fans.at(1).kind, Thermal::DeviceKind::Gpu);
  QVERIFY(fans.at(0).curveSupported);
  QVERIFY(fans.at(1).curveSupported);
}

void PlatformDetectionTest::detectsSecureBootEfiVariable() {
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const auto variable = root.filePath(QStringLiteral(
      "firmware/efi/efivars/SecureBoot-8be4df61-93ca-11d2-aa0d-00e098032b8c"));
  QVERIFY(QDir().mkpath(QFileInfo(variable).absolutePath()));
  QFile file(variable);
  QVERIFY(file.open(QIODevice::WriteOnly));
  QCOMPARE(file.write(QByteArray::fromHex("0600000001")), 5);
  file.close();

  QCOMPARE(SystemInformation::detectSecureBoot(root.path()),
           ThermalApplication::SecureBootState::Enabled);

  QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
  QCOMPARE(file.write(QByteArray::fromHex("0600000000")), 5);
  file.close();
  QCOMPARE(SystemInformation::detectSecureBoot(root.path()),
           ThermalApplication::SecureBootState::Disabled);
}

void PlatformDetectionTest::reportsNonEfiBootSeparately() {
  QTemporaryDir root;
  QCOMPARE(SystemInformation::detectSecureBoot(root.path()),
           ThermalApplication::SecureBootState::Unsupported);
}

void PlatformDetectionTest::parsesMokEnrollmentStates() {
  using ThermalApplication::MokState;
  QCOMPARE(SystemInformation::parseMokEnrollmentResult(
               "MOK.der is already enrolled\n", {}, true),
           MokState::Enrolled);
  QCOMPARE(SystemInformation::parseMokEnrollmentResult(
               "MOK.der is not enrolled\n", "pending certificate", true),
           MokState::Pending);
  QCOMPARE(SystemInformation::parseMokEnrollmentResult(
               "MOK.der is not enrolled\n", {}, true),
           MokState::NotEnrolled);
  QCOMPARE(SystemInformation::parseMokEnrollmentResult({}, {}, false),
           MokState::NotGenerated);
}

void PlatformDetectionTest::secureBootRequiresKeyEnrollmentOnVerifiedClevoHardware() {
  QTemporaryDir sysfs;
  QTemporaryDir proc;
  QVERIFY(sysfs.isValid());
  QVERIFY(proc.isValid());

  const auto writeFixture = [&sysfs](const QString &relativePath,
                                      const QByteArray &contents) {
    const auto path = sysfs.filePath(relativePath);
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
      return false;
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
  };
  QVERIFY(writeFixture(QStringLiteral("class/dmi/id/sys_vendor"), "COLORFUL\n"));
  QVERIFY(writeFixture(QStringLiteral("class/dmi/id/product_name"), "P16 TA 24\n"));
  QVERIFY(writeFixture(QStringLiteral("bus/acpi/devices/CLV0001:00/path"),
                       "\\_SB_.DCHU\n"));
  QVERIFY(writeFixture(
      QStringLiteral("firmware/efi/efivars/"
                     "SecureBoot-8be4df61-93ca-11d2-aa0d-00e098032b8c"),
      QByteArray::fromHex("0600000001")));

  qputenv("THERMAL_CONTROL_SYSFS_ROOT", sysfs.path().toUtf8());
  qputenv("THERMAL_CONTROL_PROC_ROOT", proc.path().toUtf8());
  auto controller = mockController();
  const auto secureBoot =
      controller.status().value(QStringLiteral("secureBoot")).toMap();
  QCOMPARE(secureBoot.value(QStringLiteral("requirement")).toString(),
           QStringLiteral("enroll-key"));
  QVERIFY(!secureBoot.value(QStringLiteral("acpiCallAvailable")).toBool());
  qunsetenv("THERMAL_CONTROL_SYSFS_ROOT");
  qunsetenv("THERMAL_CONTROL_PROC_ROOT");
}
