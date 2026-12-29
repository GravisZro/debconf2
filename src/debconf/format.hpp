#pragma once

#include <istream>
#include <ostream>
#include <string>

#include "debconf/item.hpp"

namespace debconf {

/// Base class for on-disk database formats.
class Format {
public:
  virtual ~Format() = default;

  /// Read one record.  Returns false at end of file.
  virtual bool read(std::istream &input, std::string &name, ItemData &data) = 0;

  /// Write one record.  Returns false on an output error.
  virtual bool write(std::ostream &output, const ItemData &data, const std::string &name) const = 0;

  virtual void beginFile(std::ostream & /*output*/) {}
  virtual void endFile(std::ostream & /*output*/) {}
};

} // namespace debconf
