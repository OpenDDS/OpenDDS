#include "OptionalFilterTypeSupportImpl.h"

#include <dds/DCPS/Marked_Default_Qos.h>
#include <dds/DCPS/Service_Participant.h>
#include <dds/DCPS/StaticIncludes.h>
#ifdef ACE_AS_STATIC_LIBS
#  include <dds/DCPS/RTPS/RtpsDiscovery.h>
#  include <dds/DCPS/transport/rtps_udp/RtpsUdp.h>
#endif

#include <ace/OS_NS_unistd.h>

#include <cstdint>
#include <iostream>
#include <set>
#include <string>

namespace {

typedef std::set<int32_t> Ids;

std::string to_string(const Ids& ids)
{
  std::string s;
  for (const auto id : ids) {
    s += (s.empty() ? "" : ",") + std::to_string(id);
  }
  return "{" + s + "}";
}

Ids read_ids(OptionalFilter::MsgDataReader* reader, DDS::ReadCondition* condition = 0)
{
  OptionalFilter::MsgSeq data;
  DDS::SampleInfoSeq info;
  const DDS::ReturnCode_t rc = condition
    ? reader->read_w_condition(data, info, DDS::LENGTH_UNLIMITED, condition)
    : reader->read(data, info, DDS::LENGTH_UNLIMITED,
                   DDS::ANY_SAMPLE_STATE, DDS::ANY_VIEW_STATE, DDS::ANY_INSTANCE_STATE);
  Ids ids;
  if (rc == DDS::RETCODE_OK) {
    for (unsigned i = 0; i < data.length(); ++i) {
      if (info[i].valid_data) {
        ids.insert(data[i].id());
      }
    }
  }
  return ids;
}

// Wait for reader to have expected, then check it doesn't get more.
bool check(const char* name, OptionalFilter::MsgDataReader* reader, const Ids& expected)
{
  Ids ids;
  for (int i = 0; i < 100 && ids.size() < expected.size(); ++i) {
    ACE_OS::sleep(ACE_Time_Value(0, 100000));
    ids = read_ids(reader);
  }
  ACE_OS::sleep(1);
  ids = read_ids(reader);
  if (ids != expected) {
    std::cerr << "ERROR: " << name << " has " << to_string(ids) << ", expected " << to_string(expected) << std::endl;
    return false;
  }
  return true;
}

}

int ACE_TMAIN(int argc, ACE_TCHAR* argv[])
{
  bool ok = true;
  try {
    DDS::DomainParticipantFactory_var dpf = TheParticipantFactoryWithArgs(argc, argv);
    DDS::DomainParticipant_var participant =
      dpf->create_participant(23, PARTICIPANT_QOS_DEFAULT, 0, OpenDDS::DCPS::DEFAULT_STATUS_MASK);
    if (!participant) {
      std::cerr << "ERROR: create_participant failed" << std::endl;
      return 1;
    }

    OptionalFilter::MsgTypeSupport_var ts = new OptionalFilter::MsgTypeSupportImpl;
    if (ts->register_type(participant, "") != DDS::RETCODE_OK) {
      std::cerr << "ERROR: register_type failed" << std::endl;
      return 1;
    }
    CORBA::String_var type_name = ts->get_type_name();
    DDS::Topic_var topic = participant->create_topic("OptionalFilter", type_name,
      TOPIC_QOS_DEFAULT, 0, OpenDDS::DCPS::DEFAULT_STATUS_MASK);
    DDS::ContentFilteredTopic_var cft = participant->create_contentfilteredtopic(
      "OptionalFilterCft", topic, "a = 3", DDS::StringSeq());
    DDS::Publisher_var pub = participant->create_publisher(PUBLISHER_QOS_DEFAULT, 0,
      OpenDDS::DCPS::DEFAULT_STATUS_MASK);
    DDS::Subscriber_var sub = participant->create_subscriber(SUBSCRIBER_QOS_DEFAULT, 0,
      OpenDDS::DCPS::DEFAULT_STATUS_MASK);
    if (!topic || !cft || !pub || !sub) {
      std::cerr << "ERROR: failed to create entities" << std::endl;
      return 1;
    }

    DDS::DataReaderQos dr_qos;
    sub->get_default_datareader_qos(dr_qos);
    dr_qos.reliability.kind = DDS::RELIABLE_RELIABILITY_QOS;
    dr_qos.history.kind = DDS::KEEP_ALL_HISTORY_QOS;
    DDS::DataReader_var cft_dr = sub->create_datareader(cft, dr_qos, 0, OpenDDS::DCPS::DEFAULT_STATUS_MASK);
    DDS::DataReader_var dr = sub->create_datareader(topic, dr_qos, 0, OpenDDS::DCPS::DEFAULT_STATUS_MASK);
    DDS::DataWriter_var dw = pub->create_datawriter(topic, DATAWRITER_QOS_DEFAULT, 0,
      OpenDDS::DCPS::DEFAULT_STATUS_MASK);
    OptionalFilter::MsgDataReader_var cft_reader = OptionalFilter::MsgDataReader::_narrow(cft_dr);
    OptionalFilter::MsgDataReader_var reader = OptionalFilter::MsgDataReader::_narrow(dr);
    OptionalFilter::MsgDataWriter_var writer = OptionalFilter::MsgDataWriter::_narrow(dw);
    if (!cft_reader || !reader || !writer) {
      std::cerr << "ERROR: failed to create readers and writer" << std::endl;
      return 1;
    }

    DDS::PublicationMatchedStatus matched = {0, 0, 0, 0, 0};
    for (int i = 0; i < 300 && matched.current_count < 2; ++i) {
      ACE_OS::sleep(ACE_Time_Value(0, 100000));
      writer->get_publication_matched_status(matched);
    }
    if (matched.current_count < 2) {
      std::cerr << "ERROR: writer didn't match both readers" << std::endl;
      return 1;
    }

    // Sample 2 doesn't have a
    for (int32_t id = 1; id <= 4; ++id) {
      OptionalFilter::Msg msg;
      msg.id(id);
      msg.b(id * 10);
      if (id != 2) {
        msg.a(id == 3 ? 5 : 3);
      }
      if (writer->write(msg, DDS::HANDLE_NIL) != DDS::RETCODE_OK) {
        std::cerr << "ERROR: write of " << id << " failed" << std::endl;
        ok = false;
      }
    }

    Ids all;
    all.insert(1);
    all.insert(2);
    all.insert(3);
    all.insert(4);
    Ids with_a3;
    with_a3.insert(1);
    with_a3.insert(4);
    ok = check("reader", reader, all) && ok;
    ok = check("content-filtered reader", cft_reader, with_a3) && ok;

#ifndef OPENDDS_NO_QUERY_CONDITION
    const auto check_qc = [&](const char* expression, const Ids& expected) {
      DDS::QueryCondition_var qc = reader->create_querycondition(DDS::ANY_SAMPLE_STATE,
        DDS::ANY_VIEW_STATE, DDS::ANY_INSTANCE_STATE, expression, DDS::StringSeq());
      const Ids qc_ids = read_ids(reader, qc);
      if (qc_ids != expected) {
        std::cerr << "ERROR: query condition \"" << expression << "\" has " << to_string(qc_ids)
                  << ", expected " << to_string(expected) << std::endl;
        ok = false;
      }
      reader->delete_readcondition(qc);
    };
    check_qc("a = 3", with_a3);
    // Evaluation stops at the absent a, unless OR's left side already matched
    check_qc("a = 3 OR b = 20", with_a3);
    check_qc("b = 20 OR a = 3", {1, 2, 4});
    check_qc("NOT (a = 3)", {3});

    // Sample 2 is checked before sample 3 matches
    DDS::QueryCondition_var qc5 = reader->create_querycondition(DDS::ANY_SAMPLE_STATE,
      DDS::ANY_VIEW_STATE, DDS::ANY_INSTANCE_STATE, "a = 5", DDS::StringSeq());
    if (!qc5->get_trigger_value()) {
      std::cerr << "ERROR: query condition for a = 5 isn't triggered" << std::endl;
      ok = false;
    }
    reader->delete_readcondition(qc5);
#endif

    participant->delete_contained_entities();
    dpf->delete_participant(participant);
    TheServiceParticipant->shutdown();
  } catch (const std::exception& e) {
    std::cerr << "ERROR: exception: " << e.what() << std::endl;
    return 1;
  }
  return ok ? 0 : 1;
}
