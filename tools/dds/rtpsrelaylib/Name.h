#ifndef OPENDDS_RTPSRELAYLIB_NAME_H
#define OPENDDS_RTPSRELAYLIB_NAME_H

#include "export.h"

#include <dds/DCPS/WildcardPattern.h>

#include <cstddef>
#include <iosfwd>
#include <string>
#include <vector>

namespace RtpsRelay {

using Atom = OpenDDS::DCPS::WildcardAtom;

struct AtomHash {
  std::size_t operator()(const Atom& atom) const
  {
    return atom.hash();
  }
};

OpenDDS_RtpsRelayLib_Export std::ostream& operator<<(std::ostream& out, const Atom& atom);

/// A partition name, parsed the way OpenDDS matches partitions
class OpenDDS_RtpsRelayLib_Export Name {
public:
  using Atoms = OpenDDS::DCPS::WildcardPattern::Atoms;
  using const_iterator = Atoms::const_iterator;

  Name() = default;

  explicit Name(const std::string& name);

  bool is_literal() const { return !is_pattern_; }
  bool is_pattern() const { return is_pattern_; }
  const_iterator begin() const { return atoms_.begin(); }
  const_iterator end() const { return atoms_.end(); }

  bool operator==(const Name& other) const
  {
    return is_pattern_ == other.is_pattern_ && atoms_ == other.atoms_;
  }
  bool operator!=(const Name& other) const
  {
    return !(*this == other);
  }

  void push_back(const Atom& atom)
  {
    is_pattern_ = is_pattern_ || atom.is_pattern();
    atoms_.push_back(atom);
  }

private:
  Atoms atoms_;
  bool is_pattern_ = false;
};

OpenDDS_RtpsRelayLib_Export std::ostream& operator<<(std::ostream& out, const Name& name);

}

#endif // RTPSRELAY_NAME_H_
