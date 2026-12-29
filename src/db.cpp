#include "debconf/db.hpp"

#include <stdexcept>

#include "debconf/config.hpp"
#include "debconf/driver.hpp"

namespace debconf {

Db &Db::instance() {
  static Db instance;
  return instance;
}

void Db::setConfig(std::shared_ptr<DbDriver> driver) { m_config = std::move(driver); }

void Db::setTemplates(std::shared_ptr<DbDriver> driver) { m_templates = std::move(driver); }

std::shared_ptr<DbDriver> Db::makeDriver(const Params &params) { return DbDriver::make(params); }

bool Db::load(const std::string &filename, const Params &defaults) {
  auto &config = Config::instance();
  if (!config.load(filename, defaults)) {
    return false;
  }
  auto configDriver = DbDriver::lookup(config.configName());
  if (!configDriver) {
    throw std::runtime_error("Configuration database \"" + config.configName() + "\" was not initialized.");
  }
  auto templateDriver = DbDriver::lookup(config.templatesName());
  if (!templateDriver) {
    throw std::runtime_error("Template database \"" + config.templatesName() + "\" was not initialized.");
  }
  instance().setConfig(configDriver);
  instance().setTemplates(templateDriver);
  return true;
}

void Db::save() {
  auto &db = instance();
  if (db.m_config) {
    db.m_config->shutdown();
  }
  if (db.m_templates) {
    db.m_templates->shutdown();
  }
  db.m_config.reset();
  db.m_templates.reset();
}

void Db::reset() {
  m_config.reset();
  m_templates.reset();
}

} // namespace debconf
