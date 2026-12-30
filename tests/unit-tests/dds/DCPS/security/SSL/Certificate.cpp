/*
 * Distributed under the OpenDDS License.
 * See: http://www.OpenDDS.org/license.html
 */

#include <dds/OpenDDSConfigWrapper.h>

#if OPENDDS_CONFIG_SECURITY

#include "gtest/gtest.h"
#include "dds/DCPS/security/OpenSSL_init.h"
#include "dds/DCPS/security/SSL/Certificate.h"
#include "dds/DCPS/security/SSL/SubjectName.h"
#include <openssl/ec.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <openssl/x509.h>
#include <iostream>

using namespace OpenDDS::Security::SSL;

namespace {

class dds_DCPS_security_SSL_Certificate : public ::testing::Test
{
public:
  dds_DCPS_security_SSL_Certificate() :
    ca_("file:../security/certs/identity/identity_ca_cert.pem"),
    ca_data_("data:,-----BEGIN CERTIFICATE-----\n"
      "MIID6DCCAtACCQCSMMZ5KQ7ffTANBgkqhkiG9w0BAQsFADCBtTELMAkGA1UEBhMC\n"
      "VVMxCzAJBgNVBAgMAk1PMRQwEgYDVQQHDAtTYWludCBMb3VpczEsMCoGA1UECgwj\n"
      "T2JqZWN0IENvbXB1dGluZyAoVGVzdCBJZGVudGl0eSBDQSkxLDAqBgNVBAMMI09i\n"
      "amVjdCBDb21wdXRpbmcgKFRlc3QgSWRlbnRpdHkgQ0EpMScwJQYJKoZIhvcNAQkB\n"
      "FhhpbmZvQG9iamVjdGNvbXB1dGluZy5jb20wHhcNMTgwNjEzMDQxMTAzWhcNMjgw\n"
      "NjEwMDQxMTAzWjCBtTELMAkGA1UEBhMCVVMxCzAJBgNVBAgMAk1PMRQwEgYDVQQH\n"
      "DAtTYWludCBMb3VpczEsMCoGA1UECgwjT2JqZWN0IENvbXB1dGluZyAoVGVzdCBJ\n"
      "ZGVudGl0eSBDQSkxLDAqBgNVBAMMI09iamVjdCBDb21wdXRpbmcgKFRlc3QgSWRl\n"
      "bnRpdHkgQ0EpMScwJQYJKoZIhvcNAQkBFhhpbmZvQG9iamVjdGNvbXB1dGluZy5j\n"
      "b20wggEiMA0GCSqGSIb3DQEBAQUAA4IBDwAwggEKAoIBAQDR3CBzI5ch2hTdvpFD\n"
      "U3bsa90po9VqyHdT3GTvk0njWD6WUcA2YUptG+i1MX9vwEtjsxHlwxpMp41J/TNn\n"
      "8kWe770zBW8lhnKfzJfAENnqWso3j01v/CUPERqxms6NYHJQucGZW11Y4vthGURd\n"
      "XGDxeiRyDVrk87G+cv5rFmPDtLEqkgSoOpJkLMOUXfWFzO/v/ZP66vhNtNu7iwc8\n"
      "kyTQPHoWS8P7+gUu3dwr0sHUrpRffssBaPrSKxPxlXrtll1x4vPoMHDTddHweJWy\n"
      "1tq5MMTve7slG44YoMbQcAYSE5m6YMHx0Ht81jWF+v/OMW7iZY2Pvv9n9A4wS3p9\n"
      "kkFZAgMBAAEwDQYJKoZIhvcNAQELBQADggEBADM5PKagItR5cStb99lqukz8uOx2\n"
      "3rexro5FITdLSEgANu4uaB4rosdL2/L8Mft6TD2HVh5Wl5uwhDxjnLTGeVGQd1HN\n"
      "bvEzWyFjAfwzoRptTZiqsZhuQgSbtEcdUotdx7GbIc/xWNMAQ6t+ruRbzFDDdq4f\n"
      "7Ob7iAVWXUV0Sm4R7bgVCIiIKztSiYoQOwiLjV4DmNGcCFs4jbLXFPQWrqzTpAPB\n"
      "cPsocF+pCa71fQnlW8L9cyn2E/6zJkzj4aYZWwc2KVJm5JBuaIIcu1oeI5IdZ5sl\n"
      "w5GeIeP0nXVHuhQf4mWrMi+KvQhorQEGftxnDhS0TWWEFVOUigRao7blBXY=\n"
      "-----END CERTIFICATE-----"),
    signed_("file:../security/certs/identity/test_participant_01_cert.pem"),
    signed_data_("data:,-----BEGIN CERTIFICATE-----\n"
      "MIIDhjCCAm4CAQEwDQYJKoZIhvcNAQELBQAwgbUxCzAJBgNVBAYTAlVTMQswCQYD\n"
      "VQQIDAJNTzEUMBIGA1UEBwwLU2FpbnQgTG91aXMxLDAqBgNVBAoMI09iamVjdCBD\n"
      "b21wdXRpbmcgKFRlc3QgSWRlbnRpdHkgQ0EpMSwwKgYDVQQDDCNPYmplY3QgQ29t\n"
      "cHV0aW5nIChUZXN0IElkZW50aXR5IENBKTEnMCUGCSqGSIb3DQEJARYYaW5mb0Bv\n"
      "YmplY3Rjb21wdXRpbmcuY29tMB4XDTIzMDcyNTA2MzExNVoXDTMzMDcyMjA2MzEx\n"
      "NVowXDEVMBMGA1UEAwwMT3p6aWUgT3ptYW5uMSEwHwYDVQQKDBhJbnRlcm5ldCBX\n"
      "aWRnaXRzIFB0eSBMdGQxEzARBgNVBAgMClNvbWUtU3RhdGUxCzAJBgNVBAYTAkFV\n"
      "MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEA0Zh19uPcQ/PWYOUXmL5A\n"
      "guBP+BpQuQKLsgdeigwQzXurQIcdK4Lz0rKQh0ZbCyZdUP1wTx0UlO+RosLhPBEl\n"
      "juesyf1Idis+GJFyiO61lK5taNj0nwIQcIJXzfgQfLG+wE3gsaio9nJ5OE2LBRZg\n"
      "9V6/fTaBQirvsL/NsQwkf9NvQAhk+nEaSxok2z35pe9ZCfy2J+Qs9SgIYrOeQ8eY\n"
      "to12Uvt4euLNzrRr7QhomIuUBLmAbiSj52Es78HqZ2Qa+1VSwPnOtDrUyNtxIF36\n"
      "9WH0TiaOfBvv1tfOG3+bmQrP4pMZyHHfbw0S08yDDxCzTYXCgbJxqg7/fsa9B8NZ\n"
      "uwIDAQABMA0GCSqGSIb3DQEBCwUAA4IBAQACefgHwieavqKmrnkm+S5WNHlXSN9e\n"
      "YLQumMfttm667K5TwlQMuKKO+wgnS3CgTBi43CsYipVwpsEMpsIcdfHc4eXXbPRc\n"
      "vje1VIpiRlfLRCeiZUBHbhfkSxAI+myEvqlZpmlvVUzmnjD3pDzHcBjslM/Jolj2\n"
      "YKUbPCq78IV+B+u/8A7q4H/QYsDCC+Hfyr1JUVMfvWiNitkqatEx3ZO0XWCGQEAb\n"
      "AjTB14qF3FhQMxpfaY/zc4cKiC/fjj9WNIGW7D7sJNiT8WKkjGZjNH8NjMI5qzUp\n"
      "fLXxT12zMxJeVYhVC7W6UvyJAeQJU7k/faxS4KljC9o0e9tOHnuKEM3k\n"
      "-----END CERTIFICATE-----"),
    signed_ec_("file:../security/certs/identity/test_participant_03_cert.pem"),
    not_signed_("file:../security/certs/identity/not_signed.pem")
  {

  }

  ~dds_DCPS_security_SSL_Certificate()
  {
  }

  static void SetUpTestCase()
  {
    openssl_init();
  }

  Certificate ca_;
  Certificate ca_data_;
  Certificate signed_;
  Certificate signed_data_;
  Certificate signed_ec_;
  Certificate not_signed_;
};

}

TEST_F(dds_DCPS_security_SSL_Certificate, Validate_RSASSA_PSS_SHA256_Success)
{
  ASSERT_EQ(signed_.validate(ca_), X509_V_OK);
}

TEST_F(dds_DCPS_security_SSL_Certificate, Validate_RSASSA_PSS_SHA256_Data_Success)
{
  ASSERT_EQ(signed_.validate(ca_data_), X509_V_OK);
}

TEST_F(dds_DCPS_security_SSL_Certificate, Validate_ECDSA_SHA256_Data_Success)
{
  ASSERT_EQ(signed_ec_.validate(ca_data_), X509_V_OK);
}

TEST_F(dds_DCPS_security_SSL_Certificate, Validate_RSASSA_PSS_SHA256_Failure_LoadingWrongKeyType)
{
  Certificate wrong_key_type("file:../security/certs/identity/test_participant_01_private_key.pem");
  ASSERT_NE(wrong_key_type.validate(ca_), X509_V_OK);
}

TEST_F(dds_DCPS_security_SSL_Certificate, Validate_RSASSA_PSS_SHA256_Failure_SelfSigned)
{
  ASSERT_NE(not_signed_.validate(ca_), X509_V_OK);
}

TEST_F(dds_DCPS_security_SSL_Certificate, SubjectNameDigest_RSASSA_PSS_SHA256_Success)
{
  typedef std::vector<unsigned char> hash_vec;

  hash_vec hash1, hash2;
  signed_.subject_name_digest(hash1);
  signed_data_.subject_name_digest(hash2);

  ASSERT_EQ(32u, hash1.size());
  ASSERT_EQ(hash1, hash2);
}

TEST_F(dds_DCPS_security_SSL_Certificate, Algorithm_RSASSA_PSS_SHA256_Success)
{
  std::string algorithm(signed_.dsign_algo());
  ASSERT_EQ(std::string("RSASSA-PSS-SHA256"), algorithm);
}

TEST_F(dds_DCPS_security_SSL_Certificate, Algorithm_ECDSA_SHA256_Success)
{
    std::string algorithm(signed_ec_.dsign_algo());
    ASSERT_EQ(std::string("ECDSA-SHA256"), algorithm);
}

TEST_F(dds_DCPS_security_SSL_Certificate, SubjectNameToString_Success)
{
  /* From this cmd: openssl x509 -noout -subject -in ./security/certs/identity/test_participant_01_cert.pem */
  std::string expected("CN = Ozzie Ozmann, O = Internet Widgits Pty Ltd, ST = Some-State, C = AU");
  std::string name;
  ASSERT_EQ(signed_.subject_name_to_str(name), 0 /* success! */);
  ASSERT_EQ(name, expected);
}

TEST_F(dds_DCPS_security_SSL_Certificate, SubjectNameFormatsMatch)
{
  // The one-line format OpenDDS uses and RFC 4514 list the attributes in opposite orders
  Certificate* const certs[] = {&ca_, &signed_, &signed_ec_};
  for (size_t i = 0; i < sizeof certs / sizeof certs[0]; ++i) {
    std::string one_line, rfc4514;
    ASSERT_EQ(0, certs[i]->subject_name_to_str(one_line));
    ASSERT_EQ(0, certs[i]->subject_name_to_str(rfc4514, XN_FLAG_RFC2253));
    SubjectName from_one_line, from_rfc4514;
    ASSERT_EQ(0, from_one_line.parse(one_line)) << one_line;
    ASSERT_EQ(0, from_rfc4514.parse(rfc4514)) << rfc4514;
    EXPECT_EQ(from_one_line, from_rfc4514) << one_line << " vs " << rfc4514;
  }
}

namespace {

struct TestName {
  X509_NAME* name;
  TestName() : name(X509_NAME_new()) {}
  ~TestName() { X509_NAME_free(name); }

  // set 0 starts a new RDN, -1 adds to the previous one
  TestName& add(const char* field, const std::string& value, int set = 0, int type = MBSTRING_UTF8)
  {
    X509_NAME_add_entry_by_txt(name, field, type, reinterpret_cast<const unsigned char*>(value.data()),
                               static_cast<int>(value.size()), -1, set);
    return *this;
  }
};

EVP_PKEY* test_key()
{
  static EVP_PKEY* key = 0;
  if (!key) {
    EVP_PKEY_CTX* const kctx = EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, 0);
    if (!kctx || EVP_PKEY_keygen_init(kctx) <= 0 || EVP_PKEY_CTX_set_rsa_keygen_bits(kctx, 2048) <= 0 ||
        EVP_PKEY_keygen(kctx, &key) <= 0) {
      ADD_FAILURE() << "key generation failed";
    }
    EVP_PKEY_CTX_free(kctx);
  }
  return key;
}

// A self-signed certificate with the given subject
Certificate make_cert(const TestName& subject)
{
  EVP_PKEY* const key = test_key();

  X509* const x = X509_new();
  X509_set_version(x, 2);
  ASN1_INTEGER_set(X509_get_serialNumber(x), 1);
  X509_gmtime_adj(X509_get_notBefore(x), 0);
  X509_gmtime_adj(X509_get_notAfter(x), 3600);
  X509_set_subject_name(x, subject.name);
  X509_set_issuer_name(x, subject.name);
  X509_set_pubkey(x, key);
  if (!X509_sign(x, key, EVP_sha256())) {
    ADD_FAILURE() << "signing failed";
  }

  BIO* const bio = BIO_new(BIO_s_mem());
  PEM_write_bio_X509(bio, x);
  char* data = 0;
  const long len = BIO_get_mem_data(bio, &data);
  const std::string pem(data, static_cast<size_t>(len));
  BIO_free(bio);
  X509_free(x);
  return Certificate("data:," + pem);
}

}

TEST(dds_DCPS_security_SSL_Certificate_SubjectName, MatchesPrintedForm)
{
  const char* const values[] = {
    "a, b+c=d", " lead", "trail ", "say \"hi\"", "back\\slash", "a/b; <c> #d", "#1", "Jos\xC3\xA9", "ctl\x01" "x",
  };
  for (size_t i = 0; i < sizeof values / sizeof values[0]; ++i) {
    TestName subject;
    subject.add("C", "US").add("O", values[i]).add("CN", "x").add("UID", "7", -1);
    const Certificate cert = make_cert(subject);
    SubjectName from_cert, one_line, rfc4514;
    ASSERT_EQ(0, cert.subject_name(from_cert)) << values[i];
    std::string printed;
    ASSERT_EQ(0, cert.subject_name_to_str(printed));
    ASSERT_EQ(0, one_line.parse(printed)) << printed;
    EXPECT_TRUE(from_cert.same_order(one_line)) << printed;
    ASSERT_EQ(0, cert.subject_name_to_str(printed, XN_FLAG_RFC2253));
    ASSERT_EQ(0, rfc4514.parse(printed)) << printed;
    EXPECT_EQ(from_cert, rfc4514) << printed;
    EXPECT_FALSE(from_cert.same_order(rfc4514)) << printed;
  }
}

TEST(dds_DCPS_security_SSL_Certificate_SubjectName, StringTypes)
{
  // "Jos\u00e9" in each string type
  const struct {
    int type;
    std::string bytes;
  } values[] = {
    {V_ASN1_UTF8STRING, "Jos\xC3\xA9"},
    {V_ASN1_T61STRING, "Jos\xE9"},
    {V_ASN1_BMPSTRING, std::string("\0J\0o\0s\0\xE9", 8)},
    {V_ASN1_UNIVERSALSTRING, std::string("\0\0\0J\0\0\0o\0\0\0s\0\0\0\xE9", 16)},
  };
  for (size_t i = 0; i < sizeof values / sizeof values[0]; ++i) {
    TestName subject;
    subject.add("C", "US").add("CN", values[i].bytes, 0, values[i].type);
    const Certificate cert = make_cert(subject);
    SubjectName from_cert, one_line;
    ASSERT_EQ(0, cert.subject_name(from_cert)) << values[i].type;
    EXPECT_EQ(from_cert, SubjectName("CN=Jos\xC3\xA9,C=US")) << values[i].type;
    std::string printed;
    ASSERT_EQ(0, cert.subject_name_to_str(printed));
    ASSERT_EQ(0, one_line.parse(printed)) << printed;
    EXPECT_TRUE(from_cert.same_order(one_line)) << printed;
  }
}

TEST(dds_DCPS_security_SSL_Certificate_SubjectName, MultiValuedRdn)
{
  TestName grouped, separate;
  grouped.add("C", "US").add("CN", "x").add("UID", "7", -1);
  separate.add("C", "US").add("CN", "x").add("UID", "7");
  SubjectName a, b;
  ASSERT_EQ(0, make_cert(grouped).subject_name(a));
  ASSERT_EQ(0, make_cert(separate).subject_name(b));
  EXPECT_NE(a, b);
  EXPECT_EQ(a, SubjectName("UID=7+CN=x,C=US"));
  EXPECT_EQ(b, SubjectName("UID=7,CN=x,C=US"));
}

TEST(dds_DCPS_security_SSL_Certificate_SubjectName, NonStringValue)
{
  // OpenSSL prints this as CN = #0303014142, and the string "#0303014142" as CN = "#0303014142"
  TestName bits, text;
  bits.add("C", "US").add("CN", std::string("\x01" "AB"), 0, V_ASN1_BIT_STRING);
  text.add("C", "US").add("CN", "#0303014142");
  SubjectName sn;
  EXPECT_EQ(1, make_cert(bits).subject_name(sn));
  std::string printed;
  ASSERT_EQ(0, make_cert(bits).subject_name_to_str(printed));
  EXPECT_EQ(1, sn.parse(printed)) << printed;
  ASSERT_EQ(0, make_cert(text).subject_name(sn));
  EXPECT_EQ(sn, SubjectName("CN=\\#0303014142,C=US"));
}

TEST(dds_DCPS_security_SSL_Certificate_SubjectName, LongOid)
{
  // OpenSSL prints both OIDs the same way, since it truncates them to 79 characters
  const std::string oid79 = "1.3.6.1.4.1.99999.111111111.222222222.333333333.444444444.555555555.666666666.7";
  ASSERT_EQ(79u, oid79.size());
  TestName a, b;
  a.add("CN", "x").add(oid79.c_str(), "admin");
  b.add("CN", "x").add((oid79 + ".1").c_str(), "admin");
  SubjectName sa, sb;
  ASSERT_EQ(0, make_cert(a).subject_name(sa));
  ASSERT_EQ(0, make_cert(b).subject_name(sb));
  EXPECT_NE(sa, sb);
  std::string printed_a, printed_b;
  ASSERT_EQ(0, make_cert(a).subject_name_to_str(printed_a));
  ASSERT_EQ(0, make_cert(b).subject_name_to_str(printed_b));
  EXPECT_EQ(printed_a, printed_b);
  EXPECT_EQ(1, sb.parse(printed_b)) << printed_b;

  // Here the printed OID ends in '.', which must not make it part of the previous value
  TestName c;
  c.add("C", "US").add("CN", "Alice").add(
    "1.3.6.1.4.1.99999.111111111.222222222.333333333.444444444.555555555.13203.8861.75030", "admin");
  std::string printed_c;
  ASSERT_EQ(0, make_cert(c).subject_name_to_str(printed_c));
  EXPECT_EQ(1, sb.parse(printed_c)) << printed_c;
}

TEST_F(dds_DCPS_security_SSL_Certificate, SerializeDeserialize_RSASSA_PSS_SHA256_Success)
{
  DDS::OctetSeq tmp;
  ASSERT_EQ(0, signed_.serialize(tmp));

  Certificate copy(tmp);
  ASSERT_EQ(copy, signed_);
}

TEST_F(dds_DCPS_security_SSL_Certificate, SerializeDeserialize_ECDSA_SHA256_Success)
{
  DDS::OctetSeq tmp;
  ASSERT_EQ(0, signed_ec_.serialize(tmp));

  Certificate copy(tmp);
  ASSERT_EQ(copy, signed_ec_);
}

TEST_F(dds_DCPS_security_SSL_Certificate, AssignmentOperator_RSASSA_PSS_SHA256)
{
  Certificate c;
  c = signed_;
  ASSERT_EQ(c, signed_);
}

TEST_F(dds_DCPS_security_SSL_Certificate, AssignmentOperator_ECDSA_SHA256)
{
  Certificate c;
  c = signed_ec_;
  ASSERT_EQ(c, signed_ec_);
}

TEST_F(dds_DCPS_security_SSL_Certificate, CopyConstruct_RSASSA_PSS_SHA256)
{
  Certificate c(signed_);
  ASSERT_EQ(c, signed_);
}

TEST_F(dds_DCPS_security_SSL_Certificate, CopyConstruct_ECDSA_SHA256)
{
  Certificate c(signed_ec_);
  ASSERT_EQ(c, signed_ec_);
}

#endif
