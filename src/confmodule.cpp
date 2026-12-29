#include "debconf/confmodule.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

#include "debconf/config.hpp"
#include "debconf/encoding.hpp"
#include "debconf/priority.hpp"
#include "debconf/question.hpp"
#include "debconf/template.hpp"
#include "debconf/util.hpp"

namespace debconf {

namespace {
constexpr int kSuccess = 0;
constexpr int kEscapedData = 1;
constexpr int kBadParams = 10;
constexpr int kSyntaxError = 20;
constexpr int kInputInvisible = 30;
} // namespace

std::string ConfModule::escape(const std::string &text) {
  std::string result;
  result.reserve(text.size());
  for (const char c : text) {
    if (c == '\\') {
      result += "\\\\";
    } else if (c == '\n') {
      result += "\\n";
    } else {
      result += c;
    }
  }
  return result;
}

std::string ConfModule::unescape(const std::string &text) {
  std::string result;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '\\' && i + 1 < text.size()) {
      if (text[i + 1] == 'n') {
        result += '\n';
      } else {
        result += text[i + 1];
      }
      ++i;
    } else {
      result += text[i];
    }
  }
  return result;
}

std::vector<std::string> ConfModule::unescapeSplit(const std::string &text) {
  std::vector<std::string> words;
  std::string word;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c == '\\' && i + 1 < text.size()) {
      word += text[i + 1] == 'n' ? '\n' : text[i + 1];
      ++i;
    } else if (std::isspace(static_cast<unsigned char>(c))) {
      if (!word.empty()) {
        words.push_back(word);
        word.clear();
      }
    } else {
      word += c;
    }
  }
  if (!word.empty()) {
    words.push_back(word);
  }
  return words;
}

std::string ConfModule::reply(int code, const std::string &message) const {
  if (message.empty()) {
    return std::to_string(code);
  }
  return std::to_string(code) + " " + message;
}

std::string ConfModule::processCommand(const std::string &line) {
  std::vector<std::string> parts;
  if (std::find(m_clientCapabilities.begin(), m_clientCapabilities.end(), "escape") != m_clientCapabilities.end()) {
    parts = unescapeSplit(line);
  } else {
    std::istringstream input(line);
    std::string part;
    while (input >> part) {
      parts.push_back(part);
    }
  }
  if (parts.empty()) {
    return reply(kSyntaxError, "Bad line received from confmodule.");
  }
  const std::string command = toLower(parts.front());
  parts.erase(parts.begin());

  if (command == "stop") {
    finish();
    return reply(kSuccess);
  }
  if (command == "input") {
    return commandInput(parts);
  }
  if (command == "go") {
    return commandGo();
  }
  if (command == "clear") {
    m_pending.clear();
    return reply(kSuccess);
  }
  if (command == "get") {
    return commandGet(parts);
  }
  if (command == "set") {
    return commandSet(parts);
  }
  if (command == "reset") {
    return commandReset(parts);
  }
  if (command == "subst") {
    return commandSubst(parts);
  }
  if (command == "register") {
    return commandRegister(parts);
  }
  if (command == "unregister") {
    return commandUnregister(parts);
  }
  if (command == "purge") {
    return commandPurge();
  }
  if (command == "metaget") {
    return commandMetaget(parts);
  }
  if (command == "fget") {
    return commandFget(parts);
  }
  if (command == "fset") {
    return commandFset(parts);
  }
  if (command == "data") {
    return commandData(parts);
  }
  if (command == "version") {
    return commandVersion(parts);
  }
  if (command == "capb") {
    return commandCapb(parts);
  }
  if (command == "exist") {
    return commandExist(parts);
  }
  if (command == "visible") {
    return commandVisible(parts);
  }
  if (command == "x_loadtemplatefile") {
    return commandLoadTemplate(parts);
  }
  if (command == "title" || command == "settitle" || command == "info" || command == "beginblock" ||
      command == "endblock" || command == "progress") {
    return reply(kSuccess);
  }
  return reply(kSyntaxError, "Unsupported command \"" + command + "\"");
}

std::string ConfModule::commandInput(const std::vector<std::string> &params) {
  if (params.size() != 2) {
    return reply(kSyntaxError, "Incorrect number of arguments");
  }
  const std::string &priority = params[0];
  auto question = Question::get(params[1]);
  if (!question) {
    return reply(kBadParams, "\"" + params[1] + "\" doesn't exist");
  }
  if (!Priority::valid(priority)) {
    return reply(kSyntaxError, "\"" + priority + "\" is not a valid priority");
  }
  const std::string type = question->getField("type").value_or("");
  bool visible = type != "error" && Priority::highEnough(priority);
  const std::string reshow = Config::instance().get("reshow");
  if (question->flag("seen").value_or("false") == "true" && reshow != "1") {
    visible = false;
  }
  const bool markSeen = visible && Config::instance().noninteractiveSeen() == "true";
  m_pending.push_back({params[1], markSeen});
  return reply(kInputInvisible, "question skipped");
}

std::string ConfModule::commandGo() {
  for (const auto &pending : m_pending) {
    if (pending.markSeen) {
      if (auto question = Question::get(pending.name)) {
        question->setFlag("seen", "true");
      }
    }
  }
  m_pending.clear();
  return reply(kSuccess, "ok");
}

std::string ConfModule::commandGet(const std::vector<std::string> &params) {
  if (params.size() != 1) {
    return reply(kSyntaxError, "Incorrect number of arguments");
  }
  auto question = Question::get(params[0]);
  if (!question) {
    return reply(kBadParams, params[0] + " doesn't exist");
  }
  const std::string value = question->value().value_or("");
  if (std::find(m_clientCapabilities.begin(), m_clientCapabilities.end(), "escape") != m_clientCapabilities.end()) {
    return reply(kEscapedData, escape(value));
  }
  return reply(kSuccess, value);
}

std::string ConfModule::commandSet(const std::vector<std::string> &params) {
  if (params.empty()) {
    return reply(kSyntaxError, "Incorrect number of arguments");
  }
  auto question = Question::get(params[0]);
  if (!question) {
    return reply(kBadParams, params[0] + " doesn't exist");
  }
  std::string value;
  for (std::size_t i = 1; i < params.size(); ++i) {
    if (i != 1) {
      value += " ";
    }
    value += params[i];
  }
  question->setValue(value);
  return reply(kSuccess, "value set");
}

std::string ConfModule::commandReset(const std::vector<std::string> &params) {
  if (params.size() != 1) {
    return reply(kSyntaxError, "Incorrect number of arguments");
  }
  auto question = Question::get(params[0]);
  if (!question) {
    return reply(kBadParams, params[0] + " doesn't exist");
  }
  if (auto tmpl = question->templateObject()) {
    question->setValue(tmpl->getField("default").value_or(""));
  }
  question->setFlag("seen", "false");
  return reply(kSuccess);
}

std::string ConfModule::commandSubst(const std::vector<std::string> &params) {
  if (params.size() < 2) {
    return reply(kSyntaxError, "Incorrect number of arguments");
  }
  auto question = Question::get(params[0]);
  if (!question) {
    return reply(kBadParams, params[0] + " doesn't exist");
  }
  std::string value;
  for (std::size_t i = 2; i < params.size(); ++i) {
    if (i != 2) {
      value += " ";
    }
    value += params[i];
  }
  if (!question->setVariable(params[1], value)) {
    return reply(kInputInvisible, "Substitution failed");
  }
  return reply(kSuccess);
}

std::string ConfModule::commandRegister(const std::vector<std::string> &params) {
  if (params.size() != 2) {
    return reply(kSyntaxError, "Incorrect number of arguments");
  }
  auto tmpl = Template::get(params[0]);
  if (!tmpl) {
    return reply(kBadParams, "No such template, \"" + params[0] + "\"");
  }
  auto question = Question::get(params[1]);
  if (!question) {
    question = Question::create(params[1], m_owner, tmpl->type());
  }
  if (!question) {
    return reply(kInputInvisible, "Internal error making question");
  }
  question->addOwner(m_owner, tmpl->type());
  question->setTemplate(params[0]);
  return reply(kSuccess);
}

std::string ConfModule::commandUnregister(const std::vector<std::string> &params) {
  if (params.size() != 1) {
    return reply(kSyntaxError, "Incorrect number of arguments");
  }
  auto question = Question::get(params[0]);
  if (!question) {
    return reply(kBadParams, params[0] + " doesn't exist");
  }
  question->removeOwner(m_owner);
  return reply(kSuccess);
}

std::string ConfModule::commandPurge() {
  auto iterator = Question::iterator();
  while (auto item = iterator->next()) {
    if (auto question = Question::get(*item)) {
      question->removeOwner(m_owner);
    }
  }
  return reply(kSuccess);
}

std::string ConfModule::commandMetaget(const std::vector<std::string> &params) {
  if (params.size() != 2) {
    return reply(kSyntaxError, "Incorrect number of arguments");
  }
  auto question = Question::get(params[0]);
  if (!question) {
    return reply(kBadParams, params[0] + " doesn't exist");
  }
  const std::string field = toLower(params[1]);
  std::optional<std::string> value;
  if (field == "value") {
    value = question->value();
  } else if (field == "description") {
    value = question->description();
  } else if (field == "extended_description") {
    value = question->extendedDescription();
  } else if (field == "choices") {
    value = question->choices();
  } else if (field == "name") {
    value = question->name();
  } else {
    value = question->getField(field);
  }
  if (!value) {
    return reply(kBadParams, field + " does not exist");
  }
  if (std::find(m_clientCapabilities.begin(), m_clientCapabilities.end(), "escape") != m_clientCapabilities.end()) {
    return reply(kEscapedData, escape(*value));
  }
  return reply(kSuccess, *value);
}

std::string ConfModule::commandFget(const std::vector<std::string> &params) {
  if (params.size() != 2) {
    return reply(kSyntaxError, "Incorrect number of arguments");
  }
  auto question = Question::get(params[0]);
  if (!question) {
    return reply(kBadParams, params[0] + " doesn't exist");
  }
  return reply(kSuccess, question->flag(params[1]).value_or("false"));
}

std::string ConfModule::commandFset(const std::vector<std::string> &params) {
  if (params.size() < 3) {
    return reply(kSyntaxError, "Incorrect number of arguments");
  }
  auto question = Question::get(params[0]);
  if (!question) {
    return reply(kBadParams, params[0] + " doesn't exist");
  }
  std::string value;
  for (std::size_t i = 2; i < params.size(); ++i) {
    if (i != 2) {
      value += " ";
    }
    value += params[i];
  }
  question->setFlag(params[1], value);
  return reply(kSuccess, value);
}

std::string ConfModule::commandData(const std::vector<std::string> &params) {
  if (params.size() < 3) {
    return reply(kSyntaxError, "Incorrect number of arguments");
  }
  const std::string &name = params[0];
  const std::string &item = toLower(params[1]);
  std::string value;
  for (std::size_t i = 2; i < params.size(); ++i) {
    if (i != 2) {
      value += " ";
    }
    value += params[i];
  }
  value = unescape(value);
  auto tmpl = Template::get(name);
  if (!tmpl) {
    if (item != "type") {
      return reply(kBadParams, "Template data field '" + item + "' received before type");
    }
    tmpl = Template::create(name, m_owner, value);
    if (!tmpl) {
      return reply(kInputInvisible, "Internal error making template");
    }
  } else {
    if (item == "type") {
      return reply(kBadParams, "Template type already set");
    }
    tmpl->set(item, Encoding::convert("UTF-8", value).value_or(value));
  }
  return reply(kSuccess);
}

std::string ConfModule::commandVersion(const std::vector<std::string> &params) {
  if (params.size() > 1) {
    return reply(kSyntaxError, "Incorrect number of arguments");
  }
  if (!params.empty()) {
    try {
      const int version = std::stoi(params[0]);
      if (version < 2) {
        return reply(kInputInvisible, "Version too low (" + params[0] + ")");
      }
      if (version > 2) {
        return reply(kInputInvisible, "Version too high (" + params[0] + ")");
      }
    } catch (const std::exception &) {
      return reply(kSyntaxError, "Invalid version");
    }
  }
  return reply(kSuccess, "2.0");
}

std::string ConfModule::commandCapb(const std::vector<std::string> &params) {
  m_clientCapabilities = params;
  return reply(kSuccess, "multiselect escape");
}

std::string ConfModule::commandExist(const std::vector<std::string> &params) {
  if (params.size() != 1) {
    return reply(kSyntaxError, "Incorrect number of arguments");
  }
  return reply(kSuccess, Question::get(params[0]) ? "true" : "false");
}

std::string ConfModule::commandVisible(const std::vector<std::string> &params) {
  if (params.size() != 2) {
    return reply(kSyntaxError, "Incorrect number of arguments");
  }
  auto question = Question::get(params[1]);
  if (!question) {
    return reply(kBadParams, params[1] + " doesn't exist");
  }
  const bool visible = Priority::highEnough(params[0]) && question->flag("seen").value_or("false") != "true";
  return reply(kSuccess, visible ? "true" : "false");
}

std::string ConfModule::commandLoadTemplate(const std::vector<std::string> &params) {
  if (params.empty() || params.size() > 2) {
    return reply(kSyntaxError, "Incorrect number of arguments");
  }
  const std::string owner = params.size() == 2 ? params[1] : m_owner;
  try {
    Template::load(params[0], owner);
  } catch (const std::exception &error) {
    return reply(kInputInvisible, escape(error.what()));
  }
  return reply(kSuccess);
}

void ConfModule::finish() {
  for (const auto &name : m_seen) {
    if (auto question = Question::get(name)) {
      question->setFlag("seen", "true");
    }
  }
  m_seen.clear();
}

} // namespace debconf
