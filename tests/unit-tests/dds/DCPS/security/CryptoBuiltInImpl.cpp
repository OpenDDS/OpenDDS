#include <dds/OpenDDSConfigWrapper.h>

#if OPENDDS_CONFIG_SECURITY

#include "dds/DCPS/LocalObject.h"
#include "dds/DCPS/security/CryptoBuiltInImpl.h"
#include "dds/DdsDcpsInfrastructureC.h"
#include "dds/DdsSecurityCoreC.h"

#include "dds/DCPS/security/CryptoBuiltInTypeSupportImpl.h"
#include "dds/DCPS/Serializer.h"
#include "dds/DCPS/RTPS/MessageTypes.h"

#include <ace/Log_Msg.h>
#include <ace/Message_Block.h>

#include "gtest/gtest.h"

#include <openssl/rand.h>

#include <cstring>
#include <string>
#include <vector>

using namespace OpenDDS::Security;
using namespace testing;

static const ::DDS::Security::ParticipantCryptoHandle Local_Participant = 1;
static const ::DDS::Security::ParticipantCryptoHandle Remote_Participant = 2;
static const ::DDS::Security::DatawriterCryptoHandle Local_Writer = 3;
static const ::DDS::Security::DatareaderCryptoHandle Local_Reader = 4;
static const ::DDS::Security::DatawriterCryptoHandle Remote_Writer = 5;
static const ::DDS::Security::DatareaderCryptoHandle Remote_Reader = 6;

namespace {

class dds_DCPS_security_CryptoBuiltInImpl : public Test
{
public:
  dds_DCPS_security_CryptoBuiltInImpl()
  : test_class_()
  {
  }

  ~dds_DCPS_security_CryptoBuiltInImpl()
  {
  }

  DDS::Security::CryptoKeyExchange& get_inst()
  {
    return test_class_;
  }

private:

  CryptoBuiltInImpl test_class_;
};

}

// In general the actual use of the internal interface isn't
// important, it is just being used to drive test cases, so
// don't report uninteresting calls


TEST_F(dds_DCPS_security_CryptoBuiltInImpl, CreateLocalParticipantTokens)
{
  ::DDS::Security::CryptoTokenSeq tokens;
  ::DDS::Security::SecurityException ex;

  // Test bad handles.  These should fail and not add any tokens
  EXPECT_FALSE(get_inst().create_local_participant_crypto_tokens(tokens, DDS::HANDLE_NIL, Remote_Participant, ex));
  EXPECT_EQ(0U, tokens.length());
  EXPECT_FALSE(get_inst().create_local_participant_crypto_tokens(tokens, Local_Participant, DDS::HANDLE_NIL, ex));
  EXPECT_EQ(0U, tokens.length());
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl, SetRemoteParticipantTokens)
{
  // The function set_remote_participant_crypto_tokens has no required
  // behavior in the stub implementation, and so it should always succeed
  ::DDS::Security::ParticipantCryptoTokenSeq tokens;
  ::DDS::Security::SecurityException ex;
  EXPECT_TRUE(get_inst().set_remote_participant_crypto_tokens(Local_Participant, Remote_Participant, tokens, ex));
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl, CreateLocalDatawriterTokens)
{
  ::DDS::Security::CryptoTokenSeq tokens;
  ::DDS::Security::SecurityException ex;

  // Test bad handles.  These should fail and not add any tokens
  EXPECT_FALSE(get_inst().create_local_datawriter_crypto_tokens(tokens, DDS::HANDLE_NIL, Remote_Reader, ex));
  EXPECT_EQ(0U, tokens.length());
  EXPECT_FALSE(get_inst().create_local_datawriter_crypto_tokens(tokens, Local_Writer, DDS::HANDLE_NIL, ex));
  EXPECT_EQ(0U, tokens.length());

  // Test with good handles and verify the output token.  The value
  // field of the token's property isn't checked in this test because
  // the stub doesn't do anything to it
  EXPECT_TRUE(get_inst().create_local_datawriter_crypto_tokens(tokens, Local_Writer, Remote_Reader, ex));
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl, SetRemoteDataWriterTokens)
{
  // The function set_remote_participant_crypto_tokens has no required
  // behavior in the stub implementation, and so it should always succeed
  ::DDS::Security::ParticipantCryptoTokenSeq tokens;
  ::DDS::Security::SecurityException ex;
  EXPECT_TRUE(get_inst().set_remote_datawriter_crypto_tokens(Local_Reader, Remote_Writer, tokens, ex));
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl, CreateLocalDataReaderTokens)
{
  ::DDS::Security::CryptoTokenSeq tokens;
  ::DDS::Security::SecurityException ex;

  // Test bad handles.  These should fail and not add any tokens
  EXPECT_FALSE(get_inst().create_local_datareader_crypto_tokens(tokens, DDS::HANDLE_NIL, Remote_Writer, ex));
  EXPECT_EQ(0U, tokens.length());
  EXPECT_FALSE(get_inst().create_local_datareader_crypto_tokens(tokens, Local_Reader, DDS::HANDLE_NIL, ex));
  EXPECT_EQ(0U, tokens.length());

  // Test with good handles and verify the output token.  The value
  // field of the token's property isn't checked in this test because
  // the stub doesn't do anything to it
  EXPECT_TRUE(get_inst().create_local_datareader_crypto_tokens(tokens, Local_Reader, Remote_Writer, ex));
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl, SetRemoteDataReaderTokens)
{
  // The function set_remote_participant_crypto_tokens has no required
  // behavior in the stub implementation, and so it should always succeed
  ::DDS::Security::ParticipantCryptoTokenSeq tokens;
  ::DDS::Security::SecurityException ex;
  EXPECT_TRUE(get_inst().set_remote_datareader_crypto_tokens(Local_Writer, Remote_Reader, tokens, ex));
}

namespace {

struct FakeSharedSecret
  : OpenDDS::DCPS::LocalObject<DDS::Security::SharedSecretHandle> {

  DDS::OctetSeq* challenge1() { return new DDS::OctetSeq; }
  DDS::OctetSeq* challenge2() { return new DDS::OctetSeq; }
  DDS::OctetSeq* sharedSecret() { return new DDS::OctetSeq; }
};

// Test fixture to allow a repeatable scenario where multiple participants are
// registered for each test case without having to repeat the code
class dds_DCPS_security_CryptoBuiltInImpl_CryptoKeyFactoryFixture : public ::testing::Test
{
public:

// Local participant IDs to use
  static const DDS::Security::IdentityHandle Auth_Only_Id_Handle      = 1;
  static const DDS::Security::PermissionsHandle Auth_Only_Perm_Handle = 2;
  static const DDS::Security::IdentityHandle Encrypt_Identity_Handle  = 3;
  static const DDS::Security::PermissionsHandle Encrypt_Perm_Handle   = 4;
  static const DDS::Security::IdentityHandle Remote_Id_Handle         = 5;
  static const DDS::Security::PermissionsHandle Remote_Perm_Handle    = 6;

  dds_DCPS_security_CryptoBuiltInImpl_CryptoKeyFactoryFixture()
    : auth_only_handle_(DDS::HANDLE_NIL)
    , encryption_handle_(DDS::HANDLE_NIL)
    , remote_handle_(DDS::HANDLE_NIL)
    , secret_handle_(new FakeSharedSecret)
  {
  }

  ~dds_DCPS_security_CryptoBuiltInImpl_CryptoKeyFactoryFixture()
  {
  }

  virtual void SetUp()
  {
    DDS::PropertySeq part_props;
    DDS::Security::ParticipantSecurityAttributes sec_attributes =
      {
        false, false, true, false, false,
        0, part_props
      };
    DDS::Security::SecurityException ex;

    // Register local particpant with authentiation only
    auth_only_handle_ = GetFactory().register_local_participant(
      Auth_Only_Id_Handle,
      Auth_Only_Perm_Handle,
      part_props,
      sec_attributes,
      ex);

    // Register local particpant with encryption
    encryption_handle_ = GetFactory().register_local_participant(
      Encrypt_Identity_Handle,
      Encrypt_Perm_Handle,
      part_props,
      sec_attributes,
      ex);

    ASSERT_FALSE(auth_only_handle_ == DDS::HANDLE_NIL) << "AuthOnly handle was Null";
    ASSERT_FALSE(encryption_handle_ == DDS::HANDLE_NIL) << "Encrypt handle was Null";

    // Register a remote participant with the Encryption handle
    remote_handle_ = GetFactory().register_matched_remote_participant(
      encryption_handle_,
      Remote_Id_Handle,
      Remote_Perm_Handle,
      secret_handle_,
      ex);

    ASSERT_FALSE(remote_handle_ == DDS::HANDLE_NIL) << "Remote handle was Null";
  }

  virtual void TearDown()
  {
    // Let the destructor do the work here
  }

  DDS::Security::CryptoKeyFactory& GetFactory()
  {
    return factory_;
  }

  DDS::Security::ParticipantCryptoHandle GetAuthOnlyParticipant()
  {
    return auth_only_handle_;
  }

  DDS::Security::ParticipantCryptoHandle GetEncryptionParticipant()
  {
    return encryption_handle_;
  }

  DDS::Security::ParticipantCryptoHandle GetRemoteParticipant()
  {
    return remote_handle_;
  }

private:
  CryptoBuiltInImpl factory_;

  DDS::Security::ParticipantCryptoHandle auth_only_handle_;
  DDS::Security::ParticipantCryptoHandle encryption_handle_;
  DDS::Security::ParticipantCryptoHandle remote_handle_;

protected:
  DDS::Security::SharedSecretHandle_var secret_handle_;
};

}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoKeyFactoryFixture, NullInputHandles)
{
  DDS::Security::CryptoKeyFactory_var test_class = new CryptoBuiltInImpl;
  DDS::Security::IdentityHandle part_id_handle = 1;
  DDS::Security::PermissionsHandle part_perm = 2;
  DDS::PropertySeq part_props;
  DDS::Security::ParticipantSecurityAttributes sec_attributes =
    {
      false, false, false, false, false,
      0, part_props
    };
  DDS::Security::SecurityException ex;

  // Test will Null ID handle, should return a NIL handle
  EXPECT_EQ(DDS::HANDLE_NIL, test_class->register_local_participant(
    DDS::HANDLE_NIL,
    part_perm,
    part_props,
    sec_attributes,
    ex));

  // Test will Null permissions handle, should return a NIL handle
  EXPECT_TRUE(DDS::HANDLE_NIL == test_class->register_local_participant(
    part_id_handle,
    DDS::HANDLE_NIL,
    part_props,
    sec_attributes,
    ex));
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoKeyFactoryFixture, TestRegisterLocal)
{
  // Provide a local identity and some permissions
  DDS::Security::IdentityHandle part_id_handle = 1;
  DDS::Security::PermissionsHandle part_perm = 1;
  DDS::PropertySeq part_props;
  DDS::Security::ParticipantSecurityAttributes sec_attributes =
    {
      false, false, false, false, false,
      0, part_props
    };
  DDS::Security::SecurityException ex;

  // Create an instance of the factory and register a set of
  // participants and check the return data.
  DDS::Security::CryptoKeyFactory_var test_class = new CryptoBuiltInImpl;

  // RTPS not protected, returns a nil handle
  EXPECT_TRUE(DDS::HANDLE_NIL == test_class->register_local_participant(
    part_id_handle,
    part_perm,
    part_props,
    sec_attributes,
    ex));

  // Re-register same handle?
  // Disabled for stub as the stub does not actually track what's registered
  //EXPECT_TRUE(DDS::HANDLE_NIL == test_class->register_local_participant(
  //  part_id_handle,
  //  part_perm,
  //  part_props,
  //  sec_attributes,
  //  ex));

  // RTPS Protected - returns valid handle
  sec_attributes.is_rtps_protected = true;
  ++part_id_handle;
  ++part_perm;
  EXPECT_FALSE(DDS::HANDLE_NIL == test_class->register_local_participant(
    part_id_handle,
    part_perm,
    part_props,
    sec_attributes,
    ex));
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoKeyFactoryFixture, RegisterRemoteParticipant)
{
  DDS::Security::CryptoKeyFactory_var test_class = new CryptoBuiltInImpl;

  // Register a single local participant to support remote participants
  ::DDS::Security::IdentityHandle local_id_handle = 1;
  ::DDS::Security::IdentityHandle local_perm_handle = 2;
  ::DDS::PropertySeq part_props;
  ::DDS::Security::ParticipantSecurityAttributes sec_attributes =
      {
        false, false, false, false, false,
        0, part_props
      };
  ::DDS::Security::SecurityException ex;

  ::DDS::Security::IdentityHandle local_handle = test_class->register_local_participant(
    local_id_handle,
    local_perm_handle,
    part_props,
    sec_attributes,
    ex);

  ::DDS::Security::IdentityHandle remote_id_handle = 4;
  ::DDS::Security::PermissionsHandle remote_perm_handle = 5;

  // Register with combinations of Null handles
  EXPECT_FALSE(DDS::HANDLE_NIL == test_class->register_matched_remote_participant(
    DDS::HANDLE_NIL,
    remote_id_handle,
    remote_perm_handle,
    secret_handle_,
    ex));

  EXPECT_TRUE(DDS::HANDLE_NIL == test_class->register_matched_remote_participant(
    local_handle,
    DDS::HANDLE_NIL,
    remote_perm_handle,
    secret_handle_,
    ex));

  // Not currently checking permissions handle since spec contradicts itself
  // regarding how to treat the return value of validate_remote_permissions():
  // Table 27 'is_access_protected' says it's fine for the handle to be NIL
  // 8.5.1.7.2 says that the handle passed to Crypto Key Factory may not be NIL
  // EXPECT_TRUE(DDS::HANDLE_NIL == test_class->register_matched_remote_participant(
  //   local_handle,
  //   remote_id_handle,
  //   DDS::HANDLE_NIL,
  //   secret_handle_,
  //   ex));

  EXPECT_TRUE(DDS::HANDLE_NIL == test_class->register_matched_remote_participant(
    local_handle,
    remote_id_handle,
    remote_perm_handle,
    0,
    ex));

  // Register with valid handles
  EXPECT_FALSE(DDS::HANDLE_NIL == test_class->register_matched_remote_participant(
    local_handle,
    remote_id_handle,
    remote_perm_handle,
    secret_handle_,
    ex));

  // Disabled because the stub does not track what is registered
  //// Re-register same handle relationship
  //EXPECT_TRUE(DDS::HANDLE_NIL == test_class->register_matched_remote_participant(
  //  local_handle,
  //  remote_id_handle,
  //  remote_perm_handle,
  //  secret_handle,
  //  ex));
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoKeyFactoryFixture, RegisterLocalDataWriterRemoteReader)
{
  ::DDS::PropertySeq datawriter_properties;
  ::DDS::Security::EndpointSecurityAttributes datawriter_security_attributes =
      {
        {false, false, false, false},
        false, false, false, 0, datawriter_properties
      };
  ::DDS::Security::SecurityException ex;

  // Register with a Null handle
  EXPECT_FALSE(DDS::HANDLE_NIL == GetFactory().register_local_datawriter(
    DDS::HANDLE_NIL,
    datawriter_properties,
    datawriter_security_attributes,
    ex));

  // Disabled for stub because it doesn't track what's registered
  //// Register with an unknown handle
  //EXPECT_TRUE(DDS::HANDLE_NIL == GetFactory().register_local_datawriter(
  //  235606,
  //  datawriter_properties,
  //  datawriter_security_attributes,
  //  ex));

  // Register with a good handle
  ::DDS::Security::DatawriterCryptoHandle local_handle = GetFactory().register_local_datawriter(
    GetEncryptionParticipant(),
    datawriter_properties,
    datawriter_security_attributes,
    ex);
  EXPECT_FALSE(DDS::HANDLE_NIL == local_handle);

  // Register a Remote datareader with some bad handles
  EXPECT_TRUE(DDS::HANDLE_NIL == GetFactory().register_matched_remote_datareader(
    DDS::HANDLE_NIL,
    GetRemoteParticipant(),
    secret_handle_,
    false,
    ex));

 EXPECT_TRUE(DDS::HANDLE_NIL == GetFactory().register_matched_remote_datareader(
    local_handle,
    DDS::HANDLE_NIL,
    secret_handle_,
    false,
    ex));

 EXPECT_TRUE(DDS::HANDLE_NIL == GetFactory().register_matched_remote_datareader(
    local_handle,
    GetRemoteParticipant(),
    0,
    false,
    ex));

 EXPECT_FALSE(DDS::HANDLE_NIL == GetFactory().register_matched_remote_datareader(
    local_handle,
    GetRemoteParticipant(),
    secret_handle_,
    false,
    ex));
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoKeyFactoryFixture, RegisterDataReaderAndRemoteWriter)
{
  ::DDS::PropertySeq datareader_properties;
  ::DDS::Security::EndpointSecurityAttributes datareader_security_attributes =
      {
        {false, false, false, false},
        false, false, false, 0, datareader_properties
      };
  ::DDS::Security::SecurityException ex;

  // Register with a Null handle
  EXPECT_FALSE(DDS::HANDLE_NIL == GetFactory().register_local_datareader(
    DDS::HANDLE_NIL,
    datareader_properties,
    datareader_security_attributes,
    ex));

  // Register with a good handle
  ::DDS::Security::DatareaderCryptoHandle local_handle = GetFactory().register_local_datareader(
    Auth_Only_Id_Handle,
    datareader_properties,
    datareader_security_attributes,
    ex);
  EXPECT_FALSE(DDS::HANDLE_NIL == local_handle);

  // Register a remote data writer with some bad handles
  // These should all return HandleNIL
  EXPECT_TRUE(DDS::HANDLE_NIL == GetFactory().register_matched_remote_datawriter(
    DDS::HANDLE_NIL,
    GetRemoteParticipant(),
    secret_handle_,
    ex));

  EXPECT_TRUE(DDS::HANDLE_NIL == GetFactory().register_matched_remote_datawriter(
    local_handle,
    DDS::HANDLE_NIL,
    secret_handle_,
    ex));

  EXPECT_TRUE(DDS::HANDLE_NIL == GetFactory().register_matched_remote_datawriter(
    local_handle,
    GetRemoteParticipant(),
    0,
    ex));

  // Register using valid handles, this will return a valid output handle
  EXPECT_FALSE(DDS::HANDLE_NIL == GetFactory().register_matched_remote_datawriter(
    local_handle,
    GetRemoteParticipant(),
    secret_handle_,
    ex));
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoKeyFactoryFixture, UnregisterParticipants)
{
  ::DDS::Security::SecurityException ex;

  EXPECT_TRUE(GetFactory().unregister_participant(GetEncryptionParticipant(), ex));

  // These are disabled for the stub
  // Already unregistered handle
  //EXPECT_FALSE(GetFactory().unregister_participant(GetEncryptionParticipant(), ex));
  // Unknown handle
  //EXPECT_FALSE(GetFactory().unregister_participant(44, ex));
  // Known handle
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoKeyFactoryFixture, UnregisterDataWriter)
{
  ::DDS::PropertySeq datawriter_properties;
  ::DDS::Security::EndpointSecurityAttributes datawriter_security_attributes =
      {
        {false, false, false, false},
        false, false, false, 0, datawriter_properties
      };
  ::DDS::Security::SecurityException ex;

  // Register a writer and then unregister it
  ::DDS::Security::DatawriterCryptoHandle local_handle = GetFactory().register_local_datawriter(
    Auth_Only_Id_Handle,
    datawriter_properties,
    datawriter_security_attributes,
    ex);
  EXPECT_FALSE(DDS::HANDLE_NIL == local_handle);
  EXPECT_TRUE(GetFactory().unregister_datawriter(local_handle, ex));

  // These are disabled for the stub
  //// Try again
  //EXPECT_FALSE(GetFactory().unregister_datawriter(local_handle, ex));
  //// Unregister a non-existant writer
  //EXPECT_FALSE(GetFactory().unregister_datawriter(4322, ex));
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoKeyFactoryFixture, UnRegisterDataReader)
{
  ::DDS::PropertySeq datareader_properties;
  ::DDS::Security::EndpointSecurityAttributes datareader_security_attributes =
      {
        {false, false, false, false},
        false, false, false, 0, datareader_properties
      };
  ::DDS::Security::SecurityException ex;

  // Register a writer and then unregister it
  ::DDS::Security::DatareaderCryptoHandle local_handle = GetFactory().register_local_datareader(
    Auth_Only_Id_Handle,
    datareader_properties,
    datareader_security_attributes,
    ex);
  EXPECT_FALSE(DDS::HANDLE_NIL == local_handle);
  EXPECT_TRUE(GetFactory().unregister_datareader(local_handle, ex));

  // These are disabled for the stub
  //// Try again
  // EXPECT_FALSE(GetFactory().unregister_datareader(local_handle, ex));
  //// Unregister a non-existant reader
  //EXPECT_FALSE(GetFactory().unregister_datareader(4322, ex));
}

namespace {

class dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest : public Test
{
public:
  dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest()
    : test_class_()
    , test_buffer_()
    , readers_()
    , writers_()
    , participants_()
  {
  }

  ~dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest()
  {
  }

  void init_buffer(CORBA::ULong length, CORBA::Octet value)
  {
    // Fill up a buffer with some data
    test_buffer_.length(length);
    for (CORBA::ULong index = 0; index < length; ++index) {
      CORBA::Octet new_value = static_cast<CORBA::Octet>(value * (index + 1));
      test_buffer_[index] = value;
      value = new_value;
    }
  }

  void init_readers(CORBA::ULong length)
  {
    init_seq(readers_, length);
  }

  void init_writers(CORBA::ULong length)
  {
    init_seq(writers_, length);
  }

  void init_participants(CORBA::ULong length)
  {
    init_seq(participants_, length);
  }

  DDS::Security::CryptoTransform& get_inst()
  {
    return test_class_;
  }

  DDS::OctetSeq& get_buffer()
  {
    return test_buffer_;
  }

  DDS::Security::DatareaderCryptoHandleSeq& get_readers()
  {
    return readers_;
  }

  DDS::Security::DatawriterCryptoHandleSeq& get_writers()
  {
    return writers_;
  }

  DDS::Security::ParticipantCryptoHandleSeq& get_participants()
  {
    return participants_;
  }

protected:

  template<class T>
  void init_seq(T& seq, CORBA::ULong length)
  {
    seq.length(length);
    for (CORBA::ULong ndx = 0; ndx < length; ++ndx) {
      seq[ndx] = static_cast<typename T::value_type>(ndx + 1);
    }
  }

  CryptoBuiltInImpl test_class_;
  DDS::OctetSeq test_buffer_;
  DDS::Security::DatareaderCryptoHandleSeq readers_;
  DDS::Security::DatawriterCryptoHandleSeq writers_;
  DDS::Security::ParticipantCryptoHandleSeq participants_;

  struct SharedSecret : DDS::Security::SharedSecretHandle {
    DDS::OctetSeq* challenge1() { return 0; }
    DDS::OctetSeq* challenge2() { return 0; }
    DDS::OctetSeq* sharedSecret() { return 0; }
  } shared_secret_;
};

}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, encode_serialized_payload_NullHandle)
{
  DDS::OctetSeq inline_qos;
  DDS::OctetSeq output;
  DDS::Security::SecurityException ex;
  DDS::Security::DatawriterCryptoHandle handle = DDS::HANDLE_NIL;
  EXPECT_FALSE(get_inst().encode_serialized_payload(output, inline_qos, get_buffer(), handle, ex));
  EXPECT_EQ(0U, output.length());
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, encode_serialized_payload_EmptyBuffer)
{
  using namespace DDS::Security;
  CryptoKeyFactory& kef = dynamic_cast<CryptoKeyFactory&>(get_inst());

  DDS::OctetSeq inline_qos;
  DDS::OctetSeq output;
  DDS::PropertySeq no_properties;
  EndpointSecurityAttributes esa = {{false, false, false, false}, false, false, false, 0, no_properties};
  SecurityException ex;
  const DatawriterCryptoHandle handle = kef.register_local_datawriter(0, no_properties, esa, ex);

  EXPECT_TRUE(get_inst().encode_serialized_payload(output, inline_qos, get_buffer(), handle, ex));
  EXPECT_EQ(get_buffer(), output);
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, encode_serialized_payload_WithData)
{
  using namespace DDS::Security;
  CryptoKeyFactory& kef = dynamic_cast<CryptoKeyFactory&>(get_inst());

  DDS::OctetSeq inline_qos;
  DDS::OctetSeq output;
  DDS::PropertySeq no_properties;
  EndpointSecurityAttributes esa = {{false, false, false, false}, false, false, false, 0, no_properties};
  SecurityException ex;
  const DatawriterCryptoHandle handle = kef.register_local_datawriter(0, no_properties, esa, ex);

  // Create a buffer of non-zero size with non-zero data
  init_buffer(50U, 3);

  EXPECT_TRUE(get_inst().encode_serialized_payload(output, inline_qos, get_buffer(), handle, ex));
  EXPECT_EQ(get_buffer(), output);
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, encode_datawriter_submessage_NullSendingHandle)
{
  DDS::OctetSeq output;
  DDS::Security::SecurityException ex;
  DDS::Security::DatawriterCryptoHandle handle = DDS::HANDLE_NIL;
  CORBA::Long index = 0;

  // Provide a valid list of reader handles
  init_readers(1);

  EXPECT_FALSE(get_inst().encode_datawriter_submessage(
    output, get_buffer(), handle, get_readers(), index, ex));
  EXPECT_EQ(0U, output.length());
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, encode_datawriter_submessage_NegativeIndex)
{
  DDS::OctetSeq output;
  DDS::Security::SecurityException ex;
  DDS::Security::DatawriterCryptoHandle handle = 1;
  CORBA::Long index = -1;

  // Provide a valid list of reader handles
  init_readers(3);

  EXPECT_FALSE(get_inst().encode_datawriter_submessage(output, get_buffer(), handle, get_readers(), index, ex));
  EXPECT_EQ(0U, output.length());
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, encode_datawriter_submessage_NilReaderAtN)
{
  ::DDS::OctetSeq output;
  ::DDS::Security::SecurityException ex;
  ::DDS::Security::DatawriterCryptoHandle handle = 1;

  // Provide a valid list of reader handles
  const ::CORBA::Long NUM_READERS = 10;
  init_readers(NUM_READERS);

  // Test each position to see if a NIL reader is handled properly
  DDS::Security::DatareaderCryptoHandleSeq& readers = get_readers();
  for (::CORBA::ULong n = 0; n < NUM_READERS; ++n) {
    // Temporarily replace the value at N with a NIL handle
    DDS::Security::DatareaderCryptoHandle temp = readers[n];
    readers[n] = DDS::HANDLE_NIL;
    ::CORBA::Long index = static_cast<CORBA::Long>(n);

    EXPECT_FALSE(get_inst().encode_datawriter_submessage(
      output, get_buffer(), handle, readers, index, ex));
    EXPECT_EQ(0U, output.length());
    EXPECT_EQ(static_cast<CORBA::Long>(n), index);

    // Restore the handle before next iteration
    readers[n] = temp;
  }
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, encode_datawriter_submessage_MultiPass)
{
  using namespace DDS::Security;
  CryptoKeyFactory& kef = dynamic_cast<CryptoKeyFactory&>(get_inst());

  DDS::OctetSeq output;
  DDS::PropertySeq no_properties;
  EndpointSecurityAttributes esa = {{false, false, false, false}, false, false, false, 0, no_properties};
  SecurityException ex;
  const DatawriterCryptoHandle handle = kef.register_local_datawriter(0, no_properties, esa, ex);

  // Provide a valid list of reader handles
  const ::CORBA::Long NUM_READERS = 10;
  init_readers(NUM_READERS);

  // Create a non-zero buffer to encode
  init_buffer(48, 7);

  // Test each position
  for (::CORBA::Long n = 0; n <= NUM_READERS; ++n) {
    ::CORBA::Long index = n;

    if (index < NUM_READERS) {
      EXPECT_TRUE(get_inst().encode_datawriter_submessage(
        output, get_buffer(), handle, get_readers(), index, ex));
      EXPECT_EQ(get_buffer(), output);
      EXPECT_LT(n, index);
    } else {
      // Out of bounds test
      EXPECT_FALSE(get_inst().encode_datawriter_submessage(
        output, get_buffer(), handle, get_readers(), index, ex));
      EXPECT_EQ(n, index);
    }
  }
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, encode_datareader_submessage_NullHandle)
{
  DDS::OctetSeq output;
  DDS::Security::SecurityException ex;
  DDS::Security::DatareaderCryptoHandle handle = DDS::HANDLE_NIL;

  // Provide a valid list of reader handles
  init_writers(1);

  EXPECT_FALSE(get_inst().encode_datareader_submessage(
    output, get_buffer(), handle, get_writers(), ex));
  EXPECT_EQ(0U, output.length());
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, encode_datareader_submessage_EmptyBuffer)
{
  DDS::OctetSeq output;
  DDS::Security::SecurityException ex;
  DDS::Security::DatareaderCryptoHandle handle = 1;

  // Provide a valid list of reader handles
  init_writers(1);

  EXPECT_TRUE(get_inst().encode_datareader_submessage(
    output, get_buffer(), handle, get_writers(), ex));
  EXPECT_EQ(get_buffer(), output);
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, encode_datareader_submessage_GoodBuffer)
{
  DDS::OctetSeq output;
  DDS::Security::SecurityException ex;
  DDS::Security::DatareaderCryptoHandle handle = 1;

  // Provide a valid list of reader handles
  init_writers(5);

  // Use a populated buffer for this test
  init_buffer(256, 127);

  EXPECT_TRUE(get_inst().encode_datareader_submessage(
    output, get_buffer(), handle, get_writers(), ex));
  EXPECT_EQ(get_buffer(), output);
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, encode_rtps_message_NullSendingHandle)
{
  DDS::OctetSeq output;
  DDS::Security::SecurityException ex;
  DDS::Security::ParticipantCryptoHandle handle = DDS::HANDLE_NIL;
  CORBA::Long index = 0;

  // Provide a valid list of participant handles
  init_participants(1);

  EXPECT_FALSE(get_inst().encode_rtps_message(
    output, get_buffer(), handle, get_participants(), index, ex));
  EXPECT_EQ(0U, output.length());
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, encode_rtps_message_NoParticipants)
{
  DDS::OctetSeq output;
  DDS::Security::SecurityException ex;
  DDS::Security::ParticipantCryptoHandle handle = 1;
  CORBA::Long index = 0;

  EXPECT_FALSE(get_inst().encode_rtps_message(
    output, get_buffer(), handle, get_participants(), index, ex));
  EXPECT_EQ(0U, output.length());
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, encode_rtps_message_NegativeIndex)
{
  DDS::OctetSeq output;
  DDS::Security::SecurityException ex;
  DDS::Security::ParticipantCryptoHandle handle = 1;
  CORBA::Long index = -1;

  // Provide a valid list of participant handles
  init_participants(1);

  EXPECT_FALSE(get_inst().encode_rtps_message(
    output, get_buffer(), handle, get_participants(), index, ex));
  EXPECT_EQ(0U, output.length());
}

// Multiple receiver handles is not currently supported in RTPS Message encoding
//
//TEST_F(dds_DCPS_security_CryptoBuiltInImpl, encode_rtps_message_NilReaderAtN)
//{
//  ::DDS::OctetSeq output;
//  ::DDS::Security::SecurityException ex;
//  ::DDS::Security::ParticipantCryptoHandle handle = 1;
//
//  // Provide a valid list of participant handles
//  const ::CORBA::Long NUM_PARTS = 10;
//  init_participants(NUM_PARTS);
//
//  // Test each position to see if a NIL reader is handled properly
//  DDS::Security::ParticipantCryptoHandleSeq& participants = get_participants();
//  for (::CORBA::Long n = 0; n < NUM_PARTS; ++n) {
//    // Temporarily replace the value at N with a NIL handle
//    DDS::Security::ParticipantCryptoHandle temp = participants[n];
//    participants[n] = DDS::HANDLE_NIL;
//    ::CORBA::Long index = n;
//
//    EXPECT_FALSE(get_inst().encode_rtps_message(
//      output, get_buffer(), handle, participants, index, ex));
//    EXPECT_EQ(0U, output.length());
//    EXPECT_EQ(n, index);
//
//    // Restore the handle before next iteration
//    participants[n] = temp;
//  }
//}
//
//TEST_F(dds_DCPS_security_CryptoBuiltInImpl, encode_rtps_message_MultiPass)
//{
//  ::DDS::OctetSeq output;
//  ::DDS::Security::SecurityException ex;
//  ::DDS::Security::ParticipantCryptoHandle handle = 1;
//
//  // Provide a valid list of participant handles
//  const ::CORBA::Long NUM_PARTS = 10;
//  init_participants(NUM_PARTS);
//
//  // Test each position to see if a NIL reader is handled properly
//  for (::CORBA::Long n = 0; n < NUM_PARTS; ++n) {
//    ::CORBA::Long index = n;
//    if (index < NUM_PARTS) {
//      EXPECT_TRUE(get_inst().encode_rtps_message(
//        output, get_buffer(), handle, get_participants(), index, ex));
//      EXPECT_EQ(get_buffer(), output);
//      EXPECT_EQ((n + 1), index);
//    } else {
//      // Out of bounds test
//      EXPECT_FALSE(get_inst().encode_rtps_message(
//        output, get_buffer(), handle, get_participants(), index, ex));
//      EXPECT_EQ(n, index);
//    }
//  }
//}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, decode_rtps_message_NilHandles)
{
  DDS::OctetSeq output;
  DDS::Security::SecurityException ex;

  EXPECT_FALSE(get_inst().decode_rtps_message(
    output, get_buffer(), DDS::HANDLE_NIL, 1, ex));
  EXPECT_FALSE(get_inst().decode_rtps_message(
    output, get_buffer(), 1, DDS::HANDLE_NIL, ex));
  EXPECT_FALSE(get_inst().decode_rtps_message(
    output, get_buffer(), DDS::HANDLE_NIL, DDS::HANDLE_NIL, ex));
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, preprocess_secure_submsg_NilHandles)
{
  ::DDS::Security::DatawriterCryptoHandle datawriter_crypto = DDS::HANDLE_NIL;
  ::DDS::Security::DatawriterCryptoHandle datareader_crypto = DDS::HANDLE_NIL;
  ::DDS::Security::SecureSubmessageCategory_t submsgcat = DDS::Security::INFO_SUBMESSAGE;
  ::DDS::Security::SecurityException ex;

  // Good recv handle, bad send handle
  EXPECT_FALSE(get_inst().preprocess_secure_submsg(
    datawriter_crypto, datareader_crypto, submsgcat, get_buffer(), 1, DDS::HANDLE_NIL, ex));

  // Good send handle, bad recv handle
  EXPECT_FALSE(get_inst().preprocess_secure_submsg(
    datawriter_crypto, datareader_crypto, submsgcat, get_buffer(), DDS::HANDLE_NIL, 1, ex));

  // Both bad handles
  EXPECT_FALSE(get_inst().preprocess_secure_submsg(
    datawriter_crypto, datareader_crypto, submsgcat, get_buffer(), DDS::HANDLE_NIL, DDS::HANDLE_NIL, ex));
}

//TEST_F(dds_DCPS_security_CryptoBuiltInImpl, preprocess_secure_submsg_Success)
//{
//  ::DDS::Security::DatawriterCryptoHandle datawriter_crypto = DDS::HANDLE_NIL;
//  ::DDS::Security::DatawriterCryptoHandle datareader_crypto = DDS::HANDLE_NIL;
//  ::DDS::Security::SecureSubmessageCategory_t submsgcat = DDS::Security::INFO_SUBMESSAGE;
//  ::DDS::Security::SecurityException ex;
//  ::DDS::Security::ParticipantCryptoHandle send_handle = 2;
//  ::DDS::Security::ParticipantCryptoHandle recv_handle = 1;
//
//  // The stub is hard-coded, functionality has not been implemented yet
//  EXPECT_TRUE(get_inst().preprocess_secure_submsg(
//    datawriter_crypto, datareader_crypto, submsgcat, get_buffer(), recv_handle, send_handle, ex));
//}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, decode_datawriter_submessage_NilHandles)
{
  ::DDS::OctetSeq output;
  ::DDS::Security::SecurityException ex;

  // Good recv handle, bad send handle
  EXPECT_FALSE(get_inst().decode_datawriter_submessage(
    output, get_buffer(), 1, DDS::HANDLE_NIL, ex));

  //// Good send handle, bad recv handle
  //EXPECT_FALSE(get_inst().decode_datawriter_submessage(
  //  output, get_buffer(), DDS::HANDLE_NIL, 1, ex));

  // Both bad handles
  EXPECT_FALSE(get_inst().decode_datawriter_submessage(
    output, get_buffer(), DDS::HANDLE_NIL, DDS::HANDLE_NIL, ex));
}

//TEST_F(dds_DCPS_security_CryptoBuiltInImpl, decode_datawriter_submessage_Success)
//{
//  ::DDS::OctetSeq output;
//  ::DDS::Security::SecurityException ex;
//
//  init_buffer(19, 2);
//
//  // Good recv handle, bad send handle
//  EXPECT_TRUE(get_inst().decode_datawriter_submessage(
//    output, get_buffer(), 1, 2, ex));
//  EXPECT_EQ(output, get_buffer());
//}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, decode_datareader_submessage_NilHandles)
{
  ::DDS::OctetSeq output;
  ::DDS::Security::SecurityException ex;

  // Good recv handle, bad send handle
  EXPECT_FALSE(get_inst().decode_datawriter_submessage(
    output, get_buffer(), 1, DDS::HANDLE_NIL, ex));

  // Good send handle, bad recv handle
  //EXPECT_FALSE(get_inst().decode_datawriter_submessage(
  //  output, get_buffer(), DDS::HANDLE_NIL, 1, ex));

  // Both bad handles
  EXPECT_FALSE(get_inst().decode_datareader_submessage(
    output, get_buffer(), DDS::HANDLE_NIL, DDS::HANDLE_NIL, ex));
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, decode_datareader_submessage_Success)
{
  ::DDS::OctetSeq output;
  ::DDS::Security::SecurityException ex;

  init_buffer(19, 2);

  // EXPECT_TRUE(get_inst().decode_datareader_submessage(
  //   output, get_buffer(), 1, 2, ex));
  // EXPECT_EQ(output, get_buffer());
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, decode_serialized_payload_NilHandles)
{
  ::DDS::OctetSeq output;
  ::DDS::OctetSeq inline_qos;
  ::DDS::Security::SecurityException ex;

  // Good recv handle, bad send handle
  EXPECT_FALSE(get_inst().decode_serialized_payload(
    output, get_buffer(), inline_qos, 1, DDS::HANDLE_NIL, ex));

  // Good send handle, bad recv handle
  // Current implementation allows this, see note in CryptoBuiltInImpl.h
//  EXPECT_FALSE(get_inst().decode_serialized_payload(
//    output, get_buffer(), inline_qos, DDS::HANDLE_NIL, 1, ex));

  // Both bad handles
  EXPECT_FALSE(get_inst().decode_serialized_payload(
    output, get_buffer(), inline_qos, DDS::HANDLE_NIL, DDS::HANDLE_NIL, ex));
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest, decode_serialized_payload_Success)
{
  using namespace DDS::Security;
  CryptoKeyFactory& kef = dynamic_cast<CryptoKeyFactory&>(get_inst());
  CryptoKeyExchange& kex = dynamic_cast<CryptoKeyExchange&>(get_inst());

  DDS::PropertySeq no_properties;
  EndpointSecurityAttributes esa = {{false, false, false, false}, true, false, false, 0, no_properties};
  SecurityException ex;
  const DatareaderCryptoHandle drch = kef.register_local_datareader(0, no_properties, esa, ex);
  const ParticipantCryptoHandle rpch = kef.register_matched_remote_participant(0, 1, 2, &shared_secret_, ex);
  const DatawriterCryptoHandle dwch = kef.register_matched_remote_datawriter(drch, rpch, &shared_secret_, ex);

  const DatawriterCryptoHandle peer_dwch = kef.register_local_datawriter(0, no_properties, esa, ex);
  DatawriterCryptoTokenSeq dwct;
  kex.create_local_datawriter_crypto_tokens(dwct, peer_dwch, 99, ex);
  kex.set_remote_datawriter_crypto_tokens(drch, dwch, dwct, ex);

  init_buffer(294, 17);
  DDS::OctetSeq output;
  DDS::OctetSeq inline_qos;
  EXPECT_TRUE(get_inst().decode_serialized_payload(output, get_buffer(), inline_qos, drch, dwch, ex));
  EXPECT_EQ(get_buffer(), output);
}

namespace {

void regr_tamper_u32(DDS::OctetSeq& buf, unsigned int offset, unsigned int value)
{
  buf[offset] = static_cast<CORBA::Octet>(value >> 24);
  buf[offset + 1] = static_cast<CORBA::Octet>(value >> 16);
  buf[offset + 2] = static_cast<CORBA::Octet>(value >> 8);
  buf[offset + 3] = static_cast<CORBA::Octet>(value);
}

// SEC_PREFIX header (4) + CryptoHeader (20) + SEC_BODY header (4).
const unsigned int SubmessageLengthOffset = 28;

} // namespace

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest,
       decode_datawriter_submessage_CryptoContentLength)
{
  using namespace DDS::Security;
  CryptoKeyFactory& kef = dynamic_cast<CryptoKeyFactory&>(get_inst());

  DDS::PropertySeq no_properties;
  EndpointSecurityAttributes esa = {{false, false, false, false}, true, false, false,
                                    PLUGIN_ENDPOINT_SECURITY_ATTRIBUTES_FLAG_IS_SUBMESSAGE_ENCRYPTED, no_properties};
  SecurityException ex;
  // Decode only needs the sender's own key, so reuse this handle on both sides.
  const DatawriterCryptoHandle dwch = kef.register_local_datawriter(0, no_properties, esa, ex);

  init_buffer(32, 9);
  DatareaderCryptoHandleSeq no_readers;
  CORBA::Long idx = 0;
  DDS::OctetSeq encoded;
  ASSERT_TRUE(get_inst().encode_datawriter_submessage(encoded, get_buffer(), dwch, no_readers, idx, ex));
  ASSERT_GT(encoded.length(), SubmessageLengthOffset + 4);

  const unsigned int wrapping[] = {0xFFFFFFFFu, 0xFFFFFFFEu, 0xFFFFFFE0u};
  for (size_t i = 0; i < sizeof wrapping / sizeof wrapping[0]; ++i) {
    DDS::OctetSeq tampered(encoded);
    regr_tamper_u32(tampered, SubmessageLengthOffset, wrapping[i]);
    DDS::OctetSeq plain;
    SecurityException ex2;
    EXPECT_FALSE(get_inst().decode_datawriter_submessage(plain, tampered, DDS::HANDLE_NIL, dwch, ex2));
    EXPECT_STREQ("CryptoContent length out of bounds", ex2.message.in());
  }

  const unsigned int available = encoded.length() - (SubmessageLengthOffset + 4);
  DDS::OctetSeq one_over(encoded);
  regr_tamper_u32(one_over, SubmessageLengthOffset, available + 1);
  DDS::OctetSeq plain;
  SecurityException ex3;
  EXPECT_FALSE(get_inst().decode_datawriter_submessage(plain, one_over, DDS::HANDLE_NIL, dwch, ex3));
  EXPECT_STREQ("CryptoContent length out of bounds", ex3.message.in());

  DDS::OctetSeq decoded;
  SecurityException ex4;
  EXPECT_TRUE(get_inst().decode_datawriter_submessage(decoded, encoded, DDS::HANDLE_NIL, dwch, ex4));
  EXPECT_EQ(get_buffer(), decoded);
}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest,
       decode_serialized_payload_CryptoContentLength)
{
  using namespace DDS::Security;
  CryptoKeyFactory& kef = dynamic_cast<CryptoKeyFactory&>(get_inst());

  DDS::PropertySeq no_properties;
  EndpointSecurityAttributes esa = {{false, false, false, false}, false, true, false,
                                    PLUGIN_ENDPOINT_SECURITY_ATTRIBUTES_FLAG_IS_PAYLOAD_ENCRYPTED, no_properties};
  SecurityException ex;
  const DatawriterCryptoHandle dwch = kef.register_local_datawriter(0, no_properties, esa, ex);

  init_buffer(294, 17);
  DDS::OctetSeq inline_qos;
  DDS::OctetSeq encoded;
  ASSERT_TRUE(get_inst().encode_serialized_payload(encoded, inline_qos, get_buffer(), dwch, ex));
  // CryptoHeader (20) precedes the length field directly (no SEC_PREFIX wrapper here).
  ASSERT_GT(encoded.length(), 24u);

  DDS::OctetSeq tampered(encoded);
  regr_tamper_u32(tampered, 20, 0xFFFFFFFFu);
  DDS::OctetSeq output;
  EXPECT_FALSE(get_inst().decode_serialized_payload(output, tampered, inline_qos, DDS::HANDLE_NIL, dwch, ex));
  EXPECT_STREQ("CryptoContent length out of bounds", ex.message.in());
}

namespace {

// SEC_PREFIX header (4) + CryptoHeader (20) + submessageId and flags (2).
const unsigned int BodyOctetsToNextOffset = 26;
const unsigned int BodyContentOffset = 28;

void regr_tamper_u16(DDS::OctetSeq& buf, unsigned int offset, unsigned short value)
{
  buf[offset] = static_cast<CORBA::Octet>(value >> 8);
  buf[offset + 1] = static_cast<CORBA::Octet>(value);
}

// Decodes a copy of encoded with the given body octetsToNext and logical length.
// The copy is backed by zeroed storage large enough that reads past the logical
// end (up to 64 KiB) stay in bounds and are deterministic.
bool regr_decode_padded(DDS::Security::CryptoTransform& crypto, DDS::Security::DatawriterCryptoHandle dwch,
                        const DDS::OctetSeq& encoded, unsigned short octetsToNext,
                        unsigned int length, DDS::OctetSeq& plain, DDS::Security::SecurityException& ex)
{
  std::vector<CORBA::Octet> storage(encoded.length() + 0x10000 + 64);
  std::memcpy(&storage[0], encoded.get_buffer(), encoded.length());
  storage[BodyOctetsToNextOffset] = static_cast<CORBA::Octet>(octetsToNext >> 8);
  storage[BodyOctetsToNextOffset + 1] = static_cast<CORBA::Octet>(octetsToNext);
  const DDS::OctetSeq view(static_cast<CORBA::ULong>(storage.size()), length, &storage[0], false);
  return crypto.decode_datawriter_submessage(plain, view, DDS::HANDLE_NIL, dwch, ex);
}

}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest,
       decode_datawriter_submessage_SubmessageLength)
{
  using namespace DDS::Security;
  CryptoKeyFactory& kef = dynamic_cast<CryptoKeyFactory&>(get_inst());
  DDS::PropertySeq no_properties;

  // A submessage with a big-endian octetsToNextHeader of 28.
  init_buffer(32, 5);
  get_buffer()[0] = 0x80;
  get_buffer()[1] = 0;
  get_buffer()[2] = 0;
  get_buffer()[3] = 28;

  const PluginEndpointSecurityAttributesMask masks[] = {
    PLUGIN_ENDPOINT_SECURITY_ATTRIBUTES_FLAG_IS_SUBMESSAGE_ENCRYPTED, // AES-GCM
    0 // GMAC only
  };
  for (size_t i = 0; i < sizeof masks / sizeof masks[0]; ++i) {
    SCOPED_TRACE(i ? "GMAC" : "AES-GCM");
    EndpointSecurityAttributes esa = {{false, false, false, false}, true, false, false, masks[i], no_properties};
    SecurityException ex;
    const DatawriterCryptoHandle dwch = kef.register_local_datawriter(0, no_properties, esa, ex);

    DatareaderCryptoHandleSeq no_readers;
    CORBA::Long idx = 0;
    DDS::OctetSeq encoded;
    ASSERT_TRUE(get_inst().encode_datawriter_submessage(encoded, get_buffer(), dwch, no_readers, idx, ex));
    const unsigned short octetsToNext =
      static_cast<unsigned short>(encoded[BodyOctetsToNextOffset] << 8 | encoded[BodyOctetsToNextOffset + 1]);
    const unsigned int postfixOffset = BodyContentOffset + octetsToNext;
    const unsigned int remaining = encoded.length() - BodyContentOffset;
    ASSERT_LT(postfixOffset, encoded.length());

    // octetsToNext lands exactly on SEC_POSTFIX.
    {
      DDS::OctetSeq plain;
      SecurityException ex2;
      EXPECT_TRUE(get_inst().decode_datawriter_submessage(plain, encoded, DDS::HANDLE_NIL, dwch, ex2));
      EXPECT_EQ(get_buffer(), plain);
    }

    // 0 would mean the submessage extends to the end, leaving no SEC_POSTFIX.
    {
      DDS::OctetSeq tampered(encoded), plain;
      regr_tamper_u16(tampered, BodyOctetsToNextOffset, 0);
      SecurityException ex2;
      EXPECT_FALSE(get_inst().decode_datawriter_submessage(plain, tampered, DDS::HANDLE_NIL, dwch, ex2));
      EXPECT_STREQ("Submessage length out of bounds", ex2.message.in());
    }

    // Exactly the remaining bytes is within bounds, but leaves no SEC_POSTFIX.
    {
      DDS::OctetSeq tampered(encoded), plain;
      regr_tamper_u16(tampered, BodyOctetsToNextOffset, static_cast<unsigned short>(remaining));
      SecurityException ex2;
      // The expected SEC_POSTFIX failure logs an error, which test runs treat as a failure.
      const u_long mask = ACE_LOG_MSG->priority_mask(ACE_Log_Msg::PROCESS);
      ACE_LOG_MSG->priority_mask(mask & ~LM_ERROR, ACE_Log_Msg::PROCESS);
      const bool decoded = get_inst().decode_datawriter_submessage(plain, tampered, DDS::HANDLE_NIL, dwch, ex2);
      ACE_LOG_MSG->priority_mask(mask, ACE_Log_Msg::PROCESS);
      EXPECT_FALSE(decoded);
      EXPECT_STRNE("Submessage length out of bounds", ex2.message.in());
    }

    const unsigned short over[] = {static_cast<unsigned short>(remaining + 1), 0xFFFF};
    for (size_t j = 0; j < sizeof over / sizeof over[0]; ++j) {
      DDS::OctetSeq plain;
      SecurityException ex2;
      EXPECT_FALSE(regr_decode_padded(get_inst(), dwch, encoded, over[j], encoded.length(), plain, ex2))
        << "octetsToNext " << over[j];
      EXPECT_STREQ("Submessage length out of bounds", ex2.message.in()) << "octetsToNext " << over[j];
    }

    // Original octetsToNext, but the input ends 4 bytes before SEC_POSTFIX.
    {
      DDS::OctetSeq plain;
      SecurityException ex2;
      EXPECT_FALSE(regr_decode_padded(get_inst(), dwch, encoded, octetsToNext, postfixOffset - 4, plain, ex2));
      EXPECT_STREQ("Submessage length out of bounds", ex2.message.in());
    }

    if (masks[i] != PLUGIN_ENDPOINT_SECURITY_ATTRIBUTES_FLAG_IS_SUBMESSAGE_ENCRYPTED) {
      continue;
    }

    // A CryptoContent length that fits in the input but not in the SEC_BODY.
    {
      DDS::OctetSeq tampered(encoded), plain;
      regr_tamper_u32(tampered, BodyContentOffset, octetsToNext - 3u);
      SecurityException ex2;
      EXPECT_FALSE(get_inst().decode_datawriter_submessage(plain, tampered, DDS::HANDLE_NIL, dwch, ex2));
      EXPECT_STREQ("CryptoContent length out of bounds", ex2.message.in());
    }

    // A 2-byte SEC_BODY followed by a SEC_POSTFIX that parses; bytes 30-31 are both
    // the low half of the CryptoContent length (4) and the SEC_POSTFIX id and flags.
    {
      DDS::OctetSeq tampered(encoded), plain;
      regr_tamper_u16(tampered, BodyOctetsToNextOffset, 2);
      regr_tamper_u32(tampered, BodyContentOffset, 4);
      std::memset(tampered.get_buffer() + BodyContentOffset + 4, 0, 22); // length, MAC, no receiver MACs
      SecurityException ex2;
      EXPECT_FALSE(get_inst().decode_datawriter_submessage(plain, tampered, DDS::HANDLE_NIL, dwch, ex2));
      EXPECT_STREQ("CryptoContent length out of bounds", ex2.message.in());
    }
  }
}

namespace {

// RTPS Header (20) + SRTPS_PREFIX header (4) + CryptoHeader (20) + SEC_BODY header (4).
const unsigned int RtpsCryptoContentLengthOffset = 48;

}

TEST_F(dds_DCPS_security_CryptoBuiltInImpl_CryptoTransformTest,
       decode_rtps_message_CryptoContentLength)
{
  using namespace DDS::Security;
  CryptoKeyFactory& kef = dynamic_cast<CryptoKeyFactory&>(get_inst());

  DDS::PropertySeq no_properties;
  ParticipantSecurityAttributes psa = {false, false, true, false, false,
                                       PLUGIN_PARTICIPANT_SECURITY_ATTRIBUTES_FLAG_IS_RTPS_ENCRYPTED, no_properties};
  SecurityException ex;
  // Decode only needs the sender's own key, so reuse this handle on both sides.
  const ParticipantCryptoHandle pch = kef.register_local_participant(1, 1, no_properties, psa, ex);
  ASSERT_NE(DDS::HANDLE_NIL, pch);

  // RTPS Header followed by one 13-byte submessage, so the SEC_BODY needs padding.
  init_buffer(33, 3);
  const CORBA::Octet header[] = {'R', 'T', 'P', 'S', 2, 5, 1, 15};
  std::memcpy(get_buffer().get_buffer(), header, sizeof header);
  const CORBA::Octet submessage[] = {0x80, 0, 0, 9};
  std::memcpy(get_buffer().get_buffer() + 20, submessage, sizeof submessage);

  ParticipantCryptoHandleSeq receivers;
  receivers.length(1);
  receivers[0] = pch;
  CORBA::Long idx = 0;
  DDS::OctetSeq encoded;
  ASSERT_TRUE(get_inst().encode_rtps_message(encoded, get_buffer(), pch, receivers, idx, ex));
  ASSERT_GT(encoded.length(), RtpsCryptoContentLengthOffset + 4);
  const unsigned int submessageLength = encoded[RtpsCryptoContentLengthOffset - 2] << 8
    | encoded[RtpsCryptoContentLengthOffset - 1];
  // The ciphertext (plaintext plus a 4-byte INFO_SRC header) is shorter than the padded SEC_BODY allows.
  ASSERT_LT(get_buffer().length() + 4u, submessageLength - 4u);

  {
    DDS::OctetSeq plain;
    SecurityException ex2;
    EXPECT_TRUE(get_inst().decode_rtps_message(plain, encoded, pch, pch, ex2));
    EXPECT_EQ(get_buffer(), plain);
  }

  // The largest length that fits in the padded SEC_BODY is within bounds.
  {
    DDS::OctetSeq tampered(encoded), plain;
    regr_tamper_u32(tampered, RtpsCryptoContentLengthOffset, submessageLength - 4);
    SecurityException ex2;
    get_inst().decode_rtps_message(plain, tampered, pch, pch, ex2);
    EXPECT_STRNE("CryptoContent length out of bounds", ex2.message.in());
  }

  // Lengths that don't fit in the SEC_BODY are rejected, up to the 32-bit maximum.
  const unsigned int rejected[] = {submessageLength - 3, 0xFFFFFFFBu,
                                   0xFFFFFFFCu, 0xFFFFFFFDu, 0xFFFFFFFEu, 0xFFFFFFFFu};
  for (size_t i = 0; i < sizeof rejected / sizeof rejected[0]; ++i) {
    DDS::OctetSeq tampered(encoded), plain;
    regr_tamper_u32(tampered, RtpsCryptoContentLengthOffset, rejected[i]);
    SecurityException ex2;
    EXPECT_FALSE(get_inst().decode_rtps_message(plain, tampered, pch, pch, ex2))
      << "length 0x" << std::hex << rejected[i];
    EXPECT_STREQ("CryptoContent length out of bounds", ex2.message.in())
      << "length 0x" << std::hex << rejected[i];
  }
}


#ifndef OPENSSL_NO_DEPRECATED_3_0

namespace {

// Access the private overrides through the public base interfaces.
DDS::Security::CryptoKeyFactory& rf_factory(CryptoBuiltInImpl& c) { return c; }
DDS::Security::CryptoKeyExchange& rf_exchange(CryptoBuiltInImpl& c) { return c; }
DDS::Security::CryptoTransform& rf_transform(CryptoBuiltInImpl& c) { return c; }

// The Nth call to RAND_bytes after construction (failing_call) returns result
// and leaves the buffer untouched. Other calls go to the saved method.
class RandomFailure {
public:
  RandomFailure(int failing_call, int result)
  : saved_(RAND_get_rand_method())
  {
    failing_ = *saved_;
    failing_.bytes = &RandomFailure::bytes;
    call_count_ = 0;
    failing_call_ = failing_call;
    result_ = result;
    saved_method_ = saved_;
    RAND_set_rand_method(&failing_);
  }

  ~RandomFailure()
  {
    RAND_set_rand_method(saved_);
  }

  bool happened() const
  {
    return call_count_ >= failing_call_;
  }

private:
  RandomFailure(const RandomFailure&);
  RandomFailure& operator=(const RandomFailure&);

  static int bytes(unsigned char* buf, int num)
  {
    ++call_count_;
    if (call_count_ == failing_call_) {
      return result_;
    }
    return saved_method_->bytes(buf, num);
  }

  const RAND_METHOD* const saved_;
  RAND_METHOD failing_;

  static int call_count_;
  static int failing_call_;
  static int result_;
  static const RAND_METHOD* saved_method_;
};

int RandomFailure::call_count_ = 0;
int RandomFailure::failing_call_ = 0;
int RandomFailure::result_ = 0;
const RAND_METHOD* RandomFailure::saved_method_ = 0;

DDS::Security::ParticipantCryptoHandle rf_register_participant(CryptoBuiltInImpl& crypto,
                                                              DDS::Security::SecurityException& ex)
{
  DDS::PropertySeq no_props;
  const DDS::Security::ParticipantSecurityAttributes psa = {
    false, false, true, false, false,
    DDS::Security::PLUGIN_PARTICIPANT_SECURITY_ATTRIBUTES_FLAG_IS_RTPS_ENCRYPTED, no_props};
  return rf_factory(crypto).register_local_participant(1, 1, no_props, psa, ex);
}

DDS::Security::DatawriterCryptoHandle rf_register_writer(CryptoBuiltInImpl& crypto,
                                                        DDS::Security::ParticipantCryptoHandle participant,
                                                        DDS::Security::PluginEndpointSecurityAttributesMask mask,
                                                        bool payload,
                                                        DDS::Security::SecurityException& ex)
{
  DDS::PropertySeq no_props;
  const DDS::Security::EndpointSecurityAttributes esa = {
    {false, false, false, false}, true, payload, false, mask, no_props};
  return rf_factory(crypto).register_local_datawriter(participant, no_props, esa, ex);
}

DDS::Security::DatareaderCryptoHandle rf_register_reader(CryptoBuiltInImpl& crypto,
                                                        DDS::Security::ParticipantCryptoHandle participant,
                                                        DDS::Security::PluginEndpointSecurityAttributesMask mask,
                                                        DDS::Security::SecurityException& ex)
{
  DDS::PropertySeq no_props;
  const DDS::Security::EndpointSecurityAttributes esa = {
    {false, false, false, false}, true, false, false, mask, no_props};
  return rf_factory(crypto).register_local_datareader(participant, no_props, esa, ex);
}

bool rf_encode(CryptoBuiltInImpl& crypto, DDS::OctetSeq& encoded, const DDS::OctetSeq& plain,
               DDS::Security::DatawriterCryptoHandle writer, DDS::Security::SecurityException& ex)
{
  DDS::Security::DatareaderCryptoHandleSeq no_readers;
  CORBA::Long index = 0;
  return rf_transform(crypto).encode_datawriter_submessage(encoded, plain, writer, no_readers, index, ex);
}

// A valid submessage: SEC_BODY id, flags 0, 16-bit big-endian length minus 4.
DDS::OctetSeq rf_submessage(unsigned int length)
{
  DDS::OctetSeq buf;
  buf.length(length);
  for (unsigned int i = 4; i < length; ++i) {
    buf[i] = static_cast<CORBA::Octet>(i * 7 + 3);
  }
  buf[0] = 0x80;
  buf[1] = 0;
  buf[2] = static_cast<CORBA::Octet>((length - 4) >> 8);
  buf[3] = static_cast<CORBA::Octet>((length - 4) & 0xFF);
  return buf;
}

bool rf_same(const DDS::OctetSeq& a, const DDS::OctetSeq& b)
{
  if (a.length() != b.length()) {
    return false;
  }
  for (unsigned int i = 0; i < a.length(); ++i) {
    if (a[i] != b[i]) {
      return false;
    }
  }
  return true;
}

void rf_expect_failure(const DDS::Security::SecurityException& ex)
{
  EXPECT_EQ(-1, ex.code);
  EXPECT_TRUE(ex.message.in() != 0 && ex.message.in()[0] != '\0');
}

// All handles share one key table, so skip the participant that was registered successfully.
void rf_expect_no_tokens(CryptoBuiltInImpl& crypto, DDS::Security::ParticipantCryptoHandle registered)
{
  DDS::OctetSeq plain;
  plain.length(4);
  for (int h = 1; h <= 8; ++h) {
    if (h == registered) {
      continue;
    }
    EXPECT_FALSE(rf_exchange(crypto).have_local_participant_crypto_tokens(h, 99)) << h;
    EXPECT_FALSE(rf_exchange(crypto).have_local_datawriter_crypto_tokens(h, 99)) << h;
    EXPECT_FALSE(rf_exchange(crypto).have_local_datareader_crypto_tokens(h, 99)) << h;
    DDS::OctetSeq encoded, no_qos;
    DDS::Security::SecurityException ex = {"", 0, 0};
    EXPECT_FALSE(rf_transform(crypto).encode_serialized_payload(encoded, no_qos, plain, h, ex)) << h;
  }
}

} // namespace

TEST(dds_DCPS_security_CryptoBuiltInImpl_RandomFailure, Register)
{
  const DDS::Security::PluginEndpointSecurityAttributesMask submessage =
    DDS::Security::PLUGIN_ENDPOINT_SECURITY_ATTRIBUTES_FLAG_IS_SUBMESSAGE_ENCRYPTED;
  const DDS::Security::PluginEndpointSecurityAttributesMask sub_and_payload = submessage |
    DDS::Security::PLUGIN_ENDPOINT_SECURITY_ATTRIBUTES_FLAG_IS_PAYLOAD_ENCRYPTED;
  const int results[] = {0, -1};
  for (size_t r = 0; r < sizeof results / sizeof results[0]; ++r) {
    const int result = results[r];

    // Participant
    {
      CryptoBuiltInImpl crypto;
      for (int call = 1; call <= 2; ++call) {
        SCOPED_TRACE(::testing::Message() << "call " << call << " result " << result);
        DDS::Security::SecurityException ex = {"", 0, 0};
        {
          RandomFailure guard(call, result);
          EXPECT_EQ(DDS::HANDLE_NIL, rf_register_participant(crypto, ex));
          EXPECT_TRUE(guard.happened());
        }
        rf_expect_failure(ex);
      }
      rf_expect_no_tokens(crypto, DDS::HANDLE_NIL);
      DDS::Security::SecurityException ex = {"", 0, 0};
      const DDS::Security::ParticipantCryptoHandle ph = rf_register_participant(crypto, ex);
      EXPECT_NE(DDS::HANDLE_NIL, ph);
      EXPECT_TRUE(rf_exchange(crypto).have_local_participant_crypto_tokens(ph, 99));
    }

    // Datawriter
    {
      CryptoBuiltInImpl crypto;
      DDS::Security::SecurityException reg_ex = {"", 0, 0};
      const DDS::Security::ParticipantCryptoHandle ph = rf_register_participant(crypto, reg_ex);
      ASSERT_NE(DDS::HANDLE_NIL, ph);
      for (int call = 1; call <= 4; ++call) {
        SCOPED_TRACE(::testing::Message() << "call " << call << " result " << result);
        DDS::Security::SecurityException ex = {"", 0, 0};
        {
          RandomFailure guard(call, result);
          EXPECT_EQ(DDS::HANDLE_NIL, rf_register_writer(crypto, ph, sub_and_payload, true, ex));
          EXPECT_TRUE(guard.happened());
        }
        rf_expect_failure(ex);
      }
      rf_expect_no_tokens(crypto, ph);
      DDS::Security::SecurityException ex = {"", 0, 0};
      const DDS::Security::DatawriterCryptoHandle dw =
        rf_register_writer(crypto, ph, sub_and_payload, true, ex);
      EXPECT_NE(DDS::HANDLE_NIL, dw);
      EXPECT_TRUE(rf_exchange(crypto).have_local_datawriter_crypto_tokens(dw, 99));
    }

    // Datareader
    {
      CryptoBuiltInImpl crypto;
      DDS::Security::SecurityException reg_ex = {"", 0, 0};
      const DDS::Security::ParticipantCryptoHandle ph = rf_register_participant(crypto, reg_ex);
      ASSERT_NE(DDS::HANDLE_NIL, ph);
      for (int call = 1; call <= 2; ++call) {
        SCOPED_TRACE(::testing::Message() << "call " << call << " result " << result);
        DDS::Security::SecurityException ex = {"", 0, 0};
        {
          RandomFailure guard(call, result);
          EXPECT_EQ(DDS::HANDLE_NIL, rf_register_reader(crypto, ph, submessage, ex));
          EXPECT_TRUE(guard.happened());
        }
        rf_expect_failure(ex);
      }
      rf_expect_no_tokens(crypto, ph);
      DDS::Security::SecurityException ex = {"", 0, 0};
      const DDS::Security::DatareaderCryptoHandle dr = rf_register_reader(crypto, ph, submessage, ex);
      EXPECT_NE(DDS::HANDLE_NIL, dr);
      EXPECT_TRUE(rf_exchange(crypto).have_local_datareader_crypto_tokens(dr, 99));
    }
  }
}

TEST(dds_DCPS_security_CryptoBuiltInImpl_RandomFailure, CreateKey)
{
  const DDS::Security::PluginEndpointSecurityAttributesMask masks[] = {
    DDS::Security::PLUGIN_ENDPOINT_SECURITY_ATTRIBUTES_FLAG_IS_SUBMESSAGE_ENCRYPTED, 0};
  const int results[] = {0, -1};
  for (size_t m = 0; m < sizeof masks / sizeof masks[0]; ++m) {
    for (size_t r = 0; r < sizeof results / sizeof results[0]; ++r) {
      for (int call = 1; call <= 2; ++call) {
        SCOPED_TRACE(::testing::Message() << "mask " << masks[m] << " call " << call
                     << " result " << results[r]);
        CryptoBuiltInImpl crypto;
        DDS::Security::SecurityException reg_ex = {"", 0, 0};
        const DDS::Security::ParticipantCryptoHandle ph = rf_register_participant(crypto, reg_ex);
        ASSERT_NE(DDS::HANDLE_NIL, ph);
        const DDS::Security::DatawriterCryptoHandle dw =
          rf_register_writer(crypto, ph, masks[m], false, reg_ex);
        ASSERT_NE(DDS::HANDLE_NIL, dw);
        const DDS::OctetSeq plain = rf_submessage(28);

        // The first key creation fails under the guard.
        DDS::OctetSeq encoded;
        {
          DDS::Security::SecurityException ex = {"", 0, 0};
          RandomFailure guard(call, results[r]);
          EXPECT_FALSE(rf_encode(crypto, encoded, plain, dw, ex));
          EXPECT_TRUE(guard.happened());
          rf_expect_failure(ex);
        }
        EXPECT_EQ(0u, encoded.length());

        // A second attempt with the key still missing fails as well.
        {
          DDS::OctetSeq again;
          DDS::Security::SecurityException ex = {"", 0, 0};
          RandomFailure guard(1, results[r]);
          EXPECT_FALSE(rf_encode(crypto, again, plain, dw, ex));
          EXPECT_TRUE(guard.happened());
          rf_expect_failure(ex);
        }

        // Without a guard the key is created and the submessage round trips.
        DDS::OctetSeq good;
        DDS::Security::SecurityException ex = {"", 0, 0};
        ASSERT_TRUE(rf_encode(crypto, good, plain, dw, ex));
        DDS::OctetSeq decoded;
        DDS::Security::SecurityException dex = {"", 0, 0};
        ASSERT_TRUE(rf_transform(crypto).decode_datawriter_submessage(decoded, good, DDS::HANDLE_NIL, dw, dex));
        EXPECT_TRUE(rf_same(plain, decoded));
      }
    }
  }
}

TEST(dds_DCPS_security_CryptoBuiltInImpl_RandomFailure, NextId)
{
  const DDS::Security::PluginEndpointSecurityAttributesMask masks[] = {
    DDS::Security::PLUGIN_ENDPOINT_SECURITY_ATTRIBUTES_FLAG_IS_SUBMESSAGE_ENCRYPTED, 0};
  const int results[] = {0, -1};
  for (size_t m = 0; m < sizeof masks / sizeof masks[0]; ++m) {
    for (size_t r = 0; r < sizeof results / sizeof results[0]; ++r) {
      SCOPED_TRACE(::testing::Message() << "mask " << masks[m] << " result " << results[r]);
      CryptoBuiltInImpl crypto;
      DDS::Security::SecurityException reg_ex = {"", 0, 0};
      const DDS::Security::ParticipantCryptoHandle ph = rf_register_participant(crypto, reg_ex);
      ASSERT_NE(DDS::HANDLE_NIL, ph);
      const DDS::Security::DatawriterCryptoHandle dw =
        rf_register_writer(crypto, ph, masks[m], false, reg_ex);
      ASSERT_NE(DDS::HANDLE_NIL, dw);

      // 1088 blocks: the second encode needs a new key (next_id).
      const DDS::OctetSeq big_msg = rf_submessage(17408);
      const DDS::OctetSeq small_msg = rf_submessage(32);
      DDS::OctetSeq first;
      DDS::Security::SecurityException ex = {"", 0, 0};
      ASSERT_TRUE(rf_encode(crypto, first, big_msg, dw, ex));

      {
        DDS::OctetSeq out;
        DDS::Security::SecurityException gex = {"", 0, 0};
        RandomFailure guard(1, results[r]);
        EXPECT_FALSE(rf_encode(crypto, out, big_msg, dw, gex));
        EXPECT_TRUE(guard.happened());
        rf_expect_failure(gex);
      }

      // The old key must not be reused after the failed next_id.
      {
        DDS::OctetSeq out;
        DDS::Security::SecurityException gex = {"", 0, 0};
        RandomFailure guard(1, results[r]);
        EXPECT_FALSE(rf_encode(crypto, out, small_msg, dw, gex));
        EXPECT_TRUE(guard.happened());
        rf_expect_failure(gex);
      }

      DDS::OctetSeq last;
      DDS::Security::SecurityException ex2 = {"", 0, 0};
      ASSERT_TRUE(rf_encode(crypto, last, small_msg, dw, ex2));

      DDS::OctetSeq plain_first, plain_last;
      DDS::Security::SecurityException dex = {"", 0, 0};
      ASSERT_TRUE(rf_transform(crypto).decode_datawriter_submessage(plain_first, first, DDS::HANDLE_NIL, dw, dex));
      EXPECT_TRUE(rf_same(big_msg, plain_first));
      ASSERT_TRUE(rf_transform(crypto).decode_datawriter_submessage(plain_last, last, DDS::HANDLE_NIL, dw, dex));
      EXPECT_TRUE(rf_same(small_msg, plain_last));

      ASSERT_GE(first.length(), 24u);
      ASSERT_GE(last.length(), 24u);
      EXPECT_NE(0, std::memcmp(&first[12], &last[12], 12));
    }
  }
}

#endif
#endif
