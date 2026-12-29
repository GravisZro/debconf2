#include <iostream>
#include <string>
#include <vector>

#include "debconf/cli.hpp"
#include "debconf/confmodule.hpp"
#include "debconf/config.hpp"
#include "debconf/db.hpp"

namespace {

void usage() {
  std::cerr << "Usage: debconf [options] command [args]\n"
               "  -o, --owner=package   Set the package that owns the "
               "command.\n"
               "  -f, --frontend=type   Select the frontend to use.\n"
               "  -p, --priority=value  Set the minimum question priority.\n"
               "      --terse           Enable terse mode.\n";
}

} // namespace

int main(int argc, char **argv) {
  std::string owner;
  std::vector<std::string> command;
  try {
    const auto options = debconf::cli::parseOptions(argc, argv,
                                                    {{'o', "owner", true, "owner"},
                                                     {'f', "frontend", true, "frontend"},
                                                     {'p', "priority", true, "priority"},
                                                     {'\0', "terse", false, "terse"},
                                                     {'h', "help", false, "help"}},
                                                    true);
    if (options.has("help")) {
      usage();
      return 0;
    }
    if (options.has("frontend")) {
      debconf::Config::instance().setFrontend(options.value("frontend"));
    }
    if (options.has("priority")) {
      debconf::Config::instance().setPriority(options.value("priority"));
    }
    if (options.has("terse")) {
      debconf::Config::instance().set("terse", "true");
    }
    owner = options.value("owner");
    command = options.args;
  } catch (const std::exception &error) {
    std::cerr << "debconf: " << error.what() << "\n";
    usage();
    return 1;
  }
  if (command.empty()) {
    usage();
    return 1;
  }
  try {
    if (!debconf::cli::loadDatabase()) {
      std::cerr << "debconf: no configuration file found\n";
      return 1;
    }
    debconf::ConfModule module;
    if (!owner.empty()) {
      module.setOwner(owner);
    }
    const int status = debconf::cli::runConfModule(command, module);
    module.finish();
    debconf::Db::save();
    return status;
  } catch (const std::exception &error) {
    std::cerr << "debconf: " << error.what() << "\n";
    return 1;
  }
}
