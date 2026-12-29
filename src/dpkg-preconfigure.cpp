#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "debconf/cli.hpp"
#include "debconf/confmodule.hpp"
#include "debconf/config.hpp"
#include "debconf/db.hpp"
#include "debconf/template.hpp"
#include "debconf/util.hpp"

namespace {

void usage() {
  std::cerr << "Usage: dpkg-preconfigure [options] [debs]\n"
               "       --apt             Apt mode.\n";
}

struct Extracted {
  std::string package;
  std::string version;
  std::string templates;
  std::string config;
};

} // namespace

int main(int argc, char **argv) {
  bool apt = false;
  std::vector<std::string> debs;
  try {
    const auto options = debconf::cli::parseOptions(argc, argv,
                                                    {{'f', "frontend", true, "frontend"},
                                                     {'p', "priority", true, "priority"},
                                                     {'\0', "terse", false, "terse"},
                                                     {'\0', "apt", false, "apt"},
                                                     {'h', "help", false, "help"}});
    if (options.has("help")) {
      usage();
      return 0;
    }
    apt = options.has("apt");
    debs = options.args;
    if (options.has("frontend")) {
      debconf::Config::instance().setFrontend(options.value("frontend"));
    }
    if (options.has("priority")) {
      debconf::Config::instance().setPriority(options.value("priority"));
    }
    if (options.has("terse")) {
      debconf::Config::instance().set("terse", "true");
    }
  } catch (const std::exception &error) {
    std::cerr << "dpkg-preconfigure: " << error.what() << "\n";
    usage();
    return 1;
  }

  if (apt) {
    const std::string input = debconf::cli::readStdin();
    std::istringstream lines(input);
    std::string line;
    while (std::getline(lines, line)) {
      line = debconf::trim(line);
      if (!line.empty()) {
        debs.push_back(line);
      }
    }
  }
  if (debs.empty()) {
    std::cerr << "dpkg-preconfigure: must specify some debs to preconfigure\n";
    return 1;
  }

  try {
    if (!debconf::cli::loadDatabase()) {
      std::cerr << "dpkg-preconfigure: no configuration file found\n";
      return 1;
    }
  } catch (const std::exception &error) {
    std::cerr << "dpkg-preconfigure: " << error.what() << "\n";
    return 1;
  }

  std::string tempdir = "/var/cache/debconf/tmp.ci";
  if (!debconf::makeDirectories(tempdir)) {
    tempdir = "/tmp/libdebconf-preconfigure";
    if (!debconf::makeDirectories(tempdir)) {
      std::cerr << "dpkg-preconfigure: unable to create temporary directory\n";
      return 1;
    }
  } else {
    std::error_code error;
    for (const auto &entry : std::filesystem::directory_iterator(tempdir, error)) {
      std::filesystem::remove_all(entry.path(), error);
    }
  }

  std::vector<std::string> command = {"apt-extracttemplates", "--tempdir", tempdir};
  command.insert(command.end(), debs.begin(), debs.end());
  const auto output = debconf::cli::captureCommand(command);
  if (!output) {
    if (!debconf::pathExists("/usr/lib/apt/apt-extracttemplates")) {
      std::cerr << "dpkg-preconfigure: delaying package configuration, since "
                   "apt-utils is not installed\n";
      return 0;
    }
    std::cerr << "dpkg-preconfigure: apt-extracttemplates failed\n";
    return 1;
  }

  std::vector<Extracted> extracted;
  std::istringstream lines(*output);
  std::string line;
  while (std::getline(lines, line)) {
    std::istringstream fields(line);
    Extracted item;
    if (!(fields >> item.package >> item.version >> item.templates)) {
      continue;
    }
    if (!(fields >> item.config)) {
      item.config.clear();
    }
    extracted.push_back(item);
  }

  for (const auto &item : extracted) {
    if (!item.templates.empty() && debconf::pathExists(item.templates)) {
      try {
        debconf::Template::load(item.templates, item.package);
      } catch (const std::exception &error) {
        std::cerr << item.package << " template parse error: " << error.what() << "\n";
        if (!item.config.empty()) {
          ::unlink(item.config.c_str());
        }
        continue;
      }
      ::unlink(item.templates.c_str());
    }
  }

  for (const auto &item : extracted) {
    if (item.config.empty() || !debconf::pathExists(item.config)) {
      continue;
    }
    ::chmod(item.config.c_str(), 0755);
    debconf::ConfModule module;
    module.setOwner(item.package);
    const int status = debconf::cli::runConfModule({item.config, "configure", item.version}, module);
    module.finish();
    if (status > 0) {
      std::cerr << item.package << " failed to preconfigure, with exit status " << status << "\n";
    }
    ::unlink(item.config.c_str());
  }

  debconf::Db::save();
  std::error_code error;
  std::filesystem::remove_all(tempdir, error);
  return 0;
}
