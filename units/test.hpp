#pragma once

#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

namespace test {

class Suite {
public:
  void check(bool condition, const std::string &expression, const std::string &file, int line) {
    if (!condition) {
      ++m_failures;
      std::cerr << file << ":" << line << ": check failed: " << expression << "\n";
    }
  }

  template <typename Left, typename Right>
  void equal(const Left &left, const Right &right, const std::string &expression, const std::string &file, int line) {
    if (!(left == right)) {
      ++m_failures;
      std::cerr << file << ":" << line << ": check failed: " << expression << " (" << left << " != " << right << ")\n";
    }
  }

  template <typename Value>
  void present(const Value &value, const std::string &expression, const std::string &file, int line) {
    if (!value.has_value()) {
      ++m_failures;
      std::cerr << file << ":" << line << ": expected a value: " << expression << "\n";
    }
  }

  int summary() const {
    if (m_failures == 0) {
      std::cout << "all checks passed\n";
      return EXIT_SUCCESS;
    }
    std::cerr << m_failures << " check(s) failed\n";
    return EXIT_FAILURE;
  }

private:
  int m_failures = 0;
};

class TempDir {
public:
  TempDir() {
    std::string pattern = (std::filesystem::temp_directory_path() / "libdebconf-XXXXXX").string();
    std::vector<char> buffer(pattern.begin(), pattern.end());
    buffer.push_back('\0');
    if (::mkdtemp(buffer.data()) != nullptr) {
      m_path = buffer.data();
    }
  }

  ~TempDir() {
    std::error_code error;
    std::filesystem::remove_all(m_path, error);
  }

  TempDir(const TempDir &) = delete;
  TempDir &operator=(const TempDir &) = delete;

  const std::string &path() const { return m_path; }

  std::string file(const std::string &name) const { return m_path + "/" + name; }

private:
  std::string m_path;
};

class EnvGuard {
public:
  EnvGuard(std::string name, std::optional<std::string> value) : m_name(std::move(name)) {
    if (const char *current = std::getenv(m_name.c_str())) {
      m_old = current;
    }
    if (value) {
      ::setenv(m_name.c_str(), value->c_str(), 1);
    } else {
      ::unsetenv(m_name.c_str());
    }
  }

  ~EnvGuard() {
    if (m_old) {
      ::setenv(m_name.c_str(), m_old->c_str(), 1);
    } else {
      ::unsetenv(m_name.c_str());
    }
  }

  EnvGuard(const EnvGuard &) = delete;
  EnvGuard &operator=(const EnvGuard &) = delete;

private:
  std::string m_name;
  std::optional<std::string> m_old;
};

} // namespace test

#define CHECK(condition) suite.check((condition), #condition, __FILE__, __LINE__)

#define CHECK_EQ(left, right) suite.equal((left), (right), #left " == " #right, __FILE__, __LINE__)

#define CHECK_PRESENT(value) suite.present((value), #value, __FILE__, __LINE__)

#define TEST_MAIN()                                                                                                    \
  int main() {                                                                                                         \
    test::Suite suite;                                                                                                 \
    run(suite);                                                                                                        \
    return suite.summary();                                                                                            \
  }
