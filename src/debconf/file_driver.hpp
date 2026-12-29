#pragma once

#include <memory>
#include <string>

#include "debconf/cache_driver.hpp"
#include "debconf/format.hpp"

namespace debconf {

/// Store the complete database in one flat file.
class FileDriver : public CacheDriver {
public:
  explicit FileDriver(const std::string &name, const Params &params);
  ~FileDriver() override;

  std::unique_ptr<Iterator> iterator() override;
  bool shutdown() override;
  bool exists(const std::string &item) override;

  const std::string &filename() const { return m_filename; }

protected:
  void load(const std::string &item) override;
  bool save(const std::string &item, const ItemData &data) override;
  bool remove(const std::string &item) override;

private:
  std::string m_filename;
  unsigned int m_mode = 0600;
  std::shared_ptr<Format> m_format;
  int m_lockFd = -1;

  void closeLock();
};

} // namespace debconf
