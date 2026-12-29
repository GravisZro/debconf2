#include <iostream>
#include <sstream>
#include <string>

#include "debconf/cli.hpp"
#include "debconf/util.hpp"
#include "debconf/confmodule.hpp"
#include "debconf/config.hpp"
#include "debconf/db.hpp"

int main(int argc, char **argv) {
  std::string owner;
  try {
    const auto options = debconf::cli::parseOptions(
        argc, argv,
        {{'f', "frontend", true, "frontend"}, {'p', "priority", true, "priority"}, {'\0', "terse", false, "terse"}});
    if (options.has("frontend")) {
      debconf::Config::instance().setFrontend(options.value("frontend"));
    }
    if (options.has("priority")) {
      debconf::Config::instance().setPriority(options.value("priority"));
    }
    if (options.has("terse")) {
      debconf::Config::instance().set("terse", "true");
    }
    if (!options.args.empty()) {
      owner = options.args.front();
    }
    if (!debconf::cli::loadDatabase()) {
      std::cerr << "debconf-communicate: no configuration file found\n";
      return 1;
    }
  } catch (const std::exception &error) {
    std::cerr << "debconf-communicate: " << error.what() << "\n";
    return 1;
  }

  debconf::ConfModule module;
  if (!owner.empty()) {
    module.setOwner(owner);
  }
  int code = 127;
  std::string line;
  while (std::getline(std::cin, line)) {
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    const std::string reply = module.processCommand(line);
    std::cout << reply << "\n";
    std::istringstream parser(reply);
    parser >> code;
    std::string verb = line.substr(0, line.find(' '));
    if (!verb.empty() && debconf::toLower(verb) == "stop") {
      break;
    }
  }
  module.finish();
  debconf::Db::save();
  return code;
}
