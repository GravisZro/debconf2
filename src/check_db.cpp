#include <iostream>
#include <map>
#include <memory>
#include <string>

#include "debconf/cli.hpp"
#include "debconf/db.hpp"
#include "debconf/question.hpp"
#include "debconf/template.hpp"

int main() {
  try {
    if (!debconf::cli::loadDatabase()) {
      std::cerr << "check_db: no configuration file found\n";
      return 1;
    }
  } catch (const std::exception &error) {
    std::cerr << "check_db: " << error.what() << "\n";
    return 1;
  }

  std::map<std::string, std::shared_ptr<debconf::Template>> templates;
  if (auto driver = debconf::Db::instance().templates()) {
    auto iterator = driver->iterator();
    while (auto name = iterator->next()) {
      templates[*name] = debconf::Template::get(*name);
    }
  }

  std::map<std::string, std::shared_ptr<debconf::Question>> questions;
  auto questionIterator = debconf::Question::iterator();
  while (auto name = questionIterator->next()) {
    auto question = debconf::Question::get(*name);
    if (!question) {
      continue;
    }
    questions[question->name()] = question;
    if (question->templateName().empty()) {
      std::cerr << "Warning: question \"" << question->name() << "\" has no template field.\n";
    }
  }

  if (auto driver = debconf::Db::instance().templates()) {
    for (const auto &[templateName, tmpl] : templates) {
      (void)tmpl;
      for (const auto &owner : driver->owners(templateName)) {
        if (!questions.contains(owner)) {
          std::cerr << "Warning: template \"" << templateName << "\" claims to be used by nonexistent question \""
                    << owner << "\".\n";
        }
      }
    }
  }
  return 0;
}
