/*
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#ifndef OPENDDS_DCPS_WILDCARD_PATTERN_H
#define OPENDDS_DCPS_WILDCARD_PATTERN_H

#include "dcps_export.h"
#include "PoolAllocator.h"

#include <ace/Basic_Types.h>

#include <cstddef>
#include <cstring>

#if !defined (ACE_LACKS_PRAGMA_ONCE)
#pragma once
#endif /* ACE_LACKS_PRAGMA_ONCE */

OPENDDS_BEGIN_VERSIONED_NAMESPACE_DECL

namespace OpenDDS {
namespace DCPS {

/// One element of a WildcardPattern
class OpenDDS_Dcps_Export WildcardAtom {
public:
  enum Kind {
    CHARACTER,
    CHARACTER_CLASS,
    ANY_CHARACTER,
    ANY_SEQUENCE
  };

  explicit WildcardAtom(Kind kind);
  explicit WildcardAtom(char c);

  Kind kind() const { return kind_; }
  char character() const { return character_; }

  bool in_class(unsigned char c) const
  {
    return (bits_[c >> 6] >> (c & 63)) & 1;
  }
  void add_to_class(unsigned char c)
  {
    bits_[c >> 6] |= ACE_UINT64(1) << (c & 63);
  }
  void negate_class();
  size_t class_size() const;

  bool matches(char c) const
  {
    switch (kind_) {
    case CHARACTER:
      return c == character_;
    case CHARACTER_CLASS:
      return in_class(static_cast<unsigned char>(c));
    case ANY_CHARACTER:
      return true;
    default:
      return false;
    }
  }

  bool is_pattern() const { return kind_ != CHARACTER; }

  size_t hash() const
  {
    size_t result = static_cast<size_t>(kind_) ^ (static_cast<size_t>(static_cast<unsigned char>(character_)) << 8);
    if (kind_ == CHARACTER_CLASS) {
      for (int i = 0; i < 4; ++i) {
        result = result * 31 + static_cast<size_t>(bits_[i] ^ (bits_[i] >> 32));
      }
    }
    return result;
  }

  bool operator==(const WildcardAtom& other) const
  {
    if (kind_ != other.kind_) {
      return false;
    }
    switch (kind_) {
    case CHARACTER:
      return character_ == other.character_;
    case CHARACTER_CLASS:
      return std::memcmp(bits_, other.bits_, sizeof bits_) == 0;
    default:
      return true;
    }
  }

  bool operator!=(const WildcardAtom& other) const { return !(*this == other); }

private:
  Kind kind_;
  char character_;
  ACE_UINT64 bits_[4];
};

/// A parsed wildcard pattern.
/// FNMATCH follows POSIX fnmatch() with no flags in the C locale, as glibc
/// does: '*', '?', '\' escapes, and bracket expressions with '!' or '^',
/// ranges, [:class:], [.c.] and [=c=].  A '[' with no closing ']' is a plain
/// character, and a trailing '\' or an unknown [:class:] never matches.  A
/// trailing '\' doesn't make the pattern a wildcard.
/// LIKE is SQL LIKE: '%', '_' and no escape character.  Bracket expressions
/// in LIKE are an OpenDDS extension.  If char_classes is false, '[' is a
/// plain character.
class OpenDDS_Dcps_Export WildcardPattern {
public:
  enum Syntax {
    FNMATCH,
    LIKE
  };

  typedef OPENDDS_VECTOR(WildcardAtom) Atoms;

  explicit WildcardPattern(const char* pattern, Syntax syntax = FNMATCH, bool char_classes = true);

  bool matches(const char* str) const;

  /// Whether the pattern has a wildcard or a bracket expression
  bool is_pattern() const { return is_pattern_; }
  bool has_char_class() const { return has_char_class_; }

  const Atoms& atoms() const { return atoms_; }
  /// Exchange the parsed atoms with atoms, which leaves this pattern unusable
  void swap_atoms(Atoms& atoms) { atoms_.swap(atoms); }

private:
  Atoms atoms_;
  bool is_pattern_;
  bool has_char_class_;
};

}
}

OPENDDS_END_VERSIONED_NAMESPACE_DECL

#endif
