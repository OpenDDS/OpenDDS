#include "OptionalFilterTypeSupportImpl.h"

#include <dds/DCPS/Marked_Default_Qos.h>
#include <dds/DCPS/Service_Participant.h>
#include <dds/DCPS/StaticIncludes.h>
#include <dds/DCPS/XTypes/DynamicDataFactory.h>
#include <dds/DCPS/XTypes/DynamicTypeSupport.h>
#include <dds/DCPS/transport/framework/TransportRegistry.h>
#include <dds/DdsDcpsSubscriptionExtC.h>
#ifdef ACE_AS_STATIC_LIBS
#  include <dds/DCPS/RTPS/RtpsDiscovery.h>
#  include <dds/DCPS/transport/rtps_udp/RtpsUdp.h>
#  include <dds/DCPS/transport/tcp/Tcp.h>
#endif

#include <ace/OS_NS_unistd.h>

#include <cstdint>
#include <iostream>
#include <set>
#include <string>
#include <vector>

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

Ids read_ids(DDS::DynamicDataReader* reader, DDS::ReadCondition* condition = 0)
{
  DDS::DynamicDataSeq data;
  DDS::SampleInfoSeq info;
  const DDS::ReturnCode_t rc = condition
    ? reader->read_w_condition(data, info, DDS::LENGTH_UNLIMITED, condition)
    : reader->read(data, info, DDS::LENGTH_UNLIMITED,
                   DDS::ANY_SAMPLE_STATE, DDS::ANY_VIEW_STATE, DDS::ANY_INSTANCE_STATE);
  Ids ids;
  if (rc == DDS::RETCODE_OK) {
    for (unsigned i = 0; i < data.length(); ++i) {
      if (info[i].valid_data) {
        DDS::Int32 id = 0;
        data[i]->get_int32_value(id, data[i]->get_member_id_by_name("id"));
        ids.insert(id);
      }
    }
  }
  return ids;
}

// Wait for reader to have expected, then check it doesn't get more.
template <typename ReaderVar>
bool check(const char* name, const ReaderVar& reader, const Ids& expected)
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

bool wait_match(DDS::DataWriter* writer, int count)
{
  DDS::PublicationMatchedStatus matched = {0, 0, 0, 0, 0};
  for (int i = 0; i < 300 && matched.current_count < count; ++i) {
    ACE_OS::sleep(ACE_Time_Value(0, 100000));
    writer->get_publication_matched_status(matched);
  }
  if (matched.current_count < count) {
    std::cerr << "ERROR: writer matched " << matched.current_count << " readers, expected " << count << std::endl;
    return false;
  }
  return true;
}

#ifndef OPENDDS_NO_QUERY_CONDITION
template <typename ReaderVar>
bool check_query(const ReaderVar& reader, const char* expression, const Ids& expected)
{
  DDS::QueryCondition_var qc = reader->create_querycondition(DDS::ANY_SAMPLE_STATE,
    DDS::ANY_VIEW_STATE, DDS::ANY_INSTANCE_STATE, expression, DDS::StringSeq());
  if (!qc) {
    std::cerr << "ERROR: failed to create query condition \"" << expression << '"' << std::endl;
    return false;
  }
  const Ids ids = read_ids(reader, qc);
  reader->delete_readcondition(qc);
  if (ids != expected) {
    std::cerr << "ERROR: query condition \"" << expression << "\" has " << to_string(ids)
              << ", expected " << to_string(expected) << std::endl;
    return false;
  }
  return true;
}
#endif

// Set the id of msg and write it
bool write_dynamic(DDS::DynamicDataWriter* writer, DDS::DynamicData* msg, int32_t id)
{
  if (!msg
      || msg->set_int32_value(msg->get_member_id_by_name("id"), id) != DDS::RETCODE_OK
      || writer->write(msg, DDS::HANDLE_NIL) != DDS::RETCODE_OK) {
    std::cerr << "ERROR: write of DynamicData " << id << " failed" << std::endl;
    return false;
  }
  return true;
}

DDS::Topic_ptr create_dynamic_topic(DDS::DomainParticipant* participant, DDS::DynamicType* type)
{
  DDS::DynamicTypeSupport_var ts = new DDS::DynamicTypeSupport(type);
  if (ts->register_type(participant, "DynamicMsg") != DDS::RETCODE_OK) {
    return 0;
  }
  DDS::TopicQos qos;
  participant->get_default_topic_qos(qos);
  qos.durability.kind = DDS::TRANSIENT_LOCAL_DURABILITY_QOS;
  qos.reliability.kind = DDS::RELIABLE_RELIABILITY_QOS;
  qos.history.kind = DDS::KEEP_ALL_HISTORY_QOS;
  return participant->create_topic("DynamicOptionalFilter", "DynamicMsg", qos, 0,
    OpenDDS::DCPS::DEFAULT_STATUS_MASK);
}

// Write DynamicData for live readers, then create more readers, which get the stored
// samples. They are in another participant, so if the writer gets the filters of the
// late readers, it evaluates them on its serialized samples.
bool check_dynamic(DDS::DomainParticipant* pub_participant, DDS::DomainParticipant* sub_participant,
                   DDS::DynamicType* type)
{
  DDS::Topic_var pub_topic = create_dynamic_topic(pub_participant, type);
  DDS::Topic_var sub_topic = create_dynamic_topic(sub_participant, type);
  DDS::Publisher_var pub = pub_participant->create_publisher(PUBLISHER_QOS_DEFAULT, 0,
    OpenDDS::DCPS::DEFAULT_STATUS_MASK);
  DDS::Subscriber_var sub = sub_participant->create_subscriber(SUBSCRIBER_QOS_DEFAULT, 0,
    OpenDDS::DCPS::DEFAULT_STATUS_MASK);
  if (!pub_topic || !sub_topic || !pub || !sub) {
    std::cerr << "ERROR: failed to create entities for DynamicData" << std::endl;
    return false;
  }
  DDS::DataWriter_var dw = pub->create_datawriter(pub_topic, DATAWRITER_QOS_USE_TOPIC_QOS, 0,
    OpenDDS::DCPS::DEFAULT_STATUS_MASK);
  DDS::DynamicDataWriter_var writer = DDS::DynamicDataWriter::_narrow(dw);
  if (!writer) {
    std::cerr << "ERROR: failed to create DynamicDataWriter" << std::endl;
    return false;
  }

  DDS::ContentFilteredTopic_var live_cft = sub_participant->create_contentfilteredtopic(
    "live", sub_topic, "a = 0", DDS::StringSeq());
  DDS::DataReader_var live_cft_dr = sub->create_datareader(live_cft, DATAREADER_QOS_USE_TOPIC_QOS, 0,
    OpenDDS::DCPS::DEFAULT_STATUS_MASK);
  DDS::DynamicDataReader_var live_cft_reader = DDS::DynamicDataReader::_narrow(live_cft_dr);
  OpenDDS::DCPS::DataReaderEx_var live_cft_ex = OpenDDS::DCPS::DataReaderEx::_narrow(live_cft_dr);
  if (!live_cft_reader || !live_cft_ex) {
    std::cerr << "ERROR: failed to create live DynamicDataReader" << std::endl;
    return false;
  }
  live_cft_ex->statistics_enabled(true);
  if (!wait_match(writer, 1)) {
    return false;
  }

  // Sample 1 has s without x, sample 2 doesn't have a or s
  for (int32_t id = 1; id <= 3; ++id) {
    DDS::DynamicData_var msg = DDS::DynamicDataFactory::get_instance()->create_data(type);
    if (msg && id != 2) {
      const DDS::MemberId s_id = msg->get_member_id_by_name("s");
      DDS::DynamicTypeMember_var s_member;
      DDS::MemberDescriptor_var s_desc;
      if (type->get_member(s_member, s_id) != DDS::RETCODE_OK
          || s_member->get_descriptor(s_desc) != DDS::RETCODE_OK) {
        std::cerr << "ERROR: failed to get the type of s" << std::endl;
        return false;
      }
      DDS::DynamicData_var s = DDS::DynamicDataFactory::get_instance()->create_data(s_desc->type());
      if ((id == 3 && s->set_int32_value(s->get_member_id_by_name("x"), 0) != DDS::RETCODE_OK)
          || msg->set_complex_value(s_id, s) != DDS::RETCODE_OK
          || msg->set_int32_value(msg->get_member_id_by_name("a"), id == 3 ? 0 : 3) != DDS::RETCODE_OK) {
        std::cerr << "ERROR: failed to set DynamicData " << id << std::endl;
        return false;
      }
    }
    if (!write_dynamic(writer, msg, id)) {
      return false;
    }
  }

  bool ok = check("live content-filtered reader", live_cft_reader, {3});
  // The statistics also count the samples that the reader filtered out itself
  OpenDDS::DCPS::LatencyStatisticsSeq stats;
  live_cft_ex->get_latency_stats(stats);
  const unsigned received = stats.length() == 1 ? stats[0].n : 0;
  const unsigned expected_received = TheServiceParticipant->publisher_content_filter() ? 1 : 3;
  if (received != expected_received) {
    std::cerr << "ERROR: live content-filtered reader received " << received << " samples, expected "
              << expected_received << std::endl;
    ok = false;
  }

#ifndef OPENDDS_NO_QUERY_CONDITION
  DDS::DataReader_var dr = sub->create_datareader(sub_topic, DATAREADER_QOS_USE_TOPIC_QOS, 0,
    OpenDDS::DCPS::DEFAULT_STATUS_MASK);
  DDS::DynamicDataReader_var reader = DDS::DynamicDataReader::_narrow(dr);
  if (!reader) {
    std::cerr << "ERROR: failed to create DynamicDataReader" << std::endl;
    return false;
  }
  ok = check("DynamicData reader", reader, {1, 2, 3}) && ok;
  ok = check_query(reader, "s.x = 0", {3}) && ok;
  ok = check_query(reader, "NOT (s.x = 3)", {3}) && ok;
  ok = check_query(reader, "id = 1 OR s.x = 0", {1, 3}) && ok;
#endif

  const auto check_cft = [&](const char* expression, const Ids& expected) {
    DDS::ContentFilteredTopic_var cft = sub_participant->create_contentfilteredtopic(
      expression, sub_topic, expression, DDS::StringSeq());
    DDS::DataReader_var dr = sub->create_datareader(cft, DATAREADER_QOS_USE_TOPIC_QOS, 0,
      OpenDDS::DCPS::DEFAULT_STATUS_MASK);
    DDS::DynamicDataReader_var reader = DDS::DynamicDataReader::_narrow(dr);
    if (!reader) {
      std::cerr << "ERROR: failed to create DynamicDataReader for " << expression << std::endl;
      ok = false;
      return;
    }
    ok = check(expression, reader, expected) && ok;
  };
  check_cft("a = 0", {3});
  check_cft("NOT (a = 3)", {3});
  check_cft("a = 3 OR id = 2", {1});
  check_cft("id = 2 OR a = 3", {1, 2});
  check_cft("id = 2 OR nope = 0", {2});
  return ok;
}

// The writer's type doesn't have b, so only the readers can evaluate a filter on
// it. This uses tcp because RTPS readers always filter for themselves.
bool check_unknown_field(DDS::DomainParticipant* pub_participant, DDS::DomainParticipant* sub_participant,
                         bool dynamic)
{
  const std::string name = std::string(dynamic ? "Dynamic" : "Generated") + "UnknownField";
  OptionalFilter::OldMsgTypeSupport_var pub_ts = new OptionalFilter::OldMsgTypeSupportImpl;
  DDS::DynamicType_var pub_type = pub_ts->get_type();
  DDS::TypeSupport_var dynamic_ts = new DDS::DynamicTypeSupport(pub_type);
  OptionalFilter::MsgTypeSupport_var sub_ts = new OptionalFilter::MsgTypeSupportImpl;
  if ((dynamic ? dynamic_ts->register_type(pub_participant, name.c_str())
               : pub_ts->register_type(pub_participant, name.c_str())) != DDS::RETCODE_OK
      || sub_ts->register_type(sub_participant, name.c_str()) != DDS::RETCODE_OK) {
    std::cerr << "ERROR: register_type failed for " << name << std::endl;
    return false;
  }

  DDS::TopicQos qos;
  pub_participant->get_default_topic_qos(qos);
  qos.reliability.kind = DDS::RELIABLE_RELIABILITY_QOS;
  qos.history.kind = DDS::KEEP_ALL_HISTORY_QOS;
  qos.durability.kind = DDS::TRANSIENT_LOCAL_DURABILITY_QOS;
  qos.representation.value.length(1);
  qos.representation.value[0] = DDS::XCDR2_DATA_REPRESENTATION;
  DDS::Topic_var pub_topic = pub_participant->create_topic(name.c_str(), name.c_str(), qos, 0,
    OpenDDS::DCPS::DEFAULT_STATUS_MASK);
  DDS::Topic_var sub_topic = sub_participant->create_topic(name.c_str(), name.c_str(), qos, 0,
    OpenDDS::DCPS::DEFAULT_STATUS_MASK);
  DDS::Publisher_var pub = pub_participant->create_publisher(PUBLISHER_QOS_DEFAULT, 0,
    OpenDDS::DCPS::DEFAULT_STATUS_MASK);
  DDS::Subscriber_var sub = sub_participant->create_subscriber(SUBSCRIBER_QOS_DEFAULT, 0,
    OpenDDS::DCPS::DEFAULT_STATUS_MASK);
  if (!pub_topic || !sub_topic || !pub || !sub) {
    std::cerr << "ERROR: failed to create entities for " << name << std::endl;
    return false;
  }
  TheTransportRegistry->bind_config("tcp", pub);
  TheTransportRegistry->bind_config("tcp", sub);

  std::vector<OptionalFilter::MsgDataReader_var> readers;
  const auto add_reader = [&](const char* filter, bool durable) {
    DDS::ContentFilteredTopic_var cft = sub_participant->create_contentfilteredtopic(
      (name + std::to_string(readers.size())).c_str(), sub_topic, filter, DDS::StringSeq());
    DDS::DataReaderQos dr_qos;
    sub->get_default_datareader_qos(dr_qos);
    sub->copy_from_topic_qos(dr_qos, qos);
    if (!durable) {
      dr_qos.durability.kind = DDS::VOLATILE_DURABILITY_QOS;
    }
    DDS::DataReader_var dr = sub->create_datareader(cft, dr_qos, 0, OpenDDS::DCPS::DEFAULT_STATUS_MASK);
    readers.push_back(OptionalFilter::MsgDataReader::_narrow(dr));
  };
  const auto check_reader = [&](unsigned i, const char* filter, const Ids& expected) {
    if (!readers[i]) {
      std::cerr << "ERROR: failed to create reader for " << name << ' ' << filter << std::endl;
      return false;
    }
    return check((name + ' ' + filter).c_str(), readers[i], expected);
  };

  DDS::DataWriter_var dw = pub->create_datawriter(pub_topic, DATAWRITER_QOS_USE_TOPIC_QOS, 0,
    OpenDDS::DCPS::DEFAULT_STATUS_MASK);
  if (!dw) {
    std::cerr << "ERROR: failed to create writer for " << name << std::endl;
    return false;
  }
  const auto write = [&](int32_t id) {
    if (dynamic) {
      DDS::DynamicDataWriter_var writer = DDS::DynamicDataWriter::_narrow(dw);
      DDS::DynamicData_var msg = DDS::DynamicDataFactory::get_instance()->create_data(pub_type);
      return write_dynamic(writer, msg, id);
    }
    OptionalFilter::OldMsgDataWriter_var writer = OptionalFilter::OldMsgDataWriter::_narrow(dw);
    OptionalFilter::OldMsg msg;
    msg.id(id);
    if (writer->write(msg, DDS::HANDLE_NIL) != DDS::RETCODE_OK) {
      std::cerr << "ERROR: write of OldMsg " << id << " failed" << std::endl;
      return false;
    }
    return true;
  };

  // The writer filters samples 1 and 2 for the only reader
  add_reader("id < 4", false);
  if (!wait_match(dw, 1) || !write(1) || !write(2)) {
    return false;
  }
  // Because of b, every reader has to filter samples 3 and 4
  add_reader("b = 0", false);
  add_reader("b = 5", false);
  if (!wait_match(dw, 3) || !write(3) || !write(4)) {
    return false;
  }
  // These get the stored samples
  add_reader("b = 0", true);
  add_reader("b = 5", true);
  add_reader("id > 1 AND b = 0", true);
  if (!wait_match(dw, 6)) {
    return false;
  }

  bool ok = check_reader(0, "live id < 4", {1, 2, 3});
  ok = check_reader(1, "live b = 0", {3, 4}) && ok;
  ok = check_reader(2, "live b = 5", {}) && ok;
  ok = check_reader(3, "late b = 0", {1, 2, 3, 4}) && ok;
  ok = check_reader(4, "late b = 5", {}) && ok;
  ok = check_reader(5, "late id > 1 AND b = 0", {2, 3, 4}) && ok;
  return ok;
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

    if (!wait_match(writer, 2)) {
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
    ok = check_query(reader, "a = 3", with_a3) && ok;
    // Evaluation stops at the absent a, unless OR's left side already matched
    ok = check_query(reader, "a = 3 OR b = 20", with_a3) && ok;
    ok = check_query(reader, "b = 20 OR a = 3", {1, 2, 4}) && ok;
    ok = check_query(reader, "NOT (a = 3)", {3}) && ok;

    // Sample 2 is checked before sample 3 matches
    DDS::QueryCondition_var qc5 = reader->create_querycondition(DDS::ANY_SAMPLE_STATE,
      DDS::ANY_VIEW_STATE, DDS::ANY_INSTANCE_STATE, "a = 5", DDS::StringSeq());
    if (!qc5->get_trigger_value()) {
      std::cerr << "ERROR: query condition for a = 5 isn't triggered" << std::endl;
      ok = false;
    }
    reader->delete_readcondition(qc5);
#endif

    // Participants can't share an RTPS transport
    DDS::DomainParticipant_var participant2 =
      dpf->create_participant(23, PARTICIPANT_QOS_DEFAULT, 0, OpenDDS::DCPS::DEFAULT_STATUS_MASK);
    DDS::DynamicType_var type = ts->get_type();
    if (!participant2 || !type) {
      std::cerr << "ERROR: failed to set up DynamicData" << std::endl;
      return 1;
    }
    TheTransportRegistry->bind_config("config2", participant2);
    ok = check_dynamic(participant, participant2, type) && ok;
    ok = check_unknown_field(participant, participant2, false) && ok;
    ok = check_unknown_field(participant, participant2, true) && ok;

    participant2->delete_contained_entities();
    dpf->delete_participant(participant2);
    participant->delete_contained_entities();
    dpf->delete_participant(participant);
    TheServiceParticipant->shutdown();
  } catch (const std::exception& e) {
    std::cerr << "ERROR: exception: " << e.what() << std::endl;
    return 1;
  }
  return ok ? 0 : 1;
}
