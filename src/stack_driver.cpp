#include "debconf/stack_driver.hpp"

#include <algorithm>
#include <functional>
#include <set>

#include "debconf/template.hpp"
#include "debconf/util.hpp"

namespace debconf {

namespace {

std::optional<std::string> applyChange(const std::vector<std::shared_ptr<DbDriver>> &stack, const std::string &item,
                                       const std::string &type, bool allowCreate,
                                       const std::function<std::optional<std::string>(DbDriver &)> &change) {
  std::size_t sourceIndex = stack.size();
  for (std::size_t i = 0; i < stack.size(); ++i) {
    if (!stack[i]->exists(item)) {
      continue;
    }
    if (!stack[i]->readonly()) {
      return change(*stack[i]);
    }
    sourceIndex = i;
    break;
  }

  const std::size_t limit = sourceIndex == stack.size() ? stack.size() : sourceIndex;
  for (std::size_t i = 0; i < limit; ++i) {
    auto &driver = stack[i];
    if (driver->readonly()) {
      continue;
    }
    if (allowCreate ? !driver->accept(item, type) : !driver->accept(item)) {
      continue;
    }
    if (sourceIndex != stack.size()) {
      StackDriver::copyItem(item, *stack[sourceIndex], *driver);
    }
    return change(*driver);
  }
  return std::nullopt;
}

} // namespace

StackDriver::StackDriver(const std::string &name, const Params &params) : DbDriver(name, params) {
  const auto found = params.find("stack");
  if (found == params.end()) {
    error("no stack set");
    return;
  }
  std::size_t start = 0;
  while (start <= found->second.size()) {
    const auto comma = found->second.find(',', start);
    const std::string item =
        trim(found->second.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
    if (!item.empty()) {
      const auto driver = DbDriver::lookup(item);
      if (!driver) {
        error("could not find a db named \"" + item + "\" to use in the stack");
      } else {
        m_stack.push_back(driver);
      }
    }
    if (comma == std::string::npos) {
      break;
    }
    start = comma + 1;
  }
  if (m_stack.empty()) {
    error("stack is empty");
  }
}

StackDriver::StackDriver(const std::string &name, std::vector<std::shared_ptr<DbDriver>> stack, const Params &params)
    : DbDriver(name, params), m_stack(std::move(stack)) {
  if (m_stack.empty()) {
    error("stack is empty");
  }
}

StackDriver::~StackDriver() = default;

void StackDriver::copyItem(const std::string &item, DbDriver &source, DbDriver &destination) {
  auto owners = source.owners(item);
  if (owners.empty()) {
    owners.push_back("unknown");
  }
  std::string type;
  if (const auto templateName = source.getField(item, "template")) {
    if (const auto tmpl = Template::get(*templateName)) {
      type = tmpl->type();
    }
  }
  for (const auto &owner : owners) {
    destination.addOwner(item, owner, type);
  }
  for (const auto &field : source.fields(item)) {
    if (const auto value = source.getField(item, field)) {
      destination.setField(item, field, *value);
    }
  }
  for (const auto &flag : source.flags(item)) {
    if (const auto value = source.getFlag(item, flag)) {
      destination.setFlag(item, flag, *value);
    }
  }
  for (const auto &variable : source.variables(item)) {
    if (const auto value = source.getVariable(item, variable)) {
      destination.setVariable(item, variable, *value);
    }
  }
}

std::unique_ptr<Iterator> StackDriver::iterator() {
  auto iterators = std::make_shared<std::vector<std::unique_ptr<Iterator>>>();
  for (auto it = m_stack.rbegin(); it != m_stack.rend(); ++it) {
    iterators->push_back((*it)->iterator());
  }
  auto index = std::make_shared<std::size_t>(0);
  auto seen = std::make_shared<std::set<std::string>>();
  return std::make_unique<Iterator>([iterators, index, seen]() -> std::optional<std::string> {
    while (*index < iterators->size()) {
      auto value = (*iterators)[*index]->next();
      if (!value) {
        ++(*index);
        continue;
      }
      if (seen->insert(*value).second) {
        return value;
      }
    }
    return std::nullopt;
  });
}

bool StackDriver::shutdown() {
  bool result = true;
  for (const auto &driver : m_stack) {
    if (!driver->shutdown()) {
      result = false;
    }
  }
  return result;
}

bool StackDriver::exists(const std::string &item) {
  return std::any_of(m_stack.begin(), m_stack.end(), [&item](const auto &driver) { return driver->exists(item); });
}

std::optional<std::string> StackDriver::addOwner(const std::string &item, const std::string &owner,
                                                 const std::string &type) {
  return applyChange(m_stack, item, type, true, [&](DbDriver &driver) { return driver.addOwner(item, owner, type); });
}

std::optional<std::string> StackDriver::removeOwner(const std::string &item, const std::string &owner) {
  return applyChange(m_stack, item, {}, false, [&](DbDriver &driver) { return driver.removeOwner(item, owner); });
}

std::vector<std::string> StackDriver::owners(const std::string &item) {
  for (const auto &driver : m_stack) {
    auto result = driver->owners(item);
    if (!result.empty()) {
      return result;
    }
  }
  return {};
}

std::optional<std::string> StackDriver::getField(const std::string &item, const std::string &field) {
  for (const auto &driver : m_stack) {
    if (auto result = driver->getField(item, field)) {
      return result;
    }
  }
  return std::nullopt;
}

std::optional<std::string> StackDriver::setField(const std::string &item, const std::string &field,
                                                 const std::string &value) {
  return applyChange(m_stack, item, {}, false, [&](DbDriver &driver) { return driver.setField(item, field, value); });
}

bool StackDriver::removeField(const std::string &item, const std::string &field) {
  for (const auto &driver : m_stack) {
    if (driver->exists(item)) {
      if (driver->readonly()) {
        break;
      }
      return driver->removeField(item, field);
    }
  }
  return false;
}

std::vector<std::string> StackDriver::fields(const std::string &item) {
  for (const auto &driver : m_stack) {
    auto result = driver->fields(item);
    if (!result.empty()) {
      return result;
    }
  }
  return {};
}

std::optional<std::string> StackDriver::getFlag(const std::string &item, const std::string &flag) {
  for (const auto &driver : m_stack) {
    if (!driver->exists(item)) {
      continue;
    }
    if (auto result = driver->getFlag(item, flag)) {
      return result;
    }
  }
  return std::nullopt;
}

std::optional<std::string> StackDriver::setFlag(const std::string &item, const std::string &flag,
                                                const std::string &value) {
  return applyChange(m_stack, item, {}, false, [&](DbDriver &driver) { return driver.setFlag(item, flag, value); });
}

std::vector<std::string> StackDriver::flags(const std::string &item) {
  for (const auto &driver : m_stack) {
    if (!driver->exists(item)) {
      continue;
    }
    auto result = driver->flags(item);
    if (!result.empty()) {
      return result;
    }
  }
  return {};
}

std::optional<std::string> StackDriver::getVariable(const std::string &item, const std::string &variable) {
  for (const auto &driver : m_stack) {
    if (auto result = driver->getVariable(item, variable)) {
      return result;
    }
  }
  return std::nullopt;
}

std::optional<std::string> StackDriver::setVariable(const std::string &item, const std::string &variable,
                                                    const std::string &value) {
  return applyChange(m_stack, item, {}, false,
                     [&](DbDriver &driver) { return driver.setVariable(item, variable, value); });
}

std::vector<std::string> StackDriver::variables(const std::string &item) {
  for (const auto &driver : m_stack) {
    auto result = driver->variables(item);
    if (!result.empty()) {
      return result;
    }
  }
  return {};
}

} // namespace debconf
