#include <iostream>
#include <string>
#include <vector>

#include "debconf/cli.hpp"
#include "debconf/db.hpp"
#include "debconf/template.hpp"

int main(int argc, char **argv) {
  std::vector<std::string> args(argv + 1, argv + argc);
  if (args.size() < 2) {
    std::cerr << "Usage: debconf-loadtemplate owner file [file ...]\n";
    return 1;
  }
  const std::string owner = args.front();
  args.erase(args.begin());
  try {
    if (!debconf::cli::loadDatabase()) {
      std::cerr << "debconf-loadtemplate: no configuration file found\n";
      return 1;
    }
    for (const auto &file : args) {
      debconf::Template::load(file, owner);
    }
    debconf::Db::save();
  } catch (const std::exception &error) {
    std::cerr << "debconf-loadtemplate: " << error.what() << "\n";
    return 1;
  }
  return 0;
}
