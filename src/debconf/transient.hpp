#pragma once

#include <map>
#include <string>
#include <vector>

namespace debconf::cli {

/// A template read outside the debconf database.
///
/// The deprecated template tools operate directly on template files, without
/// loading or modifying the system database.  This small representation keeps
/// their behaviour independent from the database drivers.
struct TransientTemplate {
  std::string name;
  std::map<std::string, std::string> fields;

  std::string get(const std::string &field) const;
  bool has(const std::string &field) const;
  void set(const std::string &field, const std::string &value);
  void remove(const std::string &field);
  std::vector<std::string> fieldNames() const;
};

std::vector<TransientTemplate> loadTransientTemplates(const std::string &filename);
std::string stringifyTransientTemplates(const std::vector<TransientTemplate> &templates);

} // namespace debconf::cli
