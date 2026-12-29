#include "test.hpp"

#include "debconf/file_driver.hpp"
#include "debconf/stack_driver.hpp"

void run(test::Suite &suite) {
  test::TempDir temporary;
  const std::string bottomFile = temporary.file("bottom.db");
  const std::string topFile = temporary.file("top.db");

  {
    debconf::FileDriver bottom("bottom", {{"filename", bottomFile}});
    CHECK(bottom.addOwner("shared", "pkg", "string").has_value());
    CHECK(bottom.setField("shared", "value", "lower").has_value());
    CHECK(bottom.setField("shared", "description", "from bottom").has_value());
    CHECK(bottom.shutdown());
  }

  auto bottom =
      std::make_shared<debconf::FileDriver>("bottom", debconf::Params{{"filename", bottomFile}, {"readonly", "true"}});
  auto top = std::make_shared<debconf::FileDriver>("top", debconf::Params{{"filename", topFile}});
  debconf::StackDriver stack("stack", std::vector<std::shared_ptr<debconf::DbDriver>>{top, bottom});

  CHECK(stack.exists("shared"));
  CHECK_EQ(stack.getField("shared", "value").value_or(""), "lower");
  CHECK_EQ(stack.owners("shared").size(), std::size_t{1});

  CHECK(stack.setField("shared", "value", "upper").has_value());
  CHECK_EQ(stack.getField("shared", "value").value_or(""), "upper");
  CHECK_EQ(stack.getField("shared", "description").value_or(""), "from bottom");
  CHECK(top->exists("shared"));
  CHECK_EQ(top->getField("shared", "description").value_or(""), "from bottom");

  CHECK(stack.addOwner("new-item", "other", "boolean").has_value());
  CHECK(stack.setField("new-item", "value", "true").has_value());
  CHECK_EQ(stack.getField("new-item", "value").value_or(""), "true");

  auto iterator = stack.iterator();
  std::vector<std::string> items;
  while (auto item = iterator->next()) {
    items.push_back(*item);
  }
  CHECK_EQ(items.size(), std::size_t{2});

  CHECK(stack.shutdown());
  CHECK_EQ(bottom->getField("shared", "value").value_or(""), "lower");

  {
    debconf::FileDriver verifyTop("top", {{"filename", topFile}});
    CHECK(verifyTop.exists("shared"));
    CHECK_EQ(verifyTop.getField("shared", "value").value_or(""), "upper");
    CHECK_EQ(verifyTop.getField("shared", "description").value_or(""), "from bottom");
    CHECK(verifyTop.exists("new-item"));
    CHECK(verifyTop.shutdown());
  }
}

TEST_MAIN()
