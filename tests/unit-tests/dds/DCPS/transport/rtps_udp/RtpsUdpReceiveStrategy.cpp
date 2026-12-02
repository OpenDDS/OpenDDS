#include <dds/OpenDDSConfigWrapper.h>

#if OPENDDS_CONFIG_SECURITY

#include <dds/DCPS/transport/rtps_udp/RtpsUdpReceiveStrategy.h>
#include <dds/DCPS/transport/rtps_udp/RtpsSampleHeader.h>

#include <dds/DCPS/security/CryptoBuiltInImpl.h>
#include <dds/DCPS/security/framework/HandleRegistry.h>
#include <dds/DCPS/GuidUtils.h>
#include <dds/DCPS/LocalObject.h>
#include <dds/DCPS/RTPS/MessageTypes.h>
#include <dds/DCPS/RTPS/MessageUtils.h>

#include <gtest/gtest.h>

#include <cstring>

using namespace OpenDDS::DCPS;
using namespace DDS::Security;
using OpenDDS::Security::CryptoBuiltInImpl;
using OpenDDS::Security::HandleRegistry;
using OpenDDS::RTPS::ENTITYID_P2P_BUILTIN_PARTICIPANT_VOLATILE_SECURE_READER;
using OpenDDS::RTPS::ENTITYID_P2P_BUILTIN_PARTICIPANT_VOLATILE_SECURE_WRITER;

namespace {

struct TestSharedSecret : LocalObject<SharedSecretHandle> {
  DDS::OctetSeq* challenge1() { return make(1); }
  DDS::OctetSeq* challenge2() { return make(2); }
  DDS::OctetSeq* sharedSecret() { return make(3); }

  static DDS::OctetSeq* make(CORBA::Octet value)
  {
    DDS::OctetSeq* const seq = new DDS::OctetSeq(32);
    seq->length(32);
    for (CORBA::ULong i = 0; i < seq->length(); ++i) {
      (*seq)[i] = value;
    }
    return seq;
  }
};

const EntityId_t writer1 = {{0, 0, 1}, ENTITYKIND_USER_WRITER_WITH_KEY};
const EntityId_t writer2 = {{0, 0, 2}, ENTITYKIND_USER_WRITER_WITH_KEY};
const EntityId_t writer3 = {{0, 0, 3}, ENTITYKIND_USER_WRITER_WITH_KEY};

DDS::PropertySeq volatile_props(const char* name)
{
  DDS::PropertySeq props(1);
  props.length(1);
  props[0].name = "dds.sec.builtin_endpoint_name";
  props[0].value = name;
  props[0].propagate = false;
  return props;
}

template <typename Submessage>
DDS::OctetSeq to_octets(Submessage sm)
{
  const Encoding encoding(Encoding::KIND_XCDR1, ENDIAN_LITTLE);
  sm.smHeader.flags = OpenDDS::RTPS::FLAG_E;
  const size_t size = serialized_size(encoding, sm);
  sm.smHeader.submessageLength = static_cast<ACE_UINT16>(size - OpenDDS::RTPS::SMHDR_SZ);
  ACE_Message_Block mb(size);
  Serializer ser(&mb, encoding);
  EXPECT_TRUE(ser << sm);
  DDS::OctetSeq octets(static_cast<CORBA::ULong>(mb.length()));
  octets.length(static_cast<CORBA::ULong>(mb.length()));
  std::memcpy(octets.get_buffer(), mb.rd_ptr(), mb.length());
  return octets;
}

DDS::OctetSeq heartbeat(const EntityId_t& writer)
{
  const OpenDDS::RTPS::HeartBeatSubmessage hb = {
    {OpenDDS::RTPS::HEARTBEAT, 0, 0}, ENTITYID_UNKNOWN, writer, {0, 1}, {0, 1}, {1}
  };
  return to_octets(hb);
}

DDS::OctetSeq acknack(const EntityId_t& reader, const EntityId_t& writer)
{
  OpenDDS::RTPS::AckNackSubmessage an = {
    {OpenDDS::RTPS::ACKNACK, 0, 0}, reader, writer, {{0, 1}, 0, OpenDDS::RTPS::LongSeq8()}, {1}
  };
  return to_octets(an);
}

DDS::OctetSeq info_ts()
{
  const OpenDDS::RTPS::InfoTimestampSubmessage ts = {{OpenDDS::RTPS::INFO_TS, 0, 0}, {1, 0}};
  return to_octets(ts);
}

// Sender "B" encodes with its own keys; receiver "V" holds B's keys as a matched peer would.
class dds_DCPS_transport_rtps_udp_RtpsUdpReceiveStrategy : public ::testing::Test {
public:
  dds_DCPS_transport_rtps_udp_RtpsUdpReceiveStrategy()
    : secret_(new TestSharedSecret)
    , registry_(make_rch<HandleRegistry>())
    , b_w1_(DDS::HANDLE_NIL)
    , b_w2_(DDS::HANDLE_NIL)
    , b_vol_reader_(DDS::HANDLE_NIL)
    , b_v_vol_writer_(DDS::HANDLE_NIL)
    , v_b_(DDS::HANDLE_NIL)
    , v_b_vol_writer_(DDS::HANDLE_NIL)
  {
    std::memset(&local_prefix_, 0, sizeof local_prefix_);
    std::memset(&remote_prefix_, 0, sizeof remote_prefix_);
    local_prefix_[0] = 1;
    remote_prefix_[0] = 2;
  }

  void SetUp()
  {
    CryptoKeyFactory& b_factory = b_;
    CryptoKeyFactory& v_factory = v_;
    CryptoKeyExchange& b_exchange = b_;
    CryptoKeyExchange& v_exchange = v_;
    SharedSecretHandle* const secret = secret_.in();
    SecurityException ex = {"", 0, 0};

    DDS::PropertySeq no_props;
    const EndpointSecurityAttributes attrs = {
      {false, false, false, false}, true, false, false,
      PLUGIN_ENDPOINT_SECURITY_ATTRIBUTES_FLAG_IS_SUBMESSAGE_ENCRYPTED, no_props
    };

    // B: two user writers and the volatile reader, matched with V.
    b_w1_ = b_factory.register_local_datawriter(DDS::HANDLE_NIL, no_props, attrs, ex);
    b_w2_ = b_factory.register_local_datawriter(DDS::HANDLE_NIL, no_props, attrs, ex);
    b_vol_reader_ = b_factory.register_local_datareader(
      DDS::HANDLE_NIL, volatile_props("BuiltinParticipantVolatileMessageSecureReader"), attrs, ex);
    const ParticipantCryptoHandle b_v =
      b_factory.register_matched_remote_participant(DDS::HANDLE_NIL, 1, 1, secret, ex);
    b_v_vol_writer_ = b_factory.register_matched_remote_datawriter(b_vol_reader_, b_v, secret, ex);
    const DatareaderCryptoHandle b_v_reader1 = b_factory.register_matched_remote_datareader(b_w1_, b_v, secret, false, ex);
    const DatareaderCryptoHandle b_v_reader2 = b_factory.register_matched_remote_datareader(b_w2_, b_v, secret, false, ex);
    DatawriterCryptoTokenSeq w1_tokens, w2_tokens;
    ASSERT_TRUE(b_exchange.create_local_datawriter_crypto_tokens(w1_tokens, b_w1_, b_v_reader1, ex));
    ASSERT_TRUE(b_exchange.create_local_datawriter_crypto_tokens(w2_tokens, b_w2_, b_v_reader2, ex));

    // V: a user reader and the volatile endpoints, matched with B.
    const DatareaderCryptoHandle v_reader =
      v_factory.register_local_datareader(DDS::HANDLE_NIL, no_props, attrs, ex);
    const DatareaderCryptoHandle v_vol_reader = v_factory.register_local_datareader(
      DDS::HANDLE_NIL, volatile_props("BuiltinParticipantVolatileMessageSecureReader"), attrs, ex);
    const DatawriterCryptoHandle v_vol_writer = v_factory.register_local_datawriter(
      DDS::HANDLE_NIL, volatile_props("BuiltinParticipantVolatileMessageSecureWriter"), attrs, ex);
    v_b_ = v_factory.register_matched_remote_participant(DDS::HANDLE_NIL, 1, 1, secret, ex);

    const DatawriterCryptoHandle v_b_w1 = v_factory.register_matched_remote_datawriter(v_reader, v_b_, secret, ex);
    ASSERT_TRUE(v_exchange.set_remote_datawriter_crypto_tokens(v_reader, v_b_w1, w1_tokens, ex));
    const DatawriterCryptoHandle v_b_w2 = v_factory.register_matched_remote_datawriter(v_reader, v_b_, secret, ex);
    ASSERT_TRUE(v_exchange.set_remote_datawriter_crypto_tokens(v_reader, v_b_w2, w2_tokens, ex));
    // Sedp registers the remote volatile writer before the remote volatile reader.
    v_b_vol_writer_ = v_factory.register_matched_remote_datawriter(v_vol_reader, v_b_, secret, ex);
    const DatareaderCryptoHandle v_b_vol_reader =
      v_factory.register_matched_remote_datareader(v_vol_writer, v_b_, secret, false, ex);
    ASSERT_NE(DDS::HANDLE_NIL, v_b_vol_writer_);
    ASSERT_NE(DDS::HANDLE_NIL, v_b_vol_reader);

    const EndpointSecurityAttributes& def = registry_->default_endpoint_security_attributes();
    registry_->insert_remote_datawriter_crypto_handle(remote(writer1), v_b_w1, def);
    registry_->insert_remote_datawriter_crypto_handle(remote(writer2), v_b_w2, def);
    registry_->insert_remote_datawriter_crypto_handle(
      remote(ENTITYID_P2P_BUILTIN_PARTICIPANT_VOLATILE_SECURE_WRITER), v_b_vol_writer_, def);
    registry_->insert_remote_datareader_crypto_handle(
      remote(ENTITYID_P2P_BUILTIN_PARTICIPANT_VOLATILE_SECURE_READER), v_b_vol_reader, def);
  }

  GUID_t remote(const EntityId_t& entity) const
  {
    return make_id(remote_prefix_, entity);
  }

  DDS::OctetSeq encode_by_writer(const DDS::OctetSeq& plain, DatawriterCryptoHandle writer)
  {
    CryptoTransform& b_transform = b_;
    SecurityException ex = {"", 0, 0};
    DDS::OctetSeq encoded;
    DatareaderCryptoHandleSeq readers;
    CORBA::Long idx = 0;
    EXPECT_TRUE(b_transform.encode_datawriter_submessage(encoded, plain, writer, readers, idx, ex));
    return encoded;
  }

  DDS::OctetSeq encode_by_volatile_reader(const DDS::OctetSeq& plain)
  {
    CryptoTransform& b_transform = b_;
    SecurityException ex = {"", 0, 0};
    DDS::OctetSeq encoded;
    DatawriterCryptoHandleSeq writers(1);
    writers.length(1);
    writers[0] = b_v_vol_writer_;
    EXPECT_TRUE(b_transform.encode_datareader_submessage(encoded, plain, b_vol_reader_, writers, ex));
    return encoded;
  }

  // Decodes on V as RtpsUdpReceiveStrategy::deliver_from_secure does, then applies the sender check.
  bool receive(const DDS::OctetSeq& encoded, DatawriterCryptoHandle* decoded_by_writer = 0)
  {
    CryptoTransform& v_transform = v_;
    SecurityException ex = {"", 0, 0};
    DatawriterCryptoHandle dwch = DDS::HANDLE_NIL;
    DatareaderCryptoHandle drch = DDS::HANDLE_NIL;
    SecureSubmessageCategory_t category = INFO_SUBMESSAGE;
    if (!v_transform.preprocess_secure_submsg(dwch, drch, category, encoded, DDS::HANDLE_NIL, v_b_, ex)) {
      ADD_FAILURE() << "preprocess_secure_submsg failed: " << ex.message.in();
      return false;
    }
    if (decoded_by_writer) {
      *decoded_by_writer = category == DATAWRITER_SUBMESSAGE ? dwch : DDS::HANDLE_NIL;
    }

    DDS::OctetSeq plain;
    const bool decoded = category == DATAWRITER_SUBMESSAGE ?
      v_transform.decode_datawriter_submessage(plain, encoded, drch, dwch, ex) :
      v_transform.decode_datareader_submessage(plain, encoded, dwch, drch, ex);
    if (!decoded) {
      ADD_FAILURE() << "decode failed: " << ex.message.in();
      return false;
    }

    ACE_Message_Block mb(plain.length());
    mb.copy(reinterpret_cast<const char*>(plain.get_buffer()), mb.size());
    RtpsSampleHeader rsh(mb);
    if (!rsh.valid()) {
      ADD_FAILURE() << "decoded submessage is not valid";
      return false;
    }
    return RtpsUdpReceiveStrategy::decoded_with_sender_key(&v_transform, *registry_, local_prefix_, remote_prefix_,
                                                           rsh.submessage_, category, dwch, drch, encoded, plain);
  }

protected:
  CryptoBuiltInImpl b_;
  CryptoBuiltInImpl v_;
  SharedSecretHandle_var secret_;
  RcHandle<HandleRegistry> registry_;
  GuidPrefix_t local_prefix_;
  GuidPrefix_t remote_prefix_;
  DatawriterCryptoHandle b_w1_;
  DatawriterCryptoHandle b_w2_;
  DatareaderCryptoHandle b_vol_reader_;
  DatawriterCryptoHandle b_v_vol_writer_;
  ParticipantCryptoHandle v_b_;
  DatawriterCryptoHandle v_b_vol_writer_;
};

}

TEST_F(dds_DCPS_transport_rtps_udp_RtpsUdpReceiveStrategy, AcceptsOwnKey)
{
  EXPECT_TRUE(receive(encode_by_writer(heartbeat(writer1), b_w1_)));
  EXPECT_TRUE(receive(encode_by_writer(heartbeat(writer2), b_w2_)));
}

TEST_F(dds_DCPS_transport_rtps_udp_RtpsUdpReceiveStrategy, AcceptsIdenticalVolatileKey)
{
  // The volatile writer and reader keys are identical, so the remote volatile writer's handle decodes first.
  DatawriterCryptoHandle decoded_by = DDS::HANDLE_NIL;
  EXPECT_TRUE(receive(encode_by_volatile_reader(acknack(ENTITYID_P2P_BUILTIN_PARTICIPANT_VOLATILE_SECURE_READER,
                                                        ENTITYID_P2P_BUILTIN_PARTICIPANT_VOLATILE_SECURE_WRITER)),
                      &decoded_by));
  EXPECT_EQ(v_b_vol_writer_, decoded_by);
}

TEST_F(dds_DCPS_transport_rtps_udp_RtpsUdpReceiveStrategy, RejectsOtherEndpointKey)
{
  EXPECT_FALSE(receive(encode_by_writer(heartbeat(writer1), b_w2_)));
  EXPECT_FALSE(receive(encode_by_writer(heartbeat(ENTITYID_P2P_BUILTIN_PARTICIPANT_VOLATILE_SECURE_WRITER), b_w1_)));
  EXPECT_FALSE(receive(encode_by_writer(heartbeat(writer3), b_w1_)));
}

TEST_F(dds_DCPS_transport_rtps_udp_RtpsUdpReceiveStrategy, RejectsNonEndpointSubmessage)
{
  EXPECT_FALSE(receive(encode_by_writer(info_ts(), b_w1_)));
}

#endif
