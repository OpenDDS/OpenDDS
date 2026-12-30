#include <dds/DCPS/DomainParticipantImpl.h>
#include <dds/DCPS/GuidUtils.h>
#include <dds/DCPS/Service_Participant.h>
#include <dds/DCPS/RTPS/GuidGenerator.h>
#include <dds/DCPS/RTPS/RtpsCoreTypeSupportImpl.h>
#include <dds/DCPS/RTPS/RtpsDiscovery.h>
#include <dds/DCPS/RTPS/Sedp.h>
#include <dds/DCPS/RTPS/Spdp.h>
#include <dds/DCPS/security/framework/HandleRegistry.h>
#include <dds/DCPS/security/framework/Properties.h>
#include <dds/DCPS/security/framework/SecurityConfig.h>
#include <dds/DCPS/LocalObject.h>
#include <dds/DCPS/transport/framework/ReceivedDataSample.h>
#include <dds/DdsSecurityCoreTypeSupportImpl.h>
#ifdef ACE_AS_STATIC_LIBS
#  include <dds/DCPS/security/BuiltInPlugins.h>
#  include <dds/DCPS/transport/rtps_udp/RtpsUdp.h>
#endif

#include <ace/OS_NS_stdlib.h>

using namespace OpenDDS::DCPS;
using namespace OpenDDS::RTPS;

namespace {

void append(DDS::PropertySeq& props, const char* name, const String& value)
{
  const DDS::Property_t prop = {name, value.c_str(), false};
  const unsigned int len = props.length();
  props.length(len + 1);
  props[len] = prop;
}

const EntityId_t writer_entity = {{0, 0, 1}, ENTITYKIND_USER_WRITER_WITH_KEY};
const EntityId_t reader_entity = {{0, 0, 2}, ENTITYKIND_USER_READER_WITH_KEY};

struct FakeSharedSecret : LocalObject<DDS::Security::SharedSecretHandle> {
  DDS::OctetSeq* challenge1() { return new DDS::OctetSeq; }
  DDS::OctetSeq* challenge2() { return new DDS::OctetSeq; }
  DDS::OctetSeq* sharedSecret() { return new DDS::OctetSeq; }
};

}

// Friend of RtpsDiscovery, Spdp and Sedp; feeds volatile messages to Sedp's reader.
class DDS_TEST {
public:
  DDS_TEST(RtpsDiscovery& disc, DDS::DomainId_t domain, const GUID_t& local)
    : disc_(disc)
    , domain_(domain)
    , spdp_(disc.get_part(domain, local))
    , local_(local)
  {
  }

  bool valid() const { return spdp_ && spdp_->sedp_; }

  void add_remote(const GUID_t& remote)
  {
    ACE_GUARD(ACE_Thread_Mutex, g, spdp_->lock_);
    DiscoveredParticipant& dp = spdp_->participants_[remote];
    assign(dp.pdata_.participantProxy.guidPrefix, remote.guidPrefix);
    dp.auth_state_ = AUTH_STATE_AUTHENTICATED;
  }

  void remove_remote(const GUID_t& remote)
  {
    ACE_GUARD(ACE_Thread_Mutex, g, spdp_->lock_);
    const Spdp::DiscoveredParticipantIter iter = spdp_->participants_.find(remote);
    if (iter != spdp_->participants_.end()) {
      spdp_->purge_discovered_participant(iter);
      spdp_->participants_.erase(iter);
    }
  }

  void ignore_publication(const GUID_t& guid)
  {
    disc_.ignore_publication(domain_, local_, guid);
  }

  // Marks the participant as ignored without removing it, so only the ignore check drops its messages.
  void mark_ignored(const GUID_t& participant)
  {
    ACE_GUARD(ACE_Thread_Mutex, g, spdp_->lock_);
    spdp_->sedp_->ignored_guids_.insert(participant);
  }

  // Registers a remote participant crypto handle, as authentication would.
  DDS::Security::ParticipantCryptoHandle register_crypto(const GUID_t& remote)
  {
    DDS::Security::SecurityException ex = {"", 0, 0};
    DDS::Security::SharedSecretHandle_var secret = new FakeSharedSecret;
    const DDS::Security::ParticipantCryptoHandle handle =
      spdp_->security_config_->get_crypto_key_factory()->register_matched_remote_participant(
        spdp_->crypto_handle_, 1, 1, secret.in(), ex);
    spdp_->sedp_->get_handle_registry()->insert_remote_participant_crypto_handle(remote, handle);
    return handle;
  }

  bool has_keys(DDS::Security::ParticipantCryptoHandle remote)
  {
    return spdp_->security_config_->get_crypto_key_exchange()->have_remote_participant_crypto_tokens(
      spdp_->crypto_handle_, remote);
  }

  void receive_tokens(const GUID_t& sender, const GUID_t& source_endpoint, bool writer, unsigned int count = 1)
  {
    DDS::Security::ParticipantVolatileMessageSecure msg;
    msg.message_identity.source_guid = make_id(sender, ENTITYID_P2P_BUILTIN_PARTICIPANT_VOLATILE_SECURE_WRITER);
    msg.message_class_id = writer ?
      DDS::Security::GMCLASSID_SECURITY_DATAWRITER_CRYPTO_TOKENS :
      DDS::Security::GMCLASSID_SECURITY_DATAREADER_CRYPTO_TOKENS;
    msg.destination_endpoint_guid = make_id(local_, writer ? reader_entity : writer_entity);
    msg.source_endpoint_guid = source_endpoint;
    msg.message_data.length(count);
    for (unsigned int i = 0; i < count; ++i) {
      msg.message_data[i].class_id = "DDS:Crypto:AES_GCM_GMAC";
    }
    deliver(sender, msg);
  }

  // Participant tokens from sender that claim to come from claimed
  void receive_participant_tokens(const GUID_t& sender, const GUID_t& claimed)
  {
    DDS::Security::ParticipantVolatileMessageSecure msg;
    msg.message_identity.source_guid = make_id(claimed, ENTITYID_P2P_BUILTIN_PARTICIPANT_VOLATILE_SECURE_WRITER);
    msg.message_class_id = DDS::Security::GMCLASSID_SECURITY_PARTICIPANT_CRYPTO_TOKENS;
    msg.destination_endpoint_guid = make_id(local_, ENTITYID_P2P_BUILTIN_PARTICIPANT_VOLATILE_SECURE_READER);
    DDS::Security::SecurityException ex = {"", 0, 0};
    DDS::Security::ParticipantCryptoTokenSeq tokens;
    spdp_->security_config_->get_crypto_key_exchange()->create_local_participant_crypto_tokens(
      tokens, spdp_->crypto_handle_, 1, ex);
    msg.message_data = reinterpret_cast<const DDS::Security::DataHolderSeq&>(tokens);
    deliver(sender, msg);
  }

  void deliver(const GUID_t& sender, DDS::Security::ParticipantVolatileMessageSecure& msg)
  {
    msg.message_identity.sequence_number = 1;
    msg.destination_participant_guid = local_;

    // Deliver as the transport would, after decoding a message from sender's volatile writer.
    const Encoding encoding(Encoding::KIND_XCDR1, ENDIAN_LITTLE);
    EncapsulationHeader encap;
    from_encoding(encap, encoding, FINAL);
    size_t size = EncapsulationHeader::serialized_size;
    serialized_size(encoding, size, msg);
    ACE_Message_Block mb(size);
    Serializer ser(&mb, encoding);
    if (!(ser << encap && ser << msg)) {
      ACE_ERROR((LM_ERROR, "ERROR: failed to serialize volatile message\n"));
      return;
    }

    ReceivedDataSample sample(mb);
    sample.header_.message_id_ = SAMPLE_DATA;
    sample.header_.publication_id_ = make_id(sender, ENTITYID_P2P_BUILTIN_PARTICIPANT_VOLATILE_SECURE_WRITER);
    TransportReceiveListener* const listener = spdp_->sedp_->participant_volatile_message_secure_reader_.in();
    listener->data_received(sample);
  }

  // Delivers the SEDP dispose that a remote participant sends when it deletes a reader.
  void receive_reader_dispose(const GUID_t& reader)
  {
    ParameterList plist;
    plist.length(1);
    plist[0].guid(reader);
    plist[0]._d(PID_ENDPOINT_GUID);

    const Encoding encoding(Encoding::KIND_XCDR1, ENDIAN_LITTLE);
    EncapsulationHeader encap;
    from_encoding(encap, encoding, MUTABLE);
    size_t size = EncapsulationHeader::serialized_size;
    serialized_size(encoding, size, plist);
    ACE_Message_Block mb(size);
    Serializer ser(&mb, encoding);
    if (!(ser << encap && ser << plist)) {
      ACE_ERROR((LM_ERROR, "ERROR: failed to serialize dispose\n"));
      return;
    }

    ReceivedDataSample sample(mb);
    sample.header_.message_id_ = DISPOSE_UNREGISTER_INSTANCE;
    sample.header_.key_fields_only_ = true;
    sample.header_.publication_id_ = make_id(reader, ENTITYID_SEDP_BUILTIN_SUBSCRIPTIONS_SECURE_WRITER);
    TransportReceiveListener* const listener = spdp_->sedp_->subscriptions_secure_reader_.in();
    listener->data_received(sample);
  }

  bool check_pending(size_t expected_writers, size_t expected_readers, const char* step)
  {
    size_t writers = 0, readers = 0;
    {
      ACE_GUARD_RETURN(ACE_Thread_Mutex, g, spdp_->lock_, false);
      writers = spdp_->sedp_->pending_remote_writer_crypto_tokens_.size();
      readers = spdp_->sedp_->pending_remote_reader_crypto_tokens_.size();
    }
    if (writers != expected_writers || readers != expected_readers) {
      ACE_ERROR((LM_ERROR, "ERROR: %C: pending writer tokens %B (expected %B), reader tokens %B (expected %B)\n",
                 step, writers, expected_writers, readers, expected_readers));
      return false;
    }
    ACE_DEBUG((LM_DEBUG, "%C: pending writer tokens %B, reader tokens %B\n", step, writers, readers));
    return true;
  }

  size_t pending_writer_tokens(const GUID_t& writer)
  {
    ACE_GUARD_RETURN(ACE_Thread_Mutex, g, spdp_->lock_, 0);
    const Sedp::DatawriterCryptoTokenSeqMap& pending = spdp_->sedp_->pending_remote_writer_crypto_tokens_;
    const Sedp::DatawriterCryptoTokenSeqMap::const_iterator iter = pending.find(writer);
    return iter == pending.end() ? 0 : iter->second.length();
  }

  void max_pending(size_t limit)
  {
    ACE_GUARD(ACE_Thread_Mutex, g, spdp_->lock_);
    spdp_->sedp_->max_pending_crypto_tokens_per_participant_ = limit;
  }

private:
  RtpsDiscovery& disc_;
  const DDS::DomainId_t domain_;
  const RcHandle<Spdp> spdp_;
  const GUID_t local_;
};

int ACE_TMAIN(int argc, ACE_TCHAR* argv[])
{
  DDS::DomainParticipantFactory_var dpf = TheServiceParticipant->get_domain_participant_factory(argc, argv);

  const char* dds_root = ACE_OS::getenv("DDS_ROOT");
  const String prefix = String("file:") + (dds_root ? dds_root : "") + "/tests/security/";

  // This governance enables RTPS protection, which uses participant crypto tokens.
  const DDS::DomainId_t domain = 4;
  const RcHandle<RtpsDiscovery> disc = make_rch<RtpsDiscovery>("RtpsDiscovery");
  TheServiceParticipant->set_security(true);
  TheServiceParticipant->add_discovery(disc);
  TheServiceParticipant->set_default_discovery(disc->key());

  const size_t max_pending = 4;
  disc->config()->max_pending_crypto_tokens_per_participant(max_pending);

  DDS::DomainParticipantQos participant_qos;
  dpf->get_default_participant_qos(participant_qos);
  DDS::PropertySeq& props = participant_qos.property.value;
  append(props, DDS::Security::Properties::AuthIdentityCA, prefix + "certs/identity/identity_ca_cert.pem");
  append(props, DDS::Security::Properties::AuthPrivateKey, prefix + "certs/identity/test_participant_01_private_key.pem");
  append(props, DDS::Security::Properties::AuthIdentityCertificate, prefix + "certs/identity/test_participant_01_cert.pem");
  append(props, DDS::Security::Properties::AccessPermissionsCA, prefix + "certs/permissions/permissions_ca_cert.pem");
  append(props, DDS::Security::Properties::AccessGovernance, prefix + "SingleParticipantWithSecurity/governance_signed.p7s");
  append(props, DDS::Security::Properties::AccessPermissions, prefix + "SingleParticipantWithSecurity/permissions_1_signed.p7s");

  DDS::DomainParticipant_var participant = dpf->create_participant(domain, participant_qos, 0, 0);
  DomainParticipantImpl* const participant_impl = dynamic_cast<DomainParticipantImpl*>(participant.in());
  if (!participant_impl) {
    ACE_ERROR((LM_ERROR, "ERROR: failed to create participant\n"));
    return EXIT_FAILURE;
  }

  DDS_TEST test(*disc, domain, participant_impl->get_id());
  if (!test.valid()) {
    ACE_ERROR((LM_ERROR, "ERROR: failed to find Spdp/Sedp for participant\n"));
    return EXIT_FAILURE;
  }

  GuidGenerator gen;
  GUID_t remote1, remote2, remote3, remote4;
  gen.populate(remote1);
  gen.populate(remote2);
  gen.populate(remote3);
  gen.populate(remote4);
  remote1.entityId = ENTITYID_PARTICIPANT;
  remote2.entityId = ENTITYID_PARTICIPANT;
  remote3.entityId = ENTITYID_PARTICIPANT;
  remote4.entityId = ENTITYID_PARTICIPANT;

  test.add_remote(remote1);

  bool ok = true;
  test.receive_tokens(remote1, make_id(remote1, writer_entity), true);
  test.receive_tokens(remote1, make_id(remote1, reader_entity), false);
  ok &= test.check_pending(1, 1, "tokens for undiscovered endpoints are cached");

  test.receive_tokens(remote1, make_id(remote2, writer_entity), true);
  test.receive_tokens(remote1, make_id(remote2, reader_entity), false);
  ok &= test.check_pending(1, 1, "tokens for another participant's endpoints are ignored");

  test.receive_tokens(remote2, make_id(remote2, writer_entity), true);
  test.receive_tokens(remote2, make_id(remote2, reader_entity), false);
  ok &= test.check_pending(1, 1, "tokens from an undiscovered participant are ignored");

  test.add_remote(remote2);
  const DDS::Security::ParticipantCryptoHandle remote2_crypto = test.register_crypto(remote2);
  test.receive_participant_tokens(remote1, remote2);
  if (test.has_keys(remote2_crypto)) {
    ACE_ERROR((LM_ERROR, "ERROR: participant tokens claiming another participant were applied\n"));
    ok = false;
  }
  test.receive_participant_tokens(remote2, remote2);
  if (!test.has_keys(remote2_crypto)) {
    ACE_ERROR((LM_ERROR, "ERROR: participant tokens from their own participant were not applied\n"));
    ok = false;
  }

  test.remove_remote(remote1);
  ok &= test.check_pending(0, 0, "removing the participant drops its cached tokens");

  const GUID_t writer2 = make_id(remote2, writer_entity);
  test.receive_tokens(remote2, writer2, true);
  ok &= test.check_pending(1, 0, "tokens for an undiscovered writer are cached");
  test.ignore_publication(writer2);
  ok &= test.check_pending(0, 0, "ignoring the writer drops its cached tokens");
  test.receive_tokens(remote2, writer2, true);
  ok &= test.check_pending(0, 0, "tokens for an ignored writer are dropped");

  const GUID_t reader2 = make_id(remote2, reader_entity);
  test.receive_tokens(remote2, reader2, false);
  ok &= test.check_pending(0, 1, "tokens for an undiscovered reader are cached");
  test.receive_reader_dispose(reader2);
  ok &= test.check_pending(0, 0, "disposing the reader drops its cached tokens");

  test.receive_tokens(remote2, reader2, false, 9);
  ok &= test.check_pending(0, 0, "messages with too many tokens are dropped");

  test.mark_ignored(remote2);
  test.receive_tokens(remote2, make_id(remote2, reader_entity), false);
  ok &= test.check_pending(0, 0, "tokens from an ignored participant are dropped");

  test.add_remote(remote3);
  for (size_t i = 0; i < 2 * max_pending; ++i) {
    const EntityId_t entity = {{0, 1, static_cast<CORBA::Octet>(i)}, ENTITYKIND_USER_WRITER_WITH_KEY};
    test.receive_tokens(remote3, make_id(remote3, entity), true);
  }
  ok &= test.check_pending(max_pending, 0, "cached tokens per participant are limited");
  const EntityId_t cached_entity = {{0, 1, 0}, ENTITYKIND_USER_WRITER_WITH_KEY};
  test.receive_tokens(remote3, make_id(remote3, cached_entity), true, 2);
  ok &= test.check_pending(max_pending, 0, "tokens for a cached endpoint are kept at the limit");
  if (test.pending_writer_tokens(make_id(remote3, cached_entity)) != 2) {
    ACE_ERROR((LM_ERROR, "ERROR: tokens for a cached endpoint were not replaced at the limit\n"));
    ok = false;
  }
  test.remove_remote(remote3);
  ok &= test.check_pending(0, 0, "removing the participant drops its cached tokens at the limit");

  test.max_pending(0);
  test.add_remote(remote4);
  for (size_t i = 0; i < 2 * max_pending; ++i) {
    const EntityId_t entity = {{0, 1, static_cast<CORBA::Octet>(i)}, ENTITYKIND_USER_WRITER_WITH_KEY};
    test.receive_tokens(remote4, make_id(remote4, entity), true);
  }
  ok &= test.check_pending(2 * max_pending, 0, "a limit of 0 does not limit cached tokens");
  test.remove_remote(remote4);
  ok &= test.check_pending(0, 0, "removing the participant drops its cached tokens without a limit");

  participant->delete_contained_entities();
  dpf->delete_participant(participant);
  TheServiceParticipant->shutdown();

  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
