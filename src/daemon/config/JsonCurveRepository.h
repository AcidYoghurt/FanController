#pragma once

#include "application/ports/CurveRepository.h"

#include <QString>

class JsonCurveRepository final : public ThermalApplication::CurveRepository {
public:
  explicit JsonCurveRepository(QString path);

  bool load(const std::string &primaryZoneId,
            std::map<std::string, ThermalDomain::FanCurve> *curves,
            std::string *error) override;
  bool save(const std::map<std::string, ThermalDomain::FanCurve> &curves,
            std::string *error) override;

private:
  QString m_path;
};
