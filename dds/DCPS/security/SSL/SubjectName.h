/*
 * Distributed under the OpenDDS License.
 * See: http://www.OpenDDS.org/license.html
 */

#ifndef OPENDDS_DCPS_SECURITY_SSL_SUBJECTNAME_H
#define OPENDDS_DCPS_SECURITY_SSL_SUBJECTNAME_H

#include <dds/Versioned_Namespace.h>
#include <dds/DCPS/security/OpenDDS_Security_Export.h>

#include <string>
#include <vector>
#include <map>
#include <algorithm>

OPENDDS_BEGIN_VERSIONED_NAMESPACE_DECL

namespace OpenDDS {
namespace Security {
namespace SSL {

/**
 * A parser for subject names, as described in DDS Security 1.2 10.4.1.5.3.1.
 *
 * Accepts the comma-separated form ("CN=a, O=b") and the slash-separated form
 * ("/O=b/CN=a"). A ',', '/' or '+' only separates attributes when the text after it,
 * up to the next '=', is an attribute name, so values can contain these characters.
 * RFC 4514 escapes ("\,", "\2C") and values in double quotes are also accepted.
 */
class OpenDDS_Security_Export Parser {
public:
  typedef std::map<std::string, std::string> RelativeDistinguishedName;
  typedef std::vector<RelativeDistinguishedName> RDNVec;

  Parser(std::string in) : in_(in), pos_(0), separator_(',') {}

  // Parse and store the result to the provided vector.
  bool parse(RDNVec& store);
  void reset(std::string in);

private:
  bool attribute_type(std::string& at);
  bool attribute_value(std::string& av, char& separator);
  bool attribute_starts_at(std::string::size_type pos) const;
  static bool valid_attribute_type(const std::string& at);
  static bool unescape(const std::string& in, std::string& out);

  std::string in_;

  // Current position in the input string.
  std::string::size_type pos_;

  // ',' or '/', the separator between relative distinguished names.
  char separator_;
};

class Certificate;

class OpenDDS_Security_Export SubjectName {
private:
  friend class Certificate;

  typedef std::map<std::string, std::string> AttrInRDN;
  typedef std::vector<AttrInRDN> AttrVec;

public:
  SubjectName();
  explicit SubjectName(const char*, bool permissive = false);
  explicit SubjectName(const std::string&, bool permissive = false);

  /**
    * @return int 0 on success; 1 on failure. permissive is ignored.
    */
  int parse(const char*, bool permissive = false);

  /**
    * @return int 0 on success; 1 on failure.
    */
  int parse(const std::string&, bool permissive = false);

  /// Subject names are equal if they have the same RDNs in the same or reversed order.
  /// The attributes within an RDN can be in any order.
  bool operator==(const SubjectName&) const;
  bool operator!=(const SubjectName&) const;

  /// Whether the RDNs are in the same order, not just the same or reversed order.
  bool same_order(const SubjectName& rhs) const { return attr_vec_ == rhs.attr_vec_; }

  typedef AttrVec::const_iterator const_iterator;
  const_iterator begin() const { return attr_vec_.begin(); }
  const_iterator end() const { return attr_vec_.end(); }

  // Return iterator to the map that contains this key.
  const_iterator find(const std::string& key) const;

private:
  AttrVec attr_vec_;
};

}  // namespace SSL
}  // namespace Security
}  // namespace OpenDDS

OPENDDS_END_VERSIONED_NAMESPACE_DECL

#endif
