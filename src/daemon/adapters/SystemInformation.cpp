#include "SystemInformation.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>

namespace {
QString readTextFile(const QString &path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    return {};
  return QString::fromUtf8(file.readAll()).trimmed();
}

bool verifiedClevoHardware(const QDir &root, const QString &vendor,
                          const QString &product) {
  const auto path = readTextFile(root.filePath(
      QStringLiteral("bus/acpi/devices/CLV0001:00/path")));
  return vendor.compare(QStringLiteral("COLORFUL"), Qt::CaseInsensitive) == 0 &&
         product.compare(QStringLiteral("P16 TA 24"),
                         Qt::CaseInsensitive) == 0 &&
         (path == QStringLiteral("\\_SB_.DCHU") ||
          path == QStringLiteral("\\_SB.DCHU"));
}
} // namespace

using ThermalApplication::MokState;
using ThermalApplication::SecureBootState;
using ThermalApplication::SystemSnapshot;

SystemInformation::SystemInformation(bool mockMode) : m_mockMode(mockMode) {}

SecureBootState SystemInformation::detectSecureBoot(QString sysfsRoot) {
  if (sysfsRoot.isEmpty())
    sysfsRoot = qEnvironmentVariable("THERMAL_CONTROL_SYSFS_ROOT", QStringLiteral("/sys"));
  const QDir root(sysfsRoot);
  if (!QFileInfo::exists(root.filePath(QStringLiteral("firmware/efi"))))
    return SecureBootState::Unsupported;

  const QDir variables(root.filePath(QStringLiteral("firmware/efi/efivars")));
  const auto entries = variables.entryList(
      {QStringLiteral("SecureBoot-*")}, QDir::Files, QDir::Name);
  if (entries.isEmpty())
    return SecureBootState::Unknown;

  QFile variable(variables.filePath(entries.constFirst()));
  if (!variable.open(QIODevice::ReadOnly))
    return SecureBootState::Unknown;
  // EFI 变量的前四字节是属性字段，第五字节是 SecureBoot 状态。
  const auto data = variable.read(5);
  if (data.size() < 5)
    return SecureBootState::Unknown;
  return data.at(4) ? SecureBootState::Enabled : SecureBootState::Disabled;
}

MokState SystemInformation::parseMokEnrollmentResult(
    const QByteArray &testKeyOutput, const QByteArray &pendingOutput,
    bool certificateExists) {
  if (!certificateExists)
    return MokState::NotGenerated;
  if (testKeyOutput.contains(QByteArrayLiteral("is already enrolled")))
    return MokState::Enrolled;
  if (!pendingOutput.trimmed().isEmpty())
    return MokState::Pending;
  if (testKeyOutput.contains(QByteArrayLiteral("is not enrolled")))
    return MokState::NotEnrolled;
  return MokState::Unknown;
}

void SystemInformation::initialize() {
  if (m_mockMode)
    return;

  const auto certificate = qEnvironmentVariable(
      "THERMAL_CONTROL_MOK_CERTIFICATE",
      QStringLiteral("/var/lib/shim-signed/mok/MOK.der"));
  QByteArray testKeyOutput;
  QByteArray pendingOutput;
  if (QFileInfo::exists(certificate)) {
    QProcess testKey;
    testKey.start(QStringLiteral("/usr/bin/mokutil"),
                  {QStringLiteral("--test-key"), certificate});
    if (testKey.waitForFinished(5000))
      testKeyOutput =
          testKey.readAllStandardOutput() + testKey.readAllStandardError();

    QProcess pending;
    pending.start(QStringLiteral("/usr/bin/mokutil"),
                  {QStringLiteral("--list-new")});
    if (pending.waitForFinished(5000) && pending.exitCode() == 0)
      pendingOutput = pending.readAllStandardOutput();
  }

  m_mok = parseMokEnrollmentResult(
      testKeyOutput, pendingOutput, QFileInfo::exists(certificate));
}

SystemSnapshot SystemInformation::snapshot() const {
  const auto sysfsRoot = qEnvironmentVariable(
      "THERMAL_CONTROL_SYSFS_ROOT", QStringLiteral("/sys"));
  const QDir root(sysfsRoot);
  const QDir proc(qEnvironmentVariable("THERMAL_CONTROL_PROC_ROOT", QStringLiteral("/proc")));
  const auto vendor = readTextFile(root.filePath(QStringLiteral("class/dmi/id/sys_vendor")));
  const auto product = readTextFile(root.filePath(QStringLiteral("class/dmi/id/product_name")));
  return {
      vendor.toStdString(),
      product.toStdString(),
      detectSecureBoot(sysfsRoot),
      m_mok,
      verifiedClevoHardware(root, vendor, product),
      QFileInfo::exists(proc.filePath(QStringLiteral("acpi/call")))};
}
