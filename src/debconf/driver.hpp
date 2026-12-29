#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <regex>
#include <stdexcept>
#include <string>
#include <vector>

#include "debconf/item.hpp"
#include "debconf/iterator.hpp"

namespace debconf {

class Format;

class DbException : public std::runtime_error {
public:
  using std::runtime_error::runtime_error;
};

/// Base class for all debconf database drivers.
///
/// The interface follows Debconf::DbDriver.  Methods which can fail return an
/// empty optional.  Fatal errors are reported by throwing DbException when the
/// driver is required, and by writing a warning to stderr otherwise.
class DbDriver : public std::enable_shared_from_this<DbDriver> {
public:
  using Factory = std::function<std::shared_ptr<DbDriver>(const Params &)>;

  explicit DbDriver(std::string name, const Params &params = {});
  virtual ~DbDriver();

  DbDriver(const DbDriver &) = delete;
  DbDriver &operator=(const DbDriver &) = delete;

  const std::string &name() const { return m_name; }
  bool readonly() const { return m_readonly; }
  bool required() const { return m_required; }
  bool backup() const { return m_backup; }
  bool failed() const { return m_failed; }
  void setFailed(bool failed) { m_failed = failed; }

  void error(const std::string &message) const;

  /// Does this driver accept an item with the given name/type?
  virtual bool accept(const std::string &item, const std::string &type = {}) const;

  /// Is the item a password question?
  bool isPassword(const std::string &item) const;

  virtual std::unique_ptr<Iterator> iterator() = 0;
  virtual bool shutdown() = 0;

  virtual bool exists(const std::string &item) = 0;
  virtual std::optional<std::string> addOwner(const std::string &item, const std::string &owner,
                                              const std::string &type = {}) = 0;
  virtual std::optional<std::string> removeOwner(const std::string &item, const std::string &owner) = 0;
  virtual std::vector<std::string> owners(const std::string &item) = 0;

  virtual std::optional<std::string> getField(const std::string &item, const std::string &field) = 0;
  virtual std::optional<std::string> setField(const std::string &item, const std::string &field,
                                              const std::string &value) = 0;
  virtual bool removeField(const std::string &item, const std::string &field) = 0;
  virtual std::vector<std::string> fields(const std::string &item) = 0;

  virtual std::optional<std::string> getFlag(const std::string &item, const std::string &flag) = 0;
  virtual std::optional<std::string> setFlag(const std::string &item, const std::string &flag,
                                             const std::string &value) = 0;
  virtual std::vector<std::string> flags(const std::string &item) = 0;

  virtual std::optional<std::string> getVariable(const std::string &item, const std::string &variable) = 0;
  virtual std::optional<std::string> setVariable(const std::string &item, const std::string &variable,
                                                 const std::string &value) = 0;
  virtual std::vector<std::string> variables(const std::string &item) = 0;

  /// Register a driver factory under a name (for example "File").
  static void registerFactory(const std::string &name, Factory factory);
  /// Create a driver from a parameter map containing a "driver" key.
  static std::shared_ptr<DbDriver> make(const Params &params);
  /// Look up an already created driver by name.
  static std::shared_ptr<DbDriver> lookup(const std::string &name);
  static std::vector<std::string> driverNames();

protected:
  std::string m_name;
  bool m_readonly = false;
  bool m_required = true;
  bool m_backup = false;
  bool m_failed = false;
  std::optional<std::regex> m_acceptName;
  std::optional<std::regex> m_rejectName;
  std::optional<std::regex> m_acceptType;
  std::optional<std::regex> m_rejectType;
  std::string m_root;
};

} // namespace debconf
