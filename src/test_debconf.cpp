#include <iostream>
#include <string>
#include <vector>

#include "debconf/cli.hpp"

int main(int argc, char **argv) {
  bool all = false;
  std::vector<std::string> args;
  try {
    const auto options = debconf::cli::parseOptions(argc, argv, {{'\0', "all", false, "all"}});
    all = options.has("all");
    args = options.args;
  } catch (const std::exception &error) {
    std::cerr << "test_debconf: " << error.what() << "\n";
    return 1;
  }

#ifdef DEBCONF_TEST_BINARY_DIR
  std::vector<std::string> command = {"ctest", "--test-dir", DEBCONF_TEST_BINARY_DIR, "--output-on-failure"};
  if (!all && !args.empty()) {
    command.push_back("-R");
    command.push_back("^test_" + args.front() + "$");
  } else if (!all) {
    std::cerr << "Usage:\n"
                 "    test_debconf.pl OneTest\n"
                 "    test_debconf.pl --all\n";
    return 1;
  }
  return debconf::cli::runExternal(command);
#else
  std::cerr << "test_debconf.pl: unit tests were not built\n";
  return 1;
#endif
}
