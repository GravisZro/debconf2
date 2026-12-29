#include "debconf/directory_driver.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>

#include "debconf/util.hpp"

namespace debconf {

DirectoryDriver::DirectoryDriver(const std::string &name, const Params &params) : CacheDriver(name, params) {
  if (const auto found = params.find("directory"); found != params.end()) {
    m_directory = found->second;
  }
  if (const auto found = params.find("extension"); found != params.end()) {
    m_extension = found->second;
  }
  if (const auto found = params.find("format"); found != params.end() && found->second != "822") {
    error("unsupported format \"" + found->second + "\"");
  }
  m_format = std::make_shared<Format822>();
  if (!params.contains("backup")) {
    m_backup = true;
  }
  if (!m_root.empty()) {
    m_directory = m_root + m_directory;
  }
  if (m_directory.empty()) {
    error("No directory specified");
    return;
  }
  if (!pathExists(m_directory) && !m_readonly) {
    if (!makeDirectories(m_directory)) {
      error("mkdir " + m_directory + ": " + std::strerror(errno));
      return;
    }
  }
  if (!pathExists(m_directory)) {
    error(m_directory + " does not exist");
    return;
  }
  if (!m_readonly) {
    const std::string lockPath = m_directory + "/.lock";
    m_lockFd = ::open(lockPath.c_str(), O_WRONLY | O_CREAT, 0600);
    if (m_lockFd < 0) {
      error("could not lock " + m_directory + ": " + std::strerror(errno));
      return;
    }
    if (::flock(m_lockFd, LOCK_EX | LOCK_NB) != 0) {
      error(m_directory + " is locked by another process: " + std::strerror(errno));
      closeLock();
    }
  }
}

DirectoryDriver::~DirectoryDriver() { closeLock(); }

void DirectoryDriver::closeLock() {
  if (m_lockFd >= 0) {
    ::flock(m_lockFd, LOCK_UN);
    ::close(m_lockFd);
    m_lockFd = -1;
  }
}

std::string DirectoryDriver::filename(const std::string &item) const {
  std::string result = item;
  std::replace(result.begin(), result.end(), '/', ':');
  return result + m_extension;
}

std::string DirectoryDriver::pathFor(const std::string &item) const { return m_directory + "/" + filename(item); }

bool DirectoryDriver::accept(const std::string &item, const std::string &type) const {
  if (item.find("../") != std::string::npos || item.find("/..") != std::string::npos) {
    return false;
  }
  return CacheDriver::accept(item, type);
}

void DirectoryDriver::load(const std::string &item) {
  const std::string path = pathFor(item);
  if (!pathExists(path)) {
    return;
  }
  std::ifstream input(path, std::ios::binary);
  if (!input) {
    m_cache[item] = nullptr;
    return;
  }
  std::string name;
  ItemData data;
  if (m_format->read(input, name, data) && !name.empty()) {
    cacheAdd(name, data);
  } else {
    m_cache[item] = nullptr;
  }
}

bool DirectoryDriver::save(const std::string &item, const ItemData &data) {
  if (!accept(item) || m_readonly) {
    return false;
  }
  const std::string path = pathFor(item);
  std::ostringstream output;
  m_format->beginFile(output);
  if (!m_format->write(output, data, item)) {
    error("could not write " + path + "-new");
    return false;
  }
  m_format->endFile(output);
  const unsigned int mode = isPassword(item) ? 0600 : 0644;
  if (!writeFile(path + "-new", output.str(), mode)) {
    error("could not write " + path + "-new");
    return false;
  }
  if (pathExists(path) && m_backup) {
    std::error_code ignored;
    std::filesystem::rename(path, path + "-old", ignored);
  }
  std::error_code renameError;
  std::filesystem::rename(path + "-new", path, renameError);
  if (renameError) {
    error("rename failed: " + renameError.message());
    return false;
  }
  return true;
}

bool DirectoryDriver::remove(const std::string &item) {
  if (m_readonly || !accept(item)) {
    return false;
  }
  const std::string path = pathFor(item);
  bool result = true;
  if (::unlink(path.c_str()) != 0 && errno != ENOENT) {
    result = false;
  }
  if (::unlink((path + "-old").c_str()) != 0 && errno != ENOENT) {
    result = false;
  }
  return result;
}

bool DirectoryDriver::exists(const std::string &item) {
  const auto found = m_cache.find(item);
  if (found != m_cache.end()) {
    return static_cast<bool>(found->second);
  }
  return pathExists(pathFor(item));
}

bool DirectoryDriver::shutdown() {
  const bool result = CacheDriver::shutdown();
  closeLock();
  return result;
}

std::unique_ptr<Iterator> DirectoryDriver::iterator() {
  std::set<std::string> names;
  std::error_code error;
  if (std::filesystem::is_directory(m_directory, error)) {
    for (const auto &entry : std::filesystem::directory_iterator(m_directory, error)) {
      if (!entry.is_regular_file()) {
        continue;
      }
      std::string name = entry.path().filename().string();
      if (name == ".lock" || name.ends_with("-old") || name.ends_with("-new")) {
        continue;
      }
      if (!m_extension.empty() && name.ends_with(m_extension)) {
        name.resize(name.size() - m_extension.size());
      }
      std::replace(name.begin(), name.end(), ':', '/');
      names.insert(name);
    }
  }
  for (const auto &[item, data] : m_cache) {
    if (data) {
      names.insert(item);
    }
  }
  auto items = std::make_shared<std::vector<std::string>>(names.begin(), names.end());
  auto position = std::make_shared<std::size_t>(0);
  return std::make_unique<Iterator>([items, position]() -> std::optional<std::string> {
    if (*position >= items->size()) {
      return std::nullopt;
    }
    return (*items)[(*position)++];
  });
}

} // namespace debconf
