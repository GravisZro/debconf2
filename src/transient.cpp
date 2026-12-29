#include "debconf/transient.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <regex>
#include <sstream>
#include <stdexcept>

#include "debconf/encoding.hpp"
#include "debconf/util.hpp"

namespace debconf::cli {

std::string TransientTemplate::get(const std::string &field) const {
  const auto found = fields.find(field);
  return found == fields.end() ? std::string{} : found->second;
}

bool TransientTemplate::has(const std::string &field) const { return fields.contains(field); }

void TransientTemplate::set(const std::string &field, const std::string &value) { fields[field] = value; }

void TransientTemplate::remove(const std::string &field) { fields.erase(field); }

std::vector<std::string> TransientTemplate::fieldNames() const {
  std::vector<std::string> result;
  for (const auto &[field, value] : fields) {
    (void)value;
    result.push_back(field);
  }
  return result;
}

std::vector<TransientTemplate> loadTransientTemplates(const std::string &filename) {
  std::ifstream input(filename);
  if (!input) {
    throw std::runtime_error(filename + ": could not open");
  }
  std::vector<std::string> lines;
  std::string line;
  while (std::getline(input, line)) {
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    lines.push_back(line);
  }

  std::vector<TransientTemplate> result;
  std::size_t index = 0;
  while (index < lines.size()) {
    while (index < lines.size() && lines[index].empty()) {
      ++index;
    }
    if (index >= lines.size()) {
      break;
    }
    std::vector<std::string> stanza;
    while (index < lines.size() && !lines[index].empty()) {
      stanza.push_back(lines[index++]);
    }

    TransientTemplate tmpl;
    std::string field;
    std::string value;
    std::string extended;
    const auto save = [&] {
      while (!extended.empty() && extended.back() == '\n') {
        extended.pop_back();
      }
      if (field.empty()) {
        return;
      }
      if (tmpl.fields.contains(field)) {
        throw std::runtime_error("duplicate template field \"" + field + "\"");
      }
      tmpl.fields[field] = value;
      if (!extended.empty()) {
        tmpl.fields["extended_" + field] = extended;
      }
    };

    const std::regex fieldPattern(R"(^([-_@.A-Za-z0-9]*):\s?(.*)$)");
    const std::regex blankContinuation(R"(^\s\.$)");
    const std::regex indentedContinuation(R"(^\s(\s+.*)$)");
    const std::regex continuation(R"(^\s(.*)$)");
    for (const auto &current : stanza) {
      std::smatch match;
      if (std::regex_match(current, match, fieldPattern)) {
        save();
        field = toLower(match[1]);
        value = match[2];
        while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back()))) {
          value.pop_back();
        }
        extended.clear();
      } else if (std::regex_match(current, blankContinuation)) {
        extended += "\n\n";
      } else if (std::regex_match(current, match, indentedContinuation)) {
        std::string bit = match[1];
        while (!bit.empty() && std::isspace(static_cast<unsigned char>(bit.back()))) {
          bit.pop_back();
        }
        if (!extended.empty() && extended.back() != '\n' && extended.back() != ' ') {
          extended += "\n";
        }
        extended += bit + "\n";
      } else if (std::regex_match(current, match, continuation)) {
        std::string bit = match[1];
        while (!bit.empty() && std::isspace(static_cast<unsigned char>(bit.back()))) {
          bit.pop_back();
        }
        if (!extended.empty() && extended.back() != '\n' && extended.back() != ' ') {
          extended += " ";
        }
        extended += bit;
      } else {
        throw std::runtime_error("Template parse error near `" + current + "'");
      }
    }
    save();

    if (!tmpl.has("template") || tmpl.get("template").empty()) {
      throw std::runtime_error("Template stanza has no Template field");
    }
    tmpl.name = tmpl.get("template");
    tmpl.remove("template");
    result.push_back(std::move(tmpl));
  }
  return result;
}

std::string stringifyTransientTemplates(const std::vector<TransientTemplate> &templates) {
  std::string result;
  for (std::size_t index = 0; index < templates.size(); ++index) {
    const auto &tmpl = templates[index];
    if (index != 0) {
      result += "\n";
    }
    result += "Template: " + tmpl.name + "\n";
    result += "Type: " + tmpl.get("type") + "\n";
    for (const auto &field : tmpl.fieldNames()) {
      if (field == "type" || field == "template" || field.starts_with("extended_")) {
        continue;
      }
      std::string label = field;
      label[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(label[0])));
      result += label + ": " + tmpl.get(field) + "\n";
      const std::string extended = tmpl.get("extended_" + field);
      if (extended.empty()) {
        continue;
      }
      const std::string wrapped = Encoding::wrap(" ", " ", extended, 80);
      std::istringstream lines(wrapped);
      std::string line;
      while (std::getline(lines, line)) {
        if (line.empty()) {
          result += " .\n";
        } else if (line.front() == ' ') {
          result += line + "\n";
        } else {
          result += " " + line + "\n";
        }
      }
    }
  }
  return result;
}

} // namespace debconf::cli
