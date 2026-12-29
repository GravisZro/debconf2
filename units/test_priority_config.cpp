#include "test.hpp"

#include "debconf/config.hpp"
#include "debconf/db.hpp"
#include "debconf/priority.hpp"
#include "debconf/util.hpp"

void run(test::Suite &suite) {
  test::EnvGuard priorityEnvironment("DEBIAN_PRIORITY", std::nullopt);
  test::EnvGuard frontendEnvironment("DEBIAN_FRONTEND", std::nullopt);
  test::EnvGuard terseEnvironment("DEBCONF_TERSE", std::nullopt);
  test::EnvGuard debugEnvironment("DEBCONF_DEBUG", std::nullopt);

  auto &config = debconf::Config::instance();
  config.reset();
  debconf::Db::instance().reset();

  CHECK(debconf::Priority::valid("low"));
  CHECK(debconf::Priority::valid("critical"));
  CHECK(!debconf::Priority::valid("bogus"));
  CHECK_EQ(debconf::Priority::value("low"), 0);
  CHECK_EQ(debconf::Priority::value("critical"), 3);
  auto list = debconf::Priority::list();
  CHECK_EQ(list.size(), std::size_t{4});
  CHECK_EQ(list.front(), "low");
  CHECK_EQ(list.back(), "critical");
  CHECK(debconf::Priority::highEnough("critical", "high"));
  CHECK(!debconf::Priority::highEnough("low", "high"));
  CHECK(debconf::Priority::highEnough("unknown", "critical"));

  test::EnvGuard titleEnvironment("DEBCONF_TEST_TITLE", "expanded");
  auto stanza = debconf::Config::parseStanza("# comment\nDriver: File\nconfig-name: ${DEBCONF_TEST_TITLE}\n");
  CHECK_EQ(stanza.at("driver"), "File");
  CHECK_EQ(stanza.at("config_name"), "expanded");

  config.set("priority", "medium");
  config.set("terse", "true");
  config.set("debug", "db");
  CHECK_EQ(config.priority(), "medium");
  CHECK_EQ(config.terse(), "true");
  CHECK_EQ(config.debug(), "db");
  CHECK(config.setPriority("high"));
  CHECK_EQ(config.get("priority"), "high");
  CHECK(!config.setPriority("bogus"));
  CHECK_EQ(config.get("priority"), "high");

  CHECK_EQ(config.frontend(), "dialog");
  CHECK(config.setFrontend("readline"));
  CHECK_EQ(config.frontend(), "readline");
  CHECK(config.frontendForced());

  test::EnvGuard dbPriority("DEBIAN_PRIORITY", "critical");
  CHECK_EQ(config.priority(), "critical");
  test::EnvGuard dbFrontend("DEBIAN_FRONTEND", "noninteractive");
  CHECK_EQ(config.frontend(), "noninteractive");
  CHECK(config.frontendForced());

  test::TempDir temporary;
  const std::string configFile = temporary.file("debconf.conf");
  const std::string text = "Config: main\n"
                           "Templates: templates\n"
                           "Frontend: dialog\n"
                           "\n"
                           "Driver: File\n"
                           "Name: main\n"
                           "Filename: " +
                           temporary.file("main.db") +
                           "\n"
                           "\n"
                           "Driver: File\n"
                           "Name: templates\n"
                           "Filename: " +
                           temporary.file("templates.db") + "\n";
  CHECK(debconf::writeFile(configFile, text));
  config.reset();
  debconf::Db::instance().reset();
  CHECK(debconf::Db::load(configFile));
  CHECK_EQ(config.configName(), "main");
  CHECK_EQ(config.templatesName(), "templates");
  CHECK(debconf::Db::instance().config() != nullptr);
  CHECK(debconf::Db::instance().templates() != nullptr);
  CHECK_EQ(debconf::Db::instance().config()->name(), "main");
  debconf::Db::save();
  config.reset();
}

TEST_MAIN()
