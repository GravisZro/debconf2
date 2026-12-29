#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "debconf/iterator.hpp"

namespace debconf {

class Template;

/// A debconf question.
///
/// Field reads first consult the config database and then fall back to the
/// associated template.  Variables in descriptions and choices are expanded.
class Question : public std::enable_shared_from_this<Question> {
public:
  static std::shared_ptr<Question> create(const std::string &name, const std::string &owner, const std::string &type);
  static std::shared_ptr<Question> get(const std::string &name);
  static std::unique_ptr<Iterator> iterator();
  static void clearCache();

  const std::string &name() const { return m_name; }

  bool addOwner(const std::string &owner, const std::string &type);
  bool removeOwner(const std::string &owner);
  std::vector<std::string> owners() const;
  std::string ownersString() const;

  std::shared_ptr<Template> templateObject() const;
  bool setTemplate(const std::string &name);
  std::string templateName() const;

  std::optional<std::string> getField(const std::string &field) const;
  std::optional<std::string> set(const std::string &field, const std::string &value);

  std::string description() const;
  std::string extendedDescription() const;
  std::string choices() const;
  std::vector<std::string> choicesSplit() const;

  std::optional<std::string> value() const;
  std::optional<std::string> setValue(const std::string &value);
  std::vector<std::string> valueSplit() const;

  std::optional<std::string> variable(const std::string &name) const;
  std::optional<std::string> setVariable(const std::string &name, const std::string &value);

  std::optional<std::string> flag(const std::string &name) const;
  std::optional<std::string> setFlag(const std::string &name, const std::string &value);

  std::string expandVariables(const std::string &text) const;

private:
  explicit Question(std::string name);

  static std::map<std::string, std::shared_ptr<Question>> m_cache;
  std::string m_name;
};

} // namespace debconf
