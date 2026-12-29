#include "debconf/format822.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

#include "debconf/util.hpp"

namespace debconf {

namespace {

std::string decodeEscapes(const std::string &value) {
  std::string result;
  result.reserve(value.size());
  for (std::size_t i = 0; i < value.size(); ++i) {
    if (value[i] == '\\' && i + 1 < value.size() && value[i + 1] == 'n') {
      result += '\n';
      ++i;
    } else {
      result += value[i];
    }
  }
  return result;
}

std::string encodeEscapes(const std::string &value) {
  std::string result;
  result.reserve(value.size());
  for (const char c : value) {
    if (c == '\n') {
      result += "\\n";
    } else {
      result += c;
    }
  }
  return result;
}

std::string capitalize(std::string value) {
  if (!value.empty()) {
    value[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(value[0])));
  }
  return value;
}

} // namespace

bool Format822::read(std::istream &input, std::string &name, ItemData &data) {
  data = ItemData{};
  std::string line;
  bool sawData = false;
  bool inVariables = false;

  while (std::getline(input, line)) {
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    if (line.empty()) {
      if (!sawData) {
        continue; // Ignore leading blank lines.
      }
      break;
    }
    sawData = true;

    if (inVariables) {
      if (!line.empty() && std::isspace(static_cast<unsigned char>(line.front()))) {
        const std::string stripped = trim(line);
        const auto equals = stripped.find('=');
        if (equals != std::string::npos) {
          const std::string variable = trim(stripped.substr(0, equals));
          std::string value = stripped.substr(equals + 1);
          if (!value.empty() && value.front() == ' ') {
            value.erase(value.begin());
          }
          data.variables[variable] = decodeEscapes(value);
        }
        continue;
      }
      inVariables = false;
    }

    const auto colon = line.find(':');
    std::string key;
    std::string value;
    if (colon == std::string::npos) {
      key = toLower(line);
    } else {
      key = toLower(line.substr(0, colon));
      value = line.substr(colon + 1);
      if (!value.empty() && value.front() == ' ') {
        value.erase(value.begin());
      }
    }

    if (key == "owners") {
      for (const auto &owner : splitList(value)) {
        if (!owner.empty()) {
          data.owners[owner] = true;
        }
      }
    } else if (key == "flags") {
      for (const auto &flag : splitList(value)) {
        if (!flag.empty()) {
          data.flags[flag] = "true";
        }
      }
    } else if (key == "variables") {
      inVariables = true;
    } else if (key == "name") {
      name = value;
    } else if (!key.empty()) {
      data.fields[key] = decodeEscapes(value);
    }
  }

  return sawData && !name.empty();
}

bool Format822::write(std::ostream &output, const ItemData &data, const std::string &name) const {
  output << "Name: " << name << "\n";
  for (const auto &[field, value] : data.fields) {
    output << capitalize(field) << ": " << encodeEscapes(value) << "\n";
  }
  if (!data.owners.empty()) {
    output << "Owners: ";
    bool first = true;
    for (const auto &[owner, present] : data.owners) {
      if (!present) {
        continue;
      }
      if (!first) {
        output << ", ";
      }
      output << owner;
      first = false;
    }
    output << "\n";
  }
  bool anyFlags = false;
  for (const auto &[flag, value] : data.flags) {
    if (value == "true") {
      anyFlags = true;
    }
  }
  if (anyFlags) {
    output << "Flags: ";
    bool first = true;
    for (const auto &[flag, value] : data.flags) {
      if (value != "true") {
        continue;
      }
      if (!first) {
        output << ", ";
      }
      output << flag;
      first = false;
    }
    output << "\n";
  }
  if (!data.variables.empty()) {
    output << "Variables:\n";
    for (const auto &[variable, value] : data.variables) {
      output << " " << variable << " = " << encodeEscapes(value) << "\n";
    }
  }
  output << "\n";
  return static_cast<bool>(output);
}

} // namespace debconf
