#include "debconf/file_driver.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>

#include "debconf/format822.hpp"
#include "debconf/util.hpp"

namespace debconf {

FileDriver::FileDriver(const std::string &name, const Params &params) : CacheDriver(name, params) {
  if (const auto found = params.find("filename"); found != params.end()) {
    m_filename = found->second;
  }
  if (const auto found = params.find("mode"); found != params.end()) {
    try {
      m_mode = static_cast<unsigned int>(std::stoul(found->second, nullptr, 8));
    } catch (const std::exception &) {
      m_mode = 0600;
    }
  }
  if (const auto found = params.find("format"); found != params.end() && found->second != "822") {
    error("unsupported format \"" + found->second + "\"");
  }
  m_format = std::make_shared<Format822>();
  if (!params.contains("backup")) {
    m_backup = true;
  }
  if (!m_root.empty()) {
    m_filename = m_root + m_filename;
  }
  if (m_filename.empty()) {
    error("No filename specified");
    return;
  }
  const std::filesystem::path path(m_filename);
  if (path.has_parent_path() && !makeDirectories(path.parent_path().string())) {
    error("mkdir " + path.parent_path().string() + ": " + std::strerror(errno));
    return;
  }
  if (!pathExists(m_filename)) {
    m_backup = false;
    if (!writeFile(m_filename, "", m_mode)) {
      error("could not open " + m_filename);
      return;
    }
  }
  if (!m_readonly) {
    m_lockFd = ::open(m_filename.c_str(), O_RDWR);
    if (m_lockFd >= 0 && ::flock(m_lockFd, LOCK_EX | LOCK_NB) != 0) {
      error(m_filename + " is locked by another process: " + std::strerror(errno));
      closeLock();
    }
  }
  std::ifstream input(m_filename, std::ios::binary);
  if (!input) {
    error("could not open " + m_filename + ": " + std::strerror(errno));
    return;
  }
  std::string item;
  ItemData data;
  while (m_format->read(input, item, data)) {
    if (!item.empty()) {
      cacheAdd(item, data);
    }
    item.clear();
    data = ItemData{};
  }
}

FileDriver::~FileDriver() { closeLock(); }

void FileDriver::closeLock() {
  if (m_lockFd >= 0) {
    ::flock(m_lockFd, LOCK_UN);
    ::close(m_lockFd);
    m_lockFd = -1;
  }
}

void FileDriver::load(const std::string & /*item*/) {}

bool FileDriver::save(const std::string & /*item*/, const ItemData & /*data*/) { return true; }

bool FileDriver::remove(const std::string & /*item*/) { return true; }

bool FileDriver::exists(const std::string &item) {
  const auto found = m_cache.find(item);
  return found != m_cache.end() && static_cast<bool>(found->second);
}

bool FileDriver::shutdown() {
  if (m_readonly) {
    closeLock();
    return true;
  }
  bool anyChanges = false;
  for (const auto &[item, data] : m_cache) {
    (void)item;
    if (!data || m_dirty[item]) {
      anyChanges = true;
      break;
    }
  }
  if (!anyChanges) {
    closeLock();
    return true;
  }
  std::ostringstream output;
  m_format->beginFile(output);
  for (const auto &[item, data] : m_cache) {
    if (!data) {
      continue;
    }
    if (!m_format->write(output, *data, item)) {
      error("could not write " + m_filename + "-new");
      closeLock();
      return false;
    }
  }
  m_format->endFile(output);
  if (!writeFile(m_filename + "-new", output.str(), m_mode)) {
    error("could not write " + m_filename + "-new");
    closeLock();
    return false;
  }
  if (pathExists(m_filename) && m_backup) {
    std::error_code ignored;
    std::filesystem::rename(m_filename, m_filename + "-old", ignored);
  }
  std::error_code renameError;
  std::filesystem::rename(m_filename + "-new", m_filename, renameError);
  if (renameError) {
    error("rename failed: " + renameError.message());
    closeLock();
    return false;
  }
  closeLock();
  return true;
}

std::unique_ptr<Iterator> FileDriver::iterator() { return CacheDriver::iterator(); }

} // namespace debconf
