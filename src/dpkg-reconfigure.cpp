#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>
#include <vector>

#include "debconf/cli.hpp"
#include "debconf/confmodule.hpp"
#include "debconf/config.hpp"
#include "debconf/db.hpp"
#include "debconf/question.hpp"
#include "debconf/template.hpp"
#include "debconf/util.hpp"

namespace {

void usage() {
  std::cerr << "Usage: dpkg-reconfigure [options] packages\n"
               "  -u, --unseen-only       Show only not yet seen questions.\n"
               "      --default-priority  Use default priority instead of "
               "low.\n"
               "      --force             Force reconfiguration of broken "
               "packages.\n"
               "      --no-reload         Do not reload templates.\n";
}

std::string queryField(const std::string &format, const std::string &package) {
  auto result = debconf::cli::captureCommand({"dpkg-query", "-W", "-f", format, package});
  return result ? *result : std::string{};
}

std::vector<std::string> controlPaths(const std::string &package) {
  auto result = debconf::cli::captureCommand({"dpkg-query", "--control-path", package});
  if (!result) {
    return {};
  }
  std::vector<std::string> paths;
  for (const auto &line : debconf::cli::splitWhitespace(*result)) {
    paths.push_back(line);
  }
  return paths;
}

std::string findControl(const std::vector<std::string> &paths, const std::string &name) {
  const std::string suffix = "/" + name;
  for (const auto &path : paths) {
    if (path.ends_with(suffix)) {
      return path;
    }
  }
  return {};
}

bool usesConfModule(const std::string &path) {
  std::ifstream input(path);
  std::string line;
  while (std::getline(input, line)) {
    if (debconf::toLower(line).find("confmodule") != std::string::npos) {
      return true;
    }
  }
  return false;
}

int runScript(const std::string &script, const std::string &action, const std::string &version,
              const std::string &owner) {
  debconf::ConfModule module;
  module.setOwner(owner);
  const int status = debconf::cli::runConfModule(version.empty() ? std::vector<std::string>{script, action}
                                                                 : std::vector<std::string>{script, action, version},
                                                 module);
  module.finish();
  return status;
}

} // namespace

int main(int argc, char **argv) {
  bool unseenOnly = false;
  bool defaultPriority = false;
  bool force = false;
  bool reload = true;
  std::vector<std::string> packages;
  try {
    const auto options = debconf::cli::parseOptions(argc, argv,
                                                    {{'f', "frontend", true, "frontend"},
                                                     {'p', "priority", true, "priority"},
                                                     {'u', "unseen-only", false, "unseen-only"},
                                                     {'\0', "default-priority", false, "default-priority"},
                                                     {'\0', "force", false, "force"},
                                                     {'\0', "no-reload", false, "no-reload"},
                                                     {'\0', "terse", false, "terse"},
                                                     {'h', "help", false, "help"}});
    if (options.has("help")) {
      usage();
      return 0;
    }
    unseenOnly = options.has("unseen-only");
    defaultPriority = options.has("default-priority");
    force = options.has("force");
    reload = !options.has("no-reload");
    packages = options.args;
    if (options.has("frontend")) {
      debconf::Config::instance().setFrontend(options.value("frontend"));
    }
    if (options.has("priority")) {
      debconf::Config::instance().setPriority(options.value("priority"));
    } else if (!defaultPriority) {
      debconf::Config::instance().setPriority("low");
    }
    if (options.has("terse")) {
      debconf::Config::instance().set("terse", "true");
    }
  } catch (const std::exception &error) {
    std::cerr << "dpkg-reconfigure: " << error.what() << "\n";
    usage();
    return 1;
  }

  if (::geteuid() != 0) {
    std::cerr << "dpkg-reconfigure must be run as root\n";
    return 1;
  }
  if (packages.empty()) {
    std::cerr << "dpkg-reconfigure: please specify a package to reconfigure\n";
    return 1;
  }

  try {
    if (!debconf::cli::loadDatabase()) {
      std::cerr << "dpkg-reconfigure: no configuration file found\n";
      return 1;
    }
  } catch (const std::exception &error) {
    std::cerr << "dpkg-reconfigure: " << error.what() << "\n";
    return 1;
  }

  if (defaultPriority) {
    if (auto question = debconf::Question::get("debconf/priority")) {
      debconf::Config::instance().setPriority(question->value().value_or("high"));
    }
  }
  if (debconf::toLower(debconf::Config::instance().frontend()) == "noninteractive" &&
      !debconf::Config::instance().frontendForced()) {
    debconf::Config::instance().setFrontend("dialog");
  }
  if (!unseenOnly) {
    debconf::Config::instance().set("reshow", "1");
  }
  ::setenv("DEBCONF_RECONFIGURE", "1", 1);

  const auto originalDirectory = std::filesystem::current_path();
  for (const auto &package : packages) {
    const std::string status = queryField("${Status}", package);
    if (!force) {
      if (status.empty() || status.ends_with("not-installed")) {
        std::cerr << "dpkg-reconfigure: " << package << " is not installed\n";
        return 1;
      }
      if (!status.ends_with(" ok installed")) {
        std::cerr << "dpkg-reconfigure: " << package << " is broken or not fully installed\n";
        return 1;
      }
    }
    const std::string version = queryField("${Version}", package);
    const std::string binaryPackage = queryField("${binary:Package}", package);
    const std::string architecture = queryField("${Architecture}", package);
    const auto paths = controlPaths(package);

    if (reload) {
      const std::string templates = findControl(paths, "templates");
      if (!templates.empty() && debconf::pathExists(templates)) {
        try {
          debconf::Template::load(templates, package);
        } catch (const std::exception &error) {
          std::cerr << "dpkg-reconfigure: " << error.what() << "\n";
        }
      }
    }

    ::setenv("DPKG_MAINTSCRIPT_PACKAGE", binaryPackage.c_str(), 1);
    ::setenv("DPKG_MAINTSCRIPT_ARCH", architecture.c_str(), 1);

    const std::vector<std::pair<std::string, std::string>> scripts = {
        {"prerm", "upgrade"}, {"preinst", "upgrade"}, {"config", "reconfigure"}, {"postinst", "configure"}};
    for (const auto &[scriptName, action] : scripts) {
      const std::string script = findControl(paths, scriptName);
      if (script.empty() || !debconf::pathExists(script) || ::access(script.c_str(), X_OK) != 0) {
        continue;
      }
      ::setenv("DPKG_MAINTSCRIPT_NAME", scriptName.c_str(), 1);
      std::filesystem::current_path("/");
      int statusCode = 0;
      if (scriptName == "config" || usesConfModule(script)) {
        statusCode = runScript(script, action, version, binaryPackage.empty() ? package : binaryPackage);
      } else {
        statusCode = debconf::cli::runExternal({script, action, version});
      }
      std::filesystem::current_path(originalDirectory);
      if (statusCode > 0) {
        debconf::Db::save();
        return statusCode;
      }
    }
  }
  debconf::Db::save();
  return 0;
}
