// Shmem messages that arrive before the receiving side has a link to their
// sender must still be read once the link exists, and each pool must be
// destroyed at shutdown.

#include "ShmemLateLinkTypeSupportImpl.h"

#include <dds/DCPS/BuiltInTopicUtils.h>
#include <dds/DCPS/Marked_Default_Qos.h>
#include <dds/DCPS/Service_Participant.h>
#include <dds/DCPS/TimeTypes.h>
#include <dds/DCPS/WaitSet.h>
#include <dds/DCPS/transport/framework/TransportRegistry.h>
#include <dds/DCPS/transport/shmem/ShmemAllocator.h>
#include <dds/DCPS/transport/shmem/ShmemInst.h>
#include <dds/DdsDcpsCoreTypeSupportImpl.h>

#include <dds/DCPS/StaticIncludes.h>
#if OPENDDS_DO_MANUAL_STATIC_INCLUDES
#  include <dds/DCPS/RTPS/RtpsDiscovery.h>
#  include <dds/DCPS/transport/rtps_udp/RtpsUdp.h>
#  include <dds/DCPS/transport/shmem/Shmem.h>
#endif

#include <ace/ACE.h>
#include <ace/Log_Msg.h>
#include <ace/OS_NS_sys_shm.h>

namespace {

using OpenDDS::DCPS::MonotonicTimePoint;
using OpenDDS::DCPS::TimeDuration;

const DDS::DomainId_t domain = 42;

DDS::DomainParticipant_var make_participant(const DDS::DomainParticipantFactory_var& dpf,
                                            const char* config)
{
  DDS::DomainParticipant_var dp =
    dpf->create_participant(domain, PARTICIPANT_QOS_DEFAULT, 0, OpenDDS::DCPS::DEFAULT_STATUS_MASK);
  if (dp) {
    TheTransportRegistry->bind_config(config, dp);
    ShmemLateLink::MessageTypeSupport_var ts = new ShmemLateLink::MessageTypeSupportImpl;
    if (ts->register_type(dp, "") != DDS::RETCODE_OK) {
      dpf->delete_participant(dp);
      return 0;
    }
  }
  return dp;
}

DDS::Topic_var make_topic(const DDS::DomainParticipant_var& dp, const char* name)
{
  ShmemLateLink::MessageTypeSupport_var ts = new ShmemLateLink::MessageTypeSupportImpl;
  CORBA::String_var type_name = ts->get_type_name();
  return dp->create_topic(name, type_name, TOPIC_QOS_DEFAULT, 0, OpenDDS::DCPS::DEFAULT_STATUS_MASK);
}

DDS::DataWriter_var make_writer(const DDS::DomainParticipant_var& dp, const char* topic)
{
  DDS::Publisher_var pub = dp->create_publisher(PUBLISHER_QOS_DEFAULT, 0, OpenDDS::DCPS::DEFAULT_STATUS_MASK);
  DDS::Topic_var t = make_topic(dp, topic);
  return pub->create_datawriter(t, DATAWRITER_QOS_DEFAULT, 0, OpenDDS::DCPS::DEFAULT_STATUS_MASK);
}

DDS::DataReader_var make_reader(const DDS::DomainParticipant_var& dp, const char* topic)
{
  DDS::Subscriber_var sub = dp->create_subscriber(SUBSCRIBER_QOS_DEFAULT, 0, OpenDDS::DCPS::DEFAULT_STATUS_MASK);
  DDS::Topic_var t = make_topic(dp, topic);
  return sub->create_datareader(t, DATAREADER_QOS_DEFAULT, 0, OpenDDS::DCPS::DEFAULT_STATUS_MASK);
}

struct ParticipantCleanup {
  ParticipantCleanup(const DDS::DomainParticipantFactory_var& dpf, const DDS::DomainParticipant_var& dp)
    : dpf_(dpf), dp_(dp) {}
  ~ParticipantCleanup()
  {
    if (dp_) {
      dp_->delete_contained_entities();
      dpf_->delete_participant(dp_);
    }
  }
  DDS::DomainParticipantFactory_var dpf_;
  DDS::DomainParticipant_var dp_;
};

DDS::StatusMask matched_status(const DDS::DataWriter_var&) { return DDS::PUBLICATION_MATCHED_STATUS; }
DDS::StatusMask matched_status(const DDS::DataReader_var&) { return DDS::SUBSCRIPTION_MATCHED_STATUS; }

CORBA::Long matched_count(const DDS::DataWriter_var& writer)
{
  DDS::PublicationMatchedStatus status = {0, 0, 0, 0, 0};
  return writer->get_publication_matched_status(status) == DDS::RETCODE_OK ? status.current_count : -1;
}

CORBA::Long matched_count(const DDS::DataReader_var& reader)
{
  DDS::SubscriptionMatchedStatus status = {0, 0, 0, 0, 0};
  return reader->get_subscription_matched_status(status) == DDS::RETCODE_OK ? status.current_count : -1;
}

template <typename Endpoint>
bool wait_for_match(const Endpoint& endpoint, int seconds)
{
  DDS::StatusCondition_var cond = endpoint->get_statuscondition();
  cond->set_enabled_statuses(matched_status(endpoint));
  DDS::WaitSet_var ws = new DDS::WaitSet;
  ws->attach_condition(cond);
  const MonotonicTimePoint deadline = MonotonicTimePoint::now() + TimeDuration(seconds);
  CORBA::Long count;
  while ((count = matched_count(endpoint)) == 0) {
    const MonotonicTimePoint now = MonotonicTimePoint::now();
    DDS::ConditionSeq active;
    if (now >= deadline || ws->wait(active, (deadline - now).to_dds_duration()) != DDS::RETCODE_OK) {
      break;
    }
  }
  ws->detach_condition(cond);
  return count > 0;
}

bool wait_for_data(const DDS::DataReader_var& reader, int seconds)
{
  DDS::ReadCondition_var rc =
    reader->create_readcondition(DDS::ANY_SAMPLE_STATE, DDS::ANY_VIEW_STATE, DDS::ANY_INSTANCE_STATE);
  DDS::WaitSet_var ws = new DDS::WaitSet;
  ws->attach_condition(rc);
  DDS::ConditionSeq active;
  const DDS::Duration_t timeout = {seconds, 0};
  const DDS::ReturnCode_t ret = ws->wait(active, timeout);
  ws->detach_condition(rc);
  reader->delete_readcondition(rc);
  return ret == DDS::RETCODE_OK;
}

int run(const DDS::DomainParticipantFactory_var& dpf)
{
  DDS::DomainParticipant_var early = make_participant(dpf, "early");
  DDS::DomainParticipant_var late = make_participant(dpf, "late");
  ParticipantCleanup early_cleanup(dpf, early), late_cleanup(dpf, late);
  if (!early || !late) {
    ACE_ERROR_RETURN((LM_ERROR, "(%P|%t) ERROR: create_participant failed\n"), 1);
  }

  DDS::DataWriter_var early_writer = make_writer(early, "EarlyToLate");
  DDS::DataReader_var early_reader = make_reader(early, "LateToEarly");
  DDS::DataReader_var churn_reader = make_reader(early, "Churn");
  if (!early_writer || !early_reader || !churn_reader) {
    ACE_ERROR_RETURN((LM_ERROR, "(%P|%t) ERROR: creating early endpoints failed\n"), 1);
  }

  // Sedp matches late's new endpoints only after early acks their announcement,
  // so early's reader signals its handshake to late before late has a link to read it.
  // If that ordering changes, this test passes without exercising the bug.
  DDS::Subscriber_var bit_sub = late->get_builtin_subscriber();
  DDS::DataReader_var pub_bit = bit_sub->lookup_datareader(OpenDDS::DCPS::BUILT_IN_PUBLICATION_TOPIC);
  if (!pub_bit || !wait_for_data(pub_bit, 30)) {
    ACE_ERROR_RETURN((LM_ERROR, "(%P|%t) ERROR: late did not discover early's writer\n"), 1);
  }

  DDS::DataReader_var late_reader = make_reader(late, "EarlyToLate");
  DDS::DataWriter_var late_writer = make_writer(late, "LateToEarly");
  if (!late_reader || !late_writer) {
    ACE_ERROR_RETURN((LM_ERROR, "(%P|%t) ERROR: creating late endpoints failed\n"), 1);
  }

  if (!wait_for_match(early_writer, 10)) {
    ACE_ERROR_RETURN((LM_ERROR, "(%P|%t) ERROR: early's writer did not match\n"), 1);
  }

  ShmemLateLink::MessageDataWriter_var mdw = ShmemLateLink::MessageDataWriter::_narrow(early_writer);
  ShmemLateLink::Message msg;
  msg.id = 1;
  if (mdw->write(msg, DDS::HANDLE_NIL) != DDS::RETCODE_OK) {
    ACE_ERROR_RETURN((LM_ERROR, "(%P|%t) ERROR: write failed\n"), 1);
  }

  if (!wait_for_data(late_reader, 10)) {
    ACE_ERROR_RETURN((LM_ERROR, "(%P|%t) ERROR: late's reader did not receive the sample\n"), 1);
  }

  ACE_DEBUG((LM_INFO, "(%P|%t) late's reader received the sample\n"));

  // Churn: a writer whose start is still pending must start even if the link
  // that saw the reader's association message is released in the meantime.
  // Relies on the same Sedp ordering as above for the reader's message to come first.
  DDS::Subscriber_var late_sub = late_reader->get_subscriber();
  late_sub->delete_datareader(late_reader);
  DDS::DataWriter_var churn_writer = make_writer(late, "Churn");
  if (!churn_writer || !wait_for_match(churn_reader, 10)) {
    ACE_ERROR_RETURN((LM_ERROR, "(%P|%t) ERROR: churn reader did not match\n"), 1);
  }
  DDS::Publisher_var late_pub = late_writer->get_publisher();
  late_pub->delete_datawriter(late_writer);
  if (!wait_for_match(churn_writer, 10)) {
    ACE_ERROR_RETURN((LM_ERROR, "(%P|%t) ERROR: churn writer did not match after its link was released\n"), 1);
  }
  return 0;
}

std::string pool_name(const char* inst)
{
  OpenDDS::DCPS::ShmemInst_rch shmem =
    OpenDDS::DCPS::dynamic_rchandle_cast<OpenDDS::DCPS::ShmemInst>(TheTransportRegistry->get_inst(inst));
  return shmem ? shmem->poolname() : "";
}

int check_pool_removed(const std::string& name)
{
  if (name.empty()) {
    ACE_ERROR_RETURN((LM_ERROR, "(%P|%t) ERROR: shmem transport instance not found\n"), 1);
  }
#ifdef OPENDDS_SHMEM_UNIX
  // ACE_Shared_Memory_Pool keys a non-numeric pool name by its crc32. A segment
  // leaked by an earlier crashed process with the same pid also fails this.
  if (ACE_OS::shmget(static_cast<key_t>(ACE::crc32(name.c_str())), 0, 0) != -1) {
    ACE_ERROR_RETURN((LM_ERROR, "(%P|%t) ERROR: shared memory segment for %C was not removed\n",
                      name.c_str()), 1);
  }
#else
  ACE_UNUSED_ARG(name);
#endif
  return 0;
}

}

int ACE_TMAIN(int argc, ACE_TCHAR* argv[])
{
  DDS::DomainParticipantFactory_var dpf = TheParticipantFactoryWithArgs(argc, argv);
  const std::string early_pool = pool_name("shmem_early"), late_pool = pool_name("shmem_late");
  int status = run(dpf);
  TheServiceParticipant->shutdown();
  status |= check_pool_removed(early_pool) | check_pool_removed(late_pool);
  return status;
}
