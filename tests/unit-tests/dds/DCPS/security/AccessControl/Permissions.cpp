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

#endif
