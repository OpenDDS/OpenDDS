#include <dds/DCPS/DataReaderImpl.h>
#include <dds/DCPS/DataWriterImpl.h>
#include <dds/DCPS/DomainParticipantImpl.h>
#include <dds/DCPS/GuidUtils.h>
#include <dds/DCPS/Marked_Default_Qos.h>
#include <dds/DCPS/Service_Participant.h>
#include <dds/DCPS/RTPS/GuidGenerator.h>
#include <dds/DCPS/RTPS/ParameterListConverter.h>
#include <dds/DCPS/RTPS/RtpsCoreTypeSupportImpl.h>
#include <dds/DCPS/RTPS/RtpsDiscovery.h>
#include <dds/DCPS/RTPS/Sedp.h>
#include <dds/DCPS/RTPS/Spdp.h>
#include <dds/DCPS/security/framework/Properties.h>
#include <dds/DCPS/security/framework/SecurityConfig.h>
#include <dds/DCPS/transport/framework/ReceivedDataSample.h>
#include <dds/DCPS/transport/framework/TransportRegistry.h>
#ifdef ACE_AS_STATIC_LIBS
#  include <dds/DCPS/security/BuiltInPlugins.h>
#  include <dds/DCPS/transport/rtps_udp/RtpsUdp.h>
#endif

#include "MessengerTypeSupportImpl.h"

#include <ace/OS_NS_stdlib.h>

#include <cstring>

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

DDS::PartitionQosPolicy partition(const char* name, const char* name2 = 0)
{
  DDS::PartitionQosPolicy policy;
  policy.name.length(name2 ? 2 : 1);
  policy.name[0] = name;
  if (name2) {
    policy.name[1] = name2;
  }
  return policy;
}

bool has_partition(const DDS::PartitionQosPolicy& policy, const char* name)
{
  return policy.name.length() == 1 && std::strcmp(policy.name[0], name) == 0;
}

bool expect(bool condition, const char* step)
{
  if (condition) {
    ACE_DEBUG((LM_DEBUG, "%C: ok\n", step));
  } else {
    ACE_ERROR((LM_ERROR, "ERROR: %C: failed\n", step));
  }
  return condition;
}

// Governance protects writes and reads on Circle and Square, but not Triangle.
// Permissions allow publishing and subscribing only in partitions foo and bar.
const char remote_topic[] = "Circle";
const EntityId_t writer_entity = {{0, 0, 1}, ENTITYKIND_USER_WRITER_WITH_KEY};
const EntityId_t reader_entity = {{0, 0, 2}, ENTITYKIND_USER_READER_WITH_KEY};

}

// Friend of Spdp and Sedp; feeds SEDP samples from a fake remote participant.
class DDS_TEST {
public:
  DDS_TEST(RtpsDiscovery& disc, DDS::DomainId_t domain, const GUID_t& local)
    : spdp_(disc.get_part(domain, local))
  {
  }

  bool valid() const { return spdp_ && spdp_->sedp_; }

  // Adds an authenticated remote participant with the same grant as the local one.
  bool add_remote(const GUID_t& remote, const DDS::DomainParticipantQos& qos)
  {
    DDS::Security::SecurityException ex = {"", 0, 0};
    const DDS::Security::PermissionsHandle perm =
      spdp_->security_config_->get_access_control()->validate_local_permissions(
        spdp_->security_config_->get_authentication(), spdp_->identity_handle_,
        spdp_->get_domain_id(), qos, ex);
    if (perm == DDS::HANDLE_NIL) {
      ACE_ERROR((LM_ERROR, "ERROR: validate_local_permissions failed: %C\n", ex.message.in()));
      return false;
    }
    ACE_GUARD_RETURN(ACE_Thread_Mutex, g, spdp_->lock_, false);
    DiscoveredParticipant& dp = spdp_->participants_[remote];
    assign(dp.pdata_.participantProxy.guidPrefix, remote.guidPrefix);
    dp.auth_state_ = AUTH_STATE_AUTHENTICATED;
    dp.permissions_handle_ = perm;
    // Matching needs a locator; nothing listens on it.
    Locator_t loc;
    loc.kind = OpenDDS::DCPS::LOCATOR_KIND_UDPv4;
    loc.port = 7;
    std::memset(loc.address, 0, sizeof loc.address);
    loc.address[12] = 127;
    loc.address[15] = 1;
    dp.pdata_.participantProxy.defaultUnicastLocatorList.length(1);
    dp.pdata_.participantProxy.defaultUnicastLocatorList[0] = loc;
    return true;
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

  void announce_writer(const GUID_t& guid, const DDS::PartitionQosPolicy& part, int deadline_sec = 1)
  {
    ParameterListConverter::DiscoveredPublication_SecurityWrapper wrapper;
    DDS::PublicationBuiltinTopicData& data = wrapper.data.ddsPublicationData;
    const DDS::DataWriterQos qos = TheServiceParticipant->initial_DataWriterQos();
    const DDS::PublisherQos pub_qos = TheServiceParticipant->initial_PublisherQos();
    data.durability = qos.durability;
    data.durability_service = qos.durability_service;
    data.latency_budget = qos.latency_budget;
    data.liveliness = qos.liveliness;
    data.reliability = qos.reliability;
    data.lifespan = qos.lifespan;
    data.ownership = qos.ownership;
    data.ownership_strength = qos.ownership_strength;
    data.destination_order = qos.destination_order;
    data.representation = qos.representation;
    data.presentation = pub_qos.presentation;
    data.topic_name = remote_topic;
    data.type_name = "Messenger::Message";
    data.partition = part;
    data.deadline.period.sec = deadline_sec;
    wrapper.data.writerProxy.remoteWriterGuid = guid;
    ParameterList plist;
    if (!ParameterListConverter::to_param_list(wrapper, plist, false, TypeInformation())) {
      ACE_ERROR((LM_ERROR, "ERROR: to_param_list failed for writer\n"));
      return;
    }
    deliver(make_id(guid, ENTITYID_SEDP_BUILTIN_PUBLICATIONS_SECURE_WRITER), plist,
            spdp_->sedp_->publications_secure_reader_.in());
  }

  void announce_reader(const GUID_t& guid, const DDS::PartitionQosPolicy& part, int deadline_sec = 1)
  {
    ParameterListConverter::DiscoveredSubscription_SecurityWrapper wrapper;
    DDS::SubscriptionBuiltinTopicData& data = wrapper.data.ddsSubscriptionData;
    const DDS::DataReaderQos qos = TheServiceParticipant->initial_DataReaderQos();
    const DDS::SubscriberQos sub_qos = TheServiceParticipant->initial_SubscriberQos();
    data.durability = qos.durability;
    data.latency_budget = qos.latency_budget;
    data.liveliness = qos.liveliness;
    data.reliability = qos.reliability;
    data.ownership = qos.ownership;
    data.destination_order = qos.destination_order;
    data.time_based_filter = qos.time_based_filter;
    data.representation = qos.representation;
    data.presentation = sub_qos.presentation;
    wrapper.data.readerProxy.expectsInlineQos = false;
    data.topic_name = remote_topic;
    data.type_name = "Messenger::Message";
    data.partition = part;
    data.deadline.period.sec = deadline_sec;
    wrapper.data.readerProxy.remoteReaderGuid = guid;
    ParameterList plist;
    if (!ParameterListConverter::to_param_list(wrapper, plist, false, TypeInformation())) {
      ACE_ERROR((LM_ERROR, "ERROR: to_param_list failed for reader\n"));
      return;
    }
    deliver(make_id(guid, ENTITYID_SEDP_BUILTIN_SUBSCRIPTIONS_SECURE_WRITER), plist,
            spdp_->sedp_->subscriptions_secure_reader_.in());
  }

  bool has_writer(const GUID_t& guid)
  {
    ACE_GUARD_RETURN(ACE_Thread_Mutex, g, spdp_->lock_, false);
    return spdp_->sedp_->discovered_publications_.count(guid) != 0;
  }

  bool has_reader(const GUID_t& guid)
  {
    ACE_GUARD_RETURN(ACE_Thread_Mutex, g, spdp_->lock_, false);
    return spdp_->sedp_->discovered_subscriptions_.count(guid) != 0;
  }

  // Checks whether local and remote endpoints are matched in both directions.
  bool matched(const GUID_t& local_writer, const GUID_t& remote_reader,
               const GUID_t& local_reader, const GUID_t& remote_writer)
  {
    ACE_GUARD_RETURN(ACE_Thread_Mutex, g, spdp_->lock_, false);
    const Sedp::LocalPublicationIter lp = spdp_->sedp_->local_publications_.find(local_writer);
    const Sedp::LocalSubscriptionIter ls = spdp_->sedp_->local_subscriptions_.find(local_reader);
    return lp != spdp_->sedp_->local_publications_.end() &&
      ls != spdp_->sedp_->local_subscriptions_.end() &&
      lp->second.matched_endpoints_.count(remote_reader) &&
      ls->second.matched_endpoints_.count(remote_writer);
  }

  bool unmatched(const GUID_t& local_writer, const GUID_t& remote_reader,
                 const GUID_t& local_reader, const GUID_t& remote_writer)
  {
    ACE_GUARD_RETURN(ACE_Thread_Mutex, g, spdp_->lock_, false);
    const Sedp::LocalPublicationIter lp = spdp_->sedp_->local_publications_.find(local_writer);
    const Sedp::LocalSubscriptionIter ls = spdp_->sedp_->local_subscriptions_.find(local_reader);
    return lp != spdp_->sedp_->local_publications_.end() &&
      ls != spdp_->sedp_->local_subscriptions_.end() &&
      !lp->second.matched_endpoints_.count(remote_reader) &&
      !ls->second.matched_endpoints_.count(remote_writer);
  }

  // Checks the partition discovery has for every local writer and reader.
  bool local_partitions(const char* part)
  {
    ACE_GUARD_RETURN(ACE_Thread_Mutex, g, spdp_->lock_, false);
    bool ok = !spdp_->sedp_->local_publications_.empty() && !spdp_->sedp_->local_subscriptions_.empty();
    for (Sedp::LocalPublicationIter i = spdp_->sedp_->local_publications_.begin();
         i != spdp_->sedp_->local_publications_.end(); ++i) {
      ok &= has_partition(i->second.publisher_qos_.partition, part);
    }
    for (Sedp::LocalSubscriptionIter i = spdp_->sedp_->local_subscriptions_.begin();
         i != spdp_->sedp_->local_subscriptions_.end(); ++i) {
      ok &= has_partition(i->second.subscriber_qos_.partition, part);
    }
    return ok;
  }

private:
  void deliver(const GUID_t& sender, const ParameterList& plist, TransportReceiveListener* listener)
  {
    // Deliver as the transport would, after decoding a message from the remote's secure SEDP writer.
    const Encoding encoding(Encoding::KIND_XCDR1, ENDIAN_LITTLE);
    EncapsulationHeader encap;
    from_encoding(encap, encoding, MUTABLE);
    size_t size = EncapsulationHeader::serialized_size;
    serialized_size(encoding, size, plist);
    ACE_Message_Block mb(size);
    Serializer ser(&mb, encoding);
    if (!(ser << encap && ser << plist)) {
      ACE_ERROR((LM_ERROR, "ERROR: failed to serialize SEDP sample\n"));
      return;
    }

    ReceivedDataSample sample(mb);
    sample.header_.message_id_ = SAMPLE_DATA;
    sample.header_.publication_id_ = sender;
    listener->data_received(sample);
  }

  const RcHandle<Spdp> spdp_;
};

int ACE_TMAIN(int argc, ACE_TCHAR* argv[])
{
  DDS::DomainParticipantFactory_var dpf = TheServiceParticipant->get_domain_participant_factory(argc, argv);

  const char* dds_root = ACE_OS::getenv("DDS_ROOT");
  const String prefix = String("file:") + (dds_root ? dds_root : "") + "/tests/security/";

  const DDS::DomainId_t domain = 0;
  const RcHandle<RtpsDiscovery> disc = make_rch<RtpsDiscovery>("RtpsDiscovery");
  TheServiceParticipant->set_security(true);
  TheServiceParticipant->add_discovery(disc);
  TheServiceParticipant->set_default_discovery(disc->key());

  // Local endpoints need RTPS to match the fake remote's locator.
  TransportConfig_rch config = TheTransportRegistry->create_config("rtps_config");
  config->instances_.push_back(TheTransportRegistry->create_inst("rtps_inst", "rtps_udp"));
  TheTransportRegistry->global_config(config);

  DDS::DomainParticipantQos participant_qos;
  dpf->get_default_participant_qos(participant_qos);
  DDS::PropertySeq& props = participant_qos.property.value;
  append(props, DDS::Security::Properties::AuthIdentityCA, prefix + "certs/identity/identity_ca_cert.pem");
  append(props, DDS::Security::Properties::AuthPrivateKey, prefix + "certs/identity/test_participant_01_private_key.pem");
  append(props, DDS::Security::Properties::AuthIdentityCertificate, prefix + "certs/identity/test_participant_01_cert.pem");
  append(props, DDS::Security::Properties::AccessPermissionsCA, prefix + "certs/permissions/permissions_ca_cert.pem");
  append(props, DDS::Security::Properties::AccessGovernance, prefix + "governance/governance_SC2_ProtectedDomain2_signed.p7s");
  append(props, DDS::Security::Properties::AccessPermissions, prefix + "attributes/permissions/permissions_test_participant_01_partitions_signed.p7s");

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

  bool ok = true;

  Messenger::MessageTypeSupport_var ts = new Messenger::MessageTypeSupportImpl;
  if (ts->register_type(participant, "") != DDS::RETCODE_OK) {
    ACE_ERROR((LM_ERROR, "ERROR: register_type failed\n"));
    return EXIT_FAILURE;
  }
  CORBA::String_var type_name = ts->get_type_name();
  DDS::Topic_var circle = participant->create_topic(remote_topic, type_name, TOPIC_QOS_DEFAULT, 0, 0);
  DDS::Topic_var square = participant->create_topic("Square", type_name, TOPIC_QOS_DEFAULT, 0, 0);
  DDS::Topic_var triangle = participant->create_topic("Triangle", type_name, TOPIC_QOS_DEFAULT, 0, 0);
  if (!circle || !square || !triangle) {
    ACE_ERROR((LM_ERROR, "ERROR: create_topic failed\n"));
    return EXIT_FAILURE;
  }

  DDS::PublisherQos pub_qos;
  participant->get_default_publisher_qos(pub_qos);
  pub_qos.partition = partition("foo");
  DDS::Publisher_var pub = participant->create_publisher(pub_qos, 0, 0);
  DDS::SubscriberQos sub_qos;
  participant->get_default_subscriber_qos(sub_qos);
  sub_qos.partition = partition("foo");
  DDS::Subscriber_var sub = participant->create_subscriber(sub_qos, 0, 0);
  if (!pub || !sub) {
    ACE_ERROR((LM_ERROR, "ERROR: create_publisher/create_subscriber failed\n"));
    return EXIT_FAILURE;
  }

  // Local endpoints on the remote's topic, so rechecks are seen to break associations.
  DDS::DataWriterQos dw_qos;
  pub->get_default_datawriter_qos(dw_qos);
  dw_qos.deadline.period.sec = 1;
  dw_qos.deadline.period.nanosec = 0;
  DDS::DataWriter_var circle_dw = pub->create_datawriter(circle, dw_qos, 0, 0);
  DDS::DataReader_var circle_dr = sub->create_datareader(circle, DATAREADER_QOS_DEFAULT, 0, 0);
  DataWriterImpl* const circle_dw_impl = dynamic_cast<DataWriterImpl*>(circle_dw.in());
  DataReaderImpl* const circle_dr_impl = dynamic_cast<DataReaderImpl*>(circle_dr.in());
  if (!circle_dw_impl || !circle_dr_impl) {
    ACE_ERROR((LM_ERROR, "ERROR: create_datawriter/create_datareader failed for %C\n", remote_topic));
    return EXIT_FAILURE;
  }
  const GUID_t local_writer = circle_dw_impl->get_guid();
  const GUID_t local_reader = circle_dr_impl->get_guid();

  // Remote endpoints: QoS updates are rechecked against the remote's permissions.
  GuidGenerator gen;
  GUID_t remote;
  gen.populate(remote);
  remote.entityId = ENTITYID_PARTICIPANT;
  if (!test.add_remote(remote, participant_qos)) {
    return EXIT_FAILURE;
  }
  const GUID_t writer = make_id(remote, writer_entity);
  const GUID_t reader = make_id(remote, reader_entity);

  test.announce_writer(writer, partition("baz"));
  test.announce_reader(reader, partition("baz"));
  ok &= expect(!test.has_writer(writer) && !test.has_reader(reader), "endpoints in a denied partition are not discovered");

  test.announce_writer(writer, partition("foo"));
  test.announce_reader(reader, partition("foo"));
  ok &= expect(test.has_writer(writer) && test.has_reader(reader), "endpoints in an allowed partition are discovered");
  ok &= expect(test.matched(local_writer, reader, local_reader, writer), "endpoints in an allowed partition are matched");

  test.announce_writer(writer, partition("foo"), 2);
  test.announce_reader(reader, partition("foo"), 2);
  ok &= expect(test.has_writer(writer) && test.has_reader(reader), "allowed QoS updates keep the endpoints");
  ok &= expect(test.matched(local_writer, reader, local_reader, writer), "allowed QoS updates keep the matches");

  test.announce_writer(writer, partition("bar"), 2);
  test.announce_reader(reader, partition("bar"), 2);
  ok &= expect(test.has_writer(writer) && test.has_reader(reader), "moving to another allowed partition keeps the endpoints");

  // foo still overlaps the local partition, so only the recheck can unmatch these.
  test.announce_writer(writer, partition("foo", "bar"), 2);
  test.announce_reader(reader, partition("foo", "bar"), 2);
  ok &= expect(test.matched(local_writer, reader, local_reader, writer), "endpoints in allowed partitions are matched");

  test.announce_writer(writer, partition("foo", "baz"), 2);
  test.announce_reader(reader, partition("foo", "baz"), 2);
  ok &= expect(!test.has_writer(writer) && !test.has_reader(reader), "adding a denied partition removes the endpoints");
  ok &= expect(test.unmatched(local_writer, reader, local_reader, writer), "adding a denied partition unmatches the endpoints");

  test.announce_writer(writer, partition("foo"));
  test.announce_reader(reader, partition("foo"));
  ok &= expect(test.has_writer(writer) && test.has_reader(reader), "endpoints are rediscovered once allowed again");
  ok &= expect(test.matched(local_writer, reader, local_reader, writer), "endpoints are matched once allowed again");

  test.remove_remote(remote);

  // Local endpoints: changing the publisher or subscriber partition is rechecked.
  // Triangle isn't protected, so its endpoints must not move while the others are denied.
  DDS::DataWriter_var dw1 = pub->create_datawriter(triangle, DATAWRITER_QOS_DEFAULT, 0, 0);
  DDS::DataWriter_var dw2 = pub->create_datawriter(square, DATAWRITER_QOS_DEFAULT, 0, 0);
  DDS::DataReader_var dr1 = sub->create_datareader(triangle, DATAREADER_QOS_DEFAULT, 0, 0);
  DDS::DataReader_var dr2 = sub->create_datareader(square, DATAREADER_QOS_DEFAULT, 0, 0);
  if (!dw1 || !dw2 || !dr1 || !dr2) {
    ACE_ERROR((LM_ERROR, "ERROR: create_datawriter/create_datareader failed\n"));
    return EXIT_FAILURE;
  }

  pub_qos.partition = partition("baz");
  ok &= expect(pub->set_qos(pub_qos) == DDS::Security::RETCODE_NOT_ALLOWED_BY_SECURITY,
               "publisher can't move to a denied partition");
  sub_qos.partition = partition("baz");
  ok &= expect(sub->set_qos(sub_qos) == DDS::Security::RETCODE_NOT_ALLOWED_BY_SECURITY,
               "subscriber can't move to a denied partition");
  pub->get_qos(pub_qos);
  sub->get_qos(sub_qos);
  ok &= expect(has_partition(pub_qos.partition, "foo") && has_partition(sub_qos.partition, "foo"),
               "rejected partitions are not applied locally");
  ok &= expect(test.local_partitions("foo"), "rejected partitions are not applied in discovery");

  pub_qos.partition = partition("bar");
  ok &= expect(pub->set_qos(pub_qos) == DDS::RETCODE_OK, "publisher can move to an allowed partition");
  sub_qos.partition = partition("bar");
  ok &= expect(sub->set_qos(sub_qos) == DDS::RETCODE_OK, "subscriber can move to an allowed partition");
  ok &= expect(test.local_partitions("bar"), "allowed partitions are applied in discovery");

  participant->delete_contained_entities();
  dpf->delete_participant(participant);
  TheServiceParticipant->shutdown();

  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
