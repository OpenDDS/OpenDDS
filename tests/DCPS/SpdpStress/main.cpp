// Races SPDP reception against participant churn and runtime config changes; meant for TSan.

#include <dds/DCPS/AtomicBool.h>
#include <dds/DCPS/BuiltInTopicUtils.h>
#include <dds/DCPS/DomainParticipantImpl.h>
#include <dds/DCPS/GuidConverter.h>
#include <dds/DCPS/GuidUtils.h>
#include <dds/DCPS/Marked_Default_Qos.h>
#include <dds/DCPS/NetworkAddress.h>
#include <dds/DCPS/Service_Participant.h>
#include <dds/DCPS/TimeTypes.h>
#include <dds/DCPS/RTPS/RtpsDiscovery.h>

#include <dds/DdsDcpsCoreTypeSupportC.h>
#include <dds/OpenDDSConfigWrapper.h>

#include <ace/Arg_Shifter.h>
#include <ace/OS_NS_stdlib.h>
#include <ace/OS_NS_unistd.h>
#include <ace/Task.h>

using namespace OpenDDS::DCPS;
using OpenDDS::RTPS::RtpsDiscovery;
using OpenDDS::RTPS::RtpsDiscovery_rch;
using OpenDDS::RTPS::RtpsDiscoveryConfig_rch;

namespace {
  const DDS::DomainId_t domain = 37;
  AtomicBool done(false);
}

class ChurnTask : public ACE_Task_Base {
public:
  explicit ChurnTask(DDS::DomainParticipantFactory_ptr dpf)
    : dpf_(DDS::DomainParticipantFactory::_duplicate(dpf))
    , iterations_(0)
    , failed_(false)
  {}

  int start(int threads)
  {
    return activate(THR_NEW_LWP | THR_JOINABLE, threads);
  }

  size_t iterations() const
  {
    ACE_Guard<ACE_Thread_Mutex> g(mutex_);
    return iterations_;
  }

  bool failed() const
  {
    ACE_Guard<ACE_Thread_Mutex> g(mutex_);
    return failed_;
  }

private:
  int svc()
  {
    size_t local_iterations = 0;
    while (!done) {
      DDS::DomainParticipant_var dp =
        dpf_->create_participant(domain, PARTICIPANT_QOS_DEFAULT, 0, DEFAULT_STATUS_MASK);
      if (!dp) {
        ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: ChurnTask::svc: create_participant failed\n"));
        set_failed();
        return -1;
      }

      // Vary the lifetime so deletion overlaps with SPDP arrival at different points.
      const int lifetime_factor = 1 + static_cast<int>(local_iterations % 8);
      ACE_OS::sleep(ACE_Time_Value(0, 25000 * lifetime_factor));

      dp->delete_contained_entities();
      if (dpf_->delete_participant(dp) != DDS::RETCODE_OK) {
        ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: ChurnTask::svc: delete_participant failed\n"));
        set_failed();
        return -1;
      }

      ++local_iterations;
      ACE_Guard<ACE_Thread_Mutex> g(mutex_);
      ++iterations_;
    }
    return 0;
  }

  void set_failed()
  {
    ACE_Guard<ACE_Thread_Mutex> g(mutex_);
    failed_ = true;
  }

  DDS::DomainParticipantFactory_var dpf_;
  mutable ACE_Thread_Mutex mutex_;
  size_t iterations_;
  bool failed_;
};

class ConfigTask : public ACE_Task_Base {
public:
  explicit ConfigTask(const RtpsDiscovery_rch& disc)
    : disc_(disc)
  {}

  int start()
  {
    return activate(THR_NEW_LWP | THR_JOINABLE, 1);
  }

private:
  int svc()
  {
    const RtpsDiscoveryConfig_rch config = disc_->config();
    // Nothing listens on these; they only give from_relay() something to compare against.
    const NetworkAddress relay_a("127.0.0.1:4444");
    const NetworkAddress relay_b("127.0.0.1:4445");
#if OPENDDS_CONFIG_SECURITY
    const bool orig_use_ice = config->use_ice();
#endif

    for (unsigned int i = 0; !done; ++i) {
      config->spdp_rtps_relay_address(i % 2 ? relay_a : relay_b);
      config->use_rtps_relay(i % 2 == 0);
      config->rtps_relay_only(i % 4 == 1);
#if OPENDDS_CONFIG_SECURITY
      config->use_ice(i % 3 == 0);
#endif
      ACE_OS::sleep(ACE_Time_Value(0, 100000));
    }

    config->rtps_relay_only(false);
    config->use_rtps_relay(false);
    config->spdp_rtps_relay_address(NetworkAddress());
#if OPENDDS_CONFIG_SECURITY
    config->use_ice(orig_use_ice);
#endif
    return 0;
  }

  const RtpsDiscovery_rch disc_;
};

bool wait_for_discovery(DDS::DomainParticipant_ptr observer, DDS::DomainParticipant_ptr target)
{
  DomainParticipantImpl* const target_impl = dynamic_cast<DomainParticipantImpl*>(target);
  if (!target_impl) {
    ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: wait_for_discovery: failed to get DomainParticipantImpl\n"));
    return false;
  }
  const GUID_t target_guid = target_impl->get_id();

  DDS::Subscriber_var bit_sub = observer->get_builtin_subscriber();
  DDS::DataReader_var dr = bit_sub->lookup_datareader(BUILT_IN_PARTICIPANT_TOPIC);
  DDS::ParticipantBuiltinTopicDataDataReader_var reader =
    DDS::ParticipantBuiltinTopicDataDataReader::_narrow(dr);
  if (!reader) {
    ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: wait_for_discovery: failed to get participant BIT reader\n"));
    return false;
  }

  const MonotonicTimePoint deadline = MonotonicTimePoint::now() + TimeDuration(30);
  while (MonotonicTimePoint::now() < deadline) {
    DDS::ParticipantBuiltinTopicDataSeq data;
    DDS::SampleInfoSeq infos;
    bool found = false;
    if (reader->read(data, infos, DDS::LENGTH_UNLIMITED, DDS::ANY_SAMPLE_STATE,
                     DDS::ANY_VIEW_STATE, DDS::ALIVE_INSTANCE_STATE) == DDS::RETCODE_OK) {
      for (CORBA::ULong i = 0; i < data.length() && !found; ++i) {
        found = infos[i].valid_data && bit_key_to_guid(data[i].key) == target_guid;
      }
      reader->return_loan(data, infos);
    }
    if (found) {
      return true;
    }
    ACE_OS::sleep(ACE_Time_Value(0, 100000));
  }

  ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: wait_for_discovery: timed out waiting for %C\n",
             LogGuid(target_guid).c_str()));
  return false;
}

int ACE_TMAIN(int argc, ACE_TCHAR* argv[])
{
  int status = EXIT_SUCCESS;

  try {
    DDS::DomainParticipantFactory_var dpf = TheParticipantFactoryWithArgs(argc, argv);

    int churn_threads = 4;
    int duration_sec = 20;
    ACE_Arg_Shifter args(argc, argv);
    while (args.is_anything_left()) {
      const ACE_TCHAR* arg = 0;
      if ((arg = args.get_the_parameter(ACE_TEXT("-threads")))) {
        churn_threads = ACE_OS::atoi(arg);
        args.consume_arg();
      } else if ((arg = args.get_the_parameter(ACE_TEXT("-duration")))) {
        duration_sec = ACE_OS::atoi(arg);
        args.consume_arg();
      } else {
        args.ignore_arg();
      }
    }

    RtpsDiscovery_rch disc = make_rch<RtpsDiscovery>("SpdpStress");
    // Announce often so data_received runs frequently.
    disc->resend_period(TimeDuration(0, 100000));
    TheServiceParticipant->add_discovery(disc);
    TheServiceParticipant->set_repo_domain(domain, disc->key());

    // Long-lived participants that keep announcing and receiving throughout the run.
    DDS::DomainParticipant_var anchor1 =
      dpf->create_participant(domain, PARTICIPANT_QOS_DEFAULT, 0, DEFAULT_STATUS_MASK);
    DDS::DomainParticipant_var anchor2 =
      dpf->create_participant(domain, PARTICIPANT_QOS_DEFAULT, 0, DEFAULT_STATUS_MASK);
    if (!anchor1 || !anchor2) {
      ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: main: failed to create anchor participants\n"));
      return EXIT_FAILURE;
    }

    ChurnTask churn(dpf);
    ConfigTask config_task(disc);
    if (churn.start(churn_threads) != 0 || config_task.start() != 0) {
      ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: main: failed to start tasks\n"));
      done = true;
      status = EXIT_FAILURE;
    } else {
      ACE_OS::sleep(ACE_Time_Value(duration_sec));
      done = true;
    }
    churn.wait();
    config_task.wait();

    ACE_DEBUG((LM_INFO, "(%P|%t) main: %B participants created and deleted by %d threads in %d seconds\n",
               churn.iterations(), churn_threads, duration_sec));

    if (churn.failed() || churn.iterations() == 0) {
      status = EXIT_FAILURE;
    }

    if (!wait_for_discovery(anchor1, anchor2) || !wait_for_discovery(anchor2, anchor1)) {
      status = EXIT_FAILURE;
    }

    anchor1->delete_contained_entities();
    anchor2->delete_contained_entities();
    dpf->delete_participant(anchor1);
    dpf->delete_participant(anchor2);
    TheServiceParticipant->shutdown();
  } catch (const CORBA::Exception& e) {
    e._tao_print_exception("ERROR: main: exception caught");
    status = EXIT_FAILURE;
  }

  return status;
}
