#include <glob.h>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "debconf/cli.hpp"
#include "debconf/db.hpp"
#include "debconf/question.hpp"
#include "debconf/template.hpp"

namespace {

void fixQuestions(std::map<std::string, std::shared_ptr<debconf::Template>> &templates, bool &fixed) {
  std::map<std::string, std::shared_ptr<debconf::Question>> questions;
  auto iterator = debconf::Question::iterator();
  while (auto name = iterator->next()) {
    auto question = debconf::Question::get(*name);
    if (!question) {
      continue;
    }
    if (question->templateName().empty()) {
      std::cerr << "question \"" << question->name() << "\" has no template field; removing it.\n";
      question->addOwner("killme", "");
      for (const auto &owner : question->owners()) {
        question->removeOwner(owner);
      }
      fixed = true;
    } else if (!templates.contains(question->templateName())) {
      std::cerr << "question \"" << question->name() << "\" uses nonexistent template " << question->templateName()
                << "; removing it.\n";
      for (const auto &owner : question->owners()) {
        question->removeOwner(owner);
      }
      fixed = true;
    } else {
      questions[question->name()] = question;
    }
  }

  auto templateDriver = debconf::Db::instance().templates();
  if (!templateDriver) {
    return;
  }
  for (const auto &[name, tmpl] : templates) {
    (void)tmpl;
    auto owners = templateDriver->owners(name);
    if (owners.empty()) {
      std::cerr << "template \"" << name << "\" has no owners; removing it.\n";
      templateDriver->addOwner(name, "killme", "");
      templateDriver->removeOwner(name, "killme");
      fixed = true;
      continue;
    }
    for (const auto &owner : owners) {
      if (!questions.contains(owner)) {
        std::cerr << "template \"" << name << "\" claims to be used by nonexistent question \"" << owner
                  << "\"; removing that.\n";
        templateDriver->removeOwner(name, owner);
        fixed = true;
      }
    }
  }
}

} // namespace

int main(int argc, char **argv) {
  const bool end = argc > 1 && std::string(argv[1]) == "end";
  try {
    if (!debconf::cli::loadDatabase()) {
      std::cerr << "fix_db: no configuration file found\n";
      return 1;
    }
  } catch (const std::exception &error) {
    std::cerr << "fix_db: " << error.what() << "\n";
    return 1;
  }

  if (!end) {
    for (int round = 0; round < 21; ++round) {
      std::map<std::string, std::shared_ptr<debconf::Template>> templates;
      if (auto driver = debconf::Db::instance().templates()) {
        auto iterator = driver->iterator();
        while (auto name = iterator->next()) {
          templates[*name] = debconf::Template::get(*name);
        }
      }
      bool roundFixed = false;
      fixQuestions(templates, roundFixed);
      if (!roundFixed) {
        break;
      }
      debconf::Db::save();
    }
  }

  glob_t paths{};
  if (::glob("/var/lib/dpkg/info/*.templates", 0, nullptr, &paths) == 0) {
    for (std::size_t i = 0; i < paths.gl_pathc; ++i) {
      const std::string filename = paths.gl_pathv[i];
      const std::string marker = "/var/lib/dpkg/info/";
      const std::string suffix = ".templates";
      if (!filename.starts_with(marker) || !filename.ends_with(suffix)) {
        continue;
      }
      const std::string package = filename.substr(marker.size(), filename.size() - marker.size() - suffix.size());
      try {
        debconf::Template::load(filename, package);
      } catch (const std::exception &error) {
        std::cerr << "fix_db: " << filename << ": " << error.what() << "\n";
      }
    }
    ::globfree(&paths);
  }
  debconf::Db::save();
  return 0;
}
