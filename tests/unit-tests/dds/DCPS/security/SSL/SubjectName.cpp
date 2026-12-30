/*
 * Distributed under the OpenDDS License.
 * See: http://www.OpenDDS.org/license.html
 */

#include <dds/OpenDDSConfigWrapper.h>

#if OPENDDS_CONFIG_SECURITY

#include "gtest/gtest.h"
#include "dds/DCPS/security/OpenSSL_init.h"
#include "dds/DCPS/security/SSL/SubjectName.h"

#include <iostream>
#include <fstream>

using namespace OpenDDS::Security::SSL;

TEST(dds_DCPS_security_SSL_SubjectName_Parser, EmptyDistinguishedName)
{
  Parser parser("");
  Parser::RDNVec store;
  ASSERT_TRUE(parser.parse(store));
  ASSERT_TRUE(store.empty());
}

TEST(dds_DCPS_security_SSL_SubjectName_Parser, EmptyRelativeDistinguishedName)
{
  Parser parser(",OU=Engineering,ST=MO");
  Parser::RDNVec store;
  ASSERT_FALSE(parser.parse(store));

  parser.reset("+CN=David Luis");
  ASSERT_FALSE(parser.parse(store));
}

TEST(dds_DCPS_security_SSL_SubjectName_Parser, InvalidAttributeType)
{
  // Must start with an alphabet
  Parser parser("1CN=David Luis");
  Parser::RDNVec store;
  ASSERT_FALSE(parser.parse(store));

  // Can't have characters other than alphabets, digits, '-', '_' and '.'
  parser.reset("C*N=David Luis");
  ASSERT_FALSE(parser.parse(store));

  // Can't be empty
  parser.reset("=David Luis");
  ASSERT_FALSE(parser.parse(store));
}

TEST(dds_DCPS_security_SSL_SubjectName_Parser, EmptyAttributeValue)
{
  Parser parser("CN=");
  Parser::RDNVec store;
  ASSERT_FALSE(parser.parse(store));

  parser.reset("CN=  ");
  ASSERT_FALSE(parser.parse(store));

  parser.reset("C=US,O=");
  ASSERT_FALSE(parser.parse(store));

  parser.reset("C=,O=Acme");
  ASSERT_FALSE(parser.parse(store));
}

TEST(dds_DCPS_security_SSL_SubjectName_Parser, ExtraSpacesAllowed)
{
  Parser parser(" CN = David Luis   , ST =  \\ Missouri  +  L = Ladue");
  Parser::RDNVec store;
  ASSERT_TRUE(parser.parse(store));
  ASSERT_EQ((size_t)2, store.size());
  ASSERT_EQ((size_t)1, store[0].size());
  ASSERT_STREQ("CN", store[0].begin()->first.c_str());
  ASSERT_STREQ("David Luis", store[0].begin()->second.c_str());
  ASSERT_EQ((size_t)2, store[1].size());
  ASSERT_TRUE(store[1].count("ST") == 1);
  // Has a leading space.
  ASSERT_STREQ(" Missouri", store[1]["ST"].c_str());
  ASSERT_TRUE(store[1].count("L") == 1);
  ASSERT_STREQ("Ladue", store[1]["L"].c_str());
}

TEST(dds_DCPS_security_SSL_SubjectName_Parser, SimpleSuccess)
{
  Parser parser("CN=David Luis,OU=Engineering Department,O=Awesome Inc.,L=Creve Coeur,ST=MO,C=US");
  Parser::RDNVec store;
  ASSERT_TRUE(parser.parse(store));
  ASSERT_EQ((size_t)6, store.size());
  ASSERT_EQ((size_t)1, store[0].size());
  ASSERT_STREQ("CN", store[0].begin()->first.c_str());
  ASSERT_STREQ("David Luis", store[0].begin()->second.c_str());
  ASSERT_STREQ("OU", store[1].begin()->first.c_str());
  ASSERT_STREQ("Engineering Department", store[1].begin()->second.c_str());
  ASSERT_STREQ("O", store[2].begin()->first.c_str());
  ASSERT_STREQ("Awesome Inc.", store[2].begin()->second.c_str());
  ASSERT_STREQ("L", store[3].begin()->first.c_str());
  ASSERT_STREQ("Creve Coeur", store[3].begin()->second.c_str());
  ASSERT_STREQ("ST", store[4].begin()->first.c_str());
  ASSERT_STREQ("MO", store[4].begin()->second.c_str());
  ASSERT_STREQ("C", store[5].begin()->first.c_str());
  ASSERT_STREQ("US", store[5].begin()->second.c_str());
}

TEST(dds_DCPS_security_SSL_SubjectName_Parser, SimpleEscapeSuccess)
{
  Parser parser("CN= David Luis\\, Fernandez ,OU=Engineering Department\\;,O=Black \\+ White Inc.,ST=MO,C=US");
  Parser::RDNVec store;
  ASSERT_TRUE(parser.parse(store));
  ASSERT_EQ((size_t)5, store.size());
  ASSERT_STREQ("CN", store[0].begin()->first.c_str());
  ASSERT_STREQ("David Luis, Fernandez", store[0].begin()->second.c_str());
  ASSERT_STREQ("OU", store[1].begin()->first.c_str());
  ASSERT_STREQ("Engineering Department;", store[1].begin()->second.c_str());
  ASSERT_STREQ("O", store[2].begin()->first.c_str());
  ASSERT_STREQ("Black + White Inc.", store[2].begin()->second.c_str());
}

TEST(dds_DCPS_security_SSL_SubjectName_Parser, MultiValue)
{
  Parser parser("CN=\\ David Luis+OU=Engineering \\+ Managing,O=Apple Inc.");
  Parser::RDNVec store;
  ASSERT_TRUE(parser.parse(store));
  ASSERT_EQ((size_t)2, store.size());
  ASSERT_TRUE(store[0].count("CN") == 1);
  ASSERT_STREQ(" David Luis", store[0]["CN"].c_str());
  ASSERT_TRUE(store[0].count("OU") == 1);
  ASSERT_STREQ("Engineering + Managing", store[0]["OU"].c_str());
  ASSERT_STREQ("O", store[1].begin()->first.c_str());
  ASSERT_STREQ("Apple Inc.", store[1].begin()->second.c_str());
}

namespace {

class dds_DCPS_security_SSL_SubjectName : public ::testing::Test {
public:
  dds_DCPS_security_SSL_SubjectName()
   : sn_ldap_single_("CN=DDS Shapes Demo")
   , sn_ldap_nom_("emailAddress=cto@acme.com,CN=DDS Shapes Demo,OU=CTO Office,O=ACME Inc.,L=Sunnyvale,ST=CA,C=US")
   , sn_dce_nom_("/C=US/ST=MO/O=Object Computing/CN=CN_TEST_DDS-SECURITY_OCI_OPENDDS/emailAddress=support@objectcomputing.com")
   , sn_ldap_cmp_("emailAddress=joe@shmoe.com,CN=Everything Goes,OU=Messy Art Gallery,O=Daytime Productions,L=Ladue,ST=MO,C=US")
   , sn_dce_cmp_("/C=US/ST=MO/L=Ladue/O=Daytime Productions/OU=Messy Art Gallery/CN=Everything Goes/emailAddress=joe@shmoe.com")
  {
  }

  ~dds_DCPS_security_SSL_SubjectName()
  {
  }

  SubjectName sn_ldap_single_;
  SubjectName sn_ldap_nom_;
  SubjectName sn_dce_nom_;
  SubjectName sn_ldap_cmp_;
  SubjectName sn_dce_cmp_;
};

}

TEST_F(dds_DCPS_security_SSL_SubjectName, Parse_LDAPv3_Single_Success)
{
  SubjectName sn;
  ASSERT_EQ(0, sn.parse("CN=DDS Shapes Demo"));
  ASSERT_EQ(sn, sn_ldap_single_);
  ASSERT_EQ(0, sn.parse("CN = DDS Shapes Demo "));
  ASSERT_EQ(sn, sn_ldap_single_);
}

TEST_F(dds_DCPS_security_SSL_SubjectName, Parse_LDAPv3_Single_Failure)
{
  SubjectName sn;
  ASSERT_EQ(1, sn.parse("  =DDS Shapes Demos"));
  ASSERT_EQ(0, sn.parse("CN = DDS Shapes Demosss"));
  ASSERT_NE(sn, sn_ldap_single_);
}

TEST_F(dds_DCPS_security_SSL_SubjectName, Parse_LDAPv3_Nominal_Success)
{
  SubjectName sn;
  ASSERT_EQ(0, sn.parse("emailAddress=cto@acme.com,CN= DDS Shapes Demo,OU= CTO Office,O=ACME Inc.,L=Sunnyvale,ST=CA,C=US"));
  ASSERT_EQ(sn, sn_ldap_nom_);
}

TEST_F(dds_DCPS_security_SSL_SubjectName, Parse_DCE_Nominal_Success)
{
  SubjectName sn;
  ASSERT_EQ(0, sn.parse("/C=US/ST=MO/O=Object Computing/CN=CN_TEST_DDS-SECURITY_OCI_OPENDDS/emailAddress=support@objectcomputing.com"));
  ASSERT_EQ(sn, sn_dce_nom_);
}

TEST_F(dds_DCPS_security_SSL_SubjectName, Parse_DCE_Nominal_NoTrim_Success)
{
  SubjectName sn;
  ASSERT_EQ(0, sn.parse("/C=US/ST=MO/O=Object Computing/CN=CN_TEST_DDS-SECURITY_OCI_OPENDDS/emailAddress=support@objectcomputing.com"));
  ASSERT_EQ(sn, sn_dce_nom_);
}

TEST_F(dds_DCPS_security_SSL_SubjectName, Parse_DCE_Nominal_ExtraTrim_Success)
{
  SubjectName sn;
  ASSERT_EQ(0, sn.parse("/ C = US / ST = MO / O = Object Computing / CN = CN_TEST_DDS-SECURITY_OCI_OPENDDS / emailAddress = support@objectcomputing.com "));
  ASSERT_EQ(sn, sn_dce_nom_);
}

TEST_F(dds_DCPS_security_SSL_SubjectName, LDAP_DCE_CMP)
{
  SubjectName sn_ldap_cmp_backwards("C=US,ST=MO,L=Ladue,O=Daytime Productions,OU=Messy Art Gallery,CN=Everything Goes,emailAddress=joe@shmoe.com");
  SubjectName sn_dce_cmp_backwards("/emailAddress=joe@shmoe.com/CN=Everything Goes/OU=Messy Art Gallery/O=Daytime Productions/L=Ladue/ST=MO/C=US");

  // The RDNs must be in the same or reversed order
  ASSERT_EQ(sn_ldap_cmp_, sn_dce_cmp_backwards);
  ASSERT_EQ(sn_ldap_cmp_, sn_ldap_cmp_backwards);
  ASSERT_EQ(sn_ldap_cmp_, sn_dce_cmp_);
  ASSERT_EQ(sn_dce_cmp_, sn_ldap_cmp_backwards);
  ASSERT_EQ(sn_dce_cmp_, sn_dce_cmp_backwards);
  ASSERT_NE(sn_ldap_cmp_, sn_ldap_nom_);
  ASSERT_NE(sn_ldap_cmp_, SubjectName("CN=Everything Goes,emailAddress=joe@shmoe.com,OU=Messy Art Gallery,O=Daytime Productions,L=Ladue,ST=MO,C=US"));
}

namespace {

::testing::AssertionResult parsed(const char* a, const char* b, SubjectName& sa, SubjectName& sb)
{
  if (sa.parse(a) != 0) {
    return ::testing::AssertionFailure() << "can't parse " << a;
  }
  if (sb.parse(b) != 0) {
    return ::testing::AssertionFailure() << "can't parse " << b;
  }
  return ::testing::AssertionSuccess();
}

::testing::AssertionResult match(const char* a, const char* b)
{
  SubjectName sa, sb;
  const ::testing::AssertionResult result = parsed(a, b, sa, sb);
  if (!result) {
    return result;
  }
  return sa == sb ? ::testing::AssertionSuccess() : ::testing::AssertionFailure() << a << " doesn't match " << b;
}

::testing::AssertionResult differ(const char* a, const char* b)
{
  SubjectName sa, sb;
  const ::testing::AssertionResult result = parsed(a, b, sa, sb);
  if (!result) {
    return result;
  }
  return sa != sb ? ::testing::AssertionSuccess() : ::testing::AssertionFailure() << a << " matches " << b;
}

}

TEST(dds_DCPS_security_SSL_SubjectName_Match, SpecExample)
{
  EXPECT_TRUE(match("emailAddress=cto@acme.com, CN=AGV/agv1, OU=CTO Office, O=ACME Inc., L=Sunnyvale, ST=CA, C=US",
            "C=US,ST=CA,L=Sunnyvale,O=ACME Inc.,OU=CTO Office,CN=AGV/agv1,emailAddress=cto@acme.com"));
  EXPECT_TRUE(match("/C=US/ST=CA/L=Sunnyvale/O=ACME Inc./OU=CTO Office/CN=AGV/agv1/emailAddress=cto@acme.com",
            "emailAddress=cto@acme.com,CN=AGV/agv1,OU=CTO Office,O=ACME Inc.,L=Sunnyvale,ST=CA,C=US"));
  // Other orders are different names
  EXPECT_TRUE(differ("emailAddress=cto@acme.com, CN=AGV/agv1, OU=CTO Office, O=ACME Inc., L=Sunnyvale, ST=CA, C=US",
            "CN=AGV/agv1,emailAddress=cto@acme.com,OU=CTO Office,O=ACME Inc.,L=Sunnyvale,ST=CA,C=US"));
  EXPECT_TRUE(differ("CN=AGV/agv1,C=US", "CN=AGV/agv2,C=US"));
  EXPECT_TRUE(differ("CN=AGV,C=US", "CN=agv,C=US"));
  EXPECT_TRUE(differ("CN=AGV,C=US", "cn=AGV,C=US"));
  EXPECT_TRUE(differ("CN=AGV,C=US", "CN=AGV,C=US,O=ACME"));
}

TEST(dds_DCPS_security_SSL_SubjectName_Match, RepeatedAttributes)
{
  EXPECT_TRUE(match("OU=a,OU=b,CN=x", "CN=x,OU=b,OU=a"));
  EXPECT_TRUE(differ("OU=a,OU=b,CN=x", "OU=b,OU=a,CN=x"));
  EXPECT_TRUE(differ("OU=a,OU=b,CN=x", "CN=x,OU=a"));
}

TEST(dds_DCPS_security_SSL_SubjectName_Match, SeparatorsInValues)
{
  // A separator only ends a value when an attribute name and '=' follow it
  EXPECT_TRUE(match("O=R+D Labs,CN=Carol", "CN=Carol,O=R\\+D Labs"));
  EXPECT_TRUE(match("O=Acme, Inc.,CN=Bob", "CN=Bob,O=Acme\\, Inc."));
  EXPECT_TRUE(match("/C=US/CN=AGV/agv1", "CN=AGV/agv1,C=US"));
  EXPECT_TRUE(match("CN=a=b,C=US", "C=US,CN=a\\=b"));
  EXPECT_TRUE(match("CN=A+UID=1,C=US", "C=US,UID=1+CN=A"));
  // A multi-valued RDN is different from separate RDNs
  EXPECT_TRUE(differ("CN=A+UID=1", "UID=1,CN=A"));

  // Numeric OIDs are attribute names, so they end the previous value
  EXPECT_TRUE(match("CN = admin, 2.3.4.5 = x", "2.3.4.5=x,CN=admin"));
  EXPECT_TRUE(differ("CN = admin, 2.3.4.5 = x", "CN=admin\\, 2.3.4.5 = x"));
}

TEST(dds_DCPS_security_SSL_SubjectName_Match, Newlines)
{
  // A subject_name element in a permissions document can wrap between attributes
  EXPECT_TRUE(match("\n  emailAddress=cto@acme.com, CN=AGV/agv1, OU=CTO Office,\n  O=ACME Inc., L=Sunnyvale,\n  ST=CA, C=US\n",
            "emailAddress=cto@acme.com,CN=AGV/agv1,OU=CTO Office,O=ACME Inc.,L=Sunnyvale,ST=CA,C=US"));
  // A line break inside a value is part of the value
  EXPECT_TRUE(differ("O=ACME\n  Inc.", "O=ACME Inc."));
  EXPECT_TRUE(match("CN=a,\n  O=b", "O=b,CN=a"));
}

TEST(dds_DCPS_security_SSL_SubjectName_Match, OpenSslOneLine)
{
  // OpenSSL's XN_FLAG_ONELINE format, which OpenDDS uses for certificate subject names
  EXPECT_TRUE(match("C = US, O = \"R+D Labs\", CN = Carol", "CN=Carol,O=R+D Labs,C=US"));
  EXPECT_TRUE(match("C = US, O = \"Acme, Inc.\", CN = Bob", "CN=Bob,O=Acme\\, Inc.,C=US"));
  EXPECT_TRUE(match("CN = Jos\\C3\\A9", "CN=Jos\xC3\xA9"));
  EXPECT_TRUE(match("CN = Carol + UID = 7, C = US", "C=US,UID=7+CN=Carol"));
  EXPECT_TRUE(match("CN = \"say \\\"hi\\\"\"", "CN=say \\\"hi\\\""));
  EXPECT_TRUE(match("CN = \"#1\"", "CN=\\#1"));
}

TEST(dds_DCPS_security_SSL_SubjectName_Match, Escapes)
{
  EXPECT_TRUE(match("CN=x\\ ,C=US", "C=US,CN=x\\20"));
  EXPECT_TRUE(differ("CN=x\\ ,C=US", "C=US,CN=x"));
  EXPECT_TRUE(match("CN=a\\/b", "CN=a/b"));
  EXPECT_TRUE(match("/C=US/CN=a+UID=1", "UID=1+CN=a,C=US"));
  EXPECT_TRUE(match("x_y=1", "x_y = 1"));
  EXPECT_TRUE(match("CN=x+", "CN=x\\+"));
  // Only text that could be an OID counts as an attribute name
  EXPECT_TRUE(match("CN=Alice, 1abc=x", "CN=Alice\\, 1abc\\=x"));
  EXPECT_TRUE(match("CN=a+1st=gold", "CN=a\\+1st\\=gold"));
}

TEST(dds_DCPS_security_SSL_SubjectName_Match, Invalid)
{
  SubjectName sn;
  EXPECT_EQ(1, sn.parse("CN=,C=US"));
  EXPECT_EQ(1, sn.parse("CN= ,C=US"));
  EXPECT_EQ(1, sn.parse("CN="));
  EXPECT_EQ(1, sn.parse("CN=x\\"));
  EXPECT_EQ(1, sn.parse("CN=\"x"));
  EXPECT_EQ(1, sn.parse("CN=\"x\" y"));
  EXPECT_EQ(1, sn.parse(""));
  EXPECT_EQ(1, sn.parse("/"));
  EXPECT_EQ(1, sn.parse("no attributes"));
  // A repeated attribute in one multi-valued RDN
  EXPECT_EQ(1, sn.parse("CN = admin + CN = intern, O = Acme"));
  EXPECT_EQ(1, sn.parse("CN=a+CN=b"));
  EXPECT_EQ(1, sn.parse("1.=x"));
  EXPECT_EQ(1, sn.parse("CN=a, 1.=b"));
  EXPECT_EQ(1, sn.parse("CN=a, =b"));
  EXPECT_EQ(1, sn.parse(static_cast<const char*>(0)));
  // Escaping a letter or digit is ambiguous with hex escapes
  EXPECT_EQ(1, sn.parse("CN=a\\Gb"));
  EXPECT_EQ(1, sn.parse("CN=a\\2"));
  EXPECT_EQ(1, sn.parse("CN=a\\2x"));
  // An unescaped leading '#' is a hex-encoded value, which OpenSSL also prints for non-string values
  EXPECT_EQ(1, sn.parse("CN=#0303014142,C=US"));
  EXPECT_EQ(0, sn.parse("CN=\\#0303014142,C=US"));
  EXPECT_EQ(0, sn.parse("CN=a#b"));
  // OpenSSL truncates numeric OIDs longer than 78 characters when printing them
  const std::string oid78 = "1.3.6.1.4.1.99999.111111111.222222222.333333333.444444444.555555555.6666666666";
  ASSERT_EQ(78u, oid78.size());
  EXPECT_EQ(0, sn.parse(oid78 + "=x"));
  EXPECT_EQ(1, sn.parse(oid78 + "7=x"));
}

#endif
