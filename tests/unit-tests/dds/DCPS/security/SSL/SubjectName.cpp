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

  // Can't have characters other than alphabets, digits, hyphens
  parser.reset("C_N=David Luis");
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

TEST(dds_DCPS_security_SSL_SubjectName_Match, SpecExample)
{
  EXPECT_EQ(SubjectName("emailAddress=cto@acme.com, CN=AGV/agv1, OU=CTO Office, O=ACME Inc., L=Sunnyvale, ST=CA, C=US"),
            SubjectName("C=US,ST=CA,L=Sunnyvale,O=ACME Inc.,OU=CTO Office,CN=AGV/agv1,emailAddress=cto@acme.com"));
  EXPECT_EQ(SubjectName("/C=US/ST=CA/L=Sunnyvale/O=ACME Inc./OU=CTO Office/CN=AGV/agv1/emailAddress=cto@acme.com"),
            SubjectName("emailAddress=cto@acme.com,CN=AGV/agv1,OU=CTO Office,O=ACME Inc.,L=Sunnyvale,ST=CA,C=US"));
  // Other orders are different names
  EXPECT_NE(SubjectName("emailAddress=cto@acme.com, CN=AGV/agv1, OU=CTO Office, O=ACME Inc., L=Sunnyvale, ST=CA, C=US"),
            SubjectName("CN=AGV/agv1,emailAddress=cto@acme.com,OU=CTO Office,O=ACME Inc.,L=Sunnyvale,ST=CA,C=US"));
  EXPECT_NE(SubjectName("CN=AGV/agv1,C=US"), SubjectName("CN=AGV/agv2,C=US"));
  EXPECT_NE(SubjectName("CN=AGV,C=US"), SubjectName("CN=agv,C=US"));
  EXPECT_NE(SubjectName("CN=AGV,C=US"), SubjectName("cn=AGV,C=US"));
  EXPECT_NE(SubjectName("CN=AGV,C=US"), SubjectName("CN=AGV,C=US,O=ACME"));
}

TEST(dds_DCPS_security_SSL_SubjectName_Match, RepeatedAttributes)
{
  EXPECT_EQ(SubjectName("OU=a,OU=b,CN=x"), SubjectName("CN=x,OU=b,OU=a"));
  EXPECT_NE(SubjectName("OU=a,OU=b,CN=x"), SubjectName("OU=b,OU=a,CN=x"));
  EXPECT_NE(SubjectName("OU=a,OU=b,CN=x"), SubjectName("CN=x,OU=a"));
}

TEST(dds_DCPS_security_SSL_SubjectName_Match, SeparatorsInValues)
{
  // A separator only ends a value when an attribute name and '=' follow it
  EXPECT_EQ(SubjectName("O=R+D Labs,CN=Carol"), SubjectName("CN=Carol,O=R\\+D Labs"));
  EXPECT_EQ(SubjectName("O=Acme, Inc.,CN=Bob"), SubjectName("CN=Bob,O=Acme\\, Inc."));
  EXPECT_EQ(SubjectName("/C=US/CN=AGV/agv1"), SubjectName("CN=AGV/agv1,C=US"));
  EXPECT_EQ(SubjectName("CN=a=b,C=US"), SubjectName("C=US,CN=a\\=b"));
  EXPECT_EQ(SubjectName("CN=A+UID=1,C=US"), SubjectName("C=US,UID=1+CN=A"));
  // A multi-valued RDN is different from separate RDNs
  EXPECT_NE(SubjectName("CN=A+UID=1"), SubjectName("UID=1,CN=A"));

  // Numeric OIDs are attribute names, so they end the previous value
  EXPECT_EQ(SubjectName("CN = admin, 2.3.4.5 = x"), SubjectName("2.3.4.5=x,CN=admin"));
  EXPECT_NE(SubjectName("CN = admin, 2.3.4.5 = x"), SubjectName("CN=admin\\, 2.3.4.5 = x"));
}

TEST(dds_DCPS_security_SSL_SubjectName_Match, Newlines)
{
  // A subject_name element in a permissions document can wrap
  EXPECT_EQ(SubjectName("\n  emailAddress=cto@acme.com, CN=AGV/agv1, OU=CTO Office, O=ACME\n  Inc., L=Sunnyvale,\n  ST=CA, C=US\n"),
            SubjectName("emailAddress=cto@acme.com,CN=AGV/agv1,OU=CTO Office,O=ACME\n  Inc.,L=Sunnyvale,ST=CA,C=US"));
  EXPECT_EQ(SubjectName("CN=a,\n  O=b"), SubjectName("O=b,CN=a"));
}

TEST(dds_DCPS_security_SSL_SubjectName_Match, OpenSslOneLine)
{
  // OpenSSL's XN_FLAG_ONELINE format, which OpenDDS uses for certificate subject names
  EXPECT_EQ(SubjectName("C = US, O = \"R+D Labs\", CN = Carol"), SubjectName("CN=Carol,O=R+D Labs,C=US"));
  EXPECT_EQ(SubjectName("C = US, O = \"Acme, Inc.\", CN = Bob"), SubjectName("CN=Bob,O=Acme\\, Inc.,C=US"));
  EXPECT_EQ(SubjectName("CN = Jos\\C3\\A9"), SubjectName("CN=Jos\xC3\xA9"));
  EXPECT_EQ(SubjectName("CN = Carol + UID = 7, C = US"), SubjectName("C=US,UID=7+CN=Carol"));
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
}

#endif
