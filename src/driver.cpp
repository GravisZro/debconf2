#include "debconf/driver.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <map>
#include <mutex>

#include "debconf/directory_driver.hpp"
#include "debconf/file_driver.hpp"
#include "debconf/stack_driver.hpp"
#include "debconf/template.hpp"
#include "debconf/util.hpp"

namespace debconf {

namespace {

std::map<std::string, DbDriver::Factory> &factories() {
  static std::map<std::string, DbDriver::Factory> value;
  return value;
}

std::map<std::string, std::shared_ptr<DbDriver>> &instances() {
  static std::map<std::string, std::shared_ptr<DbDriver>> value;
  return value;
}

bool parseBoolean(const std::string &value) {
  const std::string lower = toLower(trim(value));
  if (lower == "true" || lower == "yes" || lower == "on") {
    return true;
  }
  if (lower.empty() || lower == "false" || lower == "no" || lower == "off") {
    return false;
  }
  return std::strtol(lower.c_str(), nullptr, 10) != 0;
}

std::optional<std::regex> compileRegex(const Params &params, const std::string &key) {
  const auto found = params.find(key);
  if (found == params.end() || found->second.empty()) {
    return std::nullopt;
  }
  try {
    return std::regex(found->second, std::regex::ECMAScript | std::regex::icase);
  } catch (const std::regex_error &) {
    return std::nullopt;
  }
}

void ensureBuiltinFactories() {
  static std::once_flag once;
  std::call_once(once, [] {
    DbDriver::registerFactory("Directory", [](const Params &params) -> std::shared_ptr<DbDriver> {
      return std::make_shared<DirectoryDriver>(params.contains("name") ? params.at("name") : "Directory", params);
    });
    DbDriver::registerFactory("File", [](const Params &params) -> std::shared_ptr<DbDriver> {
      return std::make_shared<FileDriver>(params.contains("name") ? params.at("name") : "File", params);
    });
    DbDriver::registerFactory("Stack", [](const Params &params) -> std::shared_ptr<DbDriver> {
      return std::make_shared<StackDriver>(params.contains("name") ? params.at("name") : "Stack", params);
    });
  });
}

} // namespace

DbDriver::DbDriver(std::string name, const Params &params) : m_name(std::move(name)) {
  if (const auto found = params.find("readonly"); found != params.end()) {
    m_readonly = parseBoolean(found->second);
  }
  if (const auto found = params.find("required"); found != params.end()) {
    m_required = parseBoolean(found->second);
  }
  if (const auto found = params.find("backup"); found != params.end()) {
    m_backup = parseBoolean(found->second);
  }
  m_acceptName = compileRegex(params, "accept_name");
  m_rejectName = compileRegex(params, "reject_name");
  m_acceptType = compileRegex(params, "accept_type");
  m_rejectType = compileRegex(params, "reject_type");
  if (const auto found = params.find("root"); found != params.end()) {
    m_root = found->second;
  }
}

DbDriver::~DbDriver() = default;

void DbDriver::error(const std::string &message) const {
  if (m_required) {
    throw DbException("DbDriver \"" + m_name + "\": " + message);
  }
  std::cerr << "DbDriver \"" << m_name << "\" warning: " << message << "\n";
}

bool DbDriver::accept(const std::string &item, const std::string &type) const {
  if (m_failed) {
    return false;
  }
  if (m_acceptName && !std::regex_search(item, *m_acceptName)) {
    return false;
  }
  if (m_rejectName && std::regex_search(item, *m_rejectName)) {
    return false;
  }
  if (m_acceptType || m_rejectType) {
    std::string effectiveType = type;
    if (effectiveType.empty()) {
      const auto templateName = const_cast<DbDriver *>(this)->getField(item, "template");
      if (templateName) {
        const auto tmpl = Template::get(*templateName);
        if (tmpl) {
          effectiveType = tmpl->type();
        }
      }
    }
    if (m_acceptType && !std::regex_search(effectiveType, *m_acceptType)) {
      return false;
    }
    if (m_rejectType && std::regex_search(effectiveType, *m_rejectType)) {
      return false;
    }
  }
  return true;
}

bool DbDriver::isPassword(const std::string &item) const {
  const auto templateName = const_cast<DbDriver *>(this)->getField(item, "template");
  if (!templateName) {
    return false;
  }
  const auto tmpl = Template::get(*templateName);
  if (!tmpl) {
    return false;
  }
  return tmpl->type() == "password";
}

void DbDriver::registerFactory(const std::string &name, Factory factory) { factories()[name] = std::move(factory); }

std::shared_ptr<DbDriver> DbDriver::make(const Params &params) {
  ensureBuiltinFactories();
  const auto type = params.find("driver");
  if (type == params.end() || type->second.empty()) {
    throw DbException("driver type not specified");
  }
  const auto factory = factories().find(type->second);
  if (factory == factories().end()) {
    throw DbException("unknown database driver type \"" + type->second + "\"");
  }
  auto driver = factory->second(params);
  if (driver) {
    instances()[driver->name()] = driver;
  }
  return driver;
}

std::shared_ptr<DbDriver> DbDriver::lookup(const std::string &name) {
  const auto found = instances().find(name);
  if (found == instances().end()) {
    return nullptr;
  }
  return found->second;
}

std::vector<std::string> DbDriver::driverNames() {
  ensureBuiltinFactories();
  std::vector<std::string> names;
  for (const auto &[name, factory] : factories()) {
    (void)factory;
    names.push_back(name);
  }
  return names;
}

} // namespace debconf
