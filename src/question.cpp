#include "debconf/question.hpp"

#include <algorithm>
#include <stdexcept>

#include "debconf/db.hpp"
#include "debconf/template.hpp"
#include "debconf/util.hpp"

namespace debconf {

std::map<std::string, std::shared_ptr<Question>> Question::m_cache;

Question::Question(std::string name) : m_name(std::move(name)) {}

std::shared_ptr<Question> Question::create(const std::string &name, const std::string &owner, const std::string &type) {
  if (m_cache.contains(name)) {
    throw std::runtime_error("A question called \"" + name + "\" already exists");
  }
  auto question = std::shared_ptr<Question>(new Question(name));
  if (!question->addOwner(owner, type)) {
    return nullptr;
  }
  question->setFlag("seen", "false");
  m_cache[name] = question;
  return question;
}

std::shared_ptr<Question> Question::get(const std::string &name) {
  const auto found = m_cache.find(name);
  if (found != m_cache.end()) {
    return found->second;
  }
  const auto config = Db::instance().config();
  if (config && config->exists(name)) {
    auto question = std::shared_ptr<Question>(new Question(name));
    m_cache[name] = question;
    return question;
  }
  return nullptr;
}

std::unique_ptr<Iterator> Question::iterator() {
  auto config = Db::instance().config();
  if (!config) {
    return std::make_unique<Iterator>([]() { return std::nullopt; });
  }
  auto driverIterator = std::shared_ptr<Iterator>(config->iterator());
  return std::make_unique<Iterator>([driverIterator]() -> std::optional<std::string> {
    while (auto item = driverIterator->next()) {
      auto question = Question::get(*item);
      if (question) {
        return question->name();
      }
    }
    return std::nullopt;
  });
}

void Question::clearCache() { m_cache.clear(); }

bool Question::addOwner(const std::string &owner, const std::string &type) {
  const auto config = Db::instance().config();
  if (!config) {
    return false;
  }
  return config->addOwner(m_name, owner, type).has_value();
}

bool Question::removeOwner(const std::string &owner) {
  const auto config = Db::instance().config();
  if (!config) {
    return false;
  }
  const auto oldTemplate = config->getField(m_name, "template");
  if (!config->removeOwner(m_name, owner)) {
    return false;
  }
  if (oldTemplate && !oldTemplate->empty() && !config->exists(m_name)) {
    if (const auto templates = Db::instance().templates()) {
      templates->removeOwner(*oldTemplate, m_name);
    }
    m_cache.erase(m_name);
  }
  return true;
}

std::vector<std::string> Question::owners() const {
  const auto config = Db::instance().config();
  if (!config) {
    return {};
  }
  auto result = config->owners(m_name);
  std::sort(result.begin(), result.end());
  return result;
}

std::string Question::ownersString() const {
  auto result = owners();
  return joinList(result);
}

std::shared_ptr<Template> Question::templateObject() const {
  const auto name = templateName();
  if (name.empty()) {
    return nullptr;
  }
  return Template::get(name);
}

std::string Question::templateName() const {
  const auto config = Db::instance().config();
  if (!config) {
    return {};
  }
  return config->getField(m_name, "template").value_or("");
}

bool Question::setTemplate(const std::string &name) {
  const auto config = Db::instance().config();
  const auto templates = Db::instance().templates();
  if (!config || !templates) {
    return false;
  }
  const auto oldTemplate = config->getField(m_name, "template");
  if (oldTemplate && *oldTemplate == name) {
    return true;
  }
  if (oldTemplate && !oldTemplate->empty()) {
    templates->removeOwner(*oldTemplate, m_name);
  }
  if (!config->setField(m_name, "template", name)) {
    return false;
  }
  const auto type = templates->getField(name, "type").value_or("");
  return templates->addOwner(name, m_name, type).has_value();
}

std::optional<std::string> Question::getField(const std::string &field) const {
  if (field == "name") {
    return m_name;
  }
  const auto config = Db::instance().config();
  if (config) {
    if (auto value = config->getField(m_name, field)) {
      return value;
    }
  }
  if (const auto tmpl = templateObject()) {
    if (auto value = tmpl->getField(field)) {
      if (field.starts_with("description-") || field.starts_with("extended_description-") ||
          field.starts_with("choices-")) {
        return expandVariables(*value);
      }
      return value;
    }
  }
  return std::nullopt;
}

std::optional<std::string> Question::set(const std::string &field, const std::string &value) {
  const auto config = Db::instance().config();
  if (!config) {
    return std::nullopt;
  }
  return config->setField(m_name, field, value);
}

std::string Question::description() const {
  const auto tmpl = templateObject();
  if (!tmpl) {
    return {};
  }
  return expandVariables(tmpl->description());
}

std::string Question::extendedDescription() const {
  const auto tmpl = templateObject();
  if (!tmpl) {
    return {};
  }
  return expandVariables(tmpl->extendedDescription());
}

std::string Question::choices() const {
  const auto tmpl = templateObject();
  if (!tmpl) {
    return {};
  }
  return expandVariables(tmpl->choices());
}

std::vector<std::string> Question::choicesSplit() const { return splitList(choices()); }

std::optional<std::string> Question::value() const {
  const auto config = Db::instance().config();
  if (config) {
    if (auto result = config->getField(m_name, "value")) {
      return result;
    }
  }
  if (const auto tmpl = templateObject()) {
    if (auto defaultValue = tmpl->getField("default")) {
      return defaultValue;
    }
  }
  return std::nullopt;
}

std::optional<std::string> Question::setValue(const std::string &value) { return set("value", value); }

std::vector<std::string> Question::valueSplit() const { return splitList(value().value_or("")); }

std::optional<std::string> Question::variable(const std::string &name) const {
  const auto config = Db::instance().config();
  if (!config) {
    return std::nullopt;
  }
  return config->getVariable(m_name, name);
}

std::optional<std::string> Question::setVariable(const std::string &name, const std::string &value) {
  const auto config = Db::instance().config();
  if (!config) {
    return std::nullopt;
  }
  return config->setVariable(m_name, name, value);
}

std::optional<std::string> Question::flag(const std::string &name) const {
  const auto config = Db::instance().config();
  if (!config) {
    return std::nullopt;
  }
  if (name == "isdefault") {
    const auto seen = config->getFlag(m_name, "seen").value_or("false");
    return seen == "true" ? "false" : "true";
  }
  return config->getFlag(m_name, name);
}

std::optional<std::string> Question::setFlag(const std::string &name, const std::string &value) {
  const auto config = Db::instance().config();
  if (!config) {
    return std::nullopt;
  }
  if (name == "isdefault") {
    return config->setFlag(m_name, "seen", value == "true" ? "false" : "true");
  }
  return config->setFlag(m_name, name, value);
}

std::string Question::expandVariables(const std::string &text) const {
  const auto config = Db::instance().config();
  std::string result;
  for (std::size_t i = 0; i < text.size();) {
    if (text[i] == '\\' && i + 2 < text.size() && text[i + 1] == '$' && text[i + 2] == '{') {
      const auto close = text.find('}', i + 3);
      if (close == std::string::npos) {
        result += text.substr(i);
        break;
      }
      result += text.substr(i + 1, close - i);
      i = close + 1;
      continue;
    }
    if (text[i] == '$' && i + 1 < text.size() && text[i + 1] == '{') {
      const auto close = text.find('}', i + 2);
      if (close == std::string::npos) {
        result += text.substr(i);
        break;
      }
      const std::string variable = text.substr(i + 2, close - i - 2);
      if (config) {
        if (const auto value = config->getVariable(m_name, variable)) {
          result += *value;
        }
      }
      i = close + 1;
      continue;
    }
    result += text[i++];
  }
  return result;
}

} // namespace debconf
