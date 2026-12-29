#include "test.hpp"

#include <stdexcept>

#include "debconf/config.hpp"
#include "debconf/db.hpp"
#include "debconf/file_driver.hpp"
#include "debconf/question.hpp"
#include "debconf/template.hpp"
#include "debconf/util.hpp"

void run(test::Suite &suite) {
  test::TempDir temporary;
  auto config =
      std::make_shared<debconf::FileDriver>("config", debconf::Params{{"filename", temporary.file("config.db")}});
  auto templates =
      std::make_shared<debconf::FileDriver>("templates", debconf::Params{{"filename", temporary.file("templates.db")}});
  debconf::Db::instance().setConfig(config);
  debconf::Db::instance().setTemplates(templates);
  debconf::Question::clearCache();
  debconf::Template::clearCache();
  debconf::Config::instance().reset();

  auto tmpl = debconf::Template::create("pkg/question", "pkg", "string");
  CHECK(tmpl != nullptr);
  CHECK_EQ(tmpl->name(), "pkg/question");
  CHECK(tmpl->set("description", "Hello ${NAME}").has_value());
  CHECK(tmpl->set("extended_description", "Extended text").has_value());
  CHECK(tmpl->set("choices", "one, two\\, three").has_value());
  CHECK(tmpl->set("default", "default value").has_value());
  CHECK_EQ(tmpl->type(), "string");
  CHECK_EQ(tmpl->description(), "Hello ${NAME}");
  CHECK_EQ(tmpl->extendedDescription(), "Extended text");
  CHECK(tmpl->fields().size() >= 5);

  auto question = debconf::Question::get("pkg/question");
  CHECK(question != nullptr);
  CHECK_EQ(question->name(), "pkg/question");
  CHECK_EQ(question->templateName(), "pkg/question");
  CHECK(question->templateObject() == tmpl);
  CHECK_EQ(question->description(), "Hello ");
  CHECK(question->setVariable("NAME", "World").has_value());
  CHECK_EQ(question->description(), "Hello World");
  CHECK_EQ(question->extendedDescription(), "Extended text");
  CHECK_EQ(question->choices(), "one, two\\, three");
  auto choices = question->choicesSplit();
  CHECK_EQ(choices.size(), std::size_t{2});
  CHECK_EQ(choices[0], "one");
  CHECK_EQ(choices[1], "two, three");

  CHECK_EQ(question->value().value_or(""), "default value");
  CHECK(question->setValue("chosen").has_value());
  CHECK_EQ(question->value().value_or(""), "chosen");
  auto values = question->valueSplit();
  CHECK_EQ(values.size(), std::size_t{1});
  CHECK_EQ(values[0], "chosen");

  CHECK_EQ(question->flag("seen").value_or(""), "false");
  CHECK(question->setFlag("seen", "true").has_value());
  CHECK_EQ(question->flag("seen").value_or(""), "true");
  CHECK_EQ(question->flag("isdefault").value_or(""), "false");
  CHECK(question->setFlag("isdefault", "true").has_value());
  CHECK_EQ(question->flag("seen").value_or(""), "false");

  CHECK(question->addOwner("second", "string"));
  CHECK_EQ(question->owners().size(), std::size_t{2});
  CHECK_EQ(question->ownersString(), "pkg, second");

  bool duplicateRejected = false;
  try {
    debconf::Question::create("pkg/question", "third", "string");
  } catch (const std::runtime_error &) {
    duplicateRejected = true;
  }
  CHECK(duplicateRejected);

  const std::string rendered = tmpl->stringify();
  CHECK(rendered.find("Template: pkg/question\n") == 0);
  CHECK(rendered.find("Type: string\n") != std::string::npos);
  CHECK(rendered.find("Description: Hello ${NAME}\n") != std::string::npos);
  CHECK(rendered.find(" Extended text\n") != std::string::npos);
  CHECK(rendered.find("Extended_description:") == std::string::npos);

  test::EnvGuard language("LANGUAGE", "fr");
  CHECK(tmpl->set("description-fr", "Bonjour").has_value());
  debconf::Template::setI18n(true);
  CHECK_EQ(tmpl->getField("description").value_or(""), "Bonjour");
  debconf::Template::setI18n(false);
  CHECK_EQ(tmpl->getField("description").value_or(""), "Hello ${NAME}");
  debconf::Template::setI18n(true);

  const std::string templateFile = temporary.file("templates.input");
  const std::string templateText = "Template: loaded/one\n"
                                   "Type: string\n"
                                   "Description: first line\n"
                                   " second line\n"
                                   " .\n"
                                   " another paragraph\n"
                                   "\n"
                                   "Template: loaded/two\n"
                                   "Type: boolean\n"
                                   "Default: true\n";
  CHECK(debconf::writeFile(templateFile, templateText));
  auto loaded = debconf::Template::load(templateFile, "loader");
  CHECK_EQ(loaded.size(), std::size_t{2});
  CHECK_EQ(loaded[0]->name(), "loaded/one");
  CHECK_EQ(loaded[0]->description(), "first line");
  CHECK_EQ(loaded[0]->extendedDescription(), "second line\n\nanother paragraph");
  CHECK_EQ(loaded[1]->type(), "boolean");
  CHECK_EQ(loaded[1]->getField("default").value_or(""), "true");

  CHECK(question->removeOwner("pkg"));
  CHECK(debconf::Question::get("pkg/question") != nullptr);
  CHECK(question->removeOwner("second"));
  CHECK(debconf::Question::get("pkg/question") == nullptr);

  debconf::Db::save();
  debconf::Question::clearCache();
  debconf::Template::clearCache();
  debconf::Config::instance().reset();
}

TEST_MAIN()
