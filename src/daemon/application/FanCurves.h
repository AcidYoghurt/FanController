#pragma once

#include "application/ports/CurveRepository.h"
#include "application/ports/FanHardware.h"

#include <functional>

namespace ThermalApplication {

// 新加载曲线的初始修订号；每次成功保存后加一。
inline constexpr int kInitialRevision = 1;

// 管理区域曲线、修订号和仓储写入。实例与控制用例在同一线程执行。
class FanCurves {
public:
  using DefaultCurve = std::function<ThermalDomain::FanCurve()>;

  FanCurves(CurveRepository &repository, DefaultCurve defaultCurve);
  [[nodiscard]] ControlResult load(const std::vector<ControlZone> &zones);
  [[nodiscard]] const ThermalDomain::FanCurve &curve(const std::string &zoneId) const;
  [[nodiscard]] int revision(const std::string &zoneId) const;
  [[nodiscard]] ThermalDomain::FanCurve defaultFor(const ControlZone &zone) const;

  // 保存后同步应用新曲线。应用失败时恢复旧曲线及其修订号。
  [[nodiscard]] ControlResult update(
      const ControlZone &zone, ThermalDomain::FanCurve curve,
      const std::function<ControlResult()> &apply,
      ControlResult &rollbackError);

private:
  CurveRepository &m_repository;
  DefaultCurve m_defaultCurve;
  std::map<std::string, ThermalDomain::FanCurve> m_curves;
  std::map<std::string, int> m_revisions;
};

}  // namespace ThermalApplication
