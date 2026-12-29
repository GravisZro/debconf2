#include "debconf/encoding.hpp"

#include <cerrno>
#include <clocale>
#include <cstring>
#include <langinfo.h>
#include <sstream>
#include <vector>
#include <iconv.h>
#include <wchar.h>

#include "debconf/util.hpp"

namespace debconf {

namespace {

std::string &charmapStorage() {
  static std::string value;
  static bool initialized = false;
  if (!initialized) {
    initialized = true;
    const char *codeset = nl_langinfo(CODESET);
    if (codeset != nullptr) {
      value = codeset;
    }
  }
  return value;
}

std::vector<char32_t> decodeUtf8(const std::string &text) {
  std::vector<char32_t> result;
  std::size_t i = 0;
  while (i < text.size()) {
    const unsigned char first = static_cast<unsigned char>(text[i]);
    char32_t code = 0;
    std::size_t length = 1;
    if ((first & 0x80) == 0) {
      code = first;
    } else if ((first & 0xE0) == 0xC0) {
      code = first & 0x1F;
      length = 2;
    } else if ((first & 0xF0) == 0xE0) {
      code = first & 0x0F;
      length = 3;
    } else if ((first & 0xF8) == 0xF0) {
      code = first & 0x07;
      length = 4;
    } else {
      result.push_back(0xFFFD);
      ++i;
      continue;
    }
    if (i + length > text.size()) {
      result.push_back(0xFFFD);
      break;
    }
    bool valid = true;
    for (std::size_t j = 1; j < length; ++j) {
      const unsigned char next = static_cast<unsigned char>(text[i + j]);
      if ((next & 0xC0) != 0x80) {
        valid = false;
        break;
      }
      code = (code << 6) | (next & 0x3F);
    }
    result.push_back(valid ? code : 0xFFFD);
    i += length;
  }
  return result;
}

} // namespace

std::string Encoding::charmap() { return charmapStorage(); }

void Encoding::setCharmap(const std::string &charmap) { charmapStorage() = charmap; }

std::optional<std::string> Encoding::convert(const std::string &inputCharmap, const std::string &text) {
  const std::string target = charmap();
  if (target.empty()) {
    return std::nullopt;
  }
  if (toLower(inputCharmap) == toLower(target)) {
    return text;
  }
  iconv_t converter = iconv_open(target.c_str(), inputCharmap.c_str());
  if (converter == reinterpret_cast<iconv_t>(-1)) {
    return std::nullopt;
  }
  std::string output(text.size() * 4 + 4, '\0');
  char *inputPointer = const_cast<char *>(text.data());
  std::size_t inputLeft = text.size();
  char *outputPointer = output.data();
  std::size_t outputLeft = output.size();
  const std::size_t result = iconv(converter, &inputPointer, &inputLeft, &outputPointer, &outputLeft);
  iconv_close(converter);
  if (result == static_cast<std::size_t>(-1)) {
    return std::nullopt;
  }
  output.resize(output.size() - outputLeft);
  return output;
}

std::optional<std::string> Encoding::toUnicode(const std::string &text) {
  const std::string source = charmap();
  if (source.empty()) {
    return std::nullopt;
  }
  return convert(source, text);
}

std::size_t Encoding::width(const std::string &text) {
  std::size_t columns = 0;
  for (const char32_t code : decodeUtf8(text)) {
    if (code == '\t') {
      columns += 8;
      continue;
    }
    const int width = ::wcwidth(static_cast<wchar_t>(code));
    columns += width > 0 ? static_cast<std::size_t>(width) : 1;
  }
  return columns;
}

std::string Encoding::wrap(const std::string &firstIndent, const std::string &nextIndent, const std::string &text,
                           std::size_t columns) {
  std::string result;
  std::vector<std::string> lines;
  std::string current;
  for (const char c : text) {
    if (c == '\n') {
      lines.push_back(current);
      current.clear();
    } else {
      current += c;
    }
  }
  lines.push_back(current);

  bool firstLine = true;
  for (std::size_t lineIndex = 0; lineIndex < lines.size(); ++lineIndex) {
    const std::string &paragraph = lines[lineIndex];
    std::istringstream words(paragraph);
    std::string word;
    std::vector<std::string> tokens;
    while (words >> word) {
      tokens.push_back(word);
    }
    const std::string &indent = firstLine ? firstIndent : nextIndent;
    if (tokens.empty()) {
      if (lineIndex + 1 < lines.size()) {
        result += "\n";
      }
      continue;
    }
    std::string line = indent;
    bool hasWord = false;
    for (const auto &token : tokens) {
      const std::size_t separator = hasWord ? 1 : 0;
      if (hasWord && width(line) + separator + width(token) > columns) {
        result += line + "\n";
        line = nextIndent + token;
        firstLine = false;
      } else {
        if (hasWord) {
          line += " ";
        }
        line += token;
      }
      hasWord = true;
    }
    result += line;
    firstLine = false;
    if (lineIndex + 1 < lines.size()) {
      result += "\n";
    }
  }
  return result;
}

} // namespace debconf
