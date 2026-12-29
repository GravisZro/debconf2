#include <algorithm>
#include <iostream>
#include <map>
#include <regex>
#include <string>
#include <vector>

#include "debconf/cli.hpp"
#include "debconf/transient.hpp"
#include "debconf/util.hpp"

namespace {

void usage() {
  std::cerr << "Usage:\n"
               "  debconf-getlang lang master [translation]\n"
               "  debconf-getlang --stats master translation [...]\n";
}

std::string normalize(std::string value) {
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

bool isLanguageField(const std::string &field, std::string &language) {
  static const std::regex pattern("-(?:[a-z]{2}(?:_[a-z]{2})?)(?:-fuzzy)?$");
  std::smatch match;
  if (!std::regex_search(field, match, pattern)) {
    return false;
  }
  const auto dash = field.rfind('-');
  language = field.substr(dash + 1);
  return true;
}

std::vector<std::string> neededFields(const debconf::cli::TransientTemplate &tmpl) {
  std::vector<std::string> fields = {"description"};
  const std::string type = tmpl.get("type");
  if (type != "select" && type != "multiselect" && type != "note" && type != "error" && type != "boolean") {
    if (tmpl.has("default")) {
      fields.push_back("default");
    }
  }
  if (type == "select" || type == "multiselect") {
    fields.push_back("choices");
  }
  return fields;
}

int getlang(const std::string &language, const std::string &masterFile, const std::string &localizedFile, bool stats) {
  const std::string lang = debconf::toLower(language);
  std::vector<debconf::cli::TransientTemplate> masters;
  for (const auto &input : debconf::cli::loadTransientTemplates(masterFile)) {
    debconf::cli::TransientTemplate output;
    output.name = input.name;
    for (const auto &field : input.fieldNames()) {
      std::string fieldLanguage;
      if (isLanguageField(field, fieldLanguage) && fieldLanguage != lang) {
        continue;
      }
      output.set(field, input.get(field));
    }
    masters.push_back(std::move(output));
  }

  std::map<std::string, debconf::cli::TransientTemplate> localized;
  if (!localizedFile.empty()) {
    for (const auto &input : debconf::cli::loadTransientTemplates(localizedFile)) {
      localized[input.name] = input;
    }
  }

  int good = 0;
  int fuzzy = 0;
  int bad = 0;
  for (auto &master : masters) {
    auto found = localized.find(master.name);
    if (found != localized.end()) {
      const auto &translation = found->second;
      for (const auto &field : neededFields(master)) {
        const std::string targetField = field + "-" + lang;
        const std::string extendedField = "extended_" + field;
        const std::string targetExtended = "extended_" + targetField;
        const std::string fuzzyField = targetField + "-fuzzy";
        const std::string fuzzyExtended = "extended_" + fuzzyField;
        if (!translation.has(targetField)) {
          continue;
        }
        std::string masterValue = master.get(field);
        if (master.has(extendedField)) {
          masterValue += "\n" + master.get(extendedField);
        }
        std::string translatedValue = translation.get(field);
        if (translation.has(extendedField)) {
          translatedValue += "\n" + translation.get(extendedField);
        }
        if (translation.get(targetField).empty() && translation.has(fuzzyField)) {
          ++fuzzy;
          master.set(fuzzyField, translation.get(fuzzyField));
          if (translation.has(fuzzyExtended)) {
            master.set("extended_" + fuzzyField, translation.get(fuzzyExtended));
          }
          master.set(targetField, "");
        } else if (normalize(masterValue) == normalize(translatedValue)) {
          ++good;
          master.set(targetField, translation.get(targetField));
          if (translation.has(targetExtended)) {
            master.set(targetExtended, translation.get(targetExtended));
          }
        } else {
          ++fuzzy;
          master.set(fuzzyField, translation.get(targetField));
          if (translation.has(targetExtended)) {
            master.set("extended_" + fuzzyField, translation.get(targetExtended));
          }
          master.set(targetField, "");
        }
      }
    }
    for (const auto &field : neededFields(master)) {
      const std::string targetField = field + "-" + lang;
      if (!master.has(targetField)) {
        ++bad;
        master.set(targetField, "");
      }
    }
  }

  if (stats) {
    std::vector<std::string> parts;
    if (good != 0) {
      parts.push_back(std::to_string(good) + " translated strings");
    }
    if (fuzzy != 0) {
      parts.push_back(std::to_string(fuzzy) + " fuzzy translations");
    }
    if (bad != 0) {
      parts.push_back(std::to_string(bad) + " untranslated strings");
    }
    std::cout << lang << ": " << debconf::cli::join(parts, ", ") << "\n";
  } else {
    std::cout << debconf::cli::stringifyTransientTemplates(masters);
  }
  return 0;
}

} // namespace

int main(int argc, char **argv) {
  std::cerr << "debconf-getlang: This utility is deprecated; you should switch "
               "to using the po-debconf package.\n";
  bool stats = false;
  std::vector<std::string> args;
  try {
    const auto options = debconf::cli::parseOptions(argc, argv, {{'s', "stats", false, "stats"}});
    stats = options.has("stats");
    args = options.args;
  } catch (const std::exception &error) {
    std::cerr << "debconf-getlang: " << error.what() << "\n";
    usage();
    return 1;
  }

  try {
    if (stats) {
      if (args.size() < 2) {
        usage();
        return 1;
      }
      const std::string master = args.front();
      args.erase(args.begin());
      for (const auto &file : args) {
        const auto dot = file.rfind('.');
        const std::string lang = dot == std::string::npos ? file : file.substr(dot + 1);
        getlang(lang, master, file, true);
      }
      return 0;
    }
    if (args.size() < 2 || args.size() > 3) {
      usage();
      return 1;
    }
    return getlang(args[0], args[1], args.size() == 3 ? args[2] : "", false);
  } catch (const std::exception &error) {
    std::cerr << "debconf-getlang: " << error.what() << "\n";
    return 1;
  }
}
