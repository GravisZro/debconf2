#include "test.hpp"

#include "debconf/directory_driver.hpp"
#include "debconf/util.hpp"

void run(test::Suite &suite) {
  test::TempDir temporary;
  const std::string path = temporary.file("db");
  debconf::Params params{{"directory", path}, {"backup", "true"}, {"name", "mydb"}};

  {
    debconf::DirectoryDriver driver("mydb", params);
    CHECK_EQ(driver.directory(), path);
    CHECK(driver.addOwner("pkg/item", "pkg", "string").has_value());
    CHECK(driver.setField("pkg/item", "value", "answer").has_value());
    CHECK(driver.setFlag("pkg/item", "seen", "true").has_value());
    CHECK(driver.setVariable("pkg/item", "TITLE", "title").has_value());
    CHECK_EQ(driver.filename("pkg/item"), "pkg:item");
    CHECK(!debconf::pathExists(path + "/pkg:item"));
    CHECK(driver.shutdown());
  }
  CHECK(debconf::pathExists(path + "/pkg:item"));

  {
    debconf::DirectoryDriver driver("mydb", params);
    CHECK(driver.exists("pkg/item"));
    CHECK_EQ(driver.getField("pkg/item", "value").value_or(""), "answer");
    CHECK_EQ(driver.getFlag("pkg/item", "seen").value_or(""), "true");
    CHECK_EQ(driver.getVariable("pkg/item", "TITLE").value_or(""), "title");
    CHECK_EQ(driver.fields("pkg/item").size(), std::size_t{1});
    CHECK_EQ(driver.owners("pkg/item").size(), std::size_t{1});

    auto iterator = driver.iterator();
    CHECK_EQ(iterator->next().value_or(""), "pkg/item");
    CHECK(!iterator->next().has_value());

    CHECK(driver.setField("pkg/item", "value", "changed").has_value());
    CHECK(driver.shutdown());
  }
  CHECK(debconf::pathExists(path + "/pkg:item-old"));
  std::string contents;
  CHECK(debconf::readFile(path + "/pkg:item", contents));
  CHECK(contents.find("Value: changed") != std::string::npos);

  {
    debconf::Params readonlyParams = params;
    readonlyParams["readonly"] = "true";
    debconf::DirectoryDriver driver("mydb", readonlyParams);
    CHECK_EQ(driver.getField("pkg/item", "value").value_or(""), "changed");
    CHECK(driver.shutdown());
  }
  CHECK(debconf::pathExists(path + "/pkg:item"));

  {
    debconf::DirectoryDriver driver("mydb", params);
    CHECK(driver.removeOwner("pkg/item", "pkg").has_value());
    CHECK(driver.shutdown());
  }
  CHECK(!debconf::pathExists(path + "/pkg:item"));
  CHECK(!debconf::pathExists(path + "/pkg:item-old"));

  {
    debconf::DirectoryDriver driver("unsafe", params);
    CHECK(!driver.accept("pkg/../../etc/passwd"));
    CHECK(driver.accept("pkg/normal"));
  }
}

TEST_MAIN()
