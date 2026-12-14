#pragma once

#include "application/FanCurves.h"
#include "domain/DutyPolicy.h"

#include <string_view>

namespace ThermalApplication {

enum class Mode { Automatic, FullSpeed, CustomCurve, Unknown };

// 控制状态名称会通过 D-Bus 发布；集中定义，避免字面量散落。
inline constexpr std::string_view kStateProbing = "probing";
inline constexpr std::string_view kStateReady = "ready";
inline constexpr std::string_view kStateDegraded = "degraded";
inline constexpr std::string_view kStateUnsupported = "unsupported";
inline constexpr std::string_view kStateFatalError = "fatal-error";

// 管理单个守护进程的控制状态。所有操作由同一线程顺序执行。
class FanControl {
public:
  using DefaultCurve = FanCurves::DefaultCurve;

  // 调用方持有硬件和仓储，且二者的生命周期覆盖本对象。
  FanControl(FanHardware &hardware, CurveRepository &repository,
             DefaultCurve defaultCurve);

  [[nodiscard]] ControlResult initialize();
  [[nodiscard]] ControlResult setMode(Mode mode, ThermalDomain::ControlTime now);
  [[nodiscard]] ControlResult setCurve(const std::string &zoneId,
                                       ThermalDomain::FanCurve curve,
                                       ThermalDomain::ControlTime now);
  [[nodiscard]] ControlResult resetCurve(const std::string &zoneId,
                                         ThermalDomain::ControlTime now);
  // 返回是否需要向客户端发布唤醒后的新状态。
  [[nodiscard]] bool prepareForSleep(bool sleeping, ThermalDomain::ControlTime now);
  void refresh(ThermalDomain::ControlTime now);

  [[nodiscard]] std::string primaryZoneId() const;
  [[nodiscard]] const ThermalDomain::FanCurve &curve(const std::string &zoneId) const {
    return m_curves.curve(zoneId);
  }
  [[nodiscard]] int revision(const std::string &zoneId) const {
    return m_curves.revision(zoneId);
  }
  [[nodiscard]] const ThermalDomain::DutyState *runtime(const std::string &zoneId) const;
  [[nodiscard]] Mode mode() const { return m_mode; }
  [[nodiscard]] std::string_view state() const { return m_state; }
  [[nodiscard]] bool partialCapability() const { return m_snapshot.partialCapability; }
  [[nodiscard]] bool safetyOverride() const { return m_safetyOverride; }
  [[nodiscard]] const ControlResult &lastError() const { return m_lastError; }

private:
  [[nodiscard]] const ControlZone *findZone(const std::string &zoneId) const;
  [[nodiscard]] ControlResult applyMode(Mode mode, ThermalDomain::ControlTime now);
  [[nodiscard]] ControlResult applyCustomControl(ThermalDomain::ControlTime now);
  [[nodiscard]] ControlResult applyZoneCurve(const ControlZone &zone,
                                             ThermalDomain::ControlTime now,
                                             bool &safetyOverride);
  [[nodiscard]] ControlResult applySafetyDuty(const ControlZone &zone);

  FanHardware &m_hardware;
  FanCurves m_curves;
  HardwareSnapshot m_snapshot;
  std::map<std::string, ThermalDomain::DutyState> m_runtime;
  Mode m_mode = Mode::Automatic;
  std::string_view m_state = kStateProbing;
  ControlResult m_lastError;
  bool m_safetyOverride = false;
  bool m_preparingForSleep = false;
};

}  // namespace ThermalApplication
