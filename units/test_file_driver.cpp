#include "test.hpp"

#include "debconf/file_driver.hpp"
#include "debconf/util.hpp"

void run(test::Suite &suite) {
  test::TempDir temporary;
  const std::string filename = temporary.file("db/debconf.db");
  debconf::Params params{{"filename", filename}, {"backup", "true"}, {"name", "flat"}};

  {
    debconf::FileDriver driver("flat", params);
    CHECK_EQ(driver.filename(), filename);
    CHECK(driver.addOwner("one", "pkg", "string").has_value());
    CHECK(driver.addOwner("two", "pkg", "boolean").has_value());
    CHECK(driver.setField("one", "value", "1").has_value());
    CHECK(driver.setField("two", "value", "true").has_value());
    CHECK(driver.setVariable("two", "X", "line\nbreak").has_value());
    CHECK(driver.setFlag("two", "seen", "true").has_value());
    CHECK(driver.shutdown());
  }
  CHECK(debconf::pathExists(filename));

  {
    debconf::FileDriver driver("flat", params);
    CHECK(driver.exists("one"));
    CHECK(driver.exists("two"));
    CHECK_EQ(driver.getField("one", "value").value_or(""), "1");
    CHECK_EQ(driver.getVariable("two", "X").value_or(""), "line\nbreak");
    auto iterator = driver.iterator();
    CHECK_EQ(iterator->next().value_or(""), "one");
    CHECK_EQ(iterator->next().value_or(""), "two");
    CHECK(!iterator->next().has_value());

    CHECK(driver.removeOwner("one", "pkg").has_value());
    CHECK(driver.setField("two", "value", "false").has_value());
    CHECK(driver.shutdown());
  }
  CHECK(debconf::pathExists(filename + "-old"));

  {
    debconf::FileDriver driver("flat", params);
    CHECK(!driver.exists("one"));
    CHECK(driver.exists("two"));
    CHECK_EQ(driver.getField("two", "value").value_or(""), "false");
    CHECK(driver.shutdown());
  }

  {
    debconf::Params readonlyParams = params;
    readonlyParams["readonly"] = "true";
    debconf::FileDriver driver("flat", readonlyParams);
    CHECK(driver.exists("two"));
    CHECK(driver.shutdown());
  }
}

TEST_MAIN()
