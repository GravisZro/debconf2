#pragma once

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "debconf/confmodule.hpp"

namespace debconf::cli {

struct OptionSpec {
  char shortName = '\0';
  std::string longName;
  bool takesValue = false;
  std::string key;
};

struct Options {
  std::map<std::string, std::string> values;
  std::map<std::string, bool> flags;
  std::vector<std::pair<std::string, std::string>> entries;
  std::vector<std::string> args;

  bool has(const std::string &key) const;
  std::string value(const std::string &key, const std::string &fallback = {}) const;
};

/// Parse GNU-style long and short options.  Options may appear before or
/// after positional arguments unless stopAtFirstArgument is set.
Options parseOptions(int argc, char **argv, const std::vector<OptionSpec> &specs, bool stopAtFirstArgument = false);

/// Load the configured databases, optionally forcing all drivers read-only.
bool loadDatabase(bool readonly = false);

std::string readStdin();
std::vector<std::string> splitWhitespace(const std::string &text);
std::string trimRight(std::string text);
std::string join(const std::vector<std::string> &values, const std::string &separator);

/// Run a configuration module and speak the debconf protocol with it.
int runConfModule(const std::vector<std::string> &command, ConfModule &module);

/// Run an ordinary child process and return its exit status.
int runExternal(const std::vector<std::string> &command);

/// Capture the standard output of a command.
std::optional<std::string> captureCommand(const std::vector<std::string> &command);

} // namespace debconf::cli
