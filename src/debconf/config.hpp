#pragma once

#include <map>
#include <optional>
#include <string>

#include "debconf/item.hpp"

namespace debconf {

/// Debconf meta-configuration.
///
/// Values can come from a configuration file, the environment, or explicit
/// setters.  The precedence matches the Perl implementation: environment,
/// explicit value, configuration file, database default.
class Config {
public:
  static Config &instance();

  /// Parse a configuration file.  When filename is empty the standard
  /// locations are searched.  Extra defaults are applied to every driver
  /// stanza.  Returns false when no configuration file could be found.
  bool load(const std::string &filename = {}, const Params &defaults = {});

  /// Parse a single stanza of key:value pairs into a map.
  static Params parseStanza(const std::string &text);
  /// Expand ${NAME} references using the environment.
  static std::string expandEnvironment(const std::string &text);

  std::string get(const std::string &key) const;
  void set(const std::string &key, const std::string &value);
  bool has(const std::string &key) const;

  std::string configName() const { return get("config"); }
  std::string templatesName() const { return get("templates"); }

  std::string frontend();
  bool setFrontend(const std::string &frontend);
  bool frontendForced() const;

  std::string priority();
  bool setPriority(const std::string &priority);
  bool priorityForced() const;

  std::string terse();
  std::string nowarnings();
  std::string debug();
  std::string adminEmail();
  std::string noninteractiveSeen();
  std::string cValues();

  void reset();

private:
  Config() = default;

  std::map<std::string, std::string> m_values;
  bool m_frontendForced = false;
};

} // namespace debconf
