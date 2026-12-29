#include "debconf/cache_driver.hpp"

#include <algorithm>
#include <set>
#include <utility>

namespace debconf {

void CacheDriver::cacheAdd(const std::string &item, const ItemData &data) {
  if (m_cache.contains(item)) {
    return;
  }
  m_cache[item] = std::make_shared<ItemData>(data);
  m_dirty[item] = false;
}

std::shared_ptr<ItemData> CacheDriver::cached(const std::string &item) {
  auto found = m_cache.find(item);
  if (found != m_cache.end()) {
    return found->second;
  }
  load(item);
  found = m_cache.find(item);
  if (found == m_cache.end()) {
    return nullptr;
  }
  return found->second;
}

std::unique_ptr<Iterator> CacheDriver::iterator() {
  auto items = std::make_shared<std::vector<std::string>>();
  for (const auto &[item, data] : m_cache) {
    if (data) {
      items->push_back(item);
    }
  }
  std::sort(items->begin(), items->end());
  auto position = std::make_shared<std::size_t>(0);
  return std::make_unique<Iterator>([items, position]() -> std::optional<std::string> {
    if (*position >= items->size()) {
      return std::nullopt;
    }
    return (*items)[(*position)++];
  });
}

bool CacheDriver::shutdown() {
  if (m_readonly) {
    return true;
  }
  bool result = true;
  std::vector<std::string> items;
  items.reserve(m_cache.size());
  for (const auto &[item, data] : m_cache) {
    (void)data;
    items.push_back(item);
  }
  for (const auto &item : items) {
    auto found = m_cache.find(item);
    if (found == m_cache.end()) {
      continue;
    }
    if (!found->second) {
      if (!remove(item)) {
        result = false;
      }
      m_cache.erase(found);
      m_dirty.erase(item);
    } else if (m_dirty[item]) {
      if (!save(item, *found->second)) {
        result = false;
      }
      m_dirty[item] = false;
    }
  }
  return result;
}

bool CacheDriver::exists(const std::string &item) {
  const auto found = m_cache.find(item);
  return found != m_cache.end() && static_cast<bool>(found->second);
}

std::optional<std::string> CacheDriver::addOwner(const std::string &item, const std::string &owner,
                                                 const std::string &type) {
  if (m_readonly) {
    return std::nullopt;
  }
  auto data = cached(item);
  if (!data) {
    if (!accept(item, type)) {
      return std::nullopt;
    }
    auto created = std::make_shared<ItemData>();
    m_cache[item] = created;
    data = created;
  }
  if (!data->owners.contains(owner)) {
    data->owners[owner] = true;
    m_dirty[item] = true;
  }
  return owner;
}

std::optional<std::string> CacheDriver::removeOwner(const std::string &item, const std::string &owner) {
  if (m_readonly) {
    return std::nullopt;
  }
  auto data = cached(item);
  if (!data) {
    return std::nullopt;
  }
  if (data->owners.erase(owner) != 0) {
    m_dirty[item] = true;
  }
  if (data->owners.empty()) {
    m_cache[item] = nullptr;
    m_dirty[item] = true;
  }
  return owner;
}

std::vector<std::string> CacheDriver::owners(const std::string &item) {
  const auto data = cached(item);
  std::vector<std::string> result;
  if (!data) {
    return result;
  }
  for (const auto &[owner, present] : data->owners) {
    if (present) {
      result.push_back(owner);
    }
  }
  return result;
}

std::optional<std::string> CacheDriver::getField(const std::string &item, const std::string &field) {
  const auto data = cached(item);
  if (!data) {
    return std::nullopt;
  }
  const auto found = data->fields.find(field);
  if (found == data->fields.end()) {
    return std::nullopt;
  }
  return found->second;
}

std::optional<std::string> CacheDriver::setField(const std::string &item, const std::string &field,
                                                 const std::string &value) {
  if (m_readonly) {
    return std::nullopt;
  }
  const auto data = cached(item);
  if (!data) {
    return std::nullopt;
  }
  data->fields[field] = value;
  m_dirty[item] = true;
  return value;
}

bool CacheDriver::removeField(const std::string &item, const std::string &field) {
  if (m_readonly) {
    return false;
  }
  const auto data = cached(item);
  if (!data) {
    return false;
  }
  const bool removed = data->fields.erase(field) != 0;
  if (removed) {
    m_dirty[item] = true;
  }
  return removed;
}

std::vector<std::string> CacheDriver::fields(const std::string &item) {
  const auto data = cached(item);
  std::vector<std::string> result;
  if (!data) {
    return result;
  }
  for (const auto &[field, value] : data->fields) {
    (void)value;
    result.push_back(field);
  }
  return result;
}

std::optional<std::string> CacheDriver::getFlag(const std::string &item, const std::string &flag) {
  const auto data = cached(item);
  if (!data) {
    return std::nullopt;
  }
  const auto found = data->flags.find(flag);
  if (found == data->flags.end()) {
    return "false";
  }
  return found->second;
}

std::optional<std::string> CacheDriver::setFlag(const std::string &item, const std::string &flag,
                                                const std::string &value) {
  if (m_readonly) {
    return std::nullopt;
  }
  const auto data = cached(item);
  if (!data) {
    return std::nullopt;
  }
  data->flags[flag] = value;
  m_dirty[item] = true;
  return value;
}

std::vector<std::string> CacheDriver::flags(const std::string &item) {
  const auto data = cached(item);
  std::vector<std::string> result;
  if (!data) {
    return result;
  }
  for (const auto &[flag, value] : data->flags) {
    (void)value;
    result.push_back(flag);
  }
  return result;
}

std::optional<std::string> CacheDriver::getVariable(const std::string &item, const std::string &variable) {
  const auto data = cached(item);
  if (!data) {
    return std::nullopt;
  }
  const auto found = data->variables.find(variable);
  if (found == data->variables.end()) {
    return std::nullopt;
  }
  return found->second;
}

std::optional<std::string> CacheDriver::setVariable(const std::string &item, const std::string &variable,
                                                    const std::string &value) {
  if (m_readonly) {
    return std::nullopt;
  }
  const auto data = cached(item);
  if (!data) {
    return std::nullopt;
  }
  data->variables[variable] = value;
  m_dirty[item] = true;
  return value;
}

std::vector<std::string> CacheDriver::variables(const std::string &item) {
  const auto data = cached(item);
  std::vector<std::string> result;
  if (!data) {
    return result;
  }
  for (const auto &[variable, value] : data->variables) {
    (void)value;
    result.push_back(variable);
  }
  return result;
}

} // namespace debconf
