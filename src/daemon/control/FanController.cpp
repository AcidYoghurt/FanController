#include "FanController.h"

#include "CurveMapping.h"
#include "StatusMapping.h"
#include "config/FanCurveConfig.h"

#include <utility>

namespace {
auto now() { return std::chrono::steady_clock::now(); }

// 将应用层错误翻译为 Qt 字符串；无错误时返回 true。
bool succeeded(const ThermalApplication::ControlResult &result, QString *error) {
  if (!result)
    return true;
  if (error)
    *error = QString::fromStdString(result->message);
  return false;
}
}  // namespace

FanController::FanController(std::unique_ptr<BackendCatalog> catalog,
                             std::unique_ptr<ThermalApplication::CurveRepository> repository,
                             ThermalApplication::FanControl::DefaultCurve defaultCurve,
                             std::unique_ptr<ThermalApplication::SystemInfoSource> system,
                             QObject *parent)
    : QObject(parent),
      m_catalog(std::move(catalog)),
      m_repository(std::move(repository)),
      m_control(*m_catalog, *m_repository, std::move(defaultCurve)),
      m_system(std::move(system)) {
  m_telemetryTimer.setInterval(1000);
  connect(&m_telemetryTimer, &QTimer::timeout, this,
          &FanController::refreshTelemetry);
}

bool FanController::initialize(QString *error) {
  m_system->initialize();
  const auto previous = mode();
  if (!succeeded(m_control.initialize(), error))
    return false;
  if (previous != mode())
    emit modeChanged(modeToString(mode()));
  emit statusChanged(status());
  return true;
}

void FanController::startTelemetry() {
  if (!m_telemetryTimer.isActive())
    m_telemetryTimer.start();
  refreshTelemetry();
}

QVariantMap FanController::status() const {
  return StatusMapping::status(*m_catalog, m_control, *m_system, modeToString(mode()));
}

QVariantList FanController::curveProfiles() const {
  return StatusMapping::curveProfiles(*m_catalog, m_control);
}

QVariantList FanController::curve() const {
  return CurveMapping::toVariants(m_control.curve(m_control.primaryZoneId()));
}

QVariantList FanController::curveForZone(const QString &zoneId) const {
  return CurveMapping::toVariants(m_control.curve(zoneId.toStdString()));
}

bool FanController::setMode(Mode mode, QString *error) {
  const auto previous = m_control.mode();
  if (!succeeded(m_control.setMode(static_cast<ThermalApplication::Mode>(mode), now()), error))
    return false;
  if (previous != m_control.mode()) {
    emit modeChanged(modeToString(mode));
    emit statusChanged(status());
  }
  return true;
}

bool FanController::setCurve(const QVariantList &curve, QString *error) {
  return setCurveForZone(QString::fromStdString(m_control.primaryZoneId()), curve, error);
}

bool FanController::setCurveForZone(const QString &zoneId,
                                    const QVariantList &curve, QString *error) {
  if (!succeeded(m_control.setCurve(zoneId.toStdString(),
                                 CurveMapping::fromVariants(curve), now()), error))
    return false;
  notifyCurveChanged(zoneId);
  return true;
}

bool FanController::resetCurve(QString *error) {
  return resetCurveForZone(QString::fromStdString(m_control.primaryZoneId()), error);
}

bool FanController::resetCurveForZone(const QString &zoneId, QString *error) {
  if (!succeeded(m_control.resetCurve(zoneId.toStdString(), now()), error))
    return false;
  notifyCurveChanged(zoneId);
  return true;
}

void FanController::notifyCurveChanged(const QString &zoneId) {
  emit curveChanged(curveForZone(zoneId));
  emit curvesChanged(curveProfiles());
  emit statusChanged(status());
}

bool FanController::restoreAuto(QString *error) {
  return setMode(Mode::Automatic, error);
}

void FanController::prepareForSleep(bool sleeping) {
  if (m_control.prepareForSleep(sleeping, now()))
    emit statusChanged(status());
}

bool FanController::setMockSensorFailure(bool enabled) {
  if (!m_catalog->setMockSensorFailure(enabled))
    return false;
  refreshTelemetry();
  return true;
}

bool FanController::setMockSensorTemperature(const QString &sensorId,
                                             double temperature) {
  if (!m_catalog->setMockSensorTemperature(sensorId, temperature))
    return false;
  refreshTelemetry();
  return true;
}

bool FanController::setMockCommandFailure() {
  return m_catalog->setMockCommandFailure();
}

void FanController::refreshTelemetry() {
  m_control.refresh(now());
  emit statusChanged(status());
}

FanController::Mode FanController::modeFromString(QStringView value) {
  return static_cast<Mode>(Thermal::modeFromString(value));
}

QString FanController::modeToString(Mode mode) {
  return Thermal::modeToString(static_cast<Thermal::ControlMode>(mode));
}

QVariantList FanController::defaultCurve() {
  return CurveMapping::toVariants(ThermalDomain::FanCurvePolicy::normalizeDefault(
      {}, CurveMapping::fromVariants(FanCurveConfig::loadDefault(), 0)));
}

bool FanController::validateCurve(const QVariantList &curve, QString *error) {
  std::string message;
  const bool valid = ThermalDomain::FanCurvePolicy::validate(
      {}, CurveMapping::fromVariants(curve), &message);
  if (!valid && error)
    *error = QString::fromStdString(message);
  return valid;
}

int FanController::dutyForTemperature(const QVariantList &curve,
                                      double temperature, int minimumDuty) {
  return ThermalDomain::FanCurvePolicy::dutyForTemperature(
      CurveMapping::fromVariants(curve), temperature, minimumDuty);
}
