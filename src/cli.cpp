#include "debconf/cli.hpp"

#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <iostream>
#include <sstream>
#include <sys/wait.h>
#include <unistd.h>

#include "debconf/confmodule.hpp"
#include "debconf/db.hpp"
#include "debconf/util.hpp"

namespace debconf::cli {

namespace {

int waitStatus(int status) {
  if (WIFEXITED(status)) {
    return WEXITSTATUS(status);
  }
  if (WIFSIGNALED(status)) {
    return 128 + WTERMSIG(status);
  }
  return 127;
}

std::vector<char *> toArgv(const std::vector<std::string> &command) {
  std::vector<char *> argv;
  argv.reserve(command.size() + 1);
  for (const auto &argument : command) {
    argv.push_back(const_cast<char *>(argument.c_str()));
  }
  argv.push_back(nullptr);
  return argv;
}

const OptionSpec *findLong(const std::vector<OptionSpec> &specs, const std::string &name) {
  for (const auto &spec : specs) {
    if (spec.longName == name) {
      return &spec;
    }
  }
  return nullptr;
}

const OptionSpec *findShort(const std::vector<OptionSpec> &specs, char name) {
  for (const auto &spec : specs) {
    if (spec.shortName == name) {
      return &spec;
    }
  }
  return nullptr;
}

} // namespace

bool Options::has(const std::string &key) const { return flags.contains(key) || values.contains(key); }

std::string Options::value(const std::string &key, const std::string &fallback) const {
  const auto found = values.find(key);
  return found == values.end() ? fallback : found->second;
}

Options parseOptions(int argc, char **argv, const std::vector<OptionSpec> &specs, bool stopAtFirstArgument) {
  Options result;
  for (int i = 1; i < argc; ++i) {
    const std::string argument = argv[i];
    if (argument == "--") {
      for (++i; i < argc; ++i) {
        result.args.emplace_back(argv[i]);
      }
      break;
    }
    if (argument.size() > 2 && argument.starts_with("--")) {
      std::string name = argument.substr(2);
      std::optional<std::string> inlineValue;
      if (const auto equals = name.find('='); equals != std::string::npos) {
        inlineValue = name.substr(equals + 1);
        name.resize(equals);
      }
      const auto *spec = findLong(specs, name);
      if (spec == nullptr) {
        throw std::runtime_error("unknown option --" + name);
      }
      if (spec->takesValue) {
        if (!inlineValue) {
          if (i + 1 >= argc) {
            throw std::runtime_error("option --" + name + " requires a value");
          }
          inlineValue = argv[++i];
        }
        result.values[spec->key] = *inlineValue;
        result.entries.emplace_back(spec->key, *inlineValue);
      } else {
        result.flags[spec->key] = true;
        result.entries.emplace_back(spec->key, "");
      }
      continue;
    }
    if (argument.size() > 1 && argument.front() == '-') {
      for (std::size_t position = 1; position < argument.size(); ++position) {
        const auto *spec = findShort(specs, argument[position]);
        if (spec == nullptr) {
          throw std::runtime_error(std::string("unknown option -") + argument[position]);
        }
        if (spec->takesValue) {
          std::optional<std::string> value;
          if (position + 1 < argument.size()) {
            value = argument.substr(position + 1);
          } else if (i + 1 < argc) {
            value = argv[++i];
          }
          if (!value) {
            throw std::runtime_error(std::string("option -") + argument[position] + " requires a value");
          }
          result.values[spec->key] = *value;
          result.entries.emplace_back(spec->key, *value);
          break;
        }
        result.flags[spec->key] = true;
        result.entries.emplace_back(spec->key, "");
      }
      continue;
    }
    if (stopAtFirstArgument) {
      for (; i < argc; ++i) {
        result.args.emplace_back(argv[i]);
      }
      break;
    }
    result.args.push_back(argument);
  }
  return result;
}

bool loadDatabase(bool readonly) {
  Params defaults;
  if (readonly) {
    defaults["readonly"] = "true";
  }
  return Db::load({}, defaults);
}

std::string readStdin() {
  std::ostringstream buffer;
  buffer << std::cin.rdbuf();
  return buffer.str();
}

std::vector<std::string> splitWhitespace(const std::string &text) {
  std::istringstream input(text);
  std::vector<std::string> result;
  std::string word;
  while (input >> word) {
    result.push_back(word);
  }
  return result;
}

std::string trimRight(std::string text) {
  while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
    text.pop_back();
  }
  return text;
}

std::string join(const std::vector<std::string> &values, const std::string &separator) {
  std::string result;
  for (std::size_t i = 0; i < values.size(); ++i) {
    if (i != 0) {
      result += separator;
    }
    result += values[i];
  }
  return result;
}

int runConfModule(const std::vector<std::string> &command, ConfModule &module) {
  int toChild[2];
  int fromChild[2];
  if (::pipe(toChild) != 0 || ::pipe(fromChild) != 0) {
    std::cerr << "debconf: pipe failed: " << std::strerror(errno) << "\n";
    return 127;
  }
  const pid_t pid = ::fork();
  if (pid < 0) {
    std::cerr << "debconf: fork failed: " << std::strerror(errno) << "\n";
    return 127;
  }
  if (pid == 0) {
    ::dup2(toChild[0], STDIN_FILENO);
    ::dup2(fromChild[1], STDOUT_FILENO);
    ::close(toChild[0]);
    ::close(toChild[1]);
    ::close(fromChild[0]);
    ::close(fromChild[1]);
    auto argv = toArgv(command);
    ::execvp(argv[0], argv.data());
    std::cerr << "debconf: unable to execute " << command.front() << ": " << std::strerror(errno) << "\n";
    ::_exit(127);
  }
  ::close(toChild[0]);
  ::close(fromChild[1]);
  FILE *reader = ::fdopen(fromChild[0], "r");
  FILE *writer = ::fdopen(toChild[1], "w");
  if (reader == nullptr || writer == nullptr) {
    std::cerr << "debconf: fdopen failed\n";
    return 127;
  }
  ::setvbuf(writer, nullptr, _IOLBF, 0);
  char *buffer = nullptr;
  std::size_t capacity = 0;
  ssize_t length;
  while ((length = ::getline(&buffer, &capacity, reader)) != -1) {
    std::string line(buffer, static_cast<std::size_t>(length));
    if (!line.empty() && line.back() == '\n') {
      line.pop_back();
    }
    const std::string reply = module.processCommand(line);
    std::fprintf(writer, "%s\n", reply.c_str());
    std::fflush(writer);
    std::string verb = trimRight(line);
    if (const auto space = verb.find(' '); space != std::string::npos) {
      verb.resize(space);
    }
    if (verb == "stop" || verb == "STOP") {
      break;
    }
  }
  std::free(buffer);
  std::fclose(reader);
  std::fclose(writer);
  int status = 0;
  ::waitpid(pid, &status, 0);
  return waitStatus(status);
}

int runExternal(const std::vector<std::string> &command) {
  if (command.empty()) {
    return 0;
  }
  const pid_t pid = ::fork();
  if (pid < 0) {
    return 127;
  }
  if (pid == 0) {
    auto argv = toArgv(command);
    ::execvp(argv[0], argv.data());
    ::_exit(127);
  }
  int status = 0;
  ::waitpid(pid, &status, 0);
  return waitStatus(status);
}

std::optional<std::string> captureCommand(const std::vector<std::string> &command) {
  int pipeFds[2];
  if (::pipe(pipeFds) != 0) {
    return std::nullopt;
  }
  const pid_t pid = ::fork();
  if (pid < 0) {
    return std::nullopt;
  }
  if (pid == 0) {
    ::dup2(pipeFds[1], STDOUT_FILENO);
    ::close(pipeFds[0]);
    ::close(pipeFds[1]);
    auto argv = toArgv(command);
    ::execvp(argv[0], argv.data());
    ::_exit(127);
  }
  ::close(pipeFds[1]);
  std::string result;
  char buffer[4096];
  ssize_t count;
  while ((count = ::read(pipeFds[0], buffer, sizeof(buffer))) > 0) {
    result.append(buffer, static_cast<std::size_t>(count));
  }
  ::close(pipeFds[0]);
  int status = 0;
  ::waitpid(pid, &status, 0);
  if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
    return std::nullopt;
  }
  return result;
}

} // namespace debconf::cli
