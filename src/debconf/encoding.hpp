#pragma once

#include <cstddef>
#include <optional>
#include <string>

namespace debconf {

/// Character encoding helpers used when displaying translated templates.
class Encoding {
public:
  static std::string charmap();
  static void setCharmap(const std::string &charmap);

  /// Convert a string from inputCharmap to the user's charmap.  Returns an
  /// empty optional when conversion is unavailable or fails.
  static std::optional<std::string> convert(const std::string &inputCharmap, const std::string &text);

  /// Convert a string from the user's charmap to UTF-8.
  static std::optional<std::string> toUnicode(const std::string &text);

  /// Display width of a UTF-8 string in columns.
  static std::size_t width(const std::string &text);

  /// Greedy word wrap.  Explicit newlines are preserved.
  static std::string wrap(const std::string &firstIndent, const std::string &nextIndent, const std::string &text,
                          std::size_t columns = 80);
};

} // namespace debconf
