#pragma once

#include <memory>
#include <string>

#include "debconf/cache_driver.hpp"
#include "debconf/format.hpp"
#include "debconf/format822.hpp"

namespace debconf {

/// Store one database item per file in a directory.
///
/// Slashes in item names are replaced by colons.  Files are written atomically
/// through a "-new" file and renamed into place; the previous version is kept
/// as "-old" when backups are enabled.
class DirectoryDriver : public CacheDriver {
public:
  explicit DirectoryDriver(const std::string &name, const Params &params);
  ~DirectoryDriver() override;

  std::unique_ptr<Iterator> iterator() override;
  bool shutdown() override;
  bool exists(const std::string &item) override;
  bool accept(const std::string &item, const std::string &type = {}) const override;

  const std::string &directory() const { return m_directory; }
  const std::string &extension() const { return m_extension; }

  /// Convert an item name to its on-disk file name.
  std::string filename(const std::string &item) const;

protected:
  void load(const std::string &item) override;
  bool save(const std::string &item, const ItemData &data) override;
  bool remove(const std::string &item) override;

private:
  std::string m_directory;
  std::string m_extension;
  std::shared_ptr<Format> m_format;
  int m_lockFd = -1;

  std::string pathFor(const std::string &item) const;
  void closeLock();
};

} // namespace debconf
