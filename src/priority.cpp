#include "debconf/priority.hpp"

#include <algorithm>
#include <map>

#include "debconf/config.hpp"

namespace debconf {

namespace {

const std::map<std::string, int> &priorities() {
  static const std::map<std::string, int> value = {{"low", 0}, {"medium", 1}, {"high", 2}, {"critical", 3}};
  return value;
}

} // namespace

int Priority::value(const std::string &priority) {
  const auto found = priorities().find(priority);
  if (found == priorities().end()) {
    return 1 << 20;
  }
  return found->second;
}

bool Priority::valid(const std::string &priority) { return priorities().contains(priority); }

std::vector<std::string> Priority::list() {
  std::vector<std::string> result;
  for (const auto &[name, number] : priorities()) {
    (void)number;
    result.push_back(name);
  }
  std::sort(result.begin(), result.end(),
            [](const auto &left, const auto &right) { return priorities().at(left) < priorities().at(right); });
  return result;
}

bool Priority::highEnough(const std::string &priority) { return highEnough(priority, Config::instance().priority()); }

bool Priority::highEnough(const std::string &priority, const std::string &current) {
  if (!valid(priority)) {
    return true;
  }
  const auto currentValue = priorities().find(current);
  const int currentRank = currentValue == priorities().end() ? 0 : currentValue->second;
  return value(priority) >= currentRank;
}

} // namespace debconf
