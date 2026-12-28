/*
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#include <dds/rtpsrelaylib/RelayTypeSupportImpl.h>

#include <dds/DCPS/RTPS/RtpsDiscovery.h>

#include <dds/DCPS/DCPS_Utils.h>
#include <dds/DCPS/GuardCondition.h>
#include <dds/DCPS/JsonValueWriter.h>
#include <dds/DCPS/Marked_Default_Qos.h>
#include <dds/DCPS/WaitSet.h>

#ifdef ACE_AS_STATIC_LIBS
#  include <dds/DCPS/transport/rtps_udp/RtpsUdp.h>
#  include <dds/DCPS/security/BuiltInPlugins.h>
#endif

#include <ace/Arg_Shifter.h>
#include <ace/Argv_Type_Converter.h>
#include <ace/Event_Handler.h>
#include <ace/Sig_Handler.h>

#include <cstdlib>
#include <string>
#include <unordered_set>

using namespace RtpsRelay;

bool keep_running{false}, show_all{false};
static constexpr char prefix[]{"RTPS_RELAY_"};

void filter(RelayConfig& config)
{
  if (show_all) {
    return;
  }
  for (auto iter{config.config().begin()}; iter != config.config().end();) {
    if (iter->first.substr(0, sizeof(prefix) - 1) == prefix) {
      ++iter;
    } else {
      config.config().erase(iter++);
    }
  }
}

struct ShutdownHandler : ACE_Event_Handler {
  explicit ShutdownHandler(const DDS::GuardCondition_var& guard)
    : guard_{guard}
  {
    signals_.register_handler(SIGTERM, this);
    signals_.register_handler(SIGINT, this);
  }

  int handle_signal(int, siginfo_t*, ucontext_t*) override
  {
    guard_->set_trigger_value(true);
    return 0;
  }

  ACE_Sig_Handler signals_;
  const DDS::GuardCondition_var guard_;
};

int write_if_ready(const RelayConfig& config,
                   RelayConfigDataWriter_var& relay_config_data_writer,
                   const DDS::WaitSet_var& waiter,
                   bool& write_pending)
{
  DDS::PublicationMatchedStatus matches{};
  if (relay_config_data_writer->get_publication_matched_status(matches) != ::DDS::RETCODE_OK) {
    ACE_ERROR((LM_ERROR, "ERROR: get_publication_matched_status failed\n"));
    return EXIT_FAILURE;
  }
  if (matches.current_count) {
    if (relay_config_data_writer->write(config, DDS::HANDLE_NIL) != ::DDS::RETCODE_OK) {
      ACE_ERROR((LM_ERROR, "ERROR: write failed\n"));
      return EXIT_FAILURE;
    }
    constexpr DDS::Duration_t timeout{DDS::DURATION_INFINITE_SEC, DDS::DURATION_INFINITE_NSEC};
    if (relay_config_data_writer->wait_for_acknowledgments(timeout) != ::DDS::RETCODE_OK) {
      ACE_ERROR((LM_ERROR, "ERROR: wait_for_acknowledgments failed\n"));
      return EXIT_FAILURE;
    }
    std::cerr << "Sent control" << std::endl;
    if (!keep_running) {
      std::cerr << "Running until status contains requested changes" << std::endl;
    }
    DDS::StatusCondition_var status_cond{relay_config_data_writer->get_statuscondition()};
    DDS::ConditionSeq conditions;
    waiter->get_conditions(conditions);
    for (DDS::UInt32 i{0}; i < conditions.length(); ++i) {
      if (status_cond == conditions[i]) {
        waiter->detach_condition(status_cond);
      }
    }
    write_pending = false;
  }
  return EXIT_SUCCESS;
}

int write_denied_partitions_if_ready(const RelayDeniedPartitions& denied_partitions,
                                     const RelayDeniedPartitionsDataWriter_var& writer,
                                     int readers_count,
                                     const DDS::WaitSet_var& waiter,
                                     bool& deny_pending)
{
  DDS::PublicationMatchedStatus matches{};
  if (writer->get_publication_matched_status(matches) != DDS::RETCODE_OK) {
    ACE_ERROR((LM_ERROR, "ERROR: get_publication_matched_status on denied partitions writer failed\n"));
    return EXIT_FAILURE;
  }
  if (matches.current_count >= readers_count) {
    if (writer->write(denied_partitions, DDS::HANDLE_NIL) != DDS::RETCODE_OK) {
      ACE_ERROR((LM_ERROR, "ERROR: write denied partitions failed\n"));
      return EXIT_FAILURE;
    }
    constexpr DDS::Duration_t timeout{DDS::DURATION_INFINITE_SEC, DDS::DURATION_INFINITE_NSEC};
    if (writer->wait_for_acknowledgments(timeout) != DDS::RETCODE_OK) {
      ACE_ERROR((LM_ERROR, "ERROR: wait_for_acknowledgments on denied partitions writer failed\n"));
      return EXIT_FAILURE;
    }
    std::cerr << "Sent denied partitions to " << matches.current_count << " readers" << std::endl;
    DDS::StatusCondition_var status_cond{writer->get_statuscondition()};
    waiter->detach_condition(status_cond);
    deny_pending = false;
  }
  return EXIT_SUCCESS;
}

int read(const RelayConfigDataReader_var& reader, RelayConfig& config, bool& config_applied, bool& relay_lost)
{
  RelayConfig sample;
  DDS::SampleInfo info;
  DDS::ReturnCode_t ret;
  while ((ret = reader->take_next_sample(sample, info)) == DDS::RETCODE_OK) {
    if (info.valid_data) {
      filter(sample);
      std::cout << OpenDDS::DCPS::to_json(sample) << std::endl;
      if (sample.relay_id() == config.relay_id()) {
        for (auto it{config.config().begin()}; it != config.config().end();) {
          const auto sample_it{sample.config().find(it->first)};
          if (sample_it != sample.config().end() && sample_it->second == it->second) {
            config.config().erase(it++);
          } else {
            ++it;
          }
        }
        if (config.config().empty()) {
          config_applied = true;
        }
      }
    } else {
      if (info.instance_state != DDS::ALIVE_INSTANCE_STATE) {
        std::cerr << "Relay no longer available: " << sample.relay_id() << std::endl;
        if (sample.relay_id() == config.relay_id()) {
          relay_lost = true;
        }
      }
    }
  }

  if (ret != DDS::RETCODE_NO_DATA) {
    ACE_ERROR((LM_ERROR, "ERROR: read returned %C\n", OpenDDS::DCPS::retcode_to_string(ret)));
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}

int run(int argc, ACE_TCHAR* argv[])
{
  DDS::DomainParticipantFactory_var factory{TheParticipantFactoryWithArgs(argc, argv)};
  if (!factory) {
    ACE_ERROR((LM_ERROR, "ERROR: Failed to get participant factory\n"));
    return EXIT_FAILURE;
  }

  DDS::DomainId_t domain{0};
  RelayConfig config;
  std::unordered_set<std::string> denied_partitions;
  int denied_partitions_readers_count{1};

  ACE_Argv_Type_Converter atc{argc, argv};
  ACE_Arg_Shifter_T<char> args{atc.get_argc(), atc.get_ASCII_argv()};
  for (args.ignore_arg(); args.is_anything_left(); args.consume_arg()) {
    const char* arg{nullptr};
    if ((arg = args.get_the_parameter("-Domain"))) {
      domain = std::atoi(arg);
    } else if ((arg = args.get_the_parameter("-RelayId"))) {
      config.relay_id(arg);
    } else if ((arg = args.get_the_parameter("-Set"))) {
      const std::string arg_str{arg};
      const auto pos{arg_str.find_first_of('=')};
      if (pos && pos != std::string::npos) {
        const auto key{OpenDDS::DCPS::ConfigPair::canonicalize(arg_str.substr(0, pos))};
        config.config()[key] = arg_str.substr(pos + 1);
        if (key.substr(0, sizeof(prefix) - 1) != prefix) {
          show_all = true;
        }
      } else {
        throw std::runtime_error{"Argument to -Set must be NAME=Value: " + arg_str};
      }
    } else if ((arg = args.get_the_parameter("-Deny"))) {
      denied_partitions.insert(arg);
    } else if ((arg = args.get_the_parameter("-DeniedPartitionsReadersCount"))) {
      denied_partitions_readers_count = std::atoi(arg);
    } else if (args.cur_arg_strncasecmp("-ShowAll") == 0) {
      show_all = true;
    } else if (args.cur_arg_strncasecmp("-KeepRunning") == 0) {
      keep_running = true;
    } else {
      ACE_ERROR((LM_ERROR, "ERROR: Invalid argument: %C\n", args.get_current()));
      return EXIT_FAILURE;
    }
  }

  if (keep_running || config.relay_id().empty()) {
    std::cerr << "Running until Ctrl-C" << std::endl;
  }

  DDS::DomainParticipantQos participant_qos;
  factory->get_default_participant_qos(participant_qos);
  {
    const auto idx{participant_qos.property.value.length()};
    participant_qos.property.value.length(idx + 1);
    const DDS::Property_t p{OpenDDS::RTPS::RTPS_REFLECT_HEARTBEAT_COUNT, "true", false};
    participant_qos.property.value[idx] = p;
  }
  DDS::DomainParticipant_var participant{factory->create_participant(domain, participant_qos, nullptr, 0)};
  if (!participant) {
    ACE_ERROR((LM_ERROR, "ERROR: Failed to create relay participant\n"));
    return EXIT_FAILURE;
  }

  RelayConfigTypeSupport_var relay_config_ts{new RelayConfigTypeSupportImpl};
  if (relay_config_ts->register_type(participant, "") != DDS::RETCODE_OK) {
    ACE_ERROR((LM_ERROR, "ERROR: failed to register RelayConfig type\n"));
    return EXIT_FAILURE;
  }
  CORBA::String_var relay_config_type_name{relay_config_ts->get_type_name()};

  DDS::PublisherQos publisher_qos;
  participant->get_default_publisher_qos(publisher_qos);
  publisher_qos.partition.name.length(1);
  publisher_qos.partition.name[0] = config.relay_id().empty() ? "*" : config.relay_id().c_str();
  DDS::SubscriberQos subscriber_qos;
  participant->get_default_subscriber_qos(subscriber_qos);
  subscriber_qos.partition.name = publisher_qos.partition.name;

  DDS::WaitSet_var waiter = new DDS::WaitSet;

  bool write_pending{false};
  RelayConfigDataWriter_var relay_config_data_writer;
  if (!config.config().empty()) {
    if (config.relay_id().empty()) {
      ACE_ERROR((LM_ERROR, "ERROR: Attempting to change configuration without a -RelayId\n"));
      return EXIT_FAILURE;
    }

    DDS::Publisher_var publisher{participant->create_publisher(publisher_qos, nullptr, 0)};
    if (!publisher) {
      ACE_ERROR((LM_ERROR, "ERROR: failed to create publisher for %C\n", RELAY_CONFIG_CONTROL_TOPIC_NAME.c_str()));
      return EXIT_FAILURE;
    }

    DDS::Topic_var relay_config_control_topic{
      participant->create_topic(RELAY_CONFIG_CONTROL_TOPIC_NAME.c_str(), relay_config_type_name,
                                TOPIC_QOS_DEFAULT, nullptr, 0)};
    if (!relay_config_control_topic) {
      ACE_ERROR((LM_ERROR, "ERROR: failed to create %C\n", RELAY_CONFIG_CONTROL_TOPIC_NAME.c_str()));
      return EXIT_FAILURE;
    }

    DDS::DataWriter_var dw{publisher->create_datawriter(relay_config_control_topic, DATAWRITER_QOS_DEFAULT, nullptr, 0)};
    if (!dw) {
      ACE_ERROR((LM_ERROR, "ERROR: failed to create %C data writer\n", RELAY_CONFIG_CONTROL_TOPIC_NAME.c_str()));
      return EXIT_FAILURE;
    }
    relay_config_data_writer = RelayConfigDataWriter::_narrow(dw);
    if (!relay_config_data_writer) {
      ACE_ERROR((LM_ERROR, "ERROR: failed to narrow %C data writer\n", RELAY_CONFIG_CONTROL_TOPIC_NAME.c_str()));
      return EXIT_FAILURE;
    }

    DDS::StatusCondition_var cond = relay_config_data_writer->get_statuscondition();
    cond->set_enabled_statuses(DDS::PUBLICATION_MATCHED_STATUS);
    waiter->attach_condition(cond);
    write_pending = true;
  }

  bool deny_pending{false};
  RelayDeniedPartitions rdp{};
  RelayDeniedPartitionsDataWriter_var relay_denied_partitions_data_writer;
  if (!denied_partitions.empty()) {
    RelayDeniedPartitionsTypeSupport_var relay_denied_partitions_ts{new RelayDeniedPartitionsTypeSupportImpl};
    if (relay_denied_partitions_ts->register_type(participant, "") != DDS::RETCODE_OK) {
      ACE_ERROR((LM_ERROR, "ERROR: failed to register RelayDeniedPartitions type\n"));
      return EXIT_FAILURE;
    }
    CORBA::String_var relay_denied_partitions_type_name{relay_denied_partitions_ts->get_type_name()};

    DDS::Topic_var relay_denied_partitions_topic{
      participant->create_topic(RELAY_DENIED_PARTITIONS_TOPIC_NAME.c_str(), relay_denied_partitions_type_name,
                                TOPIC_QOS_DEFAULT, nullptr, 0)};
    if (!relay_denied_partitions_topic) {
      ACE_ERROR((LM_ERROR, "ERROR: failed to create %C\n", RELAY_DENIED_PARTITIONS_TOPIC_NAME.c_str()));
      return EXIT_FAILURE;
    }

    DDS::Publisher_var denied_partitions_pub{participant->create_publisher(PUBLISHER_QOS_DEFAULT, nullptr, 0)};
    if (!denied_partitions_pub) {
      ACE_ERROR((LM_ERROR, "ERROR: failed to create publisher for %C\n", RELAY_DENIED_PARTITIONS_TOPIC_NAME.c_str()));
      return EXIT_FAILURE;
    }

    DDS::DataWriterQos denied_partitions_qos;
    denied_partitions_pub->get_default_datawriter_qos(denied_partitions_qos);
    denied_partitions_qos.history.kind = DDS::KEEP_ALL_HISTORY_QOS;

    DDS::DataWriter_var dw{denied_partitions_pub->create_datawriter(relay_denied_partitions_topic, denied_partitions_qos, nullptr, 0)};
    if (!dw) {
      ACE_ERROR((LM_ERROR, "ERROR: failed to create %C data writer\n", RELAY_DENIED_PARTITIONS_TOPIC_NAME.c_str()));
      return EXIT_FAILURE;
    }
    relay_denied_partitions_data_writer = RelayDeniedPartitionsDataWriter::_narrow(dw);
    if (!relay_denied_partitions_data_writer) {
      ACE_ERROR((LM_ERROR, "ERROR: failed to narrow %C data writer\n", RELAY_DENIED_PARTITIONS_TOPIC_NAME.c_str()));
      return EXIT_FAILURE;
    }

    // Attached to the waiter only after the config changes have been applied.
    DDS::StatusCondition_var cond = relay_denied_partitions_data_writer->get_statuscondition();
    cond->set_enabled_statuses(DDS::PUBLICATION_MATCHED_STATUS);

    rdp.partitions().insert(rdp.partitions().begin(), denied_partitions.begin(), denied_partitions.end());
    rdp.add_or_remove() = Action::ACTION_ADD;
    deny_pending = true;
  }

  DDS::Subscriber_var subscriber{participant->create_subscriber(subscriber_qos, nullptr, 0)};
  if (!subscriber) {
    ACE_ERROR((LM_ERROR, "ERROR: failed to create subscriber\n"));
    return EXIT_FAILURE;
  }

  DDS::Topic_var relay_config_status_topic{
    participant->create_topic(RELAY_CONFIG_STATUS_TOPIC_NAME.c_str(), relay_config_type_name,
                              TOPIC_QOS_DEFAULT, nullptr, 0)};
  if (!relay_config_status_topic) {
    ACE_ERROR((LM_ERROR, "ERROR: failed to create %C\n", RELAY_CONFIG_STATUS_TOPIC_NAME.c_str()));
    return EXIT_FAILURE;
  }

  DDS::DataReaderQos reader_qos;
  subscriber->get_default_datareader_qos(reader_qos);
  reader_qos.reliability.kind = DDS::RELIABLE_RELIABILITY_QOS;
  reader_qos.durability.kind = DDS::TRANSIENT_LOCAL_DURABILITY_QOS;

  DDS::DataReader_var dr{subscriber->create_datareader(relay_config_status_topic, reader_qos, nullptr, 0)};
  if (!dr) {
    ACE_ERROR((LM_ERROR, "ERROR: failed to create %C data reader\n", RELAY_CONFIG_STATUS_TOPIC_NAME.c_str()));
    return EXIT_FAILURE;
  }
  RelayConfigDataReader_var relay_config_data_reader{RelayConfigDataReader::_narrow(dr)};
  if (!relay_config_data_reader) {
    ACE_ERROR((LM_ERROR, "ERROR: failed to narrow %C data reader\n", RELAY_CONFIG_STATUS_TOPIC_NAME.c_str()));
    return EXIT_FAILURE;
  }
  DDS::ReadCondition_var read_cond{
    dr->create_readcondition(DDS::NOT_READ_SAMPLE_STATE, DDS::ANY_VIEW_STATE, DDS::ANY_INSTANCE_STATE)};
  waiter->attach_condition(read_cond);

  DDS::GuardCondition_var shutdown_guard{new DDS::GuardCondition};
  ShutdownHandler handler{shutdown_guard};
  waiter->attach_condition(shutdown_guard);

  const bool run_until_shutdown{keep_running || config.relay_id().empty()};
  bool config_applied{false}, relay_lost{false}, deny_started{false};
  for (auto done{false}; !done;) {
    if (relay_config_data_writer && write_pending) {
      if (write_if_ready(config, relay_config_data_writer, waiter, write_pending) != EXIT_SUCCESS) {
        return EXIT_FAILURE;
      }
    }
    // Send the denied partitions only after the requested config changes have been applied.
    if (deny_pending && !write_pending && config.config().empty()) {
      if (!deny_started) {
        DDS::StatusCondition_var cond = relay_denied_partitions_data_writer->get_statuscondition();
        waiter->attach_condition(cond);
        deny_started = true;
      }
      if (write_denied_partitions_if_ready(rdp, relay_denied_partitions_data_writer, denied_partitions_readers_count,
                                           waiter, deny_pending) != EXIT_SUCCESS) {
        return EXIT_FAILURE;
      }
    }
    if (!run_until_shutdown) {
      if (relay_lost) {
        if (deny_pending) {
          ACE_ERROR((LM_ERROR, "ERROR: Relay %C no longer available, denied partitions were not sent\n",
                     config.relay_id().c_str()));
          return EXIT_FAILURE;
        }
        break;
      }
      if (config_applied && !deny_pending) {
        break;
      }
    }
    constexpr DDS::Duration_t timeout{DDS::DURATION_INFINITE_SEC, DDS::DURATION_INFINITE_NSEC};
    DDS::ConditionSeq active_conditions;
    if (waiter->wait(active_conditions, timeout) != DDS::RETCODE_OK) {
      ACE_ERROR((LM_ERROR, "ERROR: failed to wait()\n"));
      return EXIT_FAILURE;
    }
    for (DDS::UInt32 i{0}; i < active_conditions.length(); ++i) {
      if (read_cond == active_conditions[i]) {
        if (read(relay_config_data_reader, config, config_applied, relay_lost) != EXIT_SUCCESS) {
          return EXIT_FAILURE;
        }
      } else if (shutdown_guard == active_conditions[i]) {
        done = true;
        break;
      }
    }
  }

  DDS::ConditionSeq conditions;
  waiter->get_conditions(conditions);
  waiter->detach_conditions(conditions);

  participant->delete_contained_entities();
  factory->delete_participant(participant);
  participant = nullptr;
  factory = nullptr;
  TheServiceParticipant->shutdown();
  return EXIT_SUCCESS;
}

int ACE_TMAIN(int argc, ACE_TCHAR* argv[])
{
  try {
    return run(argc, argv);
  } catch (const CORBA::Exception& e) { // IDL-to-C++ classic sequences
    e._tao_print_exception("RtpsRelayControl.cpp run():", stderr);
  } catch (const std::exception& e) {
    ACE_ERROR((LM_ERROR, "ERROR: exception thrown from run(): %C\n", e.what()));
  } catch (...) {
    ACE_ERROR((LM_ERROR, "ERROR: unknown exception thrown from run()\n"));
  }
  return EXIT_FAILURE;
}
