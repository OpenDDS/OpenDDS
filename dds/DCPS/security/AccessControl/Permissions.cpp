/*
 * Distributed under the OpenDDS License.
 * See: http://www.OpenDDS.org/license.html
 */

#include "Permissions.h"

#include "XmlUtils.h"

#include <dds/DCPS/debug.h>

#include <dds/DCPS/security/AccessControlBuiltInImpl.h>
#include <dds/DCPS/DCPS_Utils.h>
#include <dds/DCPS/WildcardPattern.h>

#include <cstring>

OPENDDS_BEGIN_VERSIONED_NAMESPACE_DECL

namespace OpenDDS {
namespace Security {

using OpenDDS::DCPS::security_debug;

int Permissions::load(const SSL::SignedDocument& doc)
{
  using XML::XStr;
  using namespace XmlUtils;

  const std::string& xml = doc.content();
  ParserPtr parser;
  if (!get_parser(parser, doc.filename(), xml)) {
    if (security_debug.access_error) {
      ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: {access_error} Permissions::load: "
        "get_parser failed\n"));
    }
    return -1;
  }

  // Find the validity rules
  const xercesc::DOMNodeList* const grantRules =
    parser->getDocument()->getElementsByTagName(XStr(ACE_TEXT("grant")));

  for (XMLSize_t r = 0, r_len = grantRules->getLength(); r < r_len; ++r) {
    Grant_rch grant = DCPS::make_rch<Grant>();
    const xercesc::DOMNode* const grantRule = grantRules->item(r);

    // Pull out the grant name for this grant
    xercesc::DOMNamedNodeMap* rattrs = grantRule->getAttributes();
    grant->name = to_string(rattrs->item(0));

    // Pull out subject name, validity, and default
    const xercesc::DOMNodeList* grantNodes = grantRule->getChildNodes();

    bool valid_subject = false, valid_default = false;
    for (XMLSize_t gn = 0, gn_len = grantNodes->getLength(); gn < gn_len; ++gn) {

      const xercesc::DOMNode* grantNode = grantNodes->item(gn);

      const XStr g_tag(grantNode->getNodeName());

      if (g_tag == XStr(ACE_TEXT("subject_name"))) {
        valid_subject = grant->subject.parse(to_string(grantNode)) == 0;

      } else if (g_tag == XStr(ACE_TEXT("validity"))) {
        const xercesc::DOMNodeList* validityNodes = grantNode->getChildNodes();
        for (XMLSize_t vn = 0, vn_len = validityNodes->getLength(); vn < vn_len; ++vn) {
          const xercesc::DOMNode* validityNode = validityNodes->item(vn);
          const XStr v_tag(validityNode->getNodeName());
          if (v_tag == XStr(ACE_TEXT("not_before"))) {
            if (!parse_time(validityNode->getTextContent(), grant->validity.not_before)) {
              if (security_debug.access_error) {
                ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: {access_error} Permissions::load: "
                  "invalid datetime in not_before\n"));
              }
              return -1;
            }
          } else if (v_tag == XStr(ACE_TEXT("not_after"))) {
            if (!parse_time(validityNode->getTextContent(), grant->validity.not_after)) {
              if (security_debug.access_error) {
                ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: {access_error} Permissions::load: "
                  "invalid datetime in not_after\n"));
              }
              return -1;
            }
          }
        }

      } else if (g_tag == XStr(ACE_TEXT("default"))) {
        const std::string def = to_string(grantNode);
        valid_default = true;
        if (def == "ALLOW") {
          grant->default_permission = ALLOW;
        } else if (def == "DENY") {
          grant->default_permission = DENY;
        } else {
          if (security_debug.access_error) {
            ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: {access_error} Permissions::load: "
              "<default> must be ALLOW or DENY\n"));
          }
          return -1;
        }
      }
    }

    if (!valid_default) {
      if (security_debug.access_error) {
        ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: {access_error} Permissions::load: "
          "<default> is required\n"));
      }
      return -1;
    }

    // Pull out allow/deny rules
    const xercesc::DOMNodeList* adGrantNodes = grantRule->getChildNodes();

    for (XMLSize_t gn = 0, gn_len = adGrantNodes->getLength(); gn < gn_len; ++gn) {

      const xercesc::DOMNode* adGrantNode = adGrantNodes->item(gn);

      const XStr g_tag(adGrantNode->getNodeName());

      if (g_tag == XStr(ACE_TEXT("allow_rule")) || g_tag == XStr(ACE_TEXT("deny_rule"))) {
        Rule rule;

        rule.ad_type = (g_tag == XStr(ACE_TEXT("allow_rule"))) ? ALLOW : DENY;

        const xercesc::DOMNodeList* adNodeChildren = adGrantNode->getChildNodes();

        for (XMLSize_t anc = 0, anc_len = adNodeChildren->getLength(); anc < anc_len; ++anc) {
          const xercesc::DOMNode* const adNodeChild = adNodeChildren->item(anc);
          const XStr anc_tag(adNodeChild->getNodeName());
          if (anc_tag == XStr(ACE_TEXT("domains"))) {
            if (!parse_domain_id_set(adNodeChild, rule.domains)) {
              if (security_debug.access_error) {
                ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: {access_error} Permissions::load: "
                  "failed to parse domain set\n"));
              }
              return -1;
            }

          } else if (anc_tag == XStr(ACE_TEXT("publish")) || anc_tag == XStr(ACE_TEXT("subscribe"))) {
            Action action;

            action.ps_type = (anc_tag == XStr(ACE_TEXT("publish"))) ? PUBLISH : SUBSCRIBE;
            const xercesc::DOMNodeList* topicListNodes = adNodeChild->getChildNodes();

            for (XMLSize_t tln = 0, tln_len = topicListNodes->getLength(); tln < tln_len; ++tln) {

              const xercesc::DOMNode* topicListNode = topicListNodes->item(tln);

              if (XStr(ACE_TEXT("topics")) == XStr(topicListNode->getNodeName())) {
                const xercesc::DOMNodeList* topicNodes = topicListNode->getChildNodes();

                for (XMLSize_t tn = 0, tn_len = topicNodes->getLength(); tn < tn_len; ++tn) {

                  const xercesc::DOMNode* topicNode = topicNodes->item(tn);

                  if (XStr(ACE_TEXT("topic")) == XStr(topicNode->getNodeName())) {
                    action.topics.push_back(to_string(topicNode));
                  }
                }

              } else if (XStr(ACE_TEXT("partitions")) == XStr(topicListNode->getNodeName())) {
                const xercesc::DOMNodeList* partitionNodes = topicListNode->getChildNodes();

                for (XMLSize_t pn = 0, pn_len = partitionNodes->getLength(); pn < pn_len; ++pn) {

                  const xercesc::DOMNode* partitionNode = partitionNodes->item(pn);

                  if (XStr(ACE_TEXT("partition")) == XStr(partitionNode->getNodeName())) {
                    action.partitions.push_back(to_string(partitionNode));
                  }
                }
              } else if (XStr(ACE_TEXT("validity")) == XStr(topicListNode->getNodeName())) {
                const xercesc::DOMNodeList* validityNodes = topicListNode->getChildNodes();
                for (XMLSize_t vn = 0, vn_len = validityNodes->getLength(); vn < vn_len; ++vn) {
                  const xercesc::DOMNode* validityNode = validityNodes->item(vn);
                  const XStr v_tag(validityNode->getNodeName());
                  if (v_tag == XStr(ACE_TEXT("not_before"))) {
                    if (!parse_time(validityNode->getTextContent(), action.validity.not_before)) {
                      if (security_debug.access_error) {
                        ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: {access_error} Permissions::load: "
                                   "invalid datetime in not_before\n"));
                      }
                      return -1;
                    }
                  } else if (v_tag == XStr(ACE_TEXT("not_after"))) {
                    if (!parse_time(validityNode->getTextContent(), action.validity.not_after)) {
                      if (security_debug.access_error) {
                        ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: {access_error} Permissions::load: "
                                   "invalid datetime in not_after\n"));
                      }
                      return -1;
                    }
                  }
                }
              }
            }

            rule.actions.push_back(action);
          }
        }

        grant->rules.push_back(rule);
      }
    }

    if (!valid_subject) {
      if (security_debug.access_warn) {
        ACE_DEBUG((LM_WARNING, ACE_TEXT("(%P|%t) WARNING: {access_warn} Permissions::load: ")
          ACE_TEXT("Unable to parse subject name, ignoring grant.\n")));
      }
    } else if (const Grant_rch dup = find_grant_unfiltered(grant->subject)) {
      // A subject name and its reverse could be two certificates, so neither gets a grant
      if (!dup->subject.same_order(grant->subject)) {
        if (find_grant(grant->subject).is_nil()) {
          continue;
        }
        if (DCPS::log_level >= DCPS::LogLevel::Warning || security_debug.access_warn) {
          ACE_ERROR((LM_WARNING, ACE_TEXT("(%P|%t) WARNING: Permissions::load: ")
            ACE_TEXT("grants %C and %C have the same subject name in reverse order, so neither is used\n"),
            dup->name.c_str(), grant->name.c_str()));
        }
        ambiguous_subjects_.push_back(grant->subject);
      } else if (security_debug.access_warn) {
        ACE_DEBUG((LM_WARNING, ACE_TEXT("(%P|%t) WARNING: {access_warn} Permissions::load: ")
          ACE_TEXT("Ignoring grant with duplicate subject name.\n")));
      }
    } else {
      grants_.push_back(grant);
    }
  } // grant_rules

  return 0;
}

bool Permissions::has_grant(const SSL::SubjectName& name) const
{
  return !find_grant(name).is_nil();
}

Permissions::Grant_rch Permissions::find_grant(const SSL::SubjectName& name) const
{
  for (std::vector<SSL::SubjectName>::const_iterator it = ambiguous_subjects_.begin();
       it != ambiguous_subjects_.end(); ++it) {
    if (name == *it) {
      return Grant_rch();
    }
  }
  return find_grant_unfiltered(name);
}

Permissions::Grant_rch Permissions::find_grant_unfiltered(const SSL::SubjectName& name) const
{
  for (Grants::const_iterator it = grants_.begin(); it != grants_.end(); ++it) {
    if (name == (*it)->subject) {
      return *it;
    }
  }
  return Grant_rch();
}

namespace {
  typedef std::vector<std::string>::const_iterator vsiter_t;

  using DCPS::WildcardAtom;
  using DCPS::WildcardPattern;

  // The characters other than '\0' that an atom can match
  struct CharSet {
    ACE_UINT64 bits[4];
  };

  CharSet char_set(const WildcardAtom& atom)
  {
    CharSet set = {{0, 0, 0, 0}};
    switch (atom.kind()) {
    case WildcardAtom::CHARACTER: {
      const unsigned char c = static_cast<unsigned char>(atom.character());
      set.bits[c >> 6] = ACE_UINT64(1) << (c & 63);
      break;
    }
    case WildcardAtom::CHARACTER_CLASS:
      for (unsigned c = 1; c < 256; ++c) {
        if (atom.in_class(static_cast<unsigned char>(c))) {
          set.bits[c >> 6] |= ACE_UINT64(1) << (c & 63);
        }
      }
      break;
    default:
      set.bits[0] = set.bits[1] = set.bits[2] = set.bits[3] = ~ACE_UINT64(0);
      set.bits[0] &= ~ACE_UINT64(1);
      break;
    }
    return set;
  }

  // A pattern parsed as DCPS partition matching parses it
  struct Glob {
    explicit Glob(const char* pattern)
    {
      WildcardPattern(pattern).swap_atoms(atoms);
      sets.reserve(atoms.size());
      for (size_t i = 0; i < atoms.size(); ++i) {
        sets.push_back(char_set(atoms[i]));
      }
    }

    WildcardPattern::Atoms atoms;
    std::vector<CharSet> sets;
  };

  bool sets_overlap(const CharSet& a, const CharSet& b)
  {
    return (a.bits[0] & b.bits[0]) || (a.bits[1] & b.bits[1]) ||
      (a.bits[2] & b.bits[2]) || (a.bits[3] & b.bits[3]);
  }

  bool is_star(const WildcardPattern::Atoms& atoms, size_t i)
  {
    return i < atoms.size() && atoms[i].kind() == WildcardAtom::ANY_SEQUENCE;
  }

  void visit_state(std::vector<bool>& seen, std::vector<size_t>& todo, size_t state)
  {
    if (!seen[state]) {
      seen[state] = true;
      todo.push_back(state);
    }
  }

  // True if some string matches both patterns
  bool globs_overlap(const Glob& a, const Glob& b)
  {
    const WildcardPattern::Atoms& x = a.atoms;
    const WildcardPattern::Atoms& y = b.atoms;
    const size_t width = y.size() + 1;
    std::vector<bool> seen((x.size() + 1) * width);
    std::vector<size_t> todo;
    visit_state(seen, todo, 0);
    while (!todo.empty()) {
      const size_t i = todo.back() / width, j = todo.back() % width;
      todo.pop_back();
      if (i == x.size() && j == y.size()) {
        return true;
      }
      const bool x_star = is_star(x, i), y_star = is_star(y, j);
      if (x_star) {
        visit_state(seen, todo, (i + 1) * width + j);
      }
      if (y_star) {
        visit_state(seen, todo, i * width + j + 1);
      }
      // Both consume one character; '*' stays in place.
      if (i < x.size() && j < y.size() && sets_overlap(a.sets[i], b.sets[j])) {
        visit_state(seen, todo, (x_star ? i : i + 1) * width + (y_star ? j : j + 1));
      }
    }
    return false;
  }

  // True if every string matching pattern also matches allowed: they are identical,
  // or allowed is a prefix without special characters followed by one or more '*'.
  bool glob_covers(const std::string& allowed, const char* pattern)
  {
    if (allowed == pattern) {
      return true;
    }
    const size_t last = allowed.find_last_not_of('*');
    const size_t len = last == std::string::npos ? 0 : last + 1;
    if (len == allowed.size()) {
      return false;
    }
    return allowed.find_first_of("\\*?[") == len && std::strncmp(allowed.c_str(), pattern, len) == 0;
  }
}

bool Permissions::Action::topic_matches(const char* topic) const
{
  for (vsiter_t it = topics.begin(); it != topics.end(); ++it) {
    if (AccessControlBuiltInImpl::pattern_match(topic, it->c_str())) {
      return true;
    }
  }
  return false;
}

bool Permissions::Action::partitions_match(const DDS::StringSeq& entity_partitions, AllowDeny_t allow_or_deny) const
{
  const unsigned int n_entity_names = entity_partitions.length();
  if (partitions.empty() && allow_or_deny == DENY) {
    // DDS-Security v1.1 9.4.1.3.2.3.2.4
    // If there is no <partitions> section ... the deny action would
    // apply independent of the partition associated with the DDS Endpoint
    return true;
  }

  // An allow rule without <partitions> allows only the "" partition (DDS-Security v1.1 9.4.1.3.2.3.1.4),
  // and an empty entity partition list means [""] (DDS v1.4 2.2.3).
  const unsigned int n_names = n_entity_names ? n_entity_names : 1;
  for (unsigned int i = 0; i < n_names; ++i) {
    const char* const name = n_entity_names ? entity_partitions[i].in() : "";
    // DCPS matching expands a wildcard name, so allow it only if one pattern covers it
    // and deny it if it could overlap any pattern.
    const bool wildcard = DCPS::is_wildcard(name);
    const Glob name_glob(wildcard && allow_or_deny == DENY ? name : "");
    bool found = partitions.empty() && !*name;
    for (vsiter_t perm_it = partitions.begin(); !found && perm_it != partitions.end(); ++perm_it) {
      const char* const perm = perm_it->c_str();
      if (!wildcard) {
        found = AccessControlBuiltInImpl::pattern_match(name, perm);
      } else if (allow_or_deny == ALLOW) {
        found = glob_covers(*perm_it, name);
      } else {
        found = AccessControlBuiltInImpl::pattern_match(name, perm) || globs_overlap(name_glob, Glob(perm));
      }
    }
    if (allow_or_deny == ALLOW && !found) {
      // DDS-Security v1.1 9.4.1.3.2.3.1.4
      // In order for an action to meet the allowed partitions condition that appears
      // within an allow rule, the set of the Partitions associated with the DDS entity
      // ... must be contained in the set of partitions defined by the allowed partitions
      // condition section.
      return false; // i'th QoS partition name is not matched by any <partition> in Permissions
    }
    if (allow_or_deny == DENY && found) {
      // DDS-Security v1.1 9.4.1.3.2.3.2.4
      // In order for an action to be denied it must meet the denied partitions condition.
      // For this to happen one [or] more of the partition names associated with the DDS Entity
      // ... must match one [of] the partitions ... listed in the partitions condition section.
      return true; // i'th QoS partition name matches some <partition> in Permissions
    }
  }

  return allow_or_deny == ALLOW;
}

bool Permissions::Action::valid(time_t now_utc) const
{
  if (validity.not_before != 0 && now_utc < validity.not_before) {
    return false;
  }

  if (validity.not_after != 0 && now_utc > validity.not_after) {
    return false;
  }

  return true;
}

}
}

OPENDDS_END_VERSIONED_NAMESPACE_DECL
