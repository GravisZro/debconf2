#include <algorithm>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "debconf/cli.hpp"
#include "debconf/db.hpp"
#include "debconf/question.hpp"
#include "debconf/stack_driver.hpp"

namespace {

void usage() {
  std::cerr << "Usage:\n"
               "    debconf-show packagename [...] [--db=dbname]\n"
               "    debconf-show --listowners [--db=dbname]\n"
               "    debconf-show --listdbs\n";
}

void printTree(const std::shared_ptr<debconf::DbDriver> &driver, const std::string &prefix) {
  if (!driver) {
    return;
  }
  const std::string path = prefix + driver->name();
  std::cout << path << "\n";
  if (auto stack = std::dynamic_pointer_cast<debconf::StackDriver>(driver)) {
    for (const auto &child : stack->stack()) {
      printTree(child, path + "/");
    }
  }
}

bool containsOwner(const std::vector<std::string> &owners, const std::string &package) {
  return std::find(owners.begin(), owners.end(), package) != owners.end();
}

} // namespace

int main(int argc, char **argv) {
  std::string db;
  bool listOwners = false;
  bool listDbs = false;
  std::vector<std::string> packages;
  try {
    const auto options = debconf::cli::parseOptions(
        argc, argv,
        {{'\0', "db", true, "db"}, {'\0', "listowners", false, "listowners"}, {'\0', "listdbs", false, "listdbs"}});
    db = options.value("db");
    listOwners = options.has("listowners");
    listDbs = options.has("listdbs");
    packages = options.args;
  } catch (const std::exception &error) {
    std::cerr << "debconf-show: " << error.what() << "\n";
    usage();
    return 1;
  }
  if (!listOwners && !listDbs && packages.empty()) {
    usage();
    return 1;
  }
  try {
    if (!debconf::cli::loadDatabase(true)) {
      std::cerr << "debconf-show: no configuration file found\n";
      return 1;
    }
  } catch (const std::exception &error) {
    std::cerr << "debconf-show: " << error.what() << "\n";
    return 1;
  }

  auto root = debconf::Db::instance().config();
  if (!db.empty()) {
    root = debconf::DbDriver::lookup(db);
    if (!root) {
      std::cerr << "debconf-show: " << db << ": unknown database\n";
      return 1;
    }
    debconf::Db::instance().setConfig(root);
  }

  if (listDbs) {
    printTree(root, "");
    return 0;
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

  if (!packages.empty()) {
    for (const auto &question : questions) {
      const auto owners = question->owners();
      for (const auto &package : packages) {
        if (!containsOwner(owners, package)) {
          continue;
        }
        std::cout << (question->flag("seen").value_or("false") == "true" ? "* " : "  ") << question->name() << ":";
        if (question->getField("type").value_or("") == "password") {
          std::cout << " (password omitted)";
        } else if (const auto value = question->value(); value && !value->empty()) {
          std::cout << " " << *value;
        }
        std::cout << "\n";
      }
    }
  } else if (listOwners) {
    std::set<std::string> owners;
    for (const auto &question : questions) {
      for (const auto &owner : question->owners()) {
        owners.insert(owner);
      }
    }
    for (const auto &owner : owners) {
      std::cout << owner << "\n";
    }
  }
  return 0;
}
