#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <string>
#include <vector>

#include "debconf/cli.hpp"
#include "debconf/confmodule.hpp"
#include "debconf/db.hpp"
#include "debconf/template.hpp"
#include "debconf/util.hpp"

namespace {

std::string environment(const char *name) {
  const char *value = std::getenv(name);
  return value == nullptr ? std::string{} : std::string(value);
}

std::string packageFromControl(const std::string &root) {
  std::ifstream control(root + "/var/lib/dpkg/tmp.ci/control");
  std::string line;
  while (std::getline(control, line)) {
    if (line.starts_with("Package: ")) {
      return line.substr(9);
    }
  }
  return {};
}

std::string packageName(const std::string &script) {
  const std::string base = std::filesystem::path(script).filename().string();
  static const std::regex pattern(R"(^(.*?)\.(?:postinst|postrm|prerm)$)");
  std::smatch match;
  if (std::regex_match(base, match, pattern)) {
    return match[1];
  }
  return {};
}

void tryTemplates(const std::string &filename, const std::string &owner) {
  if (!filename.empty() && debconf::pathExists(filename)) {
    try {
      debconf::Template::load(filename, owner);
    } catch (const std::exception &error) {
      std::cerr << "frontend: " << filename << ": " << error.what() << "\n";
    }
  }
}

int runScript(const std::string &script, const std::string &owner, const std::string &version,
              const std::string &action) {
  debconf::ConfModule module;
  module.setOwner(owner);
  const std::vector<std::string> command =
      version.empty() ? std::vector<std::string>{script, action} : std::vector<std::string>{script, action, version};
  const int status = debconf::cli::runConfModule(command, module);
  module.finish();
  return status;
}

} // namespace

int main(int argc, char **argv) {
  std::vector<std::string> args(argv + 1, argv + argc);
  if (!args.empty() && args.front() == "--") {
    args.erase(args.begin());
  }
  if (args.empty()) {
    std::cerr << "Usage: frontend confmodule [params]\n";
    return 1;
  }

  try {
    if (!debconf::cli::loadDatabase()) {
      std::cerr << "frontend: no configuration file found\n";
      return 1;
    }
  } catch (const std::exception &error) {
    std::cerr << "frontend: " << error.what() << "\n";
    return 1;
  }

  const std::string root = environment("DPKG_ROOT");
  std::string package = environment("DEBCONF_PACKAGE");
  const std::string detected = packageName(args[0]);
  if (package.empty() && !detected.empty()) {
    package = detected;
  }
  if (package.empty() && debconf::pathExists(root + "/var/lib/dpkg/tmp.ci/control")) {
    package = packageFromControl(root);
  }

  if (package.empty()) {
    tryTemplates(args[0] + ".templates", package);
    std::string candidate;
    if (args[0].ends_with("config")) {
      candidate = args[0].substr(0, args[0].size() - 6) + "templates";
    }
    if (!candidate.empty()) {
      tryTemplates(candidate, package);
    } else {
      tryTemplates(std::filesystem::path(args[0]).filename().string() + ".templates", package);
    }
  } else {
    std::filesystem::path scriptPath(args[0]);
    const std::string baseDirectory = scriptPath.parent_path().string();
    const std::string stem = scriptPath.filename().string();
    for (const std::string suffix : {"preinst", "postinst", "prerm", "postrm"}) {
      if (stem.ends_with(suffix)) {
        const std::string templateName = stem.substr(0, stem.size() - suffix.size()) + "templates";
        tryTemplates(baseDirectory + "/" + templateName, package);
        break;
      }
    }
  }

  const std::string stem = std::filesystem::path(args[0]).filename().string();
  if ((stem.ends_with("postinst") || stem.ends_with("preinst"))) {
    const std::string base = args[0].substr(0, args[0].size() - stem.size());
    const std::string config = base + "config";
    if (debconf::pathExists(config)) {
      const std::string version = args.size() > 2 ? args[2] : "";
      const int status = runScript(config, package, version, "configure");
      if (status > 0) {
        debconf::Db::save();
        return status;
      }
    }
  }

  debconf::ConfModule module;
  module.setOwner(package);
  const int status = debconf::cli::runConfModule(args, module);
  module.finish();
  debconf::Db::save();
  return status;
}
