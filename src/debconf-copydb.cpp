#include <iostream>
#include <regex>
#include <string>
#include <vector>

#include "debconf/cli.hpp"
#include "debconf/util.hpp"
#include "debconf/db.hpp"
#include "debconf/driver.hpp"
#include "debconf/stack_driver.hpp"

namespace {

void usage() {
  std::cerr << "Usage: debconf-copydb sourcedb destdb [--pattern=pattern] "
               "[--owner-pattern=pattern] [--config=Foo:bar]\n";
}

} // namespace

int main(int argc, char **argv) {
  std::string pattern = ".*";
  std::string ownerPattern;
  std::vector<debconf::Params> configured;
  try {
    const auto options = debconf::cli::parseOptions(argc, argv,
                                                    {{'p', "pattern", true, "pattern"},
                                                     {'c', "config", true, "config"},
                                                     {'\0', "owner-pattern", true, "owner-pattern"}});
    pattern = options.value("pattern", ".*");
    ownerPattern = options.value("owner-pattern");

    debconf::Params current;
    for (const auto &[key, value] : options.entries) {
      if (key != "config") {
        continue;
      }
      const auto colon = value.find(':');
      std::string field = debconf::toLower(debconf::trim(value.substr(0, colon)));
      std::string fieldValue = colon == std::string::npos ? std::string{} : debconf::trim(value.substr(colon + 1));
      std::replace(field.begin(), field.end(), '-', '_');
      if (field.empty()) {
        throw std::runtime_error("Parse error: \"" + value + "\"");
      }
      if (field == "name" && current.contains("name")) {
        configured.push_back(current);
        current.clear();
      }
      current[field] = fieldValue;
    }
    if (!current.empty()) {
      configured.push_back(current);
    }
    for (const auto &config : configured) {
      debconf::Db::makeDriver(config);
    }

    if (options.args.size() != 2) {
      usage();
      return 1;
    }
    if (!debconf::cli::loadDatabase()) {
      std::cerr << "debconf-copydb: no configuration file found\n";
      return 1;
    }
    const std::string sourceName = options.args[0];
    const std::string destinationName = options.args[1];
    auto source = debconf::DbDriver::lookup(sourceName);
    if (!source) {
      std::cerr << "debconf-copydb: source database, \"" << sourceName << "\" does not exist\n";
      return 1;
    }
    auto destination = debconf::DbDriver::lookup(destinationName);
    if (!destination) {
      std::cerr << "debconf-copydb: destination database, \"" << destinationName << "\" does not exist\n";
      return 1;
    }

    const std::regex itemPattern(pattern);
    const std::optional<std::regex> owners =
        ownerPattern.empty() ? std::nullopt : std::optional<std::regex>(ownerPattern);
    auto iterator = source->iterator();
    while (auto item = iterator->next()) {
      if (!std::regex_search(*item, itemPattern)) {
        continue;
      }
      if (owners) {
        bool matches = false;
        for (const auto &owner : source->owners(*item)) {
          if (std::regex_search(owner, *owners)) {
            matches = true;
            break;
          }
        }
        if (!matches) {
          continue;
        }
      }
      debconf::StackDriver::copyItem(*item, *source, *destination);
    }
    destination->shutdown();
  } catch (const std::exception &error) {
    std::cerr << "debconf-copydb: " << error.what() << "\n";
    return 1;
  }
  return 0;
}
