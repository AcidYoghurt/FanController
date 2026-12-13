#pragma once

#include "domain/FanCurvePolicy.h"

#include <map>
#include <string>

namespace ThermalApplication {

class CurveRepository {
public:
  virtual ~CurveRepository() = default;

  // 读取区域曲线；文件不存在时返回 false，由用例保留默认曲线。
  virtual bool load(const std::string &primaryZoneId,
                    std::map<std::string, ThermalDomain::FanCurve> *curves,
                    std::string *error) = 0;
  // 原子保存所有区域曲线，失败时返回适配器错误。
  virtual bool save(const std::map<std::string, ThermalDomain::FanCurve> &curves,
                    std::string *error) = 0;
};

}  // namespace ThermalApplication
