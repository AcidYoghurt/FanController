#pragma once

#include <string>

namespace ThermalApplication {

enum class SecureBootState { Unknown, Unsupported, Disabled, Enabled };
enum class MokState { Unknown, NotGenerated, NotEnrolled, Pending, Enrolled };

struct SystemSnapshot {
  std::string vendor;
  std::string product;
  SecureBootState secureBoot = SecureBootState::Unknown;
  MokState mok = MokState::Unknown;
  bool clevoRelevant = false;
  bool acpiCallAvailable = false;
};

class SystemInfoSource {
public:
  virtual ~SystemInfoSource() = default;
  virtual void initialize() = 0;
  [[nodiscard]] virtual SystemSnapshot snapshot() const = 0;
};

}  // namespace ThermalApplication
