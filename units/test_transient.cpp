#include "test.hpp"

#include "debconf/transient.hpp"
#include "debconf/util.hpp"

void run(test::Suite &suite) {
  test::TempDir temporary;
  const std::string filename = temporary.file("templates");
  CHECK(debconf::writeFile(filename, "Template: one\n"
                                     "Type: string\n"
                                     "Description: short\n"
                                     " long\n"
                                     " .\n"
                                     " second paragraph\n"
                                     "\n"
                                     "Template: two\n"
                                     "Type: boolean\n"
                                     "Default: true\n"));
  const auto templates = debconf::cli::loadTransientTemplates(filename);
  CHECK_EQ(templates.size(), std::size_t{2});
  CHECK_EQ(templates[0].name, "one");
  CHECK_EQ(templates[0].get("type"), "string");
  CHECK_EQ(templates[0].get("description"), "short");
  CHECK_EQ(templates[0].get("extended_description"), "long\n\nsecond paragraph");
  CHECK_EQ(templates[1].name, "two");
  CHECK_EQ(templates[1].get("default"), "true");

  auto changed = templates;
  changed[0].set("description-fr", "court");
  const std::string rendered = debconf::cli::stringifyTransientTemplates(changed);
  CHECK(rendered.find("Template: one\n") != std::string::npos);
  CHECK(rendered.find("Type: string\n") != std::string::npos);
  CHECK(rendered.find("Description-fr: court\n") != std::string::npos);
  CHECK(rendered.find(" long\n") != std::string::npos);

  const std::string roundtripFile = temporary.file("roundtrip");
  CHECK(debconf::writeFile(roundtripFile, rendered));
  const auto roundtrip = debconf::cli::loadTransientTemplates(roundtripFile);
  CHECK_EQ(roundtrip.size(), std::size_t{2});
  CHECK_EQ(roundtrip[0].get("description-fr"), "court");
}

TEST_MAIN()
