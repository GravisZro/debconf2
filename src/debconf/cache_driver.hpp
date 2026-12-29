#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "debconf/driver.hpp"
#include "debconf/item.hpp"

namespace debconf {

/// Base class for drivers that cache whole items in memory.
///
/// A cache entry is a shared_ptr.  A null pointer is a tombstone: the item
/// existed on disk but has been deleted in this session.
class CacheDriver : public DbDriver {
public:
  using DbDriver::DbDriver;

  std::unique_ptr<Iterator> iterator() override;
  bool shutdown() override;
  bool exists(const std::string &item) override;

  std::optional<std::string> addOwner(const std::string &item, const std::string &owner,
                                      const std::string &type = {}) override;
  std::optional<std::string> removeOwner(const std::string &item, const std::string &owner) override;
  std::vector<std::string> owners(const std::string &item) override;

  std::optional<std::string> getField(const std::string &item, const std::string &field) override;
  std::optional<std::string> setField(const std::string &item, const std::string &field,
                                      const std::string &value) override;
  bool removeField(const std::string &item, const std::string &field) override;
  std::vector<std::string> fields(const std::string &item) override;

  std::optional<std::string> getFlag(const std::string &item, const std::string &flag) override;
  std::optional<std::string> setFlag(const std::string &item, const std::string &flag,
                                     const std::string &value) override;
  std::vector<std::string> flags(const std::string &item) override;

  std::optional<std::string> getVariable(const std::string &item, const std::string &variable) override;
  std::optional<std::string> setVariable(const std::string &item, const std::string &variable,
                                         const std::string &value) override;
  std::vector<std::string> variables(const std::string &item) override;

protected:
  /// Load an item from the backing store.  Subclasses must call cacheAdd().
  virtual void load(const std::string &item) = 0;
  /// Persist one dirty item.
  virtual bool save(const std::string &item, const ItemData &data) = 0;
  /// Remove one item from the backing store.
  virtual bool remove(const std::string &item) = 0;

  void cacheAdd(const std::string &item, const ItemData &data);
  /// Ensure that an item is loaded, returning null for a deleted item.
  std::shared_ptr<ItemData> cached(const std::string &item);

  std::map<std::string, std::shared_ptr<ItemData>> m_cache;
  std::map<std::string, bool> m_dirty;
};

} // namespace debconf
