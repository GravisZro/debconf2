#pragma once

#include "debconf/format.hpp"

namespace debconf {

/// The RFC-822-like database format used by debconf.
///
/// The parser deliberately accepts the same dialect as Debconf::Format::822.
class Format822 : public Format {
public:
  bool read(std::istream &input, std::string &name, ItemData &data) override;
  bool write(std::ostream &output, const ItemData &data, const std::string &name) const override;
};

} // namespace debconf
