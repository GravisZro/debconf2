#include "debconf/config.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <pwd.h>
#include <sstream>
#include <stdexcept>
#include <unistd.h>
#include <vector>

#include "debconf/db.hpp"
#include "debconf/priority.hpp"
#include "debconf/question.hpp"
#include "debconf/util.hpp"

namespace debconf {

namespace {

std::vector<std::string> configCandidates() {
  std::vector<std::string> candidates;
  if (const char *system = std::getenv("DEBCONF_SYSTEMRC"); system != nullptr && *system != '\0') {
    candidates.emplace_back(system);
  } else if (const passwd *entry = ::getpwuid(::geteuid()); entry != nullptr && entry->pw_dir != nullptr) {
    candidates.emplace_back(std::string(entry->pw_dir) + "/.debconfrc");
  }
  candidates.emplace_back("/etc/debconf.conf");
  candidates.emplace_back("/usr/share/debconf/debconf.conf");
  return candidates;
}

std::string env(const char *name) {
  const char *value = std::getenv(name);
  return value == nullptr ? "" : value;
}

} // namespace

Config &Config::instance() {
  static Config config;
  return config;
}

std::string Config::expandEnvironment(const std::string &text) {
  std::string result;
  for (std::size_t i = 0; i < text.size();) {
    if (text[i] == '$' && i + 1 < text.size() && text[i + 1] == '{') {
      const auto close = text.find('}', i + 2);
      if (close == std::string::npos) {
        result += text.substr(i);
        break;
      }
      const std::string name = text.substr(i + 2, close - i - 2);
      if (const char *value = std::getenv(name.c_str())) {
        result += value;
      }
      i = close + 1;
    } else {
      result += text[i++];
    }
  }
  return result;
}

Params Config::parseStanza(const std::string &text) {
  Params result;
  const std::string expanded = expandEnvironment(text);
  std::istringstream input(expanded);
  std::string line;
  while (std::getline(input, line)) {
    const std::string stripped = trim(line);
    if (stripped.empty() || stripped.front() == '#') {
      continue;
    }
    const auto colon = stripped.find(':');
    std::string key;
    std::string value;
    if (colon == std::string::npos) {
      key = stripped;
    } else {
      key = trim(stripped.substr(0, colon));
      value = trim(stripped.substr(colon + 1));
    }
    if (key.empty()) {
      throw std::runtime_error("Config parse error");
    }
    for (char &c : key) {
      if (c == '-') {
        c = '_';
      }
    }
    result[toLower(key)] = value;
  }
  return result;
}

bool Config::load(const std::string &filename, const Params &defaults) {
  std::string path = filename;
  if (path.empty()) {
    const std::string root = env("DPKG_ROOT");
    for (const auto &candidate : configCandidates()) {
      if (pathExists(root + candidate)) {
        path = root + candidate;
        break;
      }
    }
  }
  if (path.empty()) {
    return false;
  }
  std::string contents;
  if (!readFile(path, contents)) {
    throw std::runtime_error(path + ": could not open");
  }

  std::vector<std::string> stanzas;
  std::size_t start = 0;
  while (start <= contents.size()) {
    const auto separator = contents.find("\n\n", start);
    stanzas.push_back(contents.substr(start, separator == std::string::npos ? std::string::npos : separator - start));
    if (separator == std::string::npos) {
      break;
    }
    start = separator + 2;
  }

  bool sawGlobal = false;
  for (const auto &stanza : stanzas) {
    const auto parsed = parseStanza(stanza);
    if (parsed.empty()) {
      continue;
    }
    if (!sawGlobal) {
      sawGlobal = true;
      m_values = parsed;
      continue;
    }
    Params driverParams = defaults;
    for (const auto &[key, value] : parsed) {
      driverParams[key] = value;
    }
    if (env("DEBCONF_DB_REPLACE") != "") {
      driverParams["readonly"] = "true";
    }
    if (const std::string root = env("DPKG_ROOT"); !root.empty()) {
      driverParams["root"] = root;
    }
    Db::makeDriver(driverParams);
  }

  if (!m_values.contains("config") || !m_values.contains("templates")) {
    throw std::runtime_error("Config database or template database not specified");
  }
  return true;
}

std::string Config::get(const std::string &key) const {
  const auto found = m_values.find(key);
  return found == m_values.end() ? "" : found->second;
}

void Config::set(const std::string &key, const std::string &value) { m_values[key] = value; }

bool Config::has(const std::string &key) const { return m_values.contains(key); }

std::string Config::frontend() {
  const std::string fromEnvironment = env("DEBIAN_FRONTEND");
  if (!fromEnvironment.empty()) {
    m_frontendForced = true;
    return fromEnvironment;
  }
  if (const auto found = m_values.find("frontend"); found != m_values.end()) {
    return found->second;
  }
  if (const auto question = Question::get("debconf/frontend")) {
    const std::string value = question->value().value_or("");
    if (!value.empty()) {
      return toLower(value.substr(0, 1)) + value.substr(1);
    }
  }
  return "dialog";
}

bool Config::setFrontend(const std::string &frontend) {
  if (!env("DEBIAN_FRONTEND").empty()) {
    m_frontendForced = true;
    return false;
  }
  m_values["frontend"] = frontend;
  m_frontendForced = true;
  return true;
}

bool Config::frontendForced() const { return m_frontendForced || !env("DEBIAN_FRONTEND").empty(); }

std::string Config::priority() {
  const std::string fromEnvironment = env("DEBIAN_PRIORITY");
  if (!fromEnvironment.empty()) {
    return fromEnvironment;
  }
  if (const auto found = m_values.find("priority"); found != m_values.end() && !found->second.empty()) {
    return found->second;
  }
  if (const auto question = Question::get("debconf/priority")) {
    const std::string value = question->value().value_or("");
    if (!value.empty()) {
      return value;
    }
  }
  return "high";
}

bool Config::setPriority(const std::string &priority) {
  if (!Priority::valid(priority)) {
    std::cerr << "Ignoring invalid priority \"" << priority << "\"\n";
    return false;
  }
  m_values["priority"] = priority;
  return true;
}

bool Config::priorityForced() const { return !env("DEBIAN_PRIORITY").empty(); }

std::string Config::terse() {
  if (const auto value = env("DEBCONF_TERSE"); !value.empty()) {
    return value;
  }
  return get("terse").empty() ? "false" : get("terse");
}

std::string Config::nowarnings() {
  if (const auto value = env("DEBCONF_NOWARNINGS"); !value.empty()) {
    return value;
  }
  return get("nowarnings").empty() ? "false" : get("nowarnings");
}

std::string Config::debug() {
  if (const auto value = env("DEBCONF_DEBUG"); !value.empty()) {
    return value;
  }
  return get("debug");
}

std::string Config::adminEmail() {
  if (const auto value = env("DEBCONF_ADMIN_EMAIL"); !value.empty()) {
    return value;
  }
  return get("admin_email").empty() ? "root" : get("admin_email");
}

std::string Config::noninteractiveSeen() {
  if (const auto value = env("DEBCONF_NONINTERACTIVE_SEEN"); !value.empty()) {
    return value;
  }
  return get("noninteractive_seen").empty() ? "false" : get("noninteractive_seen");
}

std::string Config::cValues() {
  if (const auto value = env("DEBCONF_C_VALUES"); !value.empty()) {
    return value;
  }
  return get("c_values").empty() ? "false" : get("c_values");
}

void Config::reset() {
  m_values.clear();
  m_frontendForced = false;
}

} // namespace debconf
