#pragma once

#include <string>
#include <vector>

namespace debconf {

/// Split a debconf list value on commas followed by whitespace.
///
/// "\\," and "\\ " escapes are honoured, as in Question::value_split and
/// Question::choices_split in the Perl implementation.
std::vector<std::string> splitList(const std::string &value);

/// Join a list with ", ".
std::string joinList(const std::vector<std::string> &values);

/// Convert a string to lower case using the C locale.
std::string toLower(std::string value);

/// Trim ASCII whitespace from both ends.
std::string trim(const std::string &value);

/// Read an entire file.
bool readFile(const std::string &filename, std::string &contents);

/// Write an entire file, creating parent directories as needed.
bool writeFile(const std::string &filename, const std::string &contents, unsigned int mode = 0600);

/// Create a directory and all missing parents.
bool makeDirectories(const std::string &path, unsigned int mode = 0755);

/// True when path exists (file or directory).
bool pathExists(const std::string &path);

} // namespace debconf
