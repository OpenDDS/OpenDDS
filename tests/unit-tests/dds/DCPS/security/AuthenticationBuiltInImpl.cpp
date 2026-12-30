/*
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#include <dds/OpenDDSConfigWrapper.h>

#if OPENDDS_CONFIG_SECURITY
#include <dds/DCPS/GuidUtils.h>
#include <dds/DCPS/Serializer.h>
#include <dds/DCPS/security/SSL/Certificate.h>
#include <dds/DCPS/security/SSL/PrivateKey.h>
#include <dds/DCPS/security/SSL/SignedDocument.h>
#include <dds/DCPS/security/SSL/Utils.h>
#include <dds/DCPS/security/CommonUtilities.h>
#include <dds/DCPS/security/TokenReader.h>
#include <dds/DCPS/security/AuthenticationBuiltInImpl.h>
#include <dds/DCPS/security/OpenSSL_init.h>

#include <dds/DCPS/RTPS/RtpsCoreC.h>
#include <dds/DCPS/RTPS/RtpsCoreTypeSupportImpl.h>

#include <cstring>
#include <algorithm>
#include <cstdio>

#include <gtest/gtest.h>

using OpenDDS::DCPS::GUID_t;
using DDS::DomainParticipantQos;
using namespace DDS::Security;
using namespace OpenDDS::Security;
using namespace OpenDDS::Security::SSL;

/// @brief Contains all relevant data needed for a simulated participant
/// in the authentication process.
struct MockParticipantData
{
  AuthenticationBuiltInImpl auth;

  DomainParticipantQos qos;
  GUID_t guid;
  GUID_t guid_adjusted;
  GUID_t guid_adjusted_remote;
  DomainId_t domain_id;
  SecurityException ex;

  IdentityHandle id_handle;
  IdentityHandle id_handle_remote;
  IdentityToken id_token;
  IdentityToken id_token_remote;
  AuthRequestMessageToken auth_request_message_token;
  AuthRequestMessageToken auth_request_message_token_remote;
  HandshakeHandle handshake_handle;
  AuthenticatedPeerCredentialToken auth_peer_credential_token;

  DDS::OctetSeq mock_participant_builtin_topic_data;

  static unsigned char next_guid_modifier;

  static GUID_t make_guid()
  {
    // Each subsequent call should have a lexicographically-greater value than the previous
    GUID_t result = { {0x01,0x03, // Vendor ID
                       0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, next_guid_modifier},
                      { {0x01, 0x02, next_guid_modifier}, 0xFF} };

    next_guid_modifier++;

    return result;
  }

  MockParticipantData() :
    auth(),
    guid(OpenDDS::DCPS::GUID_UNKNOWN),
    guid_adjusted(OpenDDS::DCPS::GUID_UNKNOWN),
    guid_adjusted_remote(OpenDDS::DCPS::GUID_UNKNOWN),
    domain_id(),
    ex(),
    id_handle(DDS::HANDLE_NIL),
    id_handle_remote(DDS::HANDLE_NIL),
    handshake_handle(DDS::HANDLE_NIL)
  {
    guid = make_guid();
  }

  void add_property(Property_t p) {
    PropertySeq& seq = qos.property.value;
    const CORBA::ULong len = seq.length();
    seq.length(len + 1);
    seq[len] = p;
  }

  void add_binary_property(BinaryProperty_t p) {
    BinaryPropertySeq& seq = qos.property.binary_value;
    const CORBA::ULong len = seq.length();
    seq.length(len + 1);
    seq[len] = p;
  }
};

unsigned char MockParticipantData::next_guid_modifier = 0x01;


struct dds_DCPS_security_AuthenticationBuiltInImpl : public ::testing::Test
{

  virtual ~dds_DCPS_security_AuthenticationBuiltInImpl()
  {

  }

  dds_DCPS_security_AuthenticationBuiltInImpl() {
    init_mock_participant_1();
    init_mock_participant_2();
  }

  void init_mock_participant_1()
  {
    Property_t idca, pkey, pass, idcert, cperms;

    idca.name = "dds.sec.auth.identity_ca";
    idca.value = "file:../security/certs/identity/identity_ca_cert.pem";
    idca.propagate = false;

    pkey.name = "dds.sec.auth.private_key";
    pkey.value = "file:../security/certs/identity/test_participant_01_private_key.pem";
    pkey.propagate = false;

    pass.name = "dds.sec.auth.password";
    pass.value = "";
    pass.propagate = false;

    idcert.name = "dds.sec.auth.identity_certificate";
    idcert.value = "file:../security/certs/identity/test_participant_01_cert.pem";
    idcert.propagate = false;

    cperms.name = "dds.sec.access.permissions";
    cperms.value = "file:../security/permissions/permissions_test_participant_01_JoinDomain_signed.p7s";
    cperms.propagate = false;

    mp1.add_property(idca);
    mp1.add_property(pkey);
    mp1.add_property(pass);
    mp1.add_property(idcert);
    mp1.add_property(cperms);

    fake_topic_data_from_cert(static_cast<const char*>(idcert.value),
                              mp1.mock_participant_builtin_topic_data,
                              mp1.guid);
  }

  void init_mock_participant_2()
  {
    Property_t idca, pkey, pass, idcert, cperms;

    idca.name = "dds.sec.auth.identity_ca";
    idca.value = "file:../security/certs/identity/identity_ca_cert.pem";
    idca.propagate = false;

    pkey.name = "dds.sec.auth.private_key";
    pkey.value = "file:../security/certs/identity/test_participant_02_private_key.pem";
    pkey.propagate = false;

    pass.name = "dds.sec.auth.password";
    pass.value = "";
    pass.propagate = false;

    idcert.name = "dds.sec.auth.identity_certificate";
    idcert.value = "file:../security/certs/identity/test_participant_02_cert.pem";
    idcert.propagate = false;

    cperms.name = "dds.sec.access.permissions";
    cperms.value = "file:../security/permissions/permissions_test_participant_02_JoinDomain_signed.p7s";
    cperms.propagate = false;

    mp2.add_property(idca);
    mp2.add_property(pkey);
    mp2.add_property(pass);
    mp2.add_property(idcert);
    mp2.add_property(cperms);

    fake_topic_data_from_cert(static_cast<const char*>(idcert.value),
                              mp2.mock_participant_builtin_topic_data,
                              mp2.guid);
  }


  static std::string value_of(const std::string& key, const PropertySeq& s)
  {
    const CORBA::ULong n = s.length();
    for (CORBA::ULong i = 0; i < n; ++i) {
        if (strcmp(s[i].name, key.c_str()) == 0)
          return static_cast<const char*>(s[i].value);
    }
    return "";
  }

  static const DDS::OctetSeq& value_of(const std::string& key, const BinaryPropertySeq& s)
  {
    const CORBA::ULong n = s.length();
    for (CORBA::ULong i = 0; i < n; ++i) {
        if (strcmp(s[i].name, key.c_str()) == 0)
          return s[i].value;
    }
    return EmptySequence;
  }

  static void add_param(OpenDDS::RTPS::ParameterList& param_list, const OpenDDS::RTPS::Parameter& param) {
    const CORBA::ULong length = param_list.length();
    param_list.length(length + 1);
    param_list[length] = param;
  }

  static void fake_topic_data_from_cert(const std::string& path, DDS::OctetSeq& dst, GUID_t guid)
  {
    using namespace OpenDDS::DCPS;
    // Fill this with data directly from the cert

    OpenDDS::Security::SSL::Certificate cert(path);

    // Same GUID as validate_local_identity; make_adjusted_guid doesn't allow src and dst to alias.
    GUID_t adjusted_guid;
    OpenDDS::Security::SSL::make_adjusted_guid(guid, adjusted_guid, cert);

    ACE_Message_Block buffer(1024);
    //buffer.wr_ptr(cpdata.length());
    OpenDDS::DCPS::Serializer serializer(&buffer, Encoding::KIND_XCDR1, ENDIAN_BIG);

    OpenDDS::RTPS::ParameterList params;
    OpenDDS::RTPS::Parameter p;
    p.guid(adjusted_guid);
    p._d(OpenDDS::RTPS::PID_PARTICIPANT_GUID);
    add_param(params, p);

    ASSERT_TRUE(serializer << params);

    dst.length(static_cast<CORBA::ULong>(buffer.length()));
    std::memcpy(dst.get_buffer(), buffer.rd_ptr(), dst.length());
  }

  static DDS::OctetSeq EmptySequence;

  MockParticipantData mp1;
  MockParticipantData mp2;
};

DDS::OctetSeq dds_DCPS_security_AuthenticationBuiltInImpl::EmptySequence = DDS::OctetSeq();

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl, ValidateLocalIdentity_MultipleParticipants_NoClash)
{
  AuthenticationBuiltInImpl auth;
  auth.validate_local_identity(mp1.id_handle, mp1.guid_adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex);
  auth.validate_local_identity(mp2.id_handle, mp2.guid_adjusted, mp2.domain_id, mp2.qos, mp2.guid, mp2.ex);

  auth.get_identity_token(mp1.id_token, mp1.id_handle, mp1.ex);
  auth.get_identity_token(mp2.id_token, mp2.id_handle, mp2.ex);

  OpenDDS::Security::TokenReader r1(mp1.id_token),  r2(mp2.id_token);

  const char *subject1 = r1.get_property_value("dds.cert.sn"),
             *subject2 = r2.get_property_value("dds.cert.sn");

  ASSERT_NE(0, std::strcmp(subject1, subject2));
}

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl, ValidateLocalIdentity_Success)
{
  AuthenticationBuiltInImpl auth;
  IdentityHandle h;
  GUID_t adjusted;
  ValidationResult_t r = auth.validate_local_identity(h, adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_OK);
}

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl, GetIdentityToken_Success)
{
  // From this cmd:  openssl x509 -noout -subject -in certs/identity/test_participant_01_cert.pem
  std::string cert_sn("CN = Ozzie Ozmann, O = Internet Widgits Pty Ltd, ST = Some-State, C = AU");

  // Same thing but with certs/identity/identity_ca_cert.pem
  std::string ca_sn("C = US, ST = MO, L = Saint Louis, O = Object Computing (Test Identity CA), CN = Object Computing (Test Identity CA), emailAddress = info@objectcomputing.com");

  AuthenticationBuiltInImpl auth;

  auth.validate_local_identity(mp1.id_handle, mp1.guid_adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex);

  ASSERT_EQ(true, auth.get_identity_token(mp1.id_token, mp1.id_handle, mp1.ex));

  ASSERT_EQ(cert_sn, value_of("dds.cert.sn", mp1.id_token.properties));
  ASSERT_EQ(ca_sn, value_of("dds.ca.sn", mp1.id_token.properties));

  ASSERT_EQ(std::string("RSA-2048"), value_of("dds.cert.algo", mp1.id_token.properties));
  ASSERT_EQ(std::string("RSA-2048"), value_of("dds.ca.algo", mp1.id_token.properties));
}

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl, ValidateRemoteIdentity_UsingLocalAuthRequestToken_PendingHandshakeRequest)
{
  AuthenticationBuiltInImpl auth;
  SecurityException ex;

  // Local participant
  ValidationResult_t r = auth.validate_local_identity(mp1.id_handle, mp1.guid_adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, auth.get_identity_token(mp1.id_token, mp1.id_handle, mp1.ex));

  // Remote participant
  r = auth.validate_local_identity(mp2.id_handle, mp2.guid_adjusted, mp2.domain_id, mp2.qos, mp2.guid, mp2.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, auth.get_identity_token(mp2.id_token, mp2.id_handle, mp2.ex));

  // Leave the remote-auth-request-token set to TokenNil to force local-auth-request
  r = auth.validate_remote_identity(mp2.id_handle,
                                    mp1.auth_request_message_token,
                                    mp2.auth_request_message_token,
                                    mp1.id_handle,
                                    mp2.id_token,
                                    mp2.guid_adjusted,
                                    ex);

  // Expected: Local auth request token non-nil because a nil remote-auth-request-token was passed-in
  ASSERT_EQ(1u, mp1.auth_request_message_token.binary_properties.length());
  ASSERT_EQ(0, strcmp(mp1.auth_request_message_token.binary_properties[0].name, "future_challenge"));
  ASSERT_EQ(32u /* 256bit nonce = 32 bytes */, mp1.auth_request_message_token.binary_properties[0].value.length());

  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_REQUEST, r);
}

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl, ValidateRemoteIdentity_CaSubjectNameFormats)
{
  // Shared attribute values: the cases differ only in format, or in the CA's O and CN
#define CA_SN_LOC_SLASH "/C=US/ST=MO/L=Saint Louis"
#define CA_SN_LOC_COMMA "C = US, ST = MO, L = Saint Louis"
#define CA_SN_TEST_CA "Object Computing (Test Identity CA)"
#define CA_SN_OTHER_CA "Some Other CA"
#define CA_SN_EMAIL "info@objectcomputing.com"
  const std::string oversized = "C = US, O = " + std::string(5000, 'x');
  const struct {
    const char* ca_sn;
    bool rejected;
  } cases[] = {
    // Same CA in the format other implementations use (OpenSSL X509_NAME_oneline)
    {CA_SN_LOC_SLASH "/O=" CA_SN_TEST_CA "/CN=" CA_SN_TEST_CA "/emailAddress=" CA_SN_EMAIL, false},
    {CA_SN_LOC_COMMA ", O = " CA_SN_TEST_CA ", CN = " CA_SN_TEST_CA ", emailAddress = " CA_SN_EMAIL, false},
    {CA_SN_LOC_SLASH "/O=" CA_SN_OTHER_CA "/CN=" CA_SN_OTHER_CA, true},
    {CA_SN_LOC_COMMA ", O = " CA_SN_OTHER_CA ", CN = " CA_SN_OTHER_CA, true},
    // RFC 2253 order
    {"emailAddress=" CA_SN_EMAIL ",CN=" CA_SN_TEST_CA ",O=" CA_SN_TEST_CA ",L=Saint Louis,ST=MO,C=US", false},
    // Spacing doesn't matter, but the order must be the same or reversed
    {"emailAddress=" CA_SN_EMAIL ", CN=" CA_SN_TEST_CA ", O=" CA_SN_TEST_CA ", L=Saint Louis, ST=MO, C=US", false},
    {"CN=" CA_SN_TEST_CA ",C=US,O=" CA_SN_TEST_CA ",ST=MO,emailAddress=" CA_SN_EMAIL ",L=Saint Louis", true},
    {"CN=" CA_SN_OTHER_CA ", O=" CA_SN_OTHER_CA ", L=Saint Louis, ST=MO, C=US", true},
    {"", true},
    {" \t ", true},
    // A hex-encoded value can't be compared
    {"CN=#0303014142,C=US", false},
    // Unparsable names are left to the handshake
    {"not a subject name", false},
    {"CN=", false},
    {"CN= ", false},
    {"C=US,O=", false},
    // Oversized names aren't parsed
    {oversized.c_str(), false},
  };
#undef CA_SN_LOC_SLASH
#undef CA_SN_LOC_COMMA
#undef CA_SN_TEST_CA
#undef CA_SN_OTHER_CA
#undef CA_SN_EMAIL

  for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
    SCOPED_TRACE(cases[i].ca_sn);
    AuthenticationBuiltInImpl auth;
    SecurityException ex;

    ValidationResult_t r = auth.validate_local_identity(mp1.id_handle, mp1.guid_adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex);
    ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
    r = auth.validate_local_identity(mp2.id_handle, mp2.guid_adjusted, mp2.domain_id, mp2.qos, mp2.guid, mp2.ex);
    ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
    ASSERT_TRUE(auth.get_identity_token(mp2.id_token, mp2.id_handle, mp2.ex));

    PropertySeq& props = mp2.id_token.properties;
    for (CORBA::ULong j = 0; j < props.length(); ++j) {
      if (std::strcmp(props[j].name, "dds.ca.sn") == 0) {
        props[j].value = cases[i].ca_sn;
      }
    }

    r = auth.validate_remote_identity(mp2.id_handle,
                                      mp1.auth_request_message_token,
                                      mp2.auth_request_message_token,
                                      mp1.id_handle,
                                      mp2.id_token,
                                      mp2.guid_adjusted,
                                      ex);
    EXPECT_EQ(cases[i].rejected, r == DDS::Security::VALIDATION_FAILED);
    if (cases[i].rejected) {
      EXPECT_NE(std::string(ex.message.in()).find("dds.ca.sn"), std::string::npos);
    }
  }
}

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl, ValidateRemoteIdentity_LocalAuthRequestTokenNil_PendingHandshakeMessage)
{
  AuthenticationBuiltInImpl auth;
  SecurityException ex;

  // Local participant: notice how it is mp2 this time
  ValidationResult_t r = auth.validate_local_identity(mp2.id_handle, mp2.guid_adjusted, mp2.domain_id, mp2.qos, mp2.guid, mp2.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, auth.get_identity_token(mp2.id_token, mp2.id_handle, mp2.ex));

  // Remote participant: mp1 this time
  r = auth.validate_local_identity(mp1.id_handle, mp1.guid_adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, auth.get_identity_token(mp1.id_token, mp1.id_handle, mp1.ex));

  // Pretend like we're passing messages here ... tokens and guids are transfered OK
  mp1.id_token_remote = mp2.id_token;
  mp1.guid_adjusted_remote = mp2.guid_adjusted;

  // First, generate an auth-request-token for the "remote" participant mp1. TokenNil is passed in this time
  // so it will force-generate a local token associated with mp1. The results for this don't matter that much
  // because the next call to validate_remote_identity is where the magic (in this test) happens.
  // Both sides of the handshake validate remote identity
  r = auth.validate_remote_identity(mp1.id_handle_remote,
                                    mp1.auth_request_message_token,
                                    mp1.auth_request_message_token_remote,
                                    mp1.id_handle,
                                    mp1.id_token_remote,
                                    mp1.guid_adjusted_remote,
                                    ex);

  // Pretend like we're passing messages here ... tokens and guids are transfered OK
  mp2.id_token_remote = mp1.id_token;
  mp2.guid_adjusted_remote = mp1.guid_adjusted;
  mp2.auth_request_message_token_remote = mp1.auth_request_message_token;

  r = auth.validate_remote_identity(mp2.id_handle_remote,
                                    mp2.auth_request_message_token,
                                    mp2.auth_request_message_token_remote,
                                    mp2.id_handle,
                                    mp2.id_token_remote,
                                    mp2.guid_adjusted_remote,
                                    ex);

  // Make sure mp2 auth-request-token is TokenNil per the spec
  ASSERT_EQ(0u, mp2.auth_request_message_token.binary_properties.length());
  ASSERT_EQ(0u, mp2.auth_request_message_token.properties.length());
  ASSERT_EQ(0, strcmp(mp2.auth_request_message_token.class_id, ""));

  // Expected since now lexicographical GUID comparison yields: local > remote (in contrast to the test above)
  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE, r);
}

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl, BeginHandshakeRequest_UsingLocalAuthRequestToken_Success)
{
  AuthenticationBuiltInImpl auth;
  SecurityException ex;

  // Local participant
  ValidationResult_t r = auth.validate_local_identity(mp1.id_handle, mp1.guid_adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, auth.get_identity_token(mp1.id_token, mp1.id_handle, mp1.ex));

  // Remote participant
  r = auth.validate_local_identity(mp2.id_handle, mp2.guid_adjusted, mp2.domain_id, mp2.qos, mp2.guid, mp2.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, auth.get_identity_token(mp2.id_token, mp2.id_handle, mp2.ex));

  mp1.id_token_remote = mp2.id_token;
  mp1.guid_adjusted_remote = mp2.guid_adjusted;

  // Leave the remote-auth-request-token set to TokenNil to force local-auth-request
  r = auth.validate_remote_identity(mp1.id_handle_remote,
                                    mp1.auth_request_message_token,
                                    mp1.auth_request_message_token_remote,
                                    mp1.id_handle,
                                    mp1.id_token_remote,
                                    mp1.guid_adjusted_remote,
                                    ex);

  // Expected: Local auth request token non-nil because a nil remote-auth-request-token was passed-in
  ASSERT_EQ(1u, mp1.auth_request_message_token.binary_properties.length());
  ASSERT_EQ(0, strcmp(mp1.auth_request_message_token.binary_properties[0].name, "future_challenge"));
  ASSERT_EQ(32u /* 256bit nonce = 32 bytes */, mp1.auth_request_message_token.binary_properties[0].value.length());

  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_REQUEST, r);

  // Arbitrary... This isn't used in begin_handshake_request anyway!
  DDS::OctetSeq pretend_topic_data;
  pretend_topic_data.length(1);
  pretend_topic_data[0] = 'A';

  DDS::Security::HandshakeMessageToken request_token;

  // Since mp1 received VALIDATION_PENDING_HANDSHAKE_REQUEST: mp1 = initiator, mp2 = replier
  r = auth.begin_handshake_request(mp1.handshake_handle,
                                   request_token,
                                   mp1.id_handle,
                                   mp1.id_handle_remote,
                                   pretend_topic_data,
                                   ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE);
  ASSERT_NE(mp1.handshake_handle, DDS::HANDLE_NIL);

  // Since many of the out-params are randomly-generated it is only
  // practical to check the lengths of the resultant parameters
  const DDS::BinaryPropertySeq& bprops = request_token.binary_properties;
  const DDS::PropertySeq& props = request_token.properties;
  ASSERT_EQ(7u, bprops.length());
  ASSERT_EQ(0u, props.length());
  ASSERT_EQ(65u, value_of("dh1", bprops).length());
  {
    std::string expected("ECDH+prime256v1-CEUM");
    const DDS::OctetSeq& prop = value_of("c.kagree_algo", bprops);
    ASSERT_EQ(0, std::memcmp(expected.c_str(),
                              prop.get_buffer(),
                              std::min(CORBA::ULong(expected.length()),
                                       prop.length())));
  }
  {
    std::string expected("RSASSA-PSS-SHA256");
    const DDS::OctetSeq& prop = value_of("c.dsign_algo", bprops);
    ASSERT_EQ(0, std::memcmp(expected.c_str(),
                              prop.get_buffer(),
                              std::min(CORBA::ULong(expected.length()),
                                       prop.length())));
  }

  ASSERT_EQ(32u, value_of("challenge1", bprops).length());

  // The operation shall check the content of the local_auth_request_token associated
  // with the remote_identity_handle. If the value is _not_ TokenNIL then "challenge1"
  // should be equal to the local_auth_request_token "future_challenge" property.
  //
  // Above the local-auth-request was forced, so the remote_identity_handle must map to
  // a non-nil local_auth_request_token. As such, "future_challenge" and "challenge1"
  // should be equivalent.
  {
    const DDS::OctetSeq& prop1 = value_of("challenge1", bprops);
    const DDS::OctetSeq& prop2 = value_of("future_challenge", mp1.auth_request_message_token.binary_properties);
    ASSERT_EQ(0, std::memcmp(prop1.get_buffer(),
                             prop2.get_buffer(),
                             std::min(prop1.length(),
                                      prop2.length())));
  }

}

struct dds_DCPS_security_AuthenticationBuiltInImpl_BeginHandshakeReplyTest : public dds_DCPS_security_AuthenticationBuiltInImpl
{
  dds_DCPS_security_AuthenticationBuiltInImpl_BeginHandshakeReplyTest()
  {

  }

};

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl_BeginHandshakeReplyTest, BeginHandshakeReply_PendingHandshakeMessage_Success)
{
  AuthenticationBuiltInImpl auth;
  SecurityException ex;

  // Local participant: notice how it is mp2 this time
  ValidationResult_t r = auth.validate_local_identity(mp2.id_handle, mp2.guid_adjusted, mp2.domain_id, mp2.qos, mp2.guid, mp2.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, auth.get_identity_token(mp2.id_token, mp2.id_handle, mp2.ex));

  // Remote participant: mp1 this time
  r = auth.validate_local_identity(mp1.id_handle, mp1.guid_adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, auth.get_identity_token(mp1.id_token, mp1.id_handle, mp1.ex));

  mp1.id_token_remote = mp2.id_token;
  mp1.guid_adjusted_remote = mp2.guid_adjusted;

  // Both sides of the handshake validate remote identity
  r = auth.validate_remote_identity(mp1.id_handle_remote,
                                    mp1.auth_request_message_token,
                                    mp1.auth_request_message_token_remote,
                                    mp1.id_handle,
                                    mp1.id_token_remote,
                                    mp1.guid_adjusted_remote,
                                    ex);

  // Expected: Local auth request token non-nil because a nil remote-auth-request-token was passed-in
  ASSERT_EQ(1u, mp1.auth_request_message_token.binary_properties.length());
  ASSERT_EQ(0, strcmp(mp1.auth_request_message_token.binary_properties[0].name, "future_challenge"));
  ASSERT_EQ(32u /* 256bit nonce = 32 bytes */, mp1.auth_request_message_token.binary_properties[0].value.length());

  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_REQUEST, r);

  DDS::Security::HandshakeMessageToken request_token;

  // Since mp1 received VALIDATION_PENDING_HANDSHAKE_REQUEST: mp1 = initiator, mp2 = replier
  r = auth.begin_handshake_request(mp1.handshake_handle,
                                   request_token,
                                   mp1.id_handle,
                                   mp1.id_handle_remote,
                                   mp1.mock_participant_builtin_topic_data,
                                   ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE);
  ASSERT_NE(mp1.handshake_handle, DDS::HANDLE_NIL);

  r = auth.validate_remote_identity(mp1.id_handle,
                                    mp2.auth_request_message_token,
                                    mp1.auth_request_message_token,
                                    mp2.id_handle,
                                    mp1.id_token,
                                    mp1.guid_adjusted,
                                    ex);

  // Make sure mp2 auth-request-token is TokenNil because a non-nil (received over the network) remote-auth-request-token was passed in
  ASSERT_EQ(0u, mp2.auth_request_message_token.binary_properties.length());
  ASSERT_EQ(0u, mp2.auth_request_message_token.properties.length());
  ASSERT_EQ(0, strcmp(mp2.auth_request_message_token.class_id, ""));

  // mp2 is the one performing the handhsake reply
  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE, r);

  DDS::Security::HandshakeMessageToken reply_token(request_token);

  r = auth.begin_handshake_reply(mp2.handshake_handle,
                                 reply_token, // Token received from mp1 after it called begin_handshake_request
                                 mp1.id_handle,
                                 mp2.id_handle,
                                 mp2.mock_participant_builtin_topic_data,
                                 ex);
  const DDS::Security::HandshakeHandle mp2_handshake_handle = mp2.handshake_handle;

  ASSERT_EQ(r, DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE);
  ASSERT_NE(mp2_handshake_handle, DDS::HANDLE_NIL);

  // Suppose the initiator didn't get the reply and resends the request.
  DDS::Security::HandshakeMessageToken resent_request_token(request_token);

  r = auth.begin_handshake_reply(mp2.handshake_handle,
                                 resent_request_token, // Token received from mp1 after it called begin_handshake_request
                                 mp1.id_handle,
                                 mp2.id_handle,
                                 mp2.mock_participant_builtin_topic_data,
                                 ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE);
  ASSERT_EQ(mp2_handshake_handle, mp2.handshake_handle);
}

namespace {
  // Copy of request with c.kagree_algo set to algo, or removed if algo is null
  HandshakeMessageToken with_kagree_algo(const HandshakeMessageToken& request, const char* algo)
  {
    HandshakeMessageToken token(request);
    BinaryPropertySeq& props = token.binary_properties;
    CORBA::ULong out = 0;
    for (CORBA::ULong i = 0; i < props.length(); ++i) {
      if (std::strcmp(props[i].name, "c.kagree_algo") == 0) {
        if (!algo) {
          continue;
        }
        const CORBA::ULong len = static_cast<CORBA::ULong>(std::strlen(algo) + 1);
        props[i].value.length(len);
        std::memcpy(props[i].value.get_buffer(), algo, len);
      }
      if (out != i) {
        props[out] = props[i];
      }
      ++out;
    }
    props.length(out);
    return token;
  }
}

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl_BeginHandshakeReplyTest, BeginHandshakeReply_UnknownOrMissingKagreeAlgo_Failed)
{
  SecurityException ex;

  ValidationResult_t r = mp2.auth.validate_local_identity(mp2.id_handle, mp2.guid_adjusted, mp2.domain_id, mp2.qos, mp2.guid, mp2.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_TRUE(mp2.auth.get_identity_token(mp2.id_token, mp2.id_handle, mp2.ex));

  r = mp1.auth.validate_local_identity(mp1.id_handle, mp1.guid_adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_TRUE(mp1.auth.get_identity_token(mp1.id_token, mp1.id_handle, mp1.ex));

  mp1.id_token_remote = mp2.id_token;
  mp1.guid_adjusted_remote = mp2.guid_adjusted;
  r = mp1.auth.validate_remote_identity(mp1.id_handle_remote,
                                        mp1.auth_request_message_token,
                                        mp1.auth_request_message_token_remote,
                                        mp1.id_handle,
                                        mp1.id_token_remote,
                                        mp1.guid_adjusted_remote,
                                        ex);
  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_REQUEST, r);

  DDS::Security::HandshakeMessageToken request_token;
  r = mp1.auth.begin_handshake_request(mp1.handshake_handle,
                                       request_token,
                                       mp1.id_handle,
                                       mp1.id_handle_remote,
                                       mp1.mock_participant_builtin_topic_data,
                                       ex);
  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE, r);

  mp2.id_token_remote = mp1.id_token;
  mp2.guid_adjusted_remote = mp1.guid_adjusted;
  mp2.auth_request_message_token_remote = mp1.auth_request_message_token;
  r = mp2.auth.validate_remote_identity(mp2.id_handle_remote,
                                        mp2.auth_request_message_token,
                                        mp2.auth_request_message_token_remote,
                                        mp2.id_handle,
                                        mp2.id_token_remote,
                                        mp2.guid_adjusted_remote,
                                        ex);
  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE, r);

  DDS::Security::HandshakeMessageToken unknown_token = with_kagree_algo(request_token, "DH+Unknown");
  r = mp2.auth.begin_handshake_reply(mp2.handshake_handle,
                                     unknown_token,
                                     mp2.id_handle_remote,
                                     mp2.id_handle,
                                     mp2.mock_participant_builtin_topic_data,
                                     ex);
  EXPECT_EQ(DDS::Security::VALIDATION_FAILED, r);
  EXPECT_STREQ("Unsupported or missing 'c.kagree_algo' property supplied", ex.message.in());
  EXPECT_EQ(DDS::HANDLE_NIL, mp2.handshake_handle);

  DDS::Security::HandshakeMessageToken missing_token = with_kagree_algo(request_token, 0);
  ASSERT_EQ(request_token.binary_properties.length() - 1, missing_token.binary_properties.length());
  r = mp2.auth.begin_handshake_reply(mp2.handshake_handle,
                                     missing_token,
                                     mp2.id_handle_remote,
                                     mp2.id_handle,
                                     mp2.mock_participant_builtin_topic_data,
                                     ex);
  EXPECT_EQ(DDS::Security::VALIDATION_FAILED, r);
  EXPECT_STREQ("Unsupported or missing 'c.kagree_algo' property supplied", ex.message.in());
  EXPECT_EQ(DDS::HANDLE_NIL, mp2.handshake_handle);

  // The unmodified request still succeeds
  DDS::Security::HandshakeMessageToken reply_token(request_token);
  r = mp2.auth.begin_handshake_reply(mp2.handshake_handle,
                                     reply_token,
                                     mp2.id_handle_remote,
                                     mp2.id_handle,
                                     mp2.mock_participant_builtin_topic_data,
                                     ex);
  EXPECT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE, r);
}

namespace {
  // Copy of token with property name set to the given bytes
  HandshakeMessageToken with_property(const HandshakeMessageToken& token, const char* name, const char* value, size_t len)
  {
    HandshakeMessageToken result(token);
    BinaryPropertySeq& props = result.binary_properties;
    bool found = false;
    for (CORBA::ULong i = 0; i < props.length(); ++i) {
      if (std::strcmp(props[i].name, name) == 0) {
        props[i].value.length(static_cast<CORBA::ULong>(len));
        std::memcpy(props[i].value.get_buffer(), value, len);
        found = true;
      }
    }
    EXPECT_TRUE(found) << name;
    return result;
  }

  // Hash of the c.* properties of token, as for hash_c1 and hash_c2
  DDS::OctetSeq credential_hash(const HandshakeMessageToken& token)
  {
    static const char* const names[] = {"c.id", "c.perm", "c.pdata", "c.dsign_algo", "c.kagree_algo"};
    BinaryPropertySeq props;
    props.length(5);
    for (CORBA::ULong i = 0; i < 5; ++i) {
      props[i].name = names[i];
      props[i].value = TokenReader(token).get_bin_property_value(names[i]);
      props[i].propagate = true;
    }
    DDS::OctetSeq hash;
    hash_serialized(props, hash);
    return hash;
  }

  DDS::OctetSeq algo_bytes(const char* name, size_t len)
  {
    DDS::OctetSeq value;
    value.length(static_cast<CORBA::ULong>(len));
    std::memcpy(value.get_buffer(), name, len);
    return value;
  }

  void append(BinaryPropertySeq& props, const char* name, const DDS::OctetSeq& value)
  {
    const CORBA::ULong i = props.length();
    props.length(i + 1);
    props[i].name = name;
    props[i].value = value;
    props[i].propagate = true;
  }

  bool same_bytes(const DDS::OctetSeq& a, const DDS::OctetSeq& b)
  {
    return a.length() == b.length() && std::memcmp(a.get_buffer(), b.get_buffer(), a.length()) == 0;
  }
}

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl_BeginHandshakeReplyTest, Handshake_AlgoNamesWithoutNull_Success)
{
  SecurityException ex;
  Property_t debug;
  debug.name = AuthenticationBuiltInImpl::PROPERTY_HANDSHAKE_DEBUG;
  debug.value = "true";
  debug.propagate = false;
  mp2.add_property(debug);

  ValidationResult_t r = mp2.auth.validate_local_identity(mp2.id_handle, mp2.guid_adjusted, mp2.domain_id, mp2.qos, mp2.guid, mp2.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_TRUE(mp2.auth.get_identity_token(mp2.id_token, mp2.id_handle, mp2.ex));

  r = mp1.auth.validate_local_identity(mp1.id_handle, mp1.guid_adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_TRUE(mp1.auth.get_identity_token(mp1.id_token, mp1.id_handle, mp1.ex));

  mp1.id_token_remote = mp2.id_token;
  mp1.guid_adjusted_remote = mp2.guid_adjusted;
  r = mp1.auth.validate_remote_identity(mp1.id_handle_remote,
                                        mp1.auth_request_message_token,
                                        mp1.auth_request_message_token_remote,
                                        mp1.id_handle,
                                        mp1.id_token_remote,
                                        mp1.guid_adjusted_remote,
                                        ex);
  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_REQUEST, r);

  DDS::Security::HandshakeMessageToken request_token;
  r = mp1.auth.begin_handshake_request(mp1.handshake_handle,
                                       request_token,
                                       mp1.id_handle,
                                       mp1.id_handle_remote,
                                       mp1.mock_participant_builtin_topic_data,
                                       ex);
  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE, r);

  // The request is sent with the trailing null
  const char kagree[] = "ECDH+prime256v1-CEUM";
  const char dsign[] = "RSASSA-PSS-SHA256";
  EXPECT_TRUE(same_bytes(algo_bytes(kagree, sizeof kagree), value_of("c.kagree_algo", request_token.binary_properties)));
  EXPECT_TRUE(same_bytes(algo_bytes(dsign, sizeof dsign), value_of("c.dsign_algo", request_token.binary_properties)));

  mp2.id_token_remote = mp1.id_token;
  mp2.guid_adjusted_remote = mp1.guid_adjusted;
  mp2.auth_request_message_token_remote = mp1.auth_request_message_token;
  r = mp2.auth.validate_remote_identity(mp2.id_handle_remote,
                                        mp2.auth_request_message_token,
                                        mp2.auth_request_message_token_remote,
                                        mp2.id_handle,
                                        mp2.id_token_remote,
                                        mp2.guid_adjusted_remote,
                                        ex);
  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE, r);

  // c.dsign_algo must match the certificate in c.id
  const char ecdsa[] = "ECDSA-SHA256";
  DDS::Security::HandshakeMessageToken wrong_dsign = with_property(request_token, "c.dsign_algo", ecdsa, sizeof ecdsa);
  r = mp2.auth.begin_handshake_reply(mp2.handshake_handle,
                                     wrong_dsign,
                                     mp2.id_handle_remote,
                                     mp2.id_handle,
                                     mp2.mock_participant_builtin_topic_data,
                                     ex);
  EXPECT_EQ(DDS::Security::VALIDATION_FAILED, r);
  EXPECT_STREQ("'c.dsign_algo' property does not match 'c.id'", ex.message.in());

  // Names without the trailing null, as Fast DDS sends them
  DDS::Security::HandshakeMessageToken no_null =
    with_property(with_property(request_token, "c.kagree_algo", kagree, sizeof kagree - 1),
                  "c.dsign_algo", dsign, sizeof dsign - 1);
  DDS::Security::HandshakeMessageToken reply_token(no_null);
  r = mp2.auth.begin_handshake_reply(mp2.handshake_handle,
                                     reply_token,
                                     mp2.id_handle_remote,
                                     mp2.id_handle,
                                     mp2.mock_participant_builtin_topic_data,
                                     ex);
  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE, r);

  // The reply still sends the trailing null, and the hashes cover the bytes as sent
  const BinaryPropertySeq& bprops = reply_token.binary_properties;
  EXPECT_TRUE(same_bytes(value_of("c.kagree_algo", request_token.binary_properties), value_of("c.kagree_algo", bprops)));
  EXPECT_EQ(sizeof dsign, value_of("c.dsign_algo", bprops).length());
  EXPECT_TRUE(same_bytes(credential_hash(no_null), value_of("hash_c1", bprops)));
  EXPECT_TRUE(same_bytes(credential_hash(reply_token), value_of("hash_c2", bprops)));

  // The requester checks the reply's names against the certificate and the request
  DDS::Security::HandshakeMessageToken final_token;
  ex = SecurityException();
  r = mp1.auth.process_handshake(final_token, with_property(reply_token, "c.dsign_algo", ecdsa, sizeof ecdsa),
                                 mp1.handshake_handle, ex);
  EXPECT_EQ(DDS::Security::VALIDATION_FAILED, r);
  EXPECT_STREQ("'c.dsign_algo' property does not match 'c.id'", ex.message.in());

  const char modp[] = "DH+MODP-2048-256";
  ex = SecurityException();
  r = mp1.auth.process_handshake(final_token, with_property(reply_token, "c.kagree_algo", modp, sizeof modp),
                                 mp1.handshake_handle, ex);
  EXPECT_EQ(DDS::Security::VALIDATION_FAILED, r);
  EXPECT_STREQ("'c.kagree_algo' property does not match the request", ex.message.in());

  // A reply with names without the trailing null, signed over hash_c2 of the names as sent, is accepted
  DDS::Security::HandshakeMessageToken reply_no_null =
    with_property(with_property(reply_token, "c.kagree_algo", kagree, sizeof kagree - 1),
                  "c.dsign_algo", dsign, sizeof dsign - 1);
  BinaryPropertySeq sign_these;
  append(sign_these, "hash_c2", credential_hash(reply_no_null));
  append(sign_these, "challenge2", value_of("challenge2", bprops));
  append(sign_these, "dh2", value_of("dh2", bprops));
  append(sign_these, "challenge1", value_of("challenge1", bprops));
  append(sign_these, "dh1", value_of("dh1", request_token.binary_properties));
  // The requester's hash_c1 covers the request as it sent it, with the trailing nulls
  append(sign_these, "hash_c1", credential_hash(request_token));
  DDS::OctetSeq signature;
  const OpenDDS::Security::SSL::PrivateKey mp2_key("file:../security/certs/identity/test_participant_02_private_key.pem");
  ASSERT_EQ(0, OpenDDS::Security::SSL::sign_serialized(sign_these, mp2_key, signature));
  reply_no_null = with_property(reply_no_null, "signature",
                                reinterpret_cast<const char*>(signature.get_buffer()), signature.length());
  r = mp1.auth.process_handshake(final_token, reply_no_null, mp1.handshake_handle, ex);
  EXPECT_EQ(DDS::Security::VALIDATION_OK_FINAL_MESSAGE, r) << ex.message.in();
}

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl, BeginHandshakeRequest_BeginHandshakeReply_ProcessHandshake_Success)
{
  AuthenticationBuiltInImpl auth;
  SecurityException ex;

  // Local participant: notice how it is mp2 this time
  ValidationResult_t r = auth.validate_local_identity(mp2.id_handle, mp2.guid_adjusted, mp2.domain_id, mp2.qos, mp2.guid, mp2.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, auth.get_identity_token(mp2.id_token, mp2.id_handle, mp2.ex));

  // Remote participant: mp1 this time
  r = auth.validate_local_identity(mp1.id_handle, mp1.guid_adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, auth.get_identity_token(mp1.id_token, mp1.id_handle, mp1.ex));

  IdentityHandle mp1_remote_mp2;
  // Both sides of the handshake validate remote identity
  r = auth.validate_remote_identity(mp1_remote_mp2,
                                    mp1.auth_request_message_token,
                                    mp2.auth_request_message_token,
                                    mp1.id_handle,
                                    mp2.id_token,
                                    mp2.guid_adjusted,
                                    ex);

  // Expected: Local auth request token non-nil because a nil remote-auth-request-token was passed-in
  ASSERT_EQ(1u, mp1.auth_request_message_token.binary_properties.length());
  ASSERT_EQ(0, strcmp(mp1.auth_request_message_token.binary_properties[0].name, "future_challenge"));
  ASSERT_EQ(32u /* 256bit nonce = 32 bytes */, mp1.auth_request_message_token.binary_properties[0].value.length());

  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_REQUEST, r);

  DDS::Security::HandshakeMessageToken request_token;

  // Since mp1 received VALIDATION_PENDING_HANDSHAKE_REQUEST: mp1 = initiator, mp2 = replier
  r = auth.begin_handshake_request(mp1.handshake_handle,
                                   request_token,
                                   mp1.id_handle,
                                   mp1_remote_mp2,
                                   mp1.mock_participant_builtin_topic_data,
                                   ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE);
  ASSERT_NE(mp1.handshake_handle, DDS::HANDLE_NIL);

  IdentityHandle mp2_remote_mp1;
  r = auth.validate_remote_identity(mp2_remote_mp1,
                                    mp2.auth_request_message_token,
                                    mp1.auth_request_message_token,
                                    mp2.id_handle,
                                    mp1.id_token,
                                    mp1.guid_adjusted,
                                    ex);

  // Make sure mp2 auth-request-token is TokenNil because a non-nil (received over the network) remote-auth-request-token was passed in
  ASSERT_EQ(0u, mp2.auth_request_message_token.binary_properties.length());
  ASSERT_EQ(0u, mp2.auth_request_message_token.properties.length());
  ASSERT_EQ(0, strcmp(mp2.auth_request_message_token.class_id, ""));

  // mp2 is the one performing the handhsake reply
  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE, r);

  DDS::Security::HandshakeMessageToken reply_token(request_token); // Request was an in-out param

  r = auth.begin_handshake_reply(mp2.handshake_handle,
                                 reply_token,
                                 mp2_remote_mp1,
                                 mp2.id_handle,
                                 mp2.mock_participant_builtin_topic_data,
                                 ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE);
  ASSERT_NE(mp2.handshake_handle, DDS::HANDLE_NIL);

  // Process handshake on mp1
  DDS::Security::HandshakeMessageToken final_token;
  r = auth.process_handshake(final_token,
                             reply_token,
                             mp1.handshake_handle,
                             ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_OK_FINAL_MESSAGE);

  // Process handshake on mp2
  DDS::Security::HandshakeMessageToken unused_token;
  r = auth.process_handshake(unused_token,
                             final_token,
                             mp2.handshake_handle,
                             ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_OK);
}

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl, SeparateAuthImpls_BeginHandshakeRequest_BeginHandshakeReply_ProcessHandshake_Success)
{
  // The goal here is not only to test having two separate Auth impl objects, but to make sure the info available to each side is cleanly separated
  // With the obvious exception of the data that is passed in messages
  SecurityException ex;

  // Local participant: notice how it is mp2 this time
  ValidationResult_t r = mp2.auth.validate_local_identity(mp2.id_handle, mp2.guid_adjusted, mp2.domain_id, mp2.qos, mp2.guid, mp2.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, mp2.auth.get_identity_token(mp2.id_token, mp2.id_handle, mp2.ex));

  // Remote participant: mp1 this time
  r = mp1.auth.validate_local_identity(mp1.id_handle, mp1.guid_adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, mp1.auth.get_identity_token(mp1.id_token, mp1.id_handle, mp1.ex));

  // Pretend like we're passing messages here ... tokens and guids are transfered OK
  mp1.id_token_remote = mp2.id_token;
  mp1.guid_adjusted_remote = mp2.guid_adjusted;

  // Both sides of the handshake validate remote identity
  r = mp1.auth.validate_remote_identity(mp1.id_handle_remote,
                                     mp1.auth_request_message_token,
                                     mp1.auth_request_message_token_remote,
                                     mp1.id_handle,
                                     mp1.id_token_remote,
                                     mp1.guid_adjusted_remote,
                                     ex);

  // Expected: Local auth request token non-nil because a nil remote-auth-request-token was passed-in
  ASSERT_EQ(1u, mp1.auth_request_message_token.binary_properties.length());
  ASSERT_EQ(0, strcmp(mp1.auth_request_message_token.binary_properties[0].name, "future_challenge"));
  ASSERT_EQ(32u /* 256bit nonce = 32 bytes */, mp1.auth_request_message_token.binary_properties[0].value.length());

  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_REQUEST, r);

  DDS::Security::HandshakeMessageToken request_token;

  // Since mp1 received VALIDATION_PENDING_HANDSHAKE_REQUEST: mp1 = initiator, mp2 = replier
  r = mp1.auth.begin_handshake_request(mp1.handshake_handle,
                                       request_token,
                                       mp1.id_handle,
                                       mp1.id_handle_remote,
                                       mp1.mock_participant_builtin_topic_data,
                                       ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE);
  ASSERT_NE(mp1.handshake_handle, DDS::HANDLE_NIL);

  // Pretend like we're passing messages here ... tokens and guids are transfered OK
  mp2.id_token_remote = mp1.id_token;
  mp2.guid_adjusted_remote = mp1.guid_adjusted;
  mp2.auth_request_message_token_remote = mp1.auth_request_message_token;

  r = mp2.auth.validate_remote_identity(mp2.id_handle_remote,
                                     mp2.auth_request_message_token,
                                     mp2.auth_request_message_token_remote,
                                     mp2.id_handle,
                                     mp2.id_token_remote,
                                     mp2.guid_adjusted_remote,
                                     ex);

  // Make sure mp2 auth-request-token is TokenNil because a non-nil (received over the network) remote-auth-request-token was passed in
  ASSERT_EQ(0u, mp2.auth_request_message_token.binary_properties.length());
  ASSERT_EQ(0u, mp2.auth_request_message_token.properties.length());
  ASSERT_EQ(0, strcmp(mp2.auth_request_message_token.class_id, ""));

  // mp2 is the one performing the handhsake reply
  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE, r);

  DDS::Security::HandshakeMessageToken reply_token(request_token); // Request was an in-out param

  r = mp2.auth.begin_handshake_reply(mp2.handshake_handle,
                                     reply_token,
                                     mp2.id_handle_remote,
                                     mp2.id_handle,
                                     mp2.mock_participant_builtin_topic_data,
                                     ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE);
  ASSERT_NE(mp2.handshake_handle, DDS::HANDLE_NIL);

  // Process handshake on mp1
  DDS::Security::HandshakeMessageToken final_token;
  r = mp1.auth.process_handshake(final_token,
                              reply_token,
                              mp1.handshake_handle,
                              ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_OK_FINAL_MESSAGE);

  // Process handshake on mp2
  DDS::Security::HandshakeMessageToken unused_token;
  r = mp2.auth.process_handshake(unused_token,
                              final_token,
                              mp2.handshake_handle,
                              ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_OK);
}

struct dds_DCPS_security_AuthenticationBuiltInImpl_GuidBindingTest : public dds_DCPS_security_AuthenticationBuiltInImpl
{
  void SetUp()
  {
    ASSERT_EQ(VALIDATION_OK, mp1.auth.validate_local_identity(mp1.id_handle, mp1.guid_adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex));
    ASSERT_TRUE(mp1.auth.get_identity_token(mp1.id_token, mp1.id_handle, mp1.ex));
    ASSERT_EQ(VALIDATION_OK, mp2.auth.validate_local_identity(mp2.id_handle, mp2.guid_adjusted, mp2.domain_id, mp2.qos, mp2.guid, mp2.ex));
    ASSERT_TRUE(mp2.auth.get_identity_token(mp2.id_token, mp2.id_handle, mp2.ex));
  }

  // mp1 initiates and mp2 replies; each side discovered the other under the given GUID.
  void begin_handshake(const GUID_t& mp1_remote_guid, const GUID_t& mp2_remote_guid,
                       HandshakeMessageToken& request_token, HandshakeMessageToken& reply_token)
  {
    ASSERT_EQ(VALIDATION_PENDING_HANDSHAKE_REQUEST,
              mp1.auth.validate_remote_identity(mp1.id_handle_remote, mp1.auth_request_message_token,
                                                mp1.auth_request_message_token_remote, mp1.id_handle,
                                                mp2.id_token, mp1_remote_guid, mp1.ex));
    ASSERT_EQ(VALIDATION_PENDING_HANDSHAKE_MESSAGE,
              mp1.auth.begin_handshake_request(mp1.handshake_handle, request_token, mp1.id_handle,
                                               mp1.id_handle_remote, mp1.mock_participant_builtin_topic_data, mp1.ex));

    mp2.auth_request_message_token_remote = mp1.auth_request_message_token;
    ASSERT_EQ(VALIDATION_PENDING_HANDSHAKE_MESSAGE,
              mp2.auth.validate_remote_identity(mp2.id_handle_remote, mp2.auth_request_message_token,
                                                mp2.auth_request_message_token_remote, mp2.id_handle,
                                                mp1.id_token, mp2_remote_guid, mp2.ex));
    reply_token = request_token;
  }

  static GUID_t other_participant(const GUID_t& guid)
  {
    GUID_t result = guid;
    result.guidPrefix[11] ^= 0xff;
    return result;
  }
};

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl_GuidBindingTest, MatchingPrefix_Success)
{
  // Only the GUID prefix in c.pdata has to match.
  const GUID_t mp1_remote_guid = OpenDDS::DCPS::make_part_guid(mp2.guid_adjusted);
  const GUID_t mp2_remote_guid = OpenDDS::DCPS::make_part_guid(mp1.guid_adjusted);
  HandshakeMessageToken request_token, reply_token, final_token, unused_token;
  ASSERT_NO_FATAL_FAILURE(begin_handshake(mp1_remote_guid, mp2_remote_guid, request_token, reply_token));

  ASSERT_EQ(VALIDATION_PENDING_HANDSHAKE_MESSAGE,
            mp2.auth.begin_handshake_reply(mp2.handshake_handle, reply_token, mp2.id_handle_remote,
                                           mp2.id_handle, mp2.mock_participant_builtin_topic_data, mp2.ex));
  ASSERT_EQ(VALIDATION_OK_FINAL_MESSAGE,
            mp1.auth.process_handshake(final_token, reply_token, mp1.handshake_handle, mp1.ex));
  ASSERT_EQ(VALIDATION_OK,
            mp2.auth.process_handshake(unused_token, final_token, mp2.handshake_handle, mp2.ex));
}

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl_GuidBindingTest, BeginHandshakeReply_CpdataGuidMismatch_Failure)
{
  HandshakeMessageToken request_token, reply_token;
  ASSERT_NO_FATAL_FAILURE(begin_handshake(mp2.guid_adjusted, other_participant(mp1.guid_adjusted), request_token, reply_token));

  EXPECT_EQ(VALIDATION_FAILED,
            mp2.auth.begin_handshake_reply(mp2.handshake_handle, reply_token, mp2.id_handle_remote,
                                           mp2.id_handle, mp2.mock_participant_builtin_topic_data, mp2.ex));
  EXPECT_STREQ("Participant GUID in 'c.pdata' does not match the remote participant GUID", mp2.ex.message.in());
}

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl_GuidBindingTest, ProcessHandshakeReply_CpdataGuidMismatch_Failure)
{
  HandshakeMessageToken request_token, reply_token, final_token;
  ASSERT_NO_FATAL_FAILURE(begin_handshake(other_participant(mp2.guid_adjusted), mp1.guid_adjusted, request_token, reply_token));

  ASSERT_EQ(VALIDATION_PENDING_HANDSHAKE_MESSAGE,
            mp2.auth.begin_handshake_reply(mp2.handshake_handle, reply_token, mp2.id_handle_remote,
                                           mp2.id_handle, mp2.mock_participant_builtin_topic_data, mp2.ex));
  EXPECT_EQ(VALIDATION_FAILED,
            mp1.auth.process_handshake(final_token, reply_token, mp1.handshake_handle, mp1.ex));
  EXPECT_STREQ("Participant GUID in 'c.pdata' does not match the remote participant GUID", mp1.ex.message.in());
}

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl, SeparateAuthImpls_FullHandshake_NoAuthTokenTransfer_Success)
{
  // The goal here is not only to test having two separate Auth impl objects, but to make sure the info available to each side is cleanly separated
  // With the obvious exception of the data that is passed in messages
  SecurityException ex;

  // Local participant: notice how it is mp2 this time
  ValidationResult_t r = mp2.auth.validate_local_identity(mp2.id_handle, mp2.guid_adjusted, mp2.domain_id, mp2.qos, mp2.guid, mp2.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, mp2.auth.get_identity_token(mp2.id_token, mp2.id_handle, mp2.ex));

  // Remote participant: mp1 this time
  r = mp1.auth.validate_local_identity(mp1.id_handle, mp1.guid_adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, mp1.auth.get_identity_token(mp1.id_token, mp1.id_handle, mp1.ex));

  // Pretend like we're passing messages here ... tokens and guids are transfered OK
  mp1.id_token_remote = mp2.id_token;
  mp1.guid_adjusted_remote = mp2.guid_adjusted;

  // Both sides of the handshake validate remote identity
  r = mp1.auth.validate_remote_identity(mp1.id_handle_remote,
                                     mp1.auth_request_message_token,
                                     mp1.auth_request_message_token_remote,
                                     mp1.id_handle,
                                     mp1.id_token_remote,
                                     mp1.guid_adjusted_remote,
                                     ex);

  // Expected: Local auth request token non-nil because a nil remote-auth-request-token was passed-in
  ASSERT_EQ(1u, mp1.auth_request_message_token.binary_properties.length());
  ASSERT_EQ(0, strcmp(mp1.auth_request_message_token.binary_properties[0].name, "future_challenge"));
  ASSERT_EQ(32u /* 256bit nonce = 32 bytes */, mp1.auth_request_message_token.binary_properties[0].value.length());

  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_REQUEST, r);

  DDS::Security::HandshakeMessageToken request_token;

  // Since mp1 received VALIDATION_PENDING_HANDSHAKE_REQUEST: mp1 = initiator, mp2 = replier
  r = mp1.auth.begin_handshake_request(mp1.handshake_handle,
                                       request_token,
                                       mp1.id_handle,
                                       mp1.id_handle_remote,
                                       mp1.mock_participant_builtin_topic_data,
                                       ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE);
  ASSERT_NE(mp1.handshake_handle, DDS::HANDLE_NIL);

  // Pretend like we're passing messages here ... tokens and guids are transfered OK
  mp2.id_token_remote = mp1.id_token;
  mp2.guid_adjusted_remote = mp1.guid_adjusted;

  r = mp2.auth.validate_remote_identity(mp2.id_handle_remote,
                                     mp2.auth_request_message_token,
                                     mp2.auth_request_message_token_remote,
                                     mp2.id_handle,
                                     mp2.id_token_remote,
                                     mp2.guid_adjusted_remote,
                                     ex);

  // Expected: Local auth request token non-nil because a nil remote-auth-request-token was passed-in
  ASSERT_EQ(1u, mp2.auth_request_message_token.binary_properties.length());
  ASSERT_EQ(0, strcmp(mp2.auth_request_message_token.binary_properties[0].name, "future_challenge"));
  ASSERT_EQ(32u /* 256bit nonce = 32 bytes */, mp2.auth_request_message_token.binary_properties[0].value.length());

  // mp2 is the one performing the handhsake reply
  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE, r);

  DDS::Security::HandshakeMessageToken reply_token(request_token); // Request was an in-out param

  r = mp2.auth.begin_handshake_reply(mp2.handshake_handle,
                                     reply_token,
                                     mp2.id_handle_remote,
                                     mp2.id_handle,
                                     mp2.mock_participant_builtin_topic_data,
                                     ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE);
  ASSERT_NE(mp2.handshake_handle, DDS::HANDLE_NIL);

  // Process handshake on mp1
  DDS::Security::HandshakeMessageToken final_token;
  r = mp1.auth.process_handshake(final_token,
                              reply_token,
                              mp1.handshake_handle,
                              ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_OK_FINAL_MESSAGE);

  // Process handshake on mp2
  DDS::Security::HandshakeMessageToken unused_token;
  r = mp2.auth.process_handshake(unused_token,
                              final_token,
                              mp2.handshake_handle,
                              ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_OK);
}

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl, GetAuthenticationPeerCredentialToken_InitiatorAndReplier_Success)
{
  // The goal here is not only to test having two separate Auth impl objects, but to make sure the info available to each side is cleanly separated
  // With the obvious exception of the data that is passed in messages
  SecurityException ex;

  // Local participant: notice how it is mp2 this time
  ValidationResult_t r = mp2.auth.validate_local_identity(mp2.id_handle, mp2.guid_adjusted, mp2.domain_id, mp2.qos, mp2.guid, mp2.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, mp2.auth.get_identity_token(mp2.id_token, mp2.id_handle, mp2.ex));

  // Remote participant: mp1 this time
  r = mp1.auth.validate_local_identity(mp1.id_handle, mp1.guid_adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, mp1.auth.get_identity_token(mp1.id_token, mp1.id_handle, mp1.ex));

  // Pretend like we're passing messages here ... tokens and guids are transfered OK
  mp1.id_token_remote = mp2.id_token;
  mp1.guid_adjusted_remote = mp2.guid_adjusted;

  // Both sides of the handshake validate remote identity
  r = mp1.auth.validate_remote_identity(mp1.id_handle_remote,
                                     mp1.auth_request_message_token,
                                     mp1.auth_request_message_token_remote,
                                     mp1.id_handle,
                                     mp1.id_token_remote,
                                     mp1.guid_adjusted_remote,
                                     ex);

  // Expected: Local auth request token non-nil because a nil remote-auth-request-token was passed-in
  ASSERT_EQ(1u, mp1.auth_request_message_token.binary_properties.length());
  ASSERT_EQ(0, strcmp(mp1.auth_request_message_token.binary_properties[0].name, "future_challenge"));
  ASSERT_EQ(32u /* 256bit nonce = 32 bytes */, mp1.auth_request_message_token.binary_properties[0].value.length());

  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_REQUEST, r);

  DDS::Security::HandshakeMessageToken request_token;

  // Since mp1 received VALIDATION_PENDING_HANDSHAKE_REQUEST: mp1 = initiator, mp2 = replier
  r = mp1.auth.begin_handshake_request(mp1.handshake_handle,
                                       request_token,
                                       mp1.id_handle,
                                       mp1.id_handle_remote,
                                       mp1.mock_participant_builtin_topic_data,
                                       ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE);
  ASSERT_NE(mp1.handshake_handle, DDS::HANDLE_NIL);

  // Pretend like we're passing messages here ... tokens and guids are transfered OK
  mp2.id_token_remote = mp1.id_token;
  mp2.guid_adjusted_remote = mp1.guid_adjusted;
  mp2.auth_request_message_token_remote = mp1.auth_request_message_token;

  r = mp2.auth.validate_remote_identity(mp2.id_handle_remote,
                                     mp2.auth_request_message_token,
                                     mp2.auth_request_message_token_remote,
                                     mp2.id_handle,
                                     mp2.id_token_remote,
                                     mp2.guid_adjusted_remote,
                                     ex);

  // Make sure mp2 auth-request-token is TokenNil because a non-nil (received over the network) remote-auth-request-token was passed in
  ASSERT_EQ(0u, mp2.auth_request_message_token.binary_properties.length());
  ASSERT_EQ(0u, mp2.auth_request_message_token.properties.length());
  ASSERT_EQ(0, strcmp(mp2.auth_request_message_token.class_id, ""));

  // mp2 is the one performing the handhsake reply
  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE, r);

  DDS::Security::HandshakeMessageToken reply_token(request_token); // Request was an in-out param

  r = mp2.auth.begin_handshake_reply(mp2.handshake_handle,
                                     reply_token,
                                     mp2.id_handle_remote,
                                     mp2.id_handle,
                                     mp2.mock_participant_builtin_topic_data,
                                     ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE);
  ASSERT_NE(mp2.handshake_handle, DDS::HANDLE_NIL);

  // Process handshake on mp1
  DDS::Security::HandshakeMessageToken final_token;
  r = mp1.auth.process_handshake(final_token,
                              reply_token,
                              mp1.handshake_handle,
                              ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_OK_FINAL_MESSAGE);

  // Process handshake on mp2
  DDS::Security::HandshakeMessageToken unused_token;
  r = mp2.auth.process_handshake(unused_token,
                              final_token,
                              mp2.handshake_handle,
                              ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_OK);


  ASSERT_TRUE(mp1.auth.get_authenticated_peer_credential_token(mp1.auth_peer_credential_token,
                                                               mp1.handshake_handle, ex));

  ASSERT_EQ(Certificate(TokenReader(mp1.auth_peer_credential_token).get_bin_property_value("c.id")),
            Certificate(TokenReader(reply_token).get_bin_property_value("c.id")));

  ASSERT_EQ(SignedDocument(TokenReader(mp1.auth_peer_credential_token).get_bin_property_value("c.perm")),
            SignedDocument(TokenReader(reply_token).get_bin_property_value("c.perm")));


  ASSERT_TRUE(mp2.auth.get_authenticated_peer_credential_token(mp2.auth_peer_credential_token,
                                                               mp2.handshake_handle, ex));

  ASSERT_EQ(Certificate(TokenReader(mp2.auth_peer_credential_token).get_bin_property_value("c.id")),
            Certificate(TokenReader(request_token).get_bin_property_value("c.id")));

  ASSERT_EQ(SignedDocument(TokenReader(mp2.auth_peer_credential_token).get_bin_property_value("c.perm")),
            SignedDocument(TokenReader(request_token).get_bin_property_value("c.perm")));

}

TEST_F(dds_DCPS_security_AuthenticationBuiltInImpl, GetSharedSecret_InitiatorAndReplier_Match)
{
  // The goal here is not only to test having two separate Auth impl objects, but to make sure the info available to each side is cleanly separated
  // With the obvious exception of the data that is passed in messages
  SecurityException ex;

  // Local participant: notice how it is mp2 this time
  ValidationResult_t r = mp2.auth.validate_local_identity(mp2.id_handle, mp2.guid_adjusted, mp2.domain_id, mp2.qos, mp2.guid, mp2.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, mp2.auth.get_identity_token(mp2.id_token, mp2.id_handle, mp2.ex));

  // Remote participant: mp1 this time
  r = mp1.auth.validate_local_identity(mp1.id_handle, mp1.guid_adjusted, mp1.domain_id, mp1.qos, mp1.guid, mp1.ex);
  ASSERT_EQ(DDS::Security::VALIDATION_OK, r);
  ASSERT_EQ(true, mp1.auth.get_identity_token(mp1.id_token, mp1.id_handle, mp1.ex));

  // Pretend like we're passing messages here ... tokens and guids are transfered OK
  mp1.id_token_remote = mp2.id_token;
  mp1.guid_adjusted_remote = mp2.guid_adjusted;

  // Both sides of the handshake validate remote identity
  r = mp1.auth.validate_remote_identity(mp1.id_handle_remote,
                                     mp1.auth_request_message_token,
                                     mp1.auth_request_message_token_remote,
                                     mp1.id_handle,
                                     mp1.id_token_remote,
                                     mp1.guid_adjusted_remote,
                                     ex);

  // Expected: Local auth request token non-nil because a nil remote-auth-request-token was passed-in
  ASSERT_EQ(1u, mp1.auth_request_message_token.binary_properties.length());
  ASSERT_EQ(0, strcmp(mp1.auth_request_message_token.binary_properties[0].name, "future_challenge"));
  ASSERT_EQ(32u /* 256bit nonce = 32 bytes */, mp1.auth_request_message_token.binary_properties[0].value.length());

  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_REQUEST, r);

  DDS::Security::HandshakeMessageToken request_token;

  // Since mp1 received VALIDATION_PENDING_HANDSHAKE_REQUEST: mp1 = initiator, mp2 = replier
  r = mp1.auth.begin_handshake_request(mp1.handshake_handle,
                                       request_token,
                                       mp1.id_handle,
                                       mp1.id_handle_remote,
                                       mp1.mock_participant_builtin_topic_data,
                                       ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE);
  ASSERT_NE(mp1.handshake_handle, DDS::HANDLE_NIL);

  // Pretend like we're passing messages here ... tokens and guids are transfered OK
  mp2.id_token_remote = mp1.id_token;
  mp2.guid_adjusted_remote = mp1.guid_adjusted;
  mp2.auth_request_message_token_remote = mp1.auth_request_message_token;

  r = mp2.auth.validate_remote_identity(mp2.id_handle_remote,
                                     mp2.auth_request_message_token,
                                     mp2.auth_request_message_token_remote,
                                     mp2.id_handle,
                                     mp2.id_token_remote,
                                     mp2.guid_adjusted_remote,
                                     ex);

  // Make sure mp2 auth-request-token is TokenNil because a non-nil (received over the network) remote-auth-request-token was passed in
  ASSERT_EQ(0u, mp2.auth_request_message_token.binary_properties.length());
  ASSERT_EQ(0u, mp2.auth_request_message_token.properties.length());
  ASSERT_EQ(0, strcmp(mp2.auth_request_message_token.class_id, ""));

  // mp2 is the one performing the handhsake reply
  ASSERT_EQ(DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE, r);

  DDS::Security::HandshakeMessageToken reply_token(request_token); // Request was an in-out param

  r = mp2.auth.begin_handshake_reply(mp2.handshake_handle,
                                     reply_token,
                                     mp2.id_handle_remote,
                                     mp2.id_handle,
                                     mp2.mock_participant_builtin_topic_data,
                                     ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_PENDING_HANDSHAKE_MESSAGE);
  ASSERT_NE(mp2.handshake_handle, DDS::HANDLE_NIL);

  // Process handshake on mp1
  DDS::Security::HandshakeMessageToken final_token;
  r = mp1.auth.process_handshake(final_token,
                              reply_token,
                              mp1.handshake_handle,
                              ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_OK_FINAL_MESSAGE);

  // Process handshake on mp2
  DDS::Security::HandshakeMessageToken unused_token;
  r = mp2.auth.process_handshake(unused_token,
                              final_token,
                              mp2.handshake_handle,
                              ex);

  ASSERT_EQ(r, DDS::Security::VALIDATION_OK);

  SharedSecretHandle_var secret1 = mp1.auth.get_shared_secret(mp1.handshake_handle, ex);
  SharedSecretHandle_var secret2 = mp2.auth.get_shared_secret(mp2.handshake_handle, ex);
  ASSERT_NE((void*)0, secret1);
  ASSERT_NE((void*)0, secret2);
  DDS::OctetSeq_var secret1_data = secret1->sharedSecret();
  DDS::OctetSeq_var secret2_data = secret2->sharedSecret();
  ASSERT_NE(0u, secret1_data->length());
  ASSERT_EQ(secret1_data.in(), secret2_data.in());
}

#endif
