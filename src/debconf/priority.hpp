#pragma once

#include <string>
#include <vector>

namespace debconf {

/// Priority handling, matching Debconf::Priority.
class Priority {
public:
  /// Numeric rank for a priority; unknown priorities sort above critical.
  static int value(const std::string &priority);
  static bool valid(const std::string &priority);
  /// All valid priorities, from lowest to highest.
  static std::vector<std::string> list();
  /// True when the priority is high enough to be displayed at the currently
  /// configured debconf priority.
  static bool highEnough(const std::string &priority);
  static bool highEnough(const std::string &priority, const std::string &current);
};

} // namespace debconf
