#include <algorithm>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#include "debconf/cli.hpp"
#include "debconf/transient.hpp"
#include "debconf/util.hpp"

namespace {

void usage() {
  std::cerr << "Usage: debconf-mergetemplate [options] [templates.ll ...] "
               "templates\n";
}

std::string normalize(const std::string &value) {
  std::string result;
  bool pendingSpace = false;
  for (const char c : value) {
    if (std::isspace(static_cast<unsigned char>(c))) {
      pendingSpace = !result.empty();
    } else {
      if (pendingSpace) {
        result += ' ';
        pendingSpace = false;
      }
      result += c;
    }
  }
  return result;
}

std::string withExtended(const debconf::cli::TransientTemplate &tmpl, const std::string &field) {
  std::string value = tmpl.get(field);
  if (tmpl.has("extended_" + field)) {
    value += "\n" + tmpl.get("extended_" + field);
  }
  return value;
}

} // namespace

int main(int argc, char **argv) {
  std::cerr << "debconf-mergetemplate: This utility is deprecated. You should "
               "switch to using po-debconf's po2debconf program.\n";
  bool outdated = false;
  bool dropOld = false;
  std::vector<std::string> files;
  try {
    const auto options = debconf::cli::parseOptions(
        argc, argv, {{'\0', "outdated", false, "outdated"}, {'\0', "drop-old-templates", false, "drop-old-templates"}});
    outdated = options.has("outdated");
    dropOld = options.has("drop-old-templates");
    files = options.args;
  } catch (const std::exception &error) {
    std::cerr << "debconf-mergetemplate: " << error.what() << "\n";
    usage();
    return 1;
  }
  if (files.empty()) {
    usage();
    return 1;
  }

  try {
    const std::string masterFile = files.back();
    files.pop_back();

    std::map<std::string, debconf::cli::TransientTemplate> templates;
    for (const auto &tmpl : debconf::cli::loadTransientTemplates(masterFile)) {
      templates[tmpl.name] = tmpl;
    }

    for (const auto &file : files) {
      for (const auto &translation : debconf::cli::loadTransientTemplates(file)) {
        auto found = templates.find(translation.name);
        if (found == templates.end()) {
          if (!dropOld) {
            std::cerr << "debconf-mergetemplate: " << translation.name << " is outdated\n";
            templates[translation.name] = translation;
          } else {
            std::cerr << "debconf-mergetemplate: " << translation.name << " is outdated; dropping whole template!\n";
          }
          continue;
        }
        auto &master = found->second;
        for (const auto &field : translation.fieldNames()) {
          if (field.find('-') == std::string::npos || field.starts_with("extended_")) {
            continue;
          }
          const auto dash = field.find('-');
          const std::string base = field.substr(0, dash);
          if (!translation.has(base)) {
            if (outdated) {
              std::cerr << "debconf-mergetemplate: " << translation.name << " " << base << " is missing\n";
            } else {
              std::cerr << "debconf-mergetemplate: " << translation.name << " " << base << " is missing; dropping "
                        << field << "\n";
              continue;
            }
          }
          if (normalize(withExtended(translation, base)) != normalize(withExtended(master, base)) && !outdated) {
            std::cerr << "debconf-mergetemplate: " << translation.name << " " << field << " is fuzzy; dropping it\n";
            continue;
          }
          master.set(field, translation.get(field));
          const std::string extended = "extended_" + field;
          if (translation.has(extended)) {
            master.set(extended, translation.get(extended));
          } else {
            master.remove(extended);
          }
        }
      }
    }

    std::vector<debconf::cli::TransientTemplate> output;
    for (const auto &[name, tmpl] : templates) {
      (void)name;
      output.push_back(tmpl);
    }
    std::cout << debconf::cli::stringifyTransientTemplates(output);
  } catch (const std::exception &error) {
    std::cerr << "debconf-mergetemplate: " << error.what() << "\n";
    return 1;
  }
  return 0;
}
