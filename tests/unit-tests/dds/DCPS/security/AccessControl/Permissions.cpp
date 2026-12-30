#include <dds/OpenDDSConfigWrapper.h>

#if OPENDDS_CONFIG_SECURITY

#include <dds/DCPS/security/AccessControl/Permissions.h>
#include <dds/DCPS/debug.h>

#include "util.h"

#include <ace/OS_NS_unistd.h>

#include <gtest/gtest.h>

#include <fstream>
#include <string>

using namespace OpenDDS::Security;

TEST(dds_DCPS_security_AccessControl_Permissions, Permissions_Validity_t_ctor)
{
  {
    Permissions::Validity_t v;
    EXPECT_EQ(v.not_before, 0);
    EXPECT_EQ(v.not_after, 0);
  }
  {
    Permissions::Validity_t v(1,2);
    EXPECT_EQ(v.not_before, 1);
    EXPECT_EQ(v.not_after, 2);
  }
  {
    Permissions::Validity_t v1(1,2);
    Permissions::Validity_t v2(1,2);
    Permissions::Validity_t v3(3,4);
    EXPECT_EQ(v1, v2);
    EXPECT_NE(v1, v3);
    EXPECT_NE(v2, v3);
  }
}

TEST(dds_DCPS_security_AccessControl_Permissions, Permissions_Action_valid)
{
  Permissions::Action a;
  a.validity.not_before = 1;
  a.validity.not_after = 3;
  EXPECT_FALSE(a.valid(0));
  EXPECT_TRUE(a.valid(1));
  EXPECT_TRUE(a.valid(2));
  EXPECT_TRUE(a.valid(3));
  EXPECT_FALSE(a.valid(4));
}

TEST(dds_DCPS_security_AccessControl_Permissions, Permissions_load)
{
  Permissions p;
  OpenDDS::Security::SSL::SignedDocument sd;
  sd.content(
             "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
             "<dds xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" xsi:noNamespaceSchemaLocation=\"http://www.omg.org/spec/DDS-SECURITY/20170901/omg_shared_ca_permissions.xsd\">"
             "  <permissions>"
             "    <grant name=\"TheGrant\">"
             "      <subject_name>CN=Ozzie Ozmann,O=Internet Widgits Pty Ltd,ST=Some-State,C=AU</subject_name>"
             "      <validity>"
             "        <not_before>2015-09-15T01:00:00</not_before>"
             "        <not_after>2025-09-15T01:00:00</not_after>"
             "      </validity>"
             "      <allow_rule>"
             "        <domains>"
             "          <id>0</id>"
             "        </domains>"
             "        <publish>"
             "          <topics>"
             "            <topic>*</topic>"
             "          </topics>"
             "          <validity>"
             "            <not_before>2015-10-15T01:00:00</not_before>"
             "            <not_after>2025-10-15T01:00:00</not_after>"
             "          </validity>"
             "        </publish>"
             "      </allow_rule>"
             "      <default>DENY</default>"
             "    </grant>"
             "  </permissions>"
             "</dds>"
             );
  EXPECT_EQ(p.load(sd), 0);
  ASSERT_EQ(p.grants_.size(), 1U);
  Permissions::Grant_rch grant = p.grants_[0];
  EXPECT_EQ(grant->name, "TheGrant");
  EXPECT_EQ(grant->subject, OpenDDS::Security::SSL::SubjectName("CN=Ozzie Ozmann,O=Internet Widgits Pty Ltd,ST=Some-State,C=AU"));
  EXPECT_EQ(grant->validity, Permissions::Validity_t(1442278800, 1757898000));
  EXPECT_EQ(grant->default_permission, Permissions::DENY);
  ASSERT_EQ(grant->rules.size(), 1U);
  const Permissions::Rule& rule = grant->rules[0];
  EXPECT_EQ(rule.ad_type, Permissions::ALLOW);
  ASSERT_EQ(rule.domains.size(), 1U);
  EXPECT_TRUE(rule.domains.has(0));
  EXPECT_FALSE(rule.domains.has(1));
  ASSERT_EQ(rule.actions.size(), 1U);
  const Permissions::Action& action = rule.actions[0];
  EXPECT_EQ(action.ps_type, Permissions::PUBLISH);
  ASSERT_EQ(action.topics.size(), 1U);
  EXPECT_EQ(action.topics[0], "*");
  EXPECT_TRUE(action.partitions.empty());
  EXPECT_EQ(action.validity, Permissions::Validity_t(1444870800, 1760490000));
}

namespace {

std::string grants(const std::vector<std::string>& subjects)
{
  std::string doc =
    "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
    "<dds><permissions>";
  for (size_t i = 0; i < subjects.size(); ++i) {
    doc += std::string("<grant name=\"G") + char('1' + i) + "\">"
      "<subject_name>" + subjects[i] + "</subject_name>"
      "<validity><not_before>2015-09-15T01:00:00</not_before><not_after>2035-09-15T01:00:00</not_after></validity>"
      "<default>DENY</default>"
      "</grant>";
  }
  return doc + "</permissions></dds>";
}

Permissions::Grant_rch load_and_find(const char* s1, const char* s2, const char* s3, const char* find)
{
  std::vector<std::string> subjects;
  subjects.push_back(s1);
  subjects.push_back(s2);
  if (s3) {
    subjects.push_back(s3);
  }
  Permissions p;
  OpenDDS::Security::SSL::SignedDocument sd;
  sd.content(grants(subjects));
  EXPECT_EQ(p.load(sd), 0);
  return p.find_grant(OpenDDS::Security::SSL::SubjectName(find));
}

}

TEST(dds_DCPS_security_AccessControl_Permissions, Permissions_load_DuplicateSubjects)
{
  // The same name twice: the first grant is used
  Permissions::Grant_rch g = load_and_find("CN=Alice,O=Acme,C=US", "CN=Alice, O=Acme, C=US", 0, "C=US,O=Acme,CN=Alice");
  ASSERT_TRUE(g);
  EXPECT_EQ(g->name, "G1");

  // A name equal to its own reverse is just a duplicate
  g = load_and_find("CN=a,O=b,CN=a", "CN=a,O=b,CN=a", 0, "CN=a,O=b,CN=a");
  ASSERT_TRUE(g);
  EXPECT_EQ(g->name, "G1");

  // Other orders are different names
  g = load_and_find("CN=Alice,O=Acme,C=US", "O=Acme,CN=Alice,C=US", 0, "O=Acme,CN=Alice,C=US");
  ASSERT_TRUE(g);
  EXPECT_EQ(g->name, "G2");
}

TEST(dds_DCPS_security_AccessControl_Permissions, Permissions_load_ReversedSubjects)
{
  // A name and its reverse could be two certificates, so neither grant is used
  EXPECT_FALSE(load_and_find("CN=Alice,O=Acme,C=US", "C=US,O=Acme,CN=Alice", 0, "CN=Alice,O=Acme,C=US"));
  EXPECT_FALSE(load_and_find("CN=Alice,O=Acme,C=US", "C=US,O=Acme,CN=Alice", "CN=Alice,O=Acme,C=US", "C=US,O=Acme,CN=Alice"));
  EXPECT_FALSE(load_and_find("CN=", "CN=Alice,O=Acme,C=US", "C=US,O=Acme,CN=Alice", "CN=Alice,O=Acme,C=US"));
  EXPECT_FALSE(load_and_find("/O=b/CN=a", "CN=a,O=b", 0, "CN=a,O=b"));
  // Other grants are still used
  EXPECT_TRUE(load_and_find("CN=Alice,O=Acme,C=US", "C=US,O=Acme,CN=Alice", "CN=Bob,O=Acme,C=US", "CN=Bob,O=Acme,C=US"));
}

namespace {
  std::string permissions_xml(const std::string& doctype, const std::string& subject)
  {
    return
      "<?xml version=\"1.0\" encoding=\"utf-8\"?>" + doctype +
      "<dds><permissions><grant name=\"TheGrant\">"
      "<subject_name>" + subject + "</subject_name>"
      "<validity><not_before>2015-09-15T01:00:00</not_before>"
      "<not_after>2025-09-15T01:00:00</not_after></validity>"
      "<allow_rule><domains><id>0</id></domains>"
      "<publish><topics><topic>*</topic></topics></publish></allow_rule>"
      "<default>DENY</default>"
      "</grant></permissions></dds>";
  }
}

TEST(dds_DCPS_security_AccessControl_Permissions, Permissions_load_rejects_external_entity)
{
  const std::string secret = "CN=From Unsigned File,O=OpenDDS,C=US";
  char cwd[4096];
  ASSERT_TRUE(ACE_OS::getcwd(cwd, sizeof cwd) != 0);
  const std::string path = std::string(cwd) + "/Permissions_load_rejects_external_entity.txt";
  {
    std::ofstream file(path.c_str());
    file << secret;
    ASSERT_TRUE(file.good());
  }

  Permissions p;
  OpenDDS::Security::SSL::SignedDocument sd;
  sd.content(permissions_xml(
    "<!DOCTYPE dds [<!ENTITY subject SYSTEM \"" + test::file_url(path) + "\">]>", "&subject;"));
  const int result = p.load(sd);
  ACE_OS::unlink(path.c_str());

  EXPECT_NE(result, 0);
  for (size_t i = 0; i < p.grants_.size(); ++i) {
    EXPECT_NE(p.grants_[i]->subject, OpenDDS::Security::SSL::SubjectName(secret));
  }
}

TEST(dds_DCPS_security_AccessControl_Permissions, Permissions_load_rejects_entity_expansion)
{
  Permissions p;
  OpenDDS::Security::SSL::SignedDocument sd;
  sd.content(permissions_xml(
    "<!DOCTYPE dds ["
    "<!ENTITY a \"aaaaaaaaaa\">"
    "<!ENTITY b \"&a;&a;&a;&a;&a;&a;&a;&a;&a;&a;\">"
    "<!ENTITY c \"&b;&b;&b;&b;&b;&b;&b;&b;&b;&b;\">"
    "]>", "CN=&c;,O=OpenDDS"));
  EXPECT_NE(p.load(sd), 0);
  EXPECT_TRUE(p.grants_.empty());
}

namespace {
  Permissions::Action partitions_action(const char* p1, const char* p2 = 0)
  {
    Permissions::Action action;
    action.ps_type = Permissions::SUBSCRIBE;
    if (p1) {
      action.partitions.push_back(p1);
    }
    if (p2) {
      action.partitions.push_back(p2);
    }
    return action;
  }

  bool matches(const Permissions::Action& action, Permissions::AllowDeny_t ad,
               const char* n1, const char* n2 = 0)
  {
    DDS::StringSeq names;
    names.length(n2 ? 2 : 1);
    names[0] = n1;
    if (n2) {
      names[1] = n2;
    }
    return action.partitions_match(names, ad);
  }

  bool denies(const Permissions::Action& action, const char* n1, const char* n2 = 0)
  {
    return matches(action, Permissions::DENY, n1, n2);
  }

  bool allows(const Permissions::Action& action, const char* n1, const char* n2 = 0)
  {
    return matches(action, Permissions::ALLOW, n1, n2);
  }
}

TEST(dds_DCPS_security_AccessControl_Permissions, Permissions_Action_partitions_match_WildcardDeny)
{
  const Permissions::Action deny = partitions_action("secret");
  EXPECT_TRUE(denies(deny, "secret"));
  EXPECT_TRUE(denies(deny, "*"));
  EXPECT_TRUE(denies(deny, "secre*"));
  EXPECT_TRUE(denies(deny, "s?cret"));
  EXPECT_TRUE(denies(deny, "*e*t"));
  EXPECT_TRUE(denies(deny, "[s]ecret"));
  EXPECT_TRUE(denies(deny, "[]s]ecret"));
  EXPECT_TRUE(denies(deny, "[!]x]ecret"));
  EXPECT_TRUE(denies(deny, "s?cre\\t"));
  EXPECT_FALSE(denies(deny, "s?cret\\*"));
  EXPECT_FALSE(denies(deny, "s*\\"));
  EXPECT_TRUE(denies(deny, "foo", "*"));
  EXPECT_FALSE(denies(deny, "[x]ecret"));
  // An unclosed '[' is a plain character.
  EXPECT_FALSE(denies(deny, "[s"));
  EXPECT_FALSE(denies(deny, "s*["));

  EXPECT_FALSE(denies(deny, "foo"));
  EXPECT_FALSE(denies(deny, "fo\\*"));
  EXPECT_FALSE(denies(deny, "x*"));
  EXPECT_FALSE(denies(deny, "secret?"));
  EXPECT_FALSE(denies(deny, "?"));
  EXPECT_FALSE(denies(deny, "[s]ecrets"));
  EXPECT_FALSE(denies(deny, "foo", "x*"));

  const Permissions::Action deny_pattern = partitions_action("sec*");
  EXPECT_TRUE(denies(deny_pattern, "*cret"));
  EXPECT_TRUE(denies(deny_pattern, "s*"));
  EXPECT_TRUE(denies(deny_pattern, "?e?"));
  EXPECT_FALSE(denies(deny_pattern, "x?"));
  EXPECT_FALSE(denies(deny_pattern, "?x*"));

  const Permissions::Action deny_class = partitions_action("sec[r]et");
  EXPECT_TRUE(denies(deny_class, "s*"));
  EXPECT_FALSE(denies(deny_class, "x*"));

  const Permissions::Action deny_escape = partitions_action("sec\\*");
  EXPECT_TRUE(denies(deny_escape, "sec?"));
  EXPECT_FALSE(denies(deny_escape, "secr*"));
  EXPECT_FALSE(denies(deny_escape, "x?"));
}

TEST(dds_DCPS_security_AccessControl_Permissions, Permissions_Action_partitions_match_WildcardBrackets)
{
  const Permissions::Action deny = partitions_action("secret");
  EXPECT_TRUE(denies(deny, "[[:alpha:]]ecret"));
  EXPECT_TRUE(denies(deny, "[^]]ecret"));
  EXPECT_TRUE(denies(deny, "[[.s.]]ecret"));
  EXPECT_TRUE(denies(deny, "[[=s=]]ecret"));
  EXPECT_TRUE(denies(deny, "[r-t]ecret"));
  EXPECT_TRUE(denies(deny, "*[[:alpha:]]"));
  EXPECT_FALSE(denies(deny, "[[:digit:]]ecret"));
  EXPECT_FALSE(denies(deny, "[^s]ecret"));
  EXPECT_FALSE(denies(deny, "[[:foo:]]ecret"));
  EXPECT_FALSE(denies(deny, "[[:alpha:]]ecret\\"));

  const Permissions::Action deny_class = partitions_action("sec[[:alpha:]]et");
  EXPECT_TRUE(denies(deny_class, "sec?et"));
  EXPECT_TRUE(denies(deny_class, "sec[a-c]et"));
  EXPECT_FALSE(denies(deny_class, "sec[0-9]et"));

  EXPECT_TRUE(denies(partitions_action("sec[!a-z]et"), "sec[[:digit:]]et"));
  EXPECT_FALSE(denies(partitions_action("sec[!a-z]et"), "sec[[:lower:]]et"));

  // Characters above 127
  EXPECT_TRUE(denies(partitions_action("\xe9"), "[\xe0-\xff]"));
  EXPECT_FALSE(denies(partitions_action("\xe9"), "[\x80-\xdf]"));
  EXPECT_TRUE(denies(partitions_action("[\xe0-\xff]"), "[^a]"));

  // "[[:alpha:]]" matches "x", so a deny rule for "x" applies even if an allow rule for "*" also matches.
  EXPECT_TRUE(denies(partitions_action("x"), "[[:alpha:]]"));
  EXPECT_TRUE(allows(partitions_action("*"), "[[:alpha:]]"));
}

TEST(dds_DCPS_security_AccessControl_Permissions, Permissions_Action_partitions_match_WildcardAllow)
{
  const Permissions::Action allow_any_char = partitions_action("?");
  EXPECT_TRUE(allows(allow_any_char, "x"));
  EXPECT_TRUE(allows(allow_any_char, "?"));
  EXPECT_FALSE(allows(allow_any_char, "*"));

  const Permissions::Action allow_fo_char = partitions_action("fo?");
  EXPECT_TRUE(allows(allow_fo_char, "foo"));
  EXPECT_TRUE(allows(allow_fo_char, "fo?"));
  EXPECT_FALSE(allows(allow_fo_char, "fo*"));
  EXPECT_FALSE(allows(allow_fo_char, "f?o"));

  const Permissions::Action allow_all = partitions_action("*");
  EXPECT_TRUE(allows(allow_all, "*"));
  EXPECT_TRUE(allows(allow_all, "secre*"));
  EXPECT_TRUE(allows(allow_all, "foo", "[ab]?"));

  const Permissions::Action allow_fo = partitions_action("fo*");
  EXPECT_TRUE(allows(allow_fo, "fo*"));
  EXPECT_TRUE(allows(allow_fo, "foo*"));
  EXPECT_TRUE(allows(allow_fo, "fo?"));
  EXPECT_FALSE(allows(allow_fo, "f*"));
  EXPECT_FALSE(allows(allow_fo, "*"));
  EXPECT_FALSE(allows(allow_fo, "foo", "f*"));
  EXPECT_FALSE(allows(partitions_action("f\\*"), "f*"));
  EXPECT_TRUE(allows(partitions_action("**"), "*"));
  EXPECT_TRUE(allows(partitions_action("fo**"), "foo*"));

  // Coverage isn't combined across several patterns.
  EXPECT_FALSE(allows(partitions_action("foa", "fob"), "fo[ab]"));
  EXPECT_FALSE(allows(partitions_action("foo", "bar"), "*"));
}

TEST(dds_DCPS_security_AccessControl_Permissions, Permissions_Action_partitions_match_WildcardDefault)
{
  // "*" also matches the default "" partition.
  const Permissions::Action deny_default = partitions_action("");
  EXPECT_TRUE(denies(deny_default, "*"));
  EXPECT_TRUE(denies(deny_default, "**"));
  EXPECT_FALSE(denies(deny_default, "?"));
  EXPECT_FALSE(denies(deny_default, "x*"));
  EXPECT_TRUE(denies(partitions_action(0), "?"));

  EXPECT_FALSE(allows(partitions_action(0), "*"));
  EXPECT_FALSE(allows(deny_default, "*"));
  EXPECT_TRUE(allows(partitions_action("", "*"), "*"));
}

#endif
