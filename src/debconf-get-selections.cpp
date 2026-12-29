#include <algorithm>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "debconf/cli.hpp"
#include "debconf/util.hpp"
#include "debconf/db.hpp"
#include "debconf/file_driver.hpp"
#include "debconf/question.hpp"

int main(int argc, char **argv) {
  bool installer = false;
  try {
    const auto options = debconf::cli::parseOptions(argc, argv, {{'\0', "installer", false, "installer"}});
    installer = options.has("installer");
  } catch (const std::exception &error) {
    std::cerr << "debconf-get-selections: " << error.what() << "\n";
    return 1;
  }

  std::string defaultOwner = "unknown";
  try {
    if (installer) {
      std::string base = "/var/log/debian-installer/cdebconf";
      if (debconf::pathExists("/var/log/installer")) {
        base = "/var/log/installer/cdebconf";
      }
      auto config = std::make_shared<debconf::FileDriver>(
          "di_questions", debconf::Params{{"filename", base + "/questions.dat"}, {"readonly", "true"}});
      auto templates = std::make_shared<debconf::FileDriver>(
          "di_templates", debconf::Params{{"filename", base + "/templates.dat"}, {"readonly", "true"}});
      debconf::Db::instance().setConfig(config);
      debconf::Db::instance().setTemplates(templates);
      defaultOwner = "d-i";
    } else if (!debconf::cli::loadDatabase(true)) {
      std::cerr << "debconf-get-selections: no configuration file found\n";
      return 1;
    }
  } catch (const std::exception &error) {
    std::cerr << "debconf-get-selections: " << error.what() << "\n";
    return 1;
  }

  std::vector<std::shared_ptr<debconf::Question>> questions;
  auto iterator = debconf::Question::iterator();
  while (auto name = iterator->next()) {
    auto question = debconf::Question::get(*name);
    if (question) {
      questions.push_back(question);
    }
  }
  std::sort(questions.begin(), questions.end(),
            [](const auto &left, const auto &right) { return left->name() < right->name(); });

  for (const auto &question : questions) {
    const std::string type = question->getField("type").value_or("");
    if (type.empty() || type == "text" || type == "title") {
      continue;
    }
    const std::string description = question->description();
    if (!description.empty()) {
      std::cout << "# " << description << "\n";
    }
    if (type == "select" || type == "multiselect") {
      std::cout << "# Choices: " << question->choices() << "\n";
    }
    const std::string value = question->value().value_or("");
    const auto owners = question->owners();
    if (owners.empty()) {
      std::cout << defaultOwner << "\t" << question->name() << "\t" << type << "\t" << value << "\n";
    } else {
      for (const auto &owner : owners) {
        std::cout << owner << "\t" << question->name() << "\t" << type << "\t" << value << "\n";
      }
    }
  }
  return 0;
}
