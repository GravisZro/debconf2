#include "test.hpp"

#include <fstream>

#include "debconf/util.hpp"

void run(test::Suite &suite) {
  auto items = debconf::splitList("one, two, three");
  CHECK_EQ(items.size(), std::size_t{3});
  CHECK_EQ(items[0], "one");
  CHECK_EQ(items[1], "two");
  CHECK_EQ(items[2], "three");

  items = debconf::splitList("one\\, two, three\\ four, five");
  CHECK_EQ(items.size(), std::size_t{3});
  CHECK_EQ(items[0], "one, two");
  CHECK_EQ(items[1], "three four");
  CHECK_EQ(items[2], "five");

  items = debconf::splitList("one\\, two, three\\, four");
  CHECK_EQ(items.size(), std::size_t{2});
  CHECK_EQ(items[0], "one, two");
  CHECK_EQ(items[1], "three, four");

  CHECK(debconf::splitList("").empty());
  CHECK_EQ(debconf::joinList({"a", "b", "c"}), "a, b, c");
  CHECK_EQ(debconf::toLower("HeLLo"), "hello");
  CHECK_EQ(debconf::trim("  hello \t\n"), "hello");

  test::TempDir directory;
  const std::string nested = directory.file("a/b/c");
  CHECK(debconf::makeDirectories(nested));
  CHECK(debconf::pathExists(nested));

  const std::string filename = directory.file("nested/file.txt");
  CHECK(debconf::writeFile(filename, "hello\nworld\n", 0600));
  std::string contents;
  CHECK(debconf::readFile(filename, contents));
  CHECK_EQ(contents, "hello\nworld\n");
  CHECK((std::filesystem::status(filename).permissions() & std::filesystem::perms::owner_read) !=
        std::filesystem::perms::none);
}

TEST_MAIN()
