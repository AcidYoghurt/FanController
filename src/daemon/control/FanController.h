#pragma once

#include "adapters/BackendCatalog.h"
#include "application/ports/SystemInfoSource.h"
#include "application/FanControl.h"

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <memory>

// 在守护进程主线程转换控制请求和状态，并发出 Qt 信号。
class FanController final : public QObject {
  Q_OBJECT

public:
  enum class Mode {
    Automatic = static_cast<int>(ThermalApplication::Mode::Automatic),
    FullSpeed = static_cast<int>(ThermalApplication::Mode::FullSpeed),
    CustomCurve = static_cast<int>(ThermalApplication::Mode::CustomCurve),
    Unknown = static_cast<int>(ThermalApplication::Mode::Unknown),
  };
  Q_ENUM(Mode)

  // 接管硬件目录和仓储，使二者与 Qt 适配器共享生命周期。
  FanController(std::unique_ptr<BackendCatalog> catalog,
                std::unique_ptr<ThermalApplication::CurveRepository> repository,
                ThermalApplication::FanControl::DefaultCurve defaultCurve,
                std::unique_ptr<ThermalApplication::SystemInfoSource> system,
                QObject *parent = nullptr);

  // 探测后端并加载曲线。曲线无效或控制初始化失败时返回 false。
  [[nodiscard]] bool initialize(QString *error = nullptr);
  // 启动周期遥测和自定义曲线控制。
  void startTelemetry();
  // 返回适合通过 D-Bus 传输的完整状态快照。
  [[nodiscard]] QVariantMap status() const;
  [[nodiscard]] QVariantList curveProfiles() const;
  // 返回主控制区域的曲线；没有控制区域时返回空列表。
  [[nodiscard]] QVariantList curve() const;
  // 返回 `zoneId` 的曲线；区域不存在时返回空列表。
  [[nodiscard]] QVariantList curveForZone(const QString &zoneId) const;
  // 请求支持该模式的区域切换到 `mode`。
  [[nodiscard]] bool setMode(Mode mode, QString *error = nullptr);
  // 验证并保存主控制区域的曲线，但不改变当前模式。
  [[nodiscard]] bool setCurve(const QVariantList &curve,
                              QString *error = nullptr);
  // 验证并保存 `zoneId` 的曲线，但不改变当前模式。
  [[nodiscard]] bool setCurveForZone(const QString &zoneId,
                                     const QVariantList &curve,
                                     QString *error = nullptr);
  // 将主控制区域恢复为按其硬件边界归一化后的默认曲线。
  [[nodiscard]] bool resetCurve(QString *error = nullptr);
  // 将 `zoneId` 恢复为按其硬件边界归一化后的默认曲线。
  [[nodiscard]] bool resetCurveForZone(const QString &zoneId,
                                       QString *error = nullptr);
  // 尽可能把所有区域恢复为固件自动控制。
  [[nodiscard]] bool restoreAuto(QString *error = nullptr);
  [[nodiscard]] Mode mode() const noexcept { return static_cast<Mode>(m_control.mode()); }
  [[nodiscard]] bool isMockMode() const noexcept { return m_catalog->isMockMode(); }
  [[nodiscard]] bool setMockSensorFailure(bool enabled);
  [[nodiscard]] bool setMockSensorTemperature(const QString &sensorId,
                                              double temperature);
  [[nodiscard]] bool setMockCommandFailure();

  // 将公开的模式名称解析为内部枚举；未知名称返回 Mode::Unknown。
  [[nodiscard]] static Mode modeFromString(QStringView value);
  [[nodiscard]] static QString modeToString(Mode mode);
  [[nodiscard]] static QVariantList defaultCurve();
  // 按通用控制区域边界验证 `curve`，并在失败时填写 `error`。
  [[nodiscard]] static bool validateCurve(const QVariantList &curve,
                                          QString *error = nullptr);
  // 对 `curve` 进行分段线性插值，并将结果限制在最低安全占空比以上。
  [[nodiscard]] static int dutyForTemperature(const QVariantList &curve,
                                              double temperature,
                                              int minimumDuty = 40);

signals:
  void statusChanged(const QVariantMap &status);
  void modeChanged(const QString &mode);
  void curveChanged(const QVariantList &curve);
  void curvesChanged(const QVariantList &profiles);

public slots:
  // 睡眠前恢复自动模式，唤醒后恢复所选模式。
  void prepareForSleep(bool sleeping);

private slots:
  void refreshTelemetry();

private:
  void notifyCurveChanged(const QString &zoneId);

  QTimer m_telemetryTimer;
  std::unique_ptr<BackendCatalog> m_catalog;
  std::unique_ptr<ThermalApplication::CurveRepository> m_repository;
  ThermalApplication::FanControl m_control;
  std::unique_ptr<ThermalApplication::SystemInfoSource> m_system;
};
