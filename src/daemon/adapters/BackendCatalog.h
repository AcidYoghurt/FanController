#pragma once

#include "application/ports/FanHardware.h"
#include "adapters/backends/IFanBackend.h"

#include <map>
#include <memory>
#include <vector>

class MockBackend;

// 聚合 Linux 后端，转换设备拓扑和遥测供控制用例使用。
class BackendCatalog final : public ThermalApplication::FanHardware {
public:
  explicit BackendCatalog(bool mockMode);
  [[nodiscard]] ThermalApplication::HardwareSnapshot probe() override;
  [[nodiscard]] ThermalApplication::HardwareSnapshot refresh() override;
  [[nodiscard]] ThermalApplication::ControlResult setAutomatic(
      const std::string &zoneId) override;
  [[nodiscard]] ThermalApplication::ControlResult setFullSpeed(
      const std::string &zoneId) override;
  [[nodiscard]] ThermalApplication::ControlResult setDuty(
      const std::string &zoneId, int percent) override;

  [[nodiscard]] QList<Thermal::TemperatureSensor> sensors() const;
  [[nodiscard]] QList<Thermal::FanDevice> fans() const;
  [[nodiscard]] const QList<Thermal::FanZone> &zones() const { return m_zones; }
  [[nodiscard]] QList<Thermal::BackendInfo> backendInfo() const;
  [[nodiscard]] bool isMockMode() const { return m_mockMode; }
  [[nodiscard]] bool setMockSensorFailure(bool enabled);
  [[nodiscard]] bool setMockSensorTemperature(const QString &sensorId, double temperature);
  [[nodiscard]] bool setMockCommandFailure();

private:
  template <typename Backend>
  void addIfAvailable();
  void discover();
  [[nodiscard]] ThermalApplication::HardwareSnapshot snapshot();
  [[nodiscard]] IFanBackend *backendForZone(const std::string &id) const;

  const bool m_mockMode;
  std::vector<std::unique_ptr<IFanBackend>> m_backends;
  MockBackend *m_mockBackend = nullptr;
  QList<Thermal::FanZone> m_probedZones;
  QList<Thermal::FanZone> m_zones;
  // 路由指向 m_backends 持有的实例，在每次探测时重建。
  std::map<std::string, IFanBackend *> m_routes;
};
