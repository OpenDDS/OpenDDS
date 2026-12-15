#include "Name.h"

#include <cstring>
#include <ostream>

namespace RtpsRelay {

static bool may_be_pattern(const std::string& name)
{
  // Only '*', '?' and '[' can make a name a pattern
  for (const char c : name) {
    if (c == '*' || c == '?' || c == '[') {
      return true;
    }
  }
  return false;
}

Name::Name(const std::string& name)
{
  if (may_be_pattern(name)) {
    OpenDDS::DCPS::WildcardPattern pattern(name.c_str());
    if (pattern.is_pattern()) {
      pattern.swap_atoms(atoms_);
      is_pattern_ = true;
      return;
    }
  }
  // Like DCPS::PartitionName, a name that isn't a pattern is used as is
  atoms_.reserve(name.size());
  for (const char* p = name.c_str(); *p; ++p) {
    atoms_.push_back(Atom(*p));
  }
}

static void output_character(std::ostream& out, char c, const char* special)
{
  if (std::strchr(special, c)) {
    out << '\\';
  }
  out << c;
}

std::ostream& operator<<(std::ostream& out, const Atom& atom)
{
  switch (atom.kind()) {
  case Atom::CHARACTER:
    output_character(out, atom.character(), "[]!\\?*");
    break;
  case Atom::CHARACTER_CLASS:
    {
      // Write a class with more than half of the characters negated
      const bool negated = atom.class_size() > 128;
      out << (negated ? "[!" : "[");
      for (unsigned c = 1; c < 256; ++c) {
        if (atom.in_class(static_cast<unsigned char>(c)) != negated) {
          output_character(out, static_cast<char>(c), "[]!^-\\");
        }
      }
      out << ']';
    }
    break;
  case Atom::ANY_CHARACTER:
    out << '?';
    break;
  case Atom::ANY_SEQUENCE:
    out << '*';
    break;
  }

  return out;
}

std::ostream& operator<<(std::ostream& out, const Name& name) {
  for (const auto& atom : name) {
    out << atom;
  }
  return out;
}

}
