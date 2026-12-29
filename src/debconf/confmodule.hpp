#pragma once

#include <string>
#include <vector>

namespace debconf {

/// Server side of the debconf configuration protocol.
///
/// This class processes commands received from a configuration module.  It
/// uses a non-interactive frontend model: questions are validated and their
/// seen flags are updated, but no user interface is presented.
class ConfModule {
public:
  ConfModule() = default;

  void setOwner(const std::string &owner) { m_owner = owner; }
  const std::string &owner() const { return m_owner; }

  /// Process one protocol command and return the protocol reply.
  std::string processCommand(const std::string &line);

  /// Record all questions shown during this session as seen.
  void finish();

  static std::string escape(const std::string &text);
  static std::string unescape(const std::string &text);
  static std::vector<std::string> unescapeSplit(const std::string &text);

private:
  struct PendingQuestion {
    std::string name;
    bool markSeen = false;
  };

  std::string reply(int code, const std::string &message = {}) const;
  std::string commandInput(const std::vector<std::string> &params);
  std::string commandGo();
  std::string commandGet(const std::vector<std::string> &params);
  std::string commandSet(const std::vector<std::string> &params);
  std::string commandReset(const std::vector<std::string> &params);
  std::string commandSubst(const std::vector<std::string> &params);
  std::string commandRegister(const std::vector<std::string> &params);
  std::string commandUnregister(const std::vector<std::string> &params);
  std::string commandPurge();
  std::string commandMetaget(const std::vector<std::string> &params);
  std::string commandFget(const std::vector<std::string> &params);
  std::string commandFset(const std::vector<std::string> &params);
  std::string commandData(const std::vector<std::string> &params);
  std::string commandVersion(const std::vector<std::string> &params);
  std::string commandCapb(const std::vector<std::string> &params);
  std::string commandExist(const std::vector<std::string> &params);
  std::string commandVisible(const std::vector<std::string> &params);
  std::string commandLoadTemplate(const std::vector<std::string> &params);

  std::string m_owner = "unknown";
  std::vector<std::string> m_clientCapabilities;
  std::vector<PendingQuestion> m_pending;
  std::vector<std::string> m_seen;
};

} // namespace debconf
