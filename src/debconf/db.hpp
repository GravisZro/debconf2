#pragma once

#include <memory>
#include <string>

#include "debconf/driver.hpp"

namespace debconf {

/// Process-wide access to the two root debconf databases.
///
/// This mirrors the global $Debconf::Db::config and $Debconf::Db::templates
/// variables of the Perl implementation while making ownership explicit.
class Db {
public:
  static Db &instance();

  std::shared_ptr<DbDriver> config() const { return m_config; }
  std::shared_ptr<DbDriver> templates() const { return m_templates; }

  void setConfig(std::shared_ptr<DbDriver> driver);
  void setTemplates(std::shared_ptr<DbDriver> driver);

  /// Create, register and return a driver from a parameter map.
  static std::shared_ptr<DbDriver> makeDriver(const Params &params);

  /// Load a configuration file and install its root databases.
  static bool load(const std::string &filename = {}, const Params &defaults = {});

  /// Shut down both root databases and clear the global references.
  static void save();

  /// Forget the root databases without shutting them down (for tests).
  void reset();

private:
  Db() = default;
  std::shared_ptr<DbDriver> m_config;
  std::shared_ptr<DbDriver> m_templates;
};

} // namespace debconf
