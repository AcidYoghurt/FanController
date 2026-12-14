#pragma once

#include "adapters/SystemInformation.h"
#include "config/FanCurveConfig.h"
#include "config/JsonCurveRepository.h"
#include "control/CurveMapping.h"
#include "control/FanController.h"

#include <QCoreApplication>
#include <QDir>
#include <QVariantList>
#include <QVariantMap>

#include <memory>

// 供守护进程测试复用的模拟控制器与状态读取工具。
namespace FanControllerTestSupport {

inline FanController mockController(QString path = {}) {
  if (path.isEmpty())
    path = QDir::temp().filePath(QStringLiteral("thermal-control-mock-%1.json")
                                     .arg(QCoreApplication::applicationPid()));
  return FanController(std::make_unique<BackendCatalog>(true),
                       std::make_unique<JsonCurveRepository>(path), [] {
    return CurveMapping::fromVariants(FanCurveConfig::loadDefault(), 0);
  }, std::make_unique<SystemInformation>(true));
}

inline QVariantMap testCurvePoint(int temperature, int duty) {
  return {{QStringLiteral("temperature"), temperature},
          {QStringLiteral("duty"), duty}};
}

// 返回区域当前占空比；区域不存在时返回领域哨兵，便于测试断言。
inline int currentDutyForZone(const FanController &controller,
                              const QString &zoneId) {
  for (const auto &value :
       controller.status().value(QStringLiteral("zones")).toList()) {
    const auto zone = value.toMap();
    if (zone.value(QStringLiteral("zoneId")).toString() == zoneId)
      return zone.value(QStringLiteral("currentDuty")).toInt();
  }
  return ThermalDomain::kUnknownDuty;
}

}  // namespace FanControllerTestSupport
