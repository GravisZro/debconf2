#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "debconf/cli.hpp"
#include "debconf/util.hpp"
#include "debconf/db.hpp"
#include "debconf/question.hpp"
#include "debconf/template.hpp"

namespace {

const std::set<std::string> knownTypes = {"select", "boolean",  "string", "multiselect",
                                          "note",   "password", "text",   "title"};
const std::set<std::string> knownFlags = {"seen"};

void usage() {
  std::cerr << "Usage: debconf-set-selections [-vcu] [file]\n"
               "  -v, --verbose     verbose output\n"
               "  -c, --checkonly   only check the input file format\n"
               "  -u, --unseen      do not set the 'seen' flag\n";
}

std::vector<std::string> readLogicalLines(const std::string &text) {
  std::vector<std::string> result;
  std::istringstream input(text);
  std::string line;
  std::string current;
  while (std::getline(input, line)) {
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    if (!current.empty()) {
      current += line;
    } else {
      current = line;
    }
    if (!current.empty() && current.back() == '\\') {
      current.pop_back();
      continue;
    }
    result.push_back(current);
    current.clear();
  }
  if (!current.empty()) {
    result.push_back(current);
  }
  return result;
}

bool parseSelection(const std::string &line, std::string &owner, std::string &label, std::string &type,
                    std::string &content) {
  std::size_t position = 0;
  const auto next = [&](std::string &out) {
    while (position < line.size() && std::isspace(static_cast<unsigned char>(line[position]))) {
      ++position;
    }
    const std::size_t start = position;
    while (position < line.size() && !std::isspace(static_cast<unsigned char>(line[position]))) {
      ++position;
    }
    out = line.substr(start, position - start);
    return !out.empty();
  };
  if (!next(owner) || !next(label) || !next(type)) {
    return false;
  }
  if (position < line.size() && std::isspace(static_cast<unsigned char>(line[position]))) {
    ++position;
  }
  content = line.substr(position);
  return true;
}

} // namespace

int main(int argc, char **argv) {
  bool verbose = false;
  bool checkOnly = false;
  bool unseen = false;
  std::vector<std::string> files;
  try {
    const auto options = debconf::cli::parseOptions(
        argc, argv,
        {{'v', "verbose", false, "verbose"}, {'c', "checkonly", false, "checkonly"}, {'u', "unseen", false, "unseen"}});
    verbose = options.has("verbose");
    checkOnly = options.has("checkonly");
    unseen = options.has("unseen");
    files = options.args;
  } catch (const std::exception &error) {
    std::cerr << "debconf-set-selections: " << error.what() << "\n";
    usage();
    return 1;
  }
  if (files.empty()) {
    files.push_back("-");
  }

  try {
    if (!debconf::cli::loadDatabase()) {
      std::cerr << "debconf-set-selections: no configuration file found\n";
      return 1;
    }
  } catch (const std::exception &error) {
    std::cerr << "debconf-set-selections: " << error.what() << "\n";
    return 1;
  }

  int errors = 0;
  for (const auto &file : files) {
    std::string text;
    if (file == "-") {
      text = debconf::cli::readStdin();
    } else {
      if (!debconf::readFile(file, text)) {
        std::cerr << "debconf-set-selections: cannot open " << file << "\n";
        continue;
      }
    }
    for (const auto &line : readLogicalLines(text)) {
      const std::string stripped = debconf::trim(line);
      if (stripped.empty() || stripped.front() == '#') {
        continue;
      }
      std::string owner;
      std::string label;
      std::string type;
      std::string content;
      if (!parseSelection(line, owner, label, type, content)) {
        std::cerr << "error: parse error: '" << line << "'\n";
        ++errors;
        continue;
      }
      if (!knownTypes.contains(type) && !knownFlags.contains(type)) {
        std::cerr << "warning: Unknown type " << type << ", skipping line\n";
        continue;
      }
      if (verbose) {
        std::cerr << "info: Trying to set '" << label << "' [" << type << "] to '" << content << "'\n";
      }
      auto question = debconf::Question::get(label);
      if (type == "seen") {
        if (!question) {
          std::cerr << "error: Cannot find a question for " << label << "\n";
          ++errors;
        } else {
          question->setFlag("seen", content);
        }
        continue;
      }
      auto tmpl = debconf::Template::get(label);
      if (!tmpl) {
        try {
          tmpl = debconf::Template::create(label, owner, type);
        } catch (const std::exception &error) {
          std::cerr << "error: " << error.what() << "\n";
          ++errors;
          continue;
        }
        if (tmpl) {
          tmpl->set("description", "Dummy template");
          tmpl->set("extended_description", "This is a fake template used to pre-seed the debconf "
                                            "database.");
        }
      }
      if (!tmpl) {
        std::cerr << "error: Cannot create template for " << label << "\n";
        ++errors;
        continue;
      }
      tmpl->set("type", type);
      if (!question) {
        question = debconf::Question::get(label);
      }
      if (!question) {
        std::cerr << "error: Cannot find a question for " << label << "\n";
        ++errors;
        continue;
      }
      question->addOwner(owner, type);
      question->setValue(content);
      if (!unseen) {
        question->setFlag("seen", "true");
      }
    }
  }

  if (!checkOnly) {
    debconf::Db::save();
  }
  return errors == 0 ? 0 : 1;
}
