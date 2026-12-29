#include "test.hpp"

#include "debconf/encoding.hpp"

void run(test::Suite &suite) {
  debconf::Encoding::setCharmap("UTF-8");
  CHECK_EQ(debconf::Encoding::charmap(), "UTF-8");

  CHECK_EQ(debconf::Encoding::width("hello"), std::size_t{5});
  CHECK_EQ(debconf::Encoding::width("h\xc3\xa9llo"), std::size_t{5});
  CHECK_EQ(debconf::Encoding::wrap("", "", "one two three four", 7), "one two\nthree\nfour");
  CHECK_EQ(debconf::Encoding::wrap("> ", "  ", "one two three", 8), "> one\n  two\n  three");

  CHECK_EQ(debconf::Encoding::convert("UTF-8", "hello").value_or(""), "hello");
  CHECK(debconf::Encoding::convert("definitely-not-a-charset", "hello") == std::nullopt);

  const std::string latin1 = "caf\xe9";
  const auto converted = debconf::Encoding::convert("ISO-8859-1", latin1);
  CHECK_PRESENT(converted);
  CHECK_EQ(*converted, "caf\xc3\xa9");
  CHECK_EQ(debconf::Encoding::toUnicode("hello").value_or(""), "hello");
}

TEST_MAIN()
