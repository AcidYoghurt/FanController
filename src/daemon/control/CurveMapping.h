#pragma once

#include "domain/FanCurvePolicy.h"

#include <QVariantList>
#include <QVariantMap>

namespace CurveMapping {

inline ThermalDomain::FanCurve fromVariants(const QVariantList &points,
                                           int missingValue = -1) {
  ThermalDomain::FanCurve curve;
  curve.reserve(points.size());
  for (const auto &point : points) {
    const auto fields = point.toMap();
    curve.push_back({
        fields.value(QStringLiteral("temperature"), missingValue).toInt(),
        fields.value(QStringLiteral("duty"), missingValue).toInt()});
  }
  return curve;
}

inline QVariantList toVariants(const ThermalDomain::FanCurve &curve) {
  QVariantList points;
  points.reserve(curve.size());
  for (const auto &point : curve) {
    points.push_back(QVariantMap{{QStringLiteral("temperature"), point.temperature},
                                 {QStringLiteral("duty"), point.duty}});
  }
  return points;
}

}  // namespace CurveMapping
