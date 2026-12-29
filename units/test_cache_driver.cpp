#include "test.hpp"

#include <map>

#include "debconf/cache_driver.hpp"

namespace {

class MemoryDriver : public debconf::CacheDriver {
public:
  explicit MemoryDriver(const std::string &name, const debconf::Params &params = {}) : CacheDriver(name, params) {}

  std::map<std::string, debconf::ItemData> saved;
  std::vector<std::string> removed;

protected:
  void load(const std::string &item) override {
    const auto found = saved.find(item);
    if (found != saved.end()) {
      cacheAdd(item, found->second);
    }
  }

  bool save(const std::string &item, const debconf::ItemData &data) override {
    saved[item] = data;
    return true;
  }

  bool remove(const std::string &item) override {
    removed.push_back(item);
    saved.erase(item);
    return true;
  }
};

} // namespace

void run(test::Suite &suite) {
  MemoryDriver driver("memory");
  CHECK(!driver.exists("item"));
  CHECK_PRESENT(driver.addOwner("item", "owner", "string"));
  CHECK(driver.exists("item"));
  CHECK_PRESENT(driver.addOwner("item", "second", "string"));
  auto owners = driver.owners("item");
  CHECK_EQ(owners.size(), std::size_t{2});

  CHECK_PRESENT(driver.setField("item", "description", "hello"));
  CHECK_PRESENT(driver.getField("item", "description"));
  CHECK_EQ(*driver.getField("item", "description"), "hello");
  CHECK_EQ(driver.fields("item").size(), std::size_t{1});
  CHECK(driver.removeField("item", "description"));
  CHECK(!driver.removeField("item", "description"));

  CHECK_EQ(driver.getFlag("item", "seen").value_or(""), "false");
  CHECK_PRESENT(driver.setFlag("item", "seen", "true"));
  CHECK_EQ(driver.getFlag("item", "seen").value_or(""), "true");
  CHECK_EQ(driver.flags("item").size(), std::size_t{1});

  CHECK_PRESENT(driver.setVariable("item", "TITLE", "value"));
  CHECK_EQ(driver.getVariable("item", "TITLE").value_or(""), "value");
  CHECK_EQ(driver.variables("item").size(), std::size_t{1});

  auto iterator = driver.iterator();
  CHECK_EQ(iterator->next().value_or(""), "item");
  CHECK(!iterator->next().has_value());

  CHECK(driver.removeOwner("item", "owner").has_value());
  CHECK(driver.exists("item"));
  CHECK(driver.removeOwner("item", "second").has_value());
  CHECK(!driver.exists("item"));
  CHECK(driver.shutdown());
  CHECK_EQ(driver.removed.size(), std::size_t{1});

  MemoryDriver readonly("readonly", {{"readonly", "true"}});
  CHECK(!readonly.addOwner("x", "owner", "string").has_value());
  CHECK(readonly.shutdown());

  MemoryDriver clone("clone");
  clone.saved["fromdisk"] = debconf::ItemData{};
  clone.saved["fromdisk"].fields["x"] = "y";
  CHECK_EQ(clone.getField("fromdisk", "x").value_or(""), "y");
  CHECK(clone.exists("fromdisk"));

  MemoryDriver rejected("rejected", {{"reject_name", "^bad"}});
  CHECK(!rejected.addOwner("bad/item", "owner", "string").has_value());
  CHECK(rejected.addOwner("good/item", "owner", "string").has_value());
}

TEST_MAIN()
