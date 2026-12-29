#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace debconf {

/// A debconf template with internationalised fields.
///
/// Fields are stored in the template database.  Reads try locale specific
/// fields such as "description-de_DE" first, then fall back to plain fields.
class Template : public std::enable_shared_from_this<Template> {
public:
  static std::shared_ptr<Template> create(const std::string &name, const std::string &owner, const std::string &type);
  static std::shared_ptr<Template> get(const std::string &name);
  static std::vector<std::shared_ptr<Template>> load(const std::string &filename, const std::string &owner = "unknown");
  static void clearCache();

  static void setI18n(bool enabled);
  static bool i18n();

  const std::string &name() const { return m_name; }
  std::string nameString() const { return m_name; }

  std::optional<std::string> getField(const std::string &field) const;
  std::optional<std::string> set(const std::string &field, const std::string &value);
  std::vector<std::string> fields() const;
  void clearAll();

  std::string stringify() const;
  static std::string stringify(const std::vector<std::shared_ptr<Template>> &templates);

  std::string type() const;
  std::string description() const;
  std::string extendedDescription() const;
  std::string choices() const;
  std::string default_value() const;

private:
  explicit Template(std::string name);

  static std::map<std::string, std::shared_ptr<Template>> m_cache;
  static std::vector<std::string> localeList(const std::string &locale);
  static std::vector<std::string> currentLocales();

  std::string m_name;
};

} // namespace debconf
