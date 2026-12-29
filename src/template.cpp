#include "debconf/template.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <regex>
#include <sstream>
#include <stdexcept>

#include "debconf/config.hpp"
#include "debconf/db.hpp"
#include "debconf/encoding.hpp"
#include "debconf/question.hpp"
#include "debconf/util.hpp"

namespace debconf {

std::map<std::string, std::shared_ptr<Template>> Template::m_cache;
namespace {
bool g_i18n = true;

std::string localeAddTerritory(std::string locale, const std::string &territory) {
  const auto end = locale.find_first_of("_@.");
  if (end == std::string::npos) {
    return locale + territory;
  }
  return locale.substr(0, end) + territory + locale.substr(end);
}

std::string localeAddCharset(std::string locale, const std::string &charset) {
  const auto end = locale.find_first_of("@.");
  if (end == std::string::npos) {
    return locale + charset;
  }
  return locale.substr(0, end) + charset + locale.substr(end);
}
} // namespace

Template::Template(std::string name) : m_name(std::move(name)) {}

void Template::setI18n(bool enabled) { g_i18n = enabled; }

bool Template::i18n() { return g_i18n; }

std::vector<std::string> Template::localeList(const std::string &locale) {
  std::string modifier;
  std::string base = locale;
  if (const auto at = base.find('@'); at != std::string::npos) {
    const auto end = base.find('.', at);
    modifier = base.substr(at, end == std::string::npos ? std::string::npos : end - at);
    base.erase(at, end == std::string::npos ? std::string::npos : end - at);
  }
  const std::regex pattern(R"(^([^_@.]+)(_[^_@.]+)?(\..+)?)");
  std::smatch match;
  if (!std::regex_search(base, match, pattern)) {
    return {};
  }
  const std::string lang = match[1];
  const std::string territory = match[2];
  const std::string charset = match[3];

  std::vector<std::string> result = {lang};
  if (!modifier.empty()) {
    std::vector<std::string> expanded;
    for (const auto &current : result) {
      expanded.push_back(current + modifier);
      expanded.push_back(current);
    }
    result = std::move(expanded);
  }
  if (!territory.empty()) {
    std::vector<std::string> expanded;
    for (const auto &current : result) {
      expanded.push_back(localeAddTerritory(current, territory));
      expanded.push_back(current);
    }
    result = std::move(expanded);
  }
  if (!charset.empty()) {
    std::vector<std::string> expanded;
    for (const auto &current : result) {
      expanded.push_back(localeAddCharset(current, charset));
      expanded.push_back(current);
    }
    result = std::move(expanded);
  }
  for (auto &entry : result) {
    entry = toLower(entry);
  }
  return result;
}

std::vector<std::string> Template::currentLocales() {
  std::vector<std::string> result;
  if (const char *language = std::getenv("LANGUAGE"); language != nullptr && *language != '\0') {
    std::stringstream stream(language);
    std::string part;
    while (std::getline(stream, part, ':')) {
      for (const auto &entry : localeList(part)) {
        result.push_back(entry);
      }
    }
  }
  const char *variables[] = {"LC_ALL", "LC_MESSAGES", "LANG"};
  for (const char *variable : variables) {
    const char *value = std::getenv(variable);
    if (value != nullptr && *value != '\0' && std::string(value) != "C" && std::string(value) != "POSIX") {
      for (const auto &entry : localeList(value)) {
        result.push_back(entry);
      }
      break;
    }
  }
  return result;
}

std::shared_ptr<Template> Template::create(const std::string &name, const std::string &owner, const std::string &type) {
  const auto templates = Db::instance().templates();
  const auto config = Db::instance().config();
  if (!templates || !config) {
    throw std::runtime_error("database drivers are not configured");
  }

  if (templates->exists(name) && !templates->owners(name).empty()) {
    auto question = Question::get(name);
    if (question) {
      question->addOwner(owner, type);
    } else {
      question = Question::create(name, owner, type);
      if (question) {
        question->setTemplate(name);
      }
    }
    for (const auto &questionName : templates->owners(name)) {
      if (!Question::get(questionName)) {
        auto repaired = Question::create(questionName, owner, type);
        if (repaired) {
          repaired->setTemplate(name);
        }
      }
    }
    auto result = std::shared_ptr<Template>(new Template(name));
    m_cache[name] = result;
    return result;
  }

  auto result = std::shared_ptr<Template>(new Template(name));
  if (config->exists(name)) {
    if (auto question = Question::get(name)) {
      question->addOwner(owner, type);
    }
  } else if (auto question = Question::create(name, owner, type)) {
    question->setTemplate(name);
  }
  if (!templates->addOwner(name, name, type)) {
    return nullptr;
  }
  templates->setField(name, "type", type);
  m_cache[name] = result;
  return result;
}

std::shared_ptr<Template> Template::get(const std::string &name) {
  const auto found = m_cache.find(name);
  if (found != m_cache.end()) {
    return found->second;
  }
  const auto templates = Db::instance().templates();
  if (templates && templates->exists(name)) {
    auto result = std::shared_ptr<Template>(new Template(name));
    m_cache[name] = result;
    return result;
  }
  return nullptr;
}

void Template::clearCache() { m_cache.clear(); }

std::optional<std::string> Template::getField(const std::string &field) const {
  const auto templates = Db::instance().templates();
  if (!templates) {
    return std::nullopt;
  }
  const bool wantI18n = g_i18n && Config::instance().cValues() != "true";
  if (wantI18n) {
    for (auto language : currentLocales()) {
      if (language == "c") {
        language = "en";
      }
      if (auto value = templates->getField(m_name, field + "-" + language)) {
        return value;
      }
      const std::string prefix = field + "-" + language + ".";
      for (const auto &candidate : templates->fields(m_name)) {
        if (candidate.starts_with(prefix)) {
          const std::string encoding = candidate.substr(prefix.size());
          if (const auto value = templates->getField(m_name, candidate)) {
            if (auto converted = Encoding::convert(encoding, *value)) {
              return converted;
            }
          }
        }
      }
      if (language == "en") {
        break;
      }
    }
  } else if (!field.ends_with("-c") && !field.ends_with("-C")) {
    if (auto value = templates->getField(m_name, field + "-c")) {
      return value;
    }
  }

  if (auto value = templates->getField(m_name, field)) {
    return value;
  }
  if (field.find('-') != std::string::npos) {
    const std::string plain = field.substr(0, field.find('-'));
    if (auto value = templates->getField(m_name, plain)) {
      return value;
    }
    return std::string{};
  }
  return std::nullopt;
}

std::optional<std::string> Template::set(const std::string &field, const std::string &value) {
  const auto templates = Db::instance().templates();
  if (!templates) {
    return std::nullopt;
  }
  return templates->setField(m_name, field, value);
}

std::vector<std::string> Template::fields() const {
  const auto templates = Db::instance().templates();
  if (!templates) {
    return {};
  }
  return templates->fields(m_name);
}

void Template::clearAll() {
  const auto templates = Db::instance().templates();
  if (!templates) {
    return;
  }
  for (const auto &field : templates->fields(m_name)) {
    templates->removeField(m_name, field);
  }
}

std::string Template::type() const { return getField("type").value_or(""); }

std::string Template::description() const { return getField("description").value_or(""); }

std::string Template::extendedDescription() const { return getField("extended_description").value_or(""); }

std::string Template::choices() const { return getField("choices").value_or(""); }

std::string Template::default_value() const { return getField("default").value_or(""); }

std::string Template::stringify() const {
  std::string data;
  auto allFields = fields();
  for (const auto &field : allFields) {
    if (field.starts_with("extended_") || field == "template" || field == "type") {
      continue;
    }
    const auto value = getField(field).value_or("");
    std::string label = field;
    if (!label.empty()) {
      label[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(label[0])));
    }
    data += label + ": " + value + "\n";
    if (const auto extended = getField("extended_" + field)) {
      if (!extended->empty()) {
        const std::string wrapped = Encoding::wrap(" ", " ", *extended, 80);
        std::stringstream stream(wrapped);
        std::string line;
        while (std::getline(stream, line)) {
          if (line.empty()) {
            data += " .\n";
          } else if (line.front() == ' ') {
            data += line + "\n";
          } else {
            data += " " + line + "\n";
          }
        }
      }
    }
  }
  std::string result = "Template: " + m_name + "\n";
  result += "Type: " + type() + "\n";
  result += data;
  return result;
}

std::string Template::stringify(const std::vector<std::shared_ptr<Template>> &templates) {
  std::string result;
  for (std::size_t i = 0; i < templates.size(); ++i) {
    if (i != 0) {
      result += "\n";
    }
    result += templates[i]->stringify();
  }
  return result;
}

std::vector<std::shared_ptr<Template>> Template::load(const std::string &filename, const std::string &owner) {
  std::ifstream input(filename);
  if (!input) {
    throw std::runtime_error(filename + ": could not open");
  }

  std::vector<std::shared_ptr<Template>> result;
  std::vector<std::string> lines;
  std::string line;
  while (std::getline(input, line)) {
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    lines.push_back(line);
  }

  std::size_t index = 0;
  while (index < lines.size()) {
    while (index < lines.size() && lines[index].empty()) {
      ++index;
    }
    if (index >= lines.size()) {
      break;
    }
    std::vector<std::string> stanza;
    while (index < lines.size() && !lines[index].empty()) {
      stanza.push_back(lines[index++]);
    }

    std::map<std::string, std::string> data;
    std::string field;
    std::string value;
    std::string extended;

    const auto save = [&] {
      while (!extended.empty() && extended.back() == '\n') {
        extended.pop_back();
      }
      if (!field.empty()) {
        if (data.contains(field)) {
          throw std::runtime_error("duplicate template field \"" + field + "\"");
        }
        data[field] = value;
        if (!extended.empty()) {
          data["extended_" + field] = extended;
        }
      }
    };

    const std::regex fieldPattern(R"(^([-_@.A-Za-z0-9]*):\s?(.*)$)");
    const std::regex blankContinuation(R"(^\s\.$)");
    const std::regex indentedContinuation(R"(^\s(\s+.*)$)");
    const std::regex continuation(R"(^\s(.*)$)");
    for (const auto &current : stanza) {
      std::smatch match;
      if (std::regex_match(current, match, fieldPattern)) {
        save();
        field = toLower(match[1]);
        value = match[2];
        while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back()))) {
          value.pop_back();
        }
        extended.clear();
      } else if (std::regex_match(current, blankContinuation)) {
        extended += "\n\n";
      } else if (std::regex_match(current, match, indentedContinuation)) {
        std::string bit = match[1];
        while (!bit.empty() && std::isspace(static_cast<unsigned char>(bit.back()))) {
          bit.pop_back();
        }
        if (!extended.empty() && extended.back() != '\n' && extended.back() != ' ') {
          extended += "\n";
        }
        extended += bit + "\n";
      } else if (std::regex_match(current, match, continuation)) {
        std::string bit = match[1];
        while (!bit.empty() && std::isspace(static_cast<unsigned char>(bit.back()))) {
          bit.pop_back();
        }
        if (!extended.empty() && extended.back() != '\n' && extended.back() != ' ') {
          extended += " ";
        }
        extended += bit;
      } else {
        throw std::runtime_error("Template parse error near `" + current + "'");
      }
    }
    save();

    if (!data.contains("template") || data["template"].empty()) {
      throw std::runtime_error("Template stanza does not contain a "
                               "'Template:' line");
    }
    const std::string type = data.contains("type") ? data["type"] : "";
    auto tmpl = create(data["template"], owner, type);
    if (!tmpl) {
      continue;
    }
    tmpl->clearAll();
    for (const auto &[key, fieldValue] : data) {
      if (key != "template") {
        tmpl->set(key, fieldValue);
      }
    }
    result.push_back(tmpl);
  }
  return result;
}

} // namespace debconf
