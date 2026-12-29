#include "debconf/util.hpp"

#include <cctype>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>

namespace debconf {

std::vector<std::string> splitList(const std::string &value) {
  std::vector<std::string> items;
  std::string item;
  for (std::size_t i = 0; i < value.size(); ++i) {
    const char c = value[i];
    if (c == '\\' && i + 1 < value.size() && (value[i + 1] == ',' || value[i + 1] == ' ')) {
      item += value[++i];
      continue;
    }
    if (c == ',') {
      std::size_t j = i + 1;
      while (j < value.size() && std::isspace(static_cast<unsigned char>(value[j]))) {
        ++j;
      }
      if (j > i + 1) {
        items.push_back(item);
        item.clear();
        i = j - 1;
        continue;
      }
    }
    item += c;
  }
  if (!item.empty()) {
    items.push_back(item);
  }
  return items;
}

std::string joinList(const std::vector<std::string> &values) {
  std::string result;
  for (std::size_t i = 0; i < values.size(); ++i) {
    if (i != 0) {
      result += ", ";
    }
    result += values[i];
  }
  return result;
}

std::string toLower(std::string value) {
  for (char &c : value) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return value;
}

std::string trim(const std::string &value) {
  std::size_t begin = 0;
  while (begin < value.size() && std::isspace(static_cast<unsigned char>(value[begin]))) {
    ++begin;
  }
  std::size_t end = value.size();
  while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1]))) {
    --end;
  }
  return value.substr(begin, end - begin);
}

bool readFile(const std::string &filename, std::string &contents) {
  std::ifstream input(filename, std::ios::binary);
  if (!input) {
    return false;
  }
  contents.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
  return true;
}

bool makeDirectories(const std::string &path, unsigned int mode) {
  std::error_code error;
  if (std::filesystem::exists(path, error)) {
    return std::filesystem::is_directory(path, error);
  }
  if (!std::filesystem::create_directories(path, error)) {
    return false;
  }
  ::chmod(path.c_str(), static_cast<mode_t>(mode));
  return true;
}

bool writeFile(const std::string &filename, const std::string &contents, unsigned int mode) {
  const std::filesystem::path path(filename);
  if (path.has_parent_path() && !makeDirectories(path.parent_path().string())) {
    return false;
  }
  const int fd = ::open(filename.c_str(), O_WRONLY | O_CREAT | O_TRUNC, static_cast<mode_t>(mode));
  if (fd < 0) {
    return false;
  }
  std::size_t written = 0;
  while (written < contents.size()) {
    const ssize_t result = ::write(fd, contents.data() + written, contents.size() - written);
    if (result <= 0) {
      ::close(fd);
      return false;
    }
    written += static_cast<std::size_t>(result);
  }
  ::fsync(fd);
  ::close(fd);
  return true;
}

bool pathExists(const std::string &path) {
  std::error_code error;
  return std::filesystem::exists(path, error);
}

} // namespace debconf
