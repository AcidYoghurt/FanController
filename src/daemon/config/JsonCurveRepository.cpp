#include "JsonCurveRepository.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace {
ThermalDomain::FanCurve readCurve(const QJsonArray &array) {
  ThermalDomain::FanCurve curve;
  curve.reserve(array.size());
  for (const auto &value : array) {
    const auto point = value.toObject();
    curve.push_back({point.value(QStringLiteral("temperature")).toInt(-1),
                     point.value(QStringLiteral("duty")).toInt(-1)});
  }
  return curve;
}

QJsonArray writeCurve(const ThermalDomain::FanCurve &curve) {
  QJsonArray array;
  for (const auto &point : curve)
    array.push_back(QJsonObject{{QStringLiteral("temperature"), point.temperature},
                                {QStringLiteral("duty"), point.duty}});
  return array;
}
}  // namespace

JsonCurveRepository::JsonCurveRepository(QString path) : m_path(std::move(path)) {}

bool JsonCurveRepository::load(
    const std::string &primaryZoneId,
    std::map<std::string, ThermalDomain::FanCurve> *curves,
    std::string *error) {
  QFile file(m_path);
  if (!file.open(QIODevice::ReadOnly)) {
    if (error)
      *error = file.errorString().toStdString();
    return false;
  }
  const auto document = QJsonDocument::fromJson(file.readAll());
  if (document.isArray()) {
    curves->insert_or_assign(primaryZoneId, readCurve(document.array()));
    return true;
  }
  if (!document.isObject()) {
    if (error)
      *error = "Curve configuration must be a JSON array or object.";
    return false;
  }
  const auto object = document.object();
  for (auto entry = object.constBegin(); entry != object.constEnd(); ++entry)
    curves->insert_or_assign(entry.key().toStdString(), readCurve(entry.value().toArray()));
  return true;
}

bool JsonCurveRepository::save(
    const std::map<std::string, ThermalDomain::FanCurve> &curves,
    std::string *error) {
  if (!QDir().mkpath(QFileInfo(m_path).absolutePath())) {
    if (error)
      *error = "Unable to create the curve configuration directory.";
    return false;
  }
  QJsonDocument document;
  if (m_path != QStringLiteral("/var/lib/linux-thermal-control/curves.json") &&
      curves.size() == 1) {
    document = QJsonDocument(writeCurve(curves.begin()->second));
  } else {
    QJsonObject object;
    for (const auto &[zoneId, curve] : curves)
      object.insert(QString::fromStdString(zoneId), writeCurve(curve));
    document = QJsonDocument(object);
  }
  QSaveFile file(m_path);
  if (!file.open(QIODevice::WriteOnly)) {
    if (error)
      *error = file.errorString().toStdString();
    return false;
  }
  const auto contents = document.toJson(QJsonDocument::Indented);
  if (file.write(contents) != contents.size() || !file.commit()) {
    if (error)
      *error = file.errorString().toStdString();
    return false;
  }
  return true;
}
