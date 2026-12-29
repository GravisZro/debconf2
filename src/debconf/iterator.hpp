#pragma once

#include <functional>
#include <optional>
#include <string>

namespace debconf {

/// A small callback based iterator, modelled after Debconf::Iterator.
class Iterator {
public:
  using Callback = std::function<std::optional<std::string>()>;

  explicit Iterator(Callback callback);

  /// Return the next item, or an empty optional when the sequence is done.
  std::optional<std::string> next();

private:
  Callback m_callback;
};

} // namespace debconf
