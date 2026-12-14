/*
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#include "DCPS/DdsDcps_pch.h"
#include "WildcardPattern.h"

#include <cstring>

OPENDDS_BEGIN_VERSIONED_NAMESPACE_DECL

namespace OpenDDS {
namespace DCPS {

WildcardAtom::WildcardAtom(Kind kind)
  : kind_(kind)
  , character_(0)
{
  bits_[0] = bits_[1] = bits_[2] = bits_[3] = 0;
}

WildcardAtom::WildcardAtom(char c)
  : kind_(CHARACTER)
  , character_(c)
{
  bits_[0] = bits_[1] = bits_[2] = bits_[3] = 0;
}

void WildcardAtom::negate_class()
{
  for (int i = 0; i < 4; ++i) {
    bits_[i] = ~bits_[i];
  }
  // Strings can't contain NUL
  bits_[0] &= ~ACE_UINT64(1);
}

size_t WildcardAtom::class_size() const
{
  size_t count = 0;
  for (unsigned c = 0; c < 256; ++c) {
    count += in_class(static_cast<unsigned char>(c));
  }
  return count;
}

bool WildcardAtom::matches(char c) const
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

size_t WildcardAtom::hash() const
{
  size_t result = static_cast<size_t>(kind_) ^ (static_cast<size_t>(static_cast<unsigned char>(character_)) << 8);
  for (int i = 0; i < 4; ++i) {
    result = result * 31 + static_cast<size_t>(bits_[i] ^ (bits_[i] >> 32));
  }
  return result;
}

bool WildcardAtom::operator==(const WildcardAtom& other) const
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

namespace {
  // POSIX character classes in the C locale
  bool is_upper(unsigned char c) { return c >= 'A' && c <= 'Z'; }
  bool is_lower(unsigned char c) { return c >= 'a' && c <= 'z'; }
  bool is_digit(unsigned char c) { return c >= '0' && c <= '9'; }
  bool is_alpha(unsigned char c) { return is_upper(c) || is_lower(c); }
  bool is_alnum(unsigned char c) { return is_alpha(c) || is_digit(c); }
  bool is_blank(unsigned char c) { return c == ' ' || c == '\t'; }
  bool is_cntrl(unsigned char c) { return c < 32 || c == 127; }
  bool is_graph(unsigned char c) { return c > 32 && c < 127; }
  bool is_print(unsigned char c) { return c >= 32 && c < 127; }
  bool is_punct(unsigned char c) { return is_graph(c) && !is_alnum(c); }
  bool is_space(unsigned char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
  bool is_xdigit(unsigned char c) { return is_digit(c) || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f'); }

  struct NamedClass {
    const char* name;
    bool (*contains)(unsigned char);
  };

  const NamedClass named_classes[] = {
    {"alnum", is_alnum}, {"alpha", is_alpha}, {"blank", is_blank}, {"cntrl", is_cntrl},
    {"digit", is_digit}, {"graph", is_graph}, {"lower", is_lower}, {"print", is_print},
    {"punct", is_punct}, {"space", is_space}, {"upper", is_upper}, {"xdigit", is_xdigit}
  };

  bool add_named_class(WildcardAtom& atom, const char* name, size_t length)
  {
    for (size_t i = 0; i < sizeof named_classes / sizeof named_classes[0]; ++i) {
      if (std::strlen(named_classes[i].name) == length && std::strncmp(named_classes[i].name, name, length) == 0) {
        for (unsigned c = 1; c < 256; ++c) {
          if (named_classes[i].contains(static_cast<unsigned char>(c))) {
            atom.add_to_class(static_cast<unsigned char>(c));
          }
        }
        return true;
      }
    }
    return false;
  }

  enum BracketResult {
    BRACKET_OK,
    BRACKET_UNCLOSED,
    BRACKET_INVALID
  };

  enum ElementResult {
    NOT_ELEMENT,
    ELEMENT_CHARACTER,
    ELEMENT_EQUIVALENCE,
    ELEMENT_CLASS,
    ELEMENT_INVALID
  };

  // Parse [:name:], [.c.] or [=c=] at p, as glibc does in the C locale.  At
  // the end of a range, only [.c.] is recognized.
  ElementResult parse_bracket_element(const char*& p, bool range_end, unsigned char& c,
                                      const char*& name, size_t& length)
  {
    if (p[0] != '[') {
      return NOT_ELEMENT;
    }
    const char delim = p[1];
    if (delim == ':' && !range_end) {
      // glibc only allows 'a' up to 'y' in a class name
      const char* end = p + 2;
      while (*end >= 'a' && *end < 'z') {
        ++end;
      }
      if (end[0] != ':' || end[1] != ']') {
        return NOT_ELEMENT;
      }
      name = p + 2;
      length = static_cast<size_t>(end - name);
      p = end + 2;
      return ELEMENT_CLASS;
    }
    if (delim == '=' && !range_end) {
      if (p[2] && p[3] == '=' && p[4] == ']') {
        c = static_cast<unsigned char>(p[2]);
        p += 5;
        return ELEMENT_EQUIVALENCE;
      }
      return NOT_ELEMENT;
    }
    if (delim == '.') {
      if (p[2] && p[3] == '.' && p[4] == ']') {
        c = static_cast<unsigned char>(p[2]);
        p += 5;
        return ELEMENT_CHARACTER;
      }
      return ELEMENT_INVALID;
    }
    return NOT_ELEMENT;
  }

  // Remembers where scans for a closing ']' reached the end of the pattern, so
  // that many unclosed '[' don't make parsing quadratic.  A scan's result from
  // a position after its first element only depends on that position.
  class UnclosedScans {
  public:
    explicit UnclosedScans(const char* pattern)
      : pattern_(pattern)
    {}

    void start()
    {
      visited_.clear();
    }

    // Returns false if a scan from q already reached the end of the pattern
    bool visit(const char* q)
    {
      const size_t i = static_cast<size_t>(q - pattern_);
      if (i < unclosed_.size() && unclosed_[i]) {
        return false;
      }
      visited_.push_back(i);
      return true;
    }

    BracketResult unclosed()
    {
      for (size_t i = 0; i < visited_.size(); ++i) {
        if (unclosed_.size() <= visited_[i]) {
          unclosed_.resize(visited_[i] + 1, 0);
        }
        unclosed_[visited_[i]] = 1;
      }
      visited_.clear();
      return BRACKET_UNCLOSED;
    }

  private:
    const char* const pattern_;
    OPENDDS_VECTOR(size_t) visited_;
    OPENDDS_VECTOR(char) unclosed_;
  };

  // Parse a range end, or a single character, at p
  bool parse_bracket_character(const char*& p, bool escape, unsigned char& c)
  {
    if (escape && *p == '\\') {
      if (!p[1]) {
        return false;
      }
      c = static_cast<unsigned char>(p[1]);
      p += 2;
    } else {
      c = static_cast<unsigned char>(*p++);
    }
    return true;
  }

  // Parse the bracket expression starting at the '[' at p.  On success, p is
  // left at the closing ']'.
  BracketResult parse_bracket(const char*& p, bool escape, WildcardAtom& atom, UnclosedScans& scans)
  {
    scans.start();
    const char* q = p + 1;
    bool negate = false;
    if (*q == '!' || *q == '^') {
      negate = true;
      ++q;
    }
    for (bool first = true; ; first = false) {
      if (!*q) {
        return scans.unclosed();
      }
      if (!first) {
        if (*q == ']') {
          break;
        }
        if (!scans.visit(q)) {
          return scans.unclosed();
        }
      }

      unsigned char low = 0;
      const char* name;
      size_t length;
      switch (parse_bracket_element(q, false, low, name, length)) {
      case ELEMENT_CLASS:
        if (!add_named_class(atom, name, length)) {
          return BRACKET_INVALID;
        }
        continue;
      case ELEMENT_EQUIVALENCE:
        // Can't start a range
        atom.add_to_class(low);
        continue;
      case ELEMENT_INVALID:
        return BRACKET_INVALID;
      case ELEMENT_CHARACTER:
        break;
      case NOT_ELEMENT:
        if (!parse_bracket_character(q, escape, low)) {
          return scans.unclosed();
        }
        break;
      }

      if (*q != '-' || !q[1] || q[1] == ']') {
        atom.add_to_class(low);
        continue;
      }

      const char* r = q + 1;
      unsigned char high = 0;
      switch (parse_bracket_element(r, true, high, name, length)) {
      case ELEMENT_INVALID:
        return BRACKET_INVALID;
      case ELEMENT_CHARACTER:
        break;
      default:
        if (!parse_bracket_character(r, escape, high)) {
          return scans.unclosed();
        }
        break;
      }
      q = r;
      // A reversed range is empty
      for (unsigned c = low; c <= high; ++c) {
        atom.add_to_class(static_cast<unsigned char>(c));
      }
    }

    p = q;
    if (negate) {
      atom.negate_class();
    }
    return BRACKET_OK;
  }
}

WildcardPattern::WildcardPattern(const char* pattern, Syntax syntax, bool char_classes)
  : is_pattern_(false)
  , has_char_class_(false)
{
  const bool like = syntax == LIKE;
  const char any_sequence = like ? '%' : '*';
  const char any_character = like ? '_' : '?';
  // Something that never matches, for a trailing '\' or an invalid class
  const WildcardAtom never(WildcardAtom::CHARACTER_CLASS);
  UnclosedScans scans(pattern);

  for (const char* p = pattern; p && *p; ++p) {
    if (*p == any_sequence) {
      is_pattern_ = true;
      if (atoms_.empty() || atoms_.back().kind() != WildcardAtom::ANY_SEQUENCE) {
        atoms_.push_back(WildcardAtom(WildcardAtom::ANY_SEQUENCE));
      }
    } else if (*p == any_character) {
      is_pattern_ = true;
      atoms_.push_back(WildcardAtom(WildcardAtom::ANY_CHARACTER));
    } else if (*p == '[' && char_classes) {
      WildcardAtom atom(WildcardAtom::CHARACTER_CLASS);
      const char* q = p;
      const BracketResult result = parse_bracket(q, !like, atom, scans);
      if (result == BRACKET_UNCLOSED) {
        atoms_.push_back(WildcardAtom('['));
        continue;
      }
      is_pattern_ = has_char_class_ = true;
      if (result == BRACKET_INVALID) {
        atoms_.push_back(never);
        return;
      }
      atoms_.push_back(atom);
      p = q;
    } else if (*p == '\\' && !like) {
      if (!p[1]) {
        atoms_.push_back(never);
        return;
      }
      atoms_.push_back(WildcardAtom(*++p));
    } else {
      atoms_.push_back(WildcardAtom(*p));
    }
  }
}

bool WildcardPattern::matches(const char* str) const
{
  if (!str) {
    return false;
  }
  // When an atom doesn't match, go back to the last '*' and let it match one
  // more character
  const size_t count = atoms_.size();
  size_t atom = 0;
  const char* s = str;
  size_t star_atom = 0;
  const char* star_s = 0;
  while (*s) {
    if (atom < count && atoms_[atom].kind() == WildcardAtom::ANY_SEQUENCE) {
      star_atom = ++atom;
      star_s = s;
    } else if (atom < count && atoms_[atom].matches(*s)) {
      ++atom;
      ++s;
    } else if (star_s) {
      atom = star_atom;
      s = ++star_s;
    } else {
      return false;
    }
  }
  while (atom < count && atoms_[atom].kind() == WildcardAtom::ANY_SEQUENCE) {
    ++atom;
  }
  return atom == count;
}

}
}

OPENDDS_END_VERSIONED_NAMESPACE_DECL
