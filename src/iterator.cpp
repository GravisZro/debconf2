#include "debconf/iterator.hpp"

#include <utility>

namespace debconf {

Iterator::Iterator(Callback callback) : m_callback(std::move(callback)) {}

std::optional<std::string> Iterator::next() {
  if (!m_callback) {
    return std::nullopt;
  }
  return m_callback();
}

} // namespace debconf
