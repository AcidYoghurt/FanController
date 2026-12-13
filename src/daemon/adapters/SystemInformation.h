#pragma once

#include "application/ports/SystemInfoSource.h"

#include <QByteArray>
#include <QString>

// 读取 Linux 平台信息。常驻守护进程在初始化时查询一次 MOK 状态。
class SystemInformation final : public ThermalApplication::SystemInfoSource {
public:
  explicit SystemInformation(bool mockMode);
  void initialize() override;
  [[nodiscard]] ThermalApplication::SystemSnapshot snapshot() const override;
  [[nodiscard]] static ThermalApplication::SecureBootState detectSecureBoot(
      QString sysfsRoot = {});
  [[nodiscard]] static ThermalApplication::MokState parseMokEnrollmentResult(
      const QByteArray &testKeyOutput, const QByteArray &pendingOutput,
      bool certificateExists);

private:
  const bool m_mockMode;
  ThermalApplication::MokState m_mok = ThermalApplication::MokState::Unknown;
};
