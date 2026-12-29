#include "test.hpp"

#include <sstream>

#include "debconf/format822.hpp"

void run(test::Suite &suite) {
  debconf::Format822 format;
  debconf::ItemData data;
  data.fields["description"] = "A line\nand another";
  data.fields["type"] = "string";
  data.owners["pkg"] = true;
  data.owners["other"] = true;
  data.flags["seen"] = "true";
  data.flags["hidden"] = "false";
  data.variables["TITLE"] = "hello\nworld";

  std::ostringstream output;
  CHECK(format.write(output, data, "pkg/question"));
  const std::string encoded = output.str();
  CHECK(encoded.find("Name: pkg/question\n") != std::string::npos);
  CHECK(encoded.find("Description: A line\\nand another\n") != std::string::npos);
  CHECK(encoded.find("Owners: other, pkg\n") != std::string::npos);
  CHECK(encoded.find("Flags: seen\n") != std::string::npos);
  CHECK(encoded.find("Variables:\n TITLE = hello\\nworld\n") != std::string::npos);

  std::istringstream input(encoded);
  std::string name;
  debconf::ItemData decoded;
  CHECK(format.read(input, name, decoded));
  CHECK_EQ(name, "pkg/question");
  CHECK(!decoded.flags.contains("hidden"));
  data.flags.erase("hidden");
  CHECK(decoded == data);

  std::istringstream multiple(encoded + "\nName: second\nField: value\n\n");
  debconf::ItemData first;
  debconf::ItemData second;
  CHECK(format.read(multiple, name, first));
  CHECK_EQ(name, "pkg/question");
  CHECK(format.read(multiple, name, second));
  CHECK_EQ(name, "second");
  CHECK_EQ(second.fields.at("field"), "value");

  std::istringstream empty;
  CHECK(!format.read(empty, name, decoded));
}

TEST_MAIN()
