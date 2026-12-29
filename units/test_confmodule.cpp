#include "test.hpp"

#include <memory>

#include "debconf/confmodule.hpp"
#include "debconf/db.hpp"
#include "debconf/file_driver.hpp"
#include "debconf/question.hpp"
#include "debconf/template.hpp"

void run(test::Suite &suite) {
  CHECK_EQ(debconf::ConfModule::escape("a\\b\nc"), "a\\\\b\\nc");
  CHECK_EQ(debconf::ConfModule::unescape("a\\\\b\\nc"), "a\\b\nc");
  const auto words = debconf::ConfModule::unescapeSplit("one two\\ three\\nfour");
  CHECK_EQ(words.size(), std::size_t{2});
  CHECK_EQ(words[0], "one");
  CHECK_EQ(words[1], "two three\nfour");

  test::TempDir temporary;
  auto config =
      std::make_shared<debconf::FileDriver>("config", debconf::Params{{"filename", temporary.file("config.db")}});
  auto templates =
      std::make_shared<debconf::FileDriver>("templates", debconf::Params{{"filename", temporary.file("templates.db")}});
  debconf::Db::instance().setConfig(config);
  debconf::Db::instance().setTemplates(templates);
  debconf::Question::clearCache();
  debconf::Template::clearCache();

  auto tmpl = debconf::Template::create("pkg/proto", "pkg", "string");
  CHECK(tmpl != nullptr);
  tmpl->set("description", "Hello ${NAME}");
  tmpl->set("default", "fallback");

  debconf::ConfModule module;
  module.setOwner("owner");
  CHECK_EQ(module.owner(), "owner");
  CHECK(module.processCommand("VERSION 2.0").starts_with("0"));
  CHECK(module.processCommand("CAPB").starts_with("0"));
  CHECK_EQ(module.processCommand("GET pkg/proto"), "0 fallback");
  CHECK(module.processCommand("SET pkg/proto answer").starts_with("0"));
  CHECK_EQ(module.processCommand("GET pkg/proto"), "0 answer");
  CHECK_EQ(module.processCommand("METAGET pkg/proto description"), "0 Hello ");
  CHECK(module.processCommand("SUBST pkg/proto NAME World").starts_with("0"));
  CHECK_EQ(module.processCommand("METAGET pkg/proto description"), "0 Hello World");
  CHECK_EQ(module.processCommand("FGET pkg/proto seen"), "0 false");
  CHECK(module.processCommand("FSET pkg/proto seen true").starts_with("0"));
  CHECK_EQ(module.processCommand("FGET pkg/proto seen"), "0 true");
  CHECK(module.processCommand("RESET pkg/proto").starts_with("0"));
  CHECK_EQ(module.processCommand("GET pkg/proto"), "0 fallback");
  CHECK(module.processCommand("INPUT low pkg/proto").starts_with("30"));
  CHECK(module.processCommand("GO").starts_with("0"));
  CHECK(module.processCommand("EXIST pkg/proto").ends_with("true"));
  CHECK(module.processCommand("EXIST missing").ends_with("false"));
  CHECK(module.processCommand("UNREGISTER pkg/proto").starts_with("0"));
  module.finish();

  CHECK(module.processCommand("BOGUS").starts_with("20"));
  CHECK(module.processCommand("STOP").starts_with("0"));

  debconf::Db::save();
  debconf::Question::clearCache();
  debconf::Template::clearCache();
}

TEST_MAIN()
