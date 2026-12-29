#include <iostream>
#include <stdexcept>
#include <string>

#include "debconf/cli.hpp"
#include "debconf/confmodule.hpp"

namespace {

void usage() {
  std::cerr << "Usage: debconf-escape -e|-u < input-text\n"
               "  -e, --escape      escape text\n"
               "  -u, --unescape    unescape text\n";
}

} // namespace

int main(int argc, char **argv) {
  bool escape = false;
  bool unescape = false;
  try {
    const auto options = debconf::cli::parseOptions(
        argc, argv, {{'e', "escape", false, "escape"}, {'u', "unescape", false, "unescape"}});
    escape = options.has("escape");
    unescape = options.has("unescape");
    if (!options.args.empty()) {
      throw std::runtime_error("unexpected arguments");
    }
  } catch (const std::exception &error) {
    std::cerr << "debconf-escape: " << error.what() << "\n";
    usage();
    return 1;
  }
  if (escape == unescape) {
    usage();
    return 1;
  }
  const std::string input = debconf::cli::readStdin();
  std::cout << (escape ? debconf::ConfModule::escape(input) : debconf::ConfModule::unescape(input));
  return 0;
}
