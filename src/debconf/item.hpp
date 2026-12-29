#pragma once

#include <map>
#include <string>

namespace debconf {

/// A single database item.
///
/// Debconf stores both questions and templates as items.  An item has four
/// independent namespaces: owners, fields, flags and variables.  This mirrors
/// the data structure used by the Perl implementation's cache drivers.
struct ItemData {
  std::map<std::string, bool> owners;
  std::map<std::string, std::string> fields;
  std::map<std::string, std::string> variables;
  std::map<std::string, std::string> flags;

  friend bool operator==(const ItemData &, const ItemData &) = default;
};

using Params = std::map<std::string, std::string>;

} // namespace debconf
