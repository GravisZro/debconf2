#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "debconf/driver.hpp"

namespace debconf {

/// A stack of database drivers.
///
/// Items in drivers higher in the stack shadow items lower down.  Writes are
/// directed to the first writable driver in the stack; if the item is shadowed
/// it is copied to that driver first.
class StackDriver : public DbDriver {
public:
  explicit StackDriver(const std::string &name, const Params &params);
  StackDriver(const std::string &name, std::vector<std::shared_ptr<DbDriver>> stack, const Params &params = {});
  ~StackDriver() override;

  const std::vector<std::shared_ptr<DbDriver>> &stack() const { return m_stack; }

  std::unique_ptr<Iterator> iterator() override;
  bool shutdown() override;
  bool exists(const std::string &item) override;

  std::optional<std::string> addOwner(const std::string &item, const std::string &owner,
                                      const std::string &type = {}) override;
  std::optional<std::string> removeOwner(const std::string &item, const std::string &owner) override;
  std::vector<std::string> owners(const std::string &item) override;

  std::optional<std::string> getField(const std::string &item, const std::string &field) override;
  std::optional<std::string> setField(const std::string &item, const std::string &field,
                                      const std::string &value) override;
  bool removeField(const std::string &item, const std::string &field) override;
  std::vector<std::string> fields(const std::string &item) override;

  std::optional<std::string> getFlag(const std::string &item, const std::string &flag) override;
  std::optional<std::string> setFlag(const std::string &item, const std::string &flag,
                                     const std::string &value) override;
  std::vector<std::string> flags(const std::string &item) override;

  std::optional<std::string> getVariable(const std::string &item, const std::string &variable) override;
  std::optional<std::string> setVariable(const std::string &item, const std::string &variable,
                                         const std::string &value) override;
  std::vector<std::string> variables(const std::string &item) override;

  /// Copy one item from a source driver to a destination driver.
  static void copyItem(const std::string &item, DbDriver &source, DbDriver &destination);

private:
  std::vector<std::shared_ptr<DbDriver>> m_stack;

  std::optional<std::string> changeOwner(bool add, const std::string &item, const std::string &owner,
                                         const std::string &type);
  std::optional<std::string> changeField(bool add, bool remove, const std::string &item, const std::string &field,
                                         const std::string &value);
  std::optional<std::string> changeFlag(const std::string &item, const std::string &flag, const std::string &value);
  std::optional<std::string> changeVariable(const std::string &item, const std::string &variable,
                                            const std::string &value);
};

} // namespace debconf
