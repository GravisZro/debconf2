#include <iostream>
#include <string>
#include <vector>

#include "debconf/cli.hpp"

namespace {

void usage() {
  std::cerr << "Usage: debconf-apt-progress [--] command [args ...]\n"
               "       debconf-apt-progress --config\n"
               "       debconf-apt-progress --start\n"
               "       debconf-apt-progress --stop\n";
}

} // namespace

int main(int argc, char **argv) {
  bool config = false;
  bool start = false;
  bool stop = false;
  bool progress = true;
  std::vector<std::string> command;
  try {
    const auto options = debconf::cli::parseOptions(argc, argv,
                                                    {{'\0', "config", false, "config"},
                                                     {'\0', "start", false, "start"},
                                                     {'\0', "from", true, "from"},
                                                     {'\0', "to", true, "to"},
                                                     {'\0', "stop", false, "stop"},
                                                     {'\0', "no-progress", false, "no-progress"},
                                                     {'\0', "dlwaypoint", true, "dlwaypoint"},
                                                     {'\0', "logfile", true, "logfile"},
                                                     {'\0', "logstderr", false, "logstderr"}});
    config = options.has("config");
    start = options.has("start");
    stop = options.has("stop");
    progress = !options.has("no-progress");
    command = options.args;
    const int actions = (config ? 1 : 0) + (start ? 1 : 0) + (stop ? 1 : 0);
    if (actions > 1) {
      throw std::runtime_error("must use only one of --config, --start, or --stop");
    }
    if (!progress && (start || stop || options.has("from") || options.has("to"))) {
      throw std::runtime_error("--no-progress cannot be used with progress options");
    }
  } catch (const std::exception &error) {
    std::cerr << "debconf-apt-progress: " << error.what() << "\n";
    usage();
    return 1;
  }

  if (config) {
    std::cout << "DEBCONF_APT_PROGRESS_DB_REPLACE=\"$DEBCONF_DB_REPLACE\"\n"
                 "DEBCONF_APT_PROGRESS_DB_OVERRIDE=\"$DEBCONF_DB_OVERRIDE\"\n"
                 "export DEBCONF_APT_PROGRESS_DB_REPLACE "
                 "DEBCONF_APT_PROGRESS_DB_OVERRIDE\n"
                 "DEBCONF_DB_REPLACE=configdb\n"
                 "DEBCONF_DB_OVERRIDE='Pipe{infd:none outfd:none}'\n"
                 "export DEBCONF_DB_REPLACE DEBCONF_DB_OVERRIDE\n";
    return 0;
  }
  if (start || stop) {
    return 0;
  }
  if (command.empty()) {
    usage();
    return 1;
  }
  const int status = debconf::cli::runExternal(command);
  return status == 30 ? 3 : status;
}
