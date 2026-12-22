#include "SubjectName.h"

OPENDDS_BEGIN_VERSIONED_NAMESPACE_DECL

namespace OpenDDS {
namespace Security {
namespace SSL {

  SubjectName::SubjectName() {}

  SubjectName::SubjectName(const std::string& in, bool permissive)
  {
    parse(in, permissive);
  }

  SubjectName::SubjectName(const char* in, bool permissive)
  {
    parse(in, permissive);
  }

  int SubjectName::parse(const std::string& in, bool permissive)
  {
    return parse(in.c_str(), permissive);
  }

  int SubjectName::parse(const char* in, bool /*permissive*/)
  {
    attr_vec_.clear();
    if (!in) {
      return 1;
    }

    Parser parser(in);
    if (!parser.parse(attr_vec_)) {
      attr_vec_.clear();
      return 1;
    }
    return attr_vec_.empty() ? 1 : 0;
  }

  bool SubjectName::operator==(const SubjectName& rhs) const
  {
    return attr_vec_ == rhs.attr_vec_
      || (attr_vec_.size() == rhs.attr_vec_.size()
          && std::equal(attr_vec_.begin(), attr_vec_.end(), rhs.attr_vec_.rbegin()));
  }

  bool SubjectName::operator!=(const SubjectName& rhs) const
  {
    return !(*this == rhs);
  }

  SubjectName::const_iterator SubjectName::find(const std::string& key) const
  {
    for (const_iterator it = begin(); it != end(); ++it) {
      if (it->find(key) != it->end()) {
        return it;
      }
    }
    return end();
  }

  namespace {
    const char* const spaces = " \t\r\n";

    bool is_alpha(char c)
    {
      return ('A' <= c && c <= 'Z') || ('a' <= c && c <= 'z');
    }

    bool is_digit(char c)
    {
      return '0' <= c && c <= '9';
    }

    int hex_value(char c)
    {
      if (is_digit(c)) {
        return c - '0';
      }
      if ('a' <= c && c <= 'f') {
        return c - 'a' + 10;
      }
      if ('A' <= c && c <= 'F') {
        return c - 'A' + 10;
      }
      return -1;
    }

    bool is_space(char c)
    {
      return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    }

    bool is_name_char(char c)
    {
      return is_alpha(c) || is_digit(c) || c == '.' || c == '-' || c == '_';
    }

    // OpenSSL truncates longer numeric OIDs when it prints a name
    const std::string::size_type max_oid_length = 78;

    std::string trim(const std::string& s)
    {
      const std::string::size_type start = s.find_first_not_of(spaces);
      if (start == std::string::npos) {
        return std::string();
      }
      return s.substr(start, s.find_last_not_of(spaces) - start + 1);
    }
  }

  void Parser::reset(std::string in)
  {
    in_ = in;
    pos_ = 0;
    separator_ = ',';
  }

  bool Parser::parse(RDNVec& store)
  {
    pos_ = in_.find_first_not_of(spaces);
    if (pos_ == std::string::npos) {
      return true;
    }
    separator_ = ',';
    if (in_[pos_] == '/') {
      separator_ = '/';
      ++pos_;
      if (in_.find_first_not_of(spaces, pos_) == std::string::npos) {
        return true;
      }
    }

    RelativeDistinguishedName rdn;
    while (true) {
      std::string at, av;
      char separator = 0;
      if (!attribute_type(at) || !attribute_value(av, separator)) {
        return false;
      }
      // A repeated attribute in one multi-valued RDN can't be represented, so don't accept it
      if (!rdn.insert(std::make_pair(at, av)).second) {
        return false;
      }
      if (separator != '+') {
        store.push_back(rdn);
        rdn.clear();
      }
      if (!separator) {
        return true;
      }
    }
  }

  bool Parser::valid_attribute_type(const std::string& at)
  {
    // DDS Security 1.2 allows letters, digits and '.', starting with a letter.
    // '-' and '_' are also accepted, and so are numeric OIDs like 2.5.4.3,
    // which OpenSSL uses for attributes it has no name for.
    if (at.empty()) {
      return false;
    }
    if (is_digit(at[0])) {
      for (std::string::size_type i = 0; i < at.size(); ++i) {
        if (at[i] == '.' ? i + 1 == at.size() || !is_digit(at[i + 1]) : !is_digit(at[i])) {
          return false;
        }
      }
      return true;
    }
    if (!is_alpha(at[0])) {
      return false;
    }
    for (std::string::size_type i = 1; i < at.size(); ++i) {
      if (!is_name_char(at[i])) {
        return false;
      }
    }
    return true;
  }

  bool Parser::attribute_starts_at(std::string::size_type pos) const
  {
    // Whether an attribute name and '=' are at pos, scanning only as far as the name could go
    while (pos < in_.size() && is_space(in_[pos])) {
      ++pos;
    }
    const std::string::size_type name_start = pos;
    while (pos < in_.size() && is_name_char(in_[pos])) {
      ++pos;
    }
    const std::string::size_type name_end = pos;
    while (pos < in_.size() && is_space(in_[pos])) {
      ++pos;
    }
    if (pos >= in_.size() || in_[pos] != '=') {
      return false;
    }
    // An empty name or one made of digits and dots also counts, so a truncated OID makes the parse fail
    const std::string name = in_.substr(name_start, name_end - name_start);
    return name.find_first_not_of("0123456789.") == std::string::npos || valid_attribute_type(name);
  }

  bool Parser::attribute_type(std::string& at)
  {
    const std::string::size_type equal_pos = in_.find('=', pos_);
    if (equal_pos == std::string::npos) {
      return false;
    }
    at = trim(in_.substr(pos_, equal_pos - pos_));
    pos_ = equal_pos + 1;
    return valid_attribute_type(at) && (!is_digit(at[0]) || at.size() <= max_oid_length);
  }

  bool Parser::attribute_value(std::string& av, char& separator)
  {
    separator = 0;
    const std::string::size_type start = in_.find_first_not_of(spaces, pos_);
    std::string raw;

    if (start != std::string::npos && in_[start] == '"') {
      // A quoted value, as OpenSSL's one-line format writes values with special characters
      std::string::size_type i = start + 1;
      for (; i < in_.size() && in_[i] != '"'; ++i) {
        if (in_[i] == '\\') {
          ++i;
        }
      }
      if (i >= in_.size()) {
        return false;
      }
      raw = in_.substr(start + 1, i - start - 1);
      pos_ = in_.find_first_not_of(spaces, i + 1);
      if (pos_ != std::string::npos) {
        const char c = in_[pos_];
        if ((c != separator_ && c != '+') || !attribute_starts_at(pos_ + 1)) {
          return false;
        }
        separator = c;
        ++pos_;
      }
    } else {
      std::string::size_type i = pos_;
      for (; i < in_.size(); ++i) {
        const char c = in_[i];
        if (c == '\\') {
          ++i;
        } else if ((c == separator_ || c == '+') && attribute_starts_at(i + 1)) {
          separator = c;
          break;
        }
      }
      if (i > in_.size()) {
        return false; // Trailing backslash
      }
      raw = in_.substr(pos_, i - pos_);
      pos_ = separator ? i + 1 : in_.size();

      // Leading and trailing whitespace isn't part of the value unless it's escaped.
      const std::string::size_type first = raw.find_first_not_of(spaces);
      if (first == std::string::npos) {
        return false;
      }
      std::string::size_type last = raw.find_last_not_of(spaces);
      if (last + 1 < raw.size() && raw[last] == '\\') {
        std::string::size_type backslashes = 0;
        for (std::string::size_type j = last + 1; j-- > first && raw[j] == '\\';) {
          ++backslashes;
        }
        if (backslashes % 2) {
          ++last;
        }
      }
      raw = raw.substr(first, last - first + 1);
      // An unescaped leading '#' is a hex-encoded value, which OpenSSL also prints for non-string values
      if (raw[0] == '#') {
        return false;
      }
    }

    return unescape(raw, av) && !av.empty();
  }

  bool Parser::unescape(const std::string& in, std::string& out)
  {
    out.clear();
    for (std::string::size_type i = 0; i < in.size(); ++i) {
      if (in[i] != '\\') {
        out += in[i];
        continue;
      }
      if (++i == in.size()) {
        return false;
      }
      const int high = hex_value(in[i]);
      const int low = i + 1 < in.size() ? hex_value(in[i + 1]) : -1;
      if (high >= 0 && low >= 0) {
        out += static_cast<char>(high * 16 + low);
        ++i;
      } else if (is_alpha(in[i]) || is_digit(in[i])) {
        return false;
      } else {
        out += in[i];
      }
    }
    return true;
  }

}  // namespace SSL
}  // namespace Security
}  // namespace OpenDDS

OPENDDS_END_VERSIONED_NAMESPACE_DECL
