#include "ScenarioManager.h"
#include "AllocationHelper.h"

#include <util.h>
#include <json_conversion.h>

#include <dds/DCPS/WaitSet.h>
#include <dds/DCPS/GuardCondition.h>
#include <dds/DCPS/DCPS_Utils.h>
#include <dds/DCPS/ConfigStoreImpl.h>

#include <ace/OS_NS_unistd.h>

#include <algorithm>
#include <cctype>
#include <iostream>
#include <sstream>
#include <thread>
#include <mutex>
#include <condition_variable>

using namespace Bench;
using namespace Bench::TestController;

namespace {
  const size_t DEFAULT_MAX_DECIMAL_PLACES = 9u;
  const size_t SCENARIO_TIMEOUT_GRACE_PERIOD = 10u;

  bool starts_with(const std::string& str, const std::string& prefix)
  {
    return str.compare(0, prefix.size(), prefix) == 0;
  }

  std::string to_lower(std::string str)
  {
    for (size_t i = 0; i < str.size(); ++i) {
      str[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(str[i])));
    }
    return str;
  }

  // Property names match like OpenDDS config keys (case and separator insensitive)
  bool same_config_key(const std::string& a, const char* b)
  {
    using OpenDDS::DCPS::ConfigPair;
    return ConfigPair::canonicalize(a) == ConfigPair::canonicalize(b);
  }

  const Builder::ConfigProperty* find_config_property(const Builder::ConfigSection& section, const std::string& name)
  {
    for (CORBA::ULong i = 0; i < section.properties.length(); ++i) {
      if (same_config_key(name, section.properties[i].name.in())) {
        return &section.properties[i];
      }
    }
    return nullptr;
  }

  void set_config_property(Builder::ConfigSection& section, const std::string& name, const std::string& value)
  {
    for (CORBA::ULong i = 0; i < section.properties.length(); ++i) {
      if (same_config_key(name, section.properties[i].name.in())) {
        section.properties[i].value = value.c_str();
        return;
      }
    }
    const CORBA::ULong len = section.properties.length();
    section.properties.length(len + 1);
    section.properties[len].name = name.c_str();
    section.properties[len].value = value.c_str();
  }

  unsigned get_config_uint(const Builder::ConfigSection& section, const std::string& name, unsigned default_value)
  {
    const Builder::ConfigProperty* const prop = find_config_property(section, name);
    if (!prop) {
      return default_value;
    }
    try {
      return static_cast<unsigned>(std::stoul(prop->value.in()));
    } catch (const std::exception&) {
      throw std::runtime_error("Invalid value '" + std::string(prop->value.in()) + "' for " + name + " in --local-only");
    }
  }
}

ScenarioManager::ScenarioManager(
  const std::string& bench_root,
  const std::string& test_context,
  const ScenarioOverrides& overrides,
  DdsEntities& dds_entities)
: bench_root_(bench_root)
, test_context_(test_context)
, overrides_(overrides)
, dds_entities_(dds_entities)
{
}

ScenarioManager::~ScenarioManager()
{
}

Nodes ScenarioManager::discover_nodes(unsigned wait_for_nodes)
{
  ACE_OS::sleep(wait_for_nodes);
  Nodes available_nodes = dds_entities_.status_listener_.get_available_nodes();
  if (available_nodes.empty()) {
    throw std::runtime_error("no available nodes discovered during wait");
  }
  return available_nodes;
}

void ScenarioManager::customize_configs(std::map<std::string, std::string>& worker_configs)
{
  using namespace std::chrono;
  system_clock::time_point cnow = system_clock::now();
  Builder::TimeStamp now = Builder::get_sys_time();

  for (auto it = worker_configs.begin(); it != worker_configs.end(); ++it) {
    // Convert to C++ IDL-generated structures
    std::stringstream iss(it->second);
    Bench::WorkerConfig wc{};
    if (!Bench::json_2_idl(iss, wc)) {
      throw std::runtime_error("Can't parse json configs for customization");
    }

    // Apply Individual Overrides
    if (!overrides_.bench_partition_suffix.empty()) {
      for (CORBA::ULong i = 0; i < wc.process.participants.length(); ++i) {
        for (CORBA::ULong j = 0; j < wc.process.participants[i].subscribers.length(); ++j) {
          for (CORBA::ULong k = 0; k < wc.process.participants[i].subscribers[j].qos.partition.name.length(); ++k) {
            std::string temp(wc.process.participants[i].subscribers[j].qos.partition.name[k].in());
            if (temp.substr(0, 6) == "bench_") {
              wc.process.participants[i].subscribers[j].qos.partition.name[k] = (temp + overrides_.bench_partition_suffix).c_str();
              wc.process.participants[i].subscribers[j].qos_mask.partition.has_name = true;
            }
          }
        }
        for (CORBA::ULong j = 0; j < wc.process.participants[i].publishers.length(); ++j) {
          for (CORBA::ULong k = 0; k < wc.process.participants[i].publishers[j].qos.partition.name.length(); ++k) {
            std::string temp(wc.process.participants[i].publishers[j].qos.partition.name[k].in());
            if (temp.substr(0, 6) == "bench_") {
              wc.process.participants[i].publishers[j].qos.partition.name[k] = (temp + overrides_.bench_partition_suffix).c_str();
              wc.process.participants[i].publishers[j].qos_mask.partition.has_name = true;
            }
          }
        }
      }
    }

    std::cout << "Processing Overrides for config '" << it->first << "'" << std::endl;

    if (overrides_.create_time_delta) {
      wc.create_time = now + Builder::from_seconds(overrides_.create_time_delta);
      std::cout << "- Overriding create_time to be "
                << overrides_.create_time_delta << " seconds from now: "
                << iso8601(cnow + seconds(overrides_.create_time_delta)) << std::endl;
    } else {
      // TODO FIXME This won't be right for all test scenarios, but not sure how else to avoid uninitialized values for now
      wc.create_time = Builder::ZERO;
    }

    if (overrides_.enable_time_delta) {
      wc.enable_time = now + Builder::from_seconds(overrides_.enable_time_delta);
      std::cout << "- Overriding enable_time to be "
                << overrides_.enable_time_delta << " seconds from now: "
                << iso8601(cnow + seconds(overrides_.enable_time_delta)) << std::endl;
    }

    if (overrides_.start_time_delta) {
      wc.start_time = now + Builder::from_seconds(overrides_.start_time_delta);
      std::cout << "- Overriding start_time to be "
                << overrides_.start_time_delta << " seconds from now: "
                << iso8601(cnow + seconds(overrides_.start_time_delta)) << std::endl;
    }

    if (overrides_.stop_time_delta) {
      wc.stop_time = now + Builder::from_seconds(overrides_.stop_time_delta);
      std::cout << "- Overriding stop_time to be "
                << overrides_.stop_time_delta << " seconds from now: "
                << iso8601(cnow + seconds(overrides_.stop_time_delta)) << std::endl;
    }

    if (overrides_.destruction_time_delta) {
      wc.destruction_time = now + Builder::from_seconds(overrides_.destruction_time_delta);
      std::cout << "- Overriding destruction_time to be "
                << overrides_.destruction_time_delta << " seconds from now: "
                << iso8601(cnow + seconds(overrides_.destruction_time_delta)) << std::endl;
    }

    // Convert back to JSON
    std::stringstream oss;
    if (!Bench::idl_2_json(wc, oss, DEFAULT_MAX_DECIMAL_PLACES)) {
      throw std::runtime_error("Can't reserialize customized json configs");
    }
    it->second = oss.str();
  }
}

void ScenarioManager::apply_local_only(const ScenarioPrototype& scenario_prototype,
  std::map<std::string, std::string>& worker_configs)
{
  // Number of instances of each worker config across the scenario
  std::map<std::string, size_t> instances;
  for (CORBA::ULong i = 0; i < scenario_prototype.nodes.length(); ++i) {
    const NodePrototype& np = scenario_prototype.nodes[i];
    for (CORBA::ULong j = 0; j < np.workers.length(); ++j) {
      instances[np.workers[j].config.in()] += std::max(np.count, 1u) * std::max(np.workers[j].count, 1u);
    }
  }
  for (CORBA::ULong i = 0; i < scenario_prototype.any_node.length(); ++i) {
    const WorkerPrototype& wp = scenario_prototype.any_node[i];
    instances[wp.config.in()] += std::max(wp.count, 1u);
  }

  std::map<std::string, Bench::WorkerConfig> parsed;
  std::map<unsigned, size_t> participants_per_domain;
  for (const auto& config : worker_configs) {
    std::stringstream iss(config.second);
    Bench::WorkerConfig& wc = parsed[config.first];
    if (!Bench::json_2_idl(iss, wc)) {
      throw std::runtime_error("Can't parse json config '" + config.first + "' for --local-only");
    }
    for (CORBA::ULong i = 0; i < wc.process.participants.length(); ++i) {
      participants_per_domain[wc.process.participants[i].domain] += instances[config.first];
    }
  }

  for (auto& config : worker_configs) {
    Bench::WorkerConfig& wc = parsed[config.first];
    if (wc.process.participants.length() == 0) {
      continue;
    }
    std::cout << "Restricting config '" << config.first << "' to the local host" << std::endl;

    Builder::ConfigSectionSeq& sections = wc.process.config_sections;
    bool has_common = false;
    bool has_rtps_discovery = false;
    bool has_rtps_udp = false;
    for (CORBA::ULong i = 0; i < sections.length(); ++i) {
      Builder::ConfigSection& section = sections[i];
      // OpenDDS section names aren't case sensitive
      const std::string name = to_lower(section.name.in());
      if (name == "common") {
        has_common = true;
        set_config_property(section, "DCPSDefaultAddress", "127.0.0.1");
        const Builder::ConfigProperty* const disc = find_config_property(section, "DCPSDefaultDiscovery");
        if (disc && std::string(disc->value.in()) == "DEFAULT_RTPS") {
          std::cout << "- Warning: common uses DEFAULT_RTPS discovery, which isn't restricted" << std::endl;
        }
      } else if (starts_with(name, "domain/")) {
        const Builder::ConfigProperty* const disc = find_config_property(section, "DiscoveryConfig");
        if (disc && std::string(disc->value.in()) == "DEFAULT_RTPS") {
          std::cout << "- Warning: " << section.name.in() << " uses DEFAULT_RTPS discovery, which isn't restricted" << std::endl;
        }
      } else if (starts_with(name, "rtps_discovery/")) {
        has_rtps_discovery = true;
        // Without multicast, SPDP needs explicit unicast destinations: the
        // participant ports every participant in the scenario could be using.
        // A participant may take two IDs (separate IPv4 and IPv6 sockets),
        // plus some headroom for other participants on the host.
        const unsigned pb = get_config_uint(section, "PB", 7400);
        const unsigned dg = get_config_uint(section, "DG", 250);
        const unsigned pg = get_config_uint(section, "PG", 2);
        const unsigned d1 = get_config_uint(section, "D1", 10);
        std::ostringstream send_addrs;
        for (const auto& domain_count : participants_per_domain) {
          const size_t ids = 2 * domain_count.second + 8;
          for (size_t id = 0; id < ids; ++id) {
            if (send_addrs.tellp() > 0) {
              send_addrs << ',';
            }
            send_addrs << "127.0.0.1:" << (pb + dg * domain_count.first + d1 + pg * id);
          }
        }
        set_config_property(section, "SedpMulticast", "0");
        // SPDP always sends to its multicast group. TTL 0 keeps IPv4 on the host,
        // and an interface-local group keeps IPv6 there.
        set_config_property(section, "TTL", "0");
        set_config_property(section, "Ipv6DefaultMulticastGroup", "FF01::1");
        set_config_property(section, "SpdpSendAddrs", send_addrs.str());
        set_config_property(section, "Ipv6SpdpLocalAddress", "[::1]:0");
        set_config_property(section, "Ipv6SedpLocalAddress", "[::1]:0");
      } else if (starts_with(name, "transport/")) {
        const Builder::ConfigProperty* const type = find_config_property(section, "transport_type");
        if (type && std::string(type->value.in()) == "rtps_udp") {
          has_rtps_udp = true;
          set_config_property(section, "use_multicast", "0");
          set_config_property(section, "ipv6_local_address", "[::1]:0");
        }
      }
    }
    if (!has_common) {
      const CORBA::ULong len = sections.length();
      sections.length(len + 1);
      sections[len].name = "common";
      set_config_property(sections[len], "DCPSDefaultAddress", "127.0.0.1");
    }
    if (!has_rtps_discovery) {
      std::cout << "- Warning: no rtps_discovery section to restrict; discovery may still leave the host" << std::endl;
    }
    if (!has_rtps_udp) {
      std::cout << "- Warning: no rtps_udp transport section to restrict; default transports may still use multicast" << std::endl;
    }

    std::stringstream oss;
    if (!Bench::idl_2_json(wc, oss, DEFAULT_MAX_DECIMAL_PLACES)) {
      throw std::runtime_error("Can't reserialize json config '" + config.first + "' for --local-only");
    }
    config.second = oss.str();
  }
}

bool ScenarioManager::is_matched(const std::string& str, const std::string& pat) const
{
  if (pat.empty() ||
      (!OpenDDS::DCPS::is_wildcard(pat.c_str()) && pat == str) ||
      (OpenDDS::DCPS::is_wildcard(pat.c_str()) && ACE::wild_match(str.c_str(), pat.c_str(), true, true))) {
    return true;
  }
  return false;
}

AllocatedScenario ScenarioManager::allocate_scenario(const ScenarioPrototype& scenario_prototype,
  const Nodes& available_nodes, bool debug_alloc)
{
  if (scenario_prototype.nodes.length() == 0 &&
      scenario_prototype.any_node.length() == 0) {
    throw std::runtime_error("Scenario Prototype is empty!");
  }

  // Get a set of matched node controllers for each node prototype
  std::vector<AllocationHelper::MatchedNodeControllers> matched_ncs(scenario_prototype.nodes.length());
  for (unsigned i = 0; i < scenario_prototype.nodes.length(); ++i) {
    const NodePrototype& nodeproto = scenario_prototype.nodes[i];
    for (Nodes::const_iterator it = available_nodes.begin(); it != available_nodes.end(); ++it) {
      if (is_matched(it->second.name.in(), nodeproto.name_wildcard.in())) {
        matched_ncs[i].push_back(it->first);
      }
    }
  }

  AllocationHelper::NodeControllerWeights nc_weights;
  for (unsigned i = 0; i < scenario_prototype.nodes.length(); ++i) {
    const NodePrototype& nodeproto = scenario_prototype.nodes[i];
    // Probability that a matched node controller is allocated to a node in this prototype
    double my_prob = 0.0;
    if (nodeproto.exclusive && nodeproto.count > 0) {
      if (nodeproto.count > matched_ncs[i].size()) {
        std::string msg = "Not enough nodes for node prototype with wildcard '" +
          std::string(nodeproto.name_wildcard.in()) + "'!";
        throw std::runtime_error(msg);
      }
      my_prob = static_cast<double>(nodeproto.count)/matched_ncs[i].size();
    }

    // Update the weight for each of the matched node controller
    for (unsigned j = 0; j < matched_ncs[i].size(); ++j) {
      const NodeController::NodeId& nc_id = matched_ncs[i][j];
      if (nc_weights.find(nc_id) != nc_weights.end()) {
        nc_weights[nc_id].max_prob = std::max(nc_weights[nc_id].max_prob, my_prob);
        ++nc_weights[nc_id].overlap_count;
      } else {
        nc_weights[nc_id].id = nc_id;
        nc_weights[nc_id].max_prob = my_prob;
        nc_weights[nc_id].overlap_count = 1;
      }
    }
  }

  // Read in worker config files
  std::map<std::string, std::string> worker_configs;
  for (unsigned i = 0; i < scenario_prototype.nodes.length(); ++i) {
    AllocationHelper::read_protoworker_configs(test_context_, scenario_prototype.nodes[i].workers,
      worker_configs, debug_alloc);
  }
  AllocationHelper::read_protoworker_configs(test_context_, scenario_prototype.any_node,
    worker_configs, debug_alloc);

  if (overrides_.local_only && !debug_alloc) {
    apply_local_only(scenario_prototype, worker_configs);
  }

  AllocatedScenario allocated_scenario{};
  allocated_scenario.timeout = scenario_prototype.timeout;

  // Node controllers allocated to exclusive nodes
  std::set<NodeController::NodeId, OpenDDS::DCPS::GUID_tKeyLessThan> exclusive_ncs;

  // Allocate exclusive node configs first
  AllocationHelper::alloc_exclusive_node_configs(allocated_scenario, exclusive_ncs,
    nc_weights, matched_ncs, scenario_prototype, worker_configs);

  // For node controllers that will be used for non-exclusive nodes
  AllocationHelper::ConfigIndexMap nonexclusive_ncs;

  // Then allocate non-exclusive node configs
  AllocationHelper::alloc_nonexclusive_node_configs(allocated_scenario,
    nonexclusive_ncs, nc_weights, matched_ncs, scenario_prototype, worker_configs);

  // Node controllers that haven't been used at all
  std::vector<NodeController::NodeId> any_ncs;
  for (Nodes::const_iterator it = available_nodes.begin(); it != available_nodes.end(); ++it) {
    const NodeController::NodeId& nid = it->first;
    if ((nc_weights.find(nid) == nc_weights.end()) ||
        (exclusive_ncs.find(nid) == exclusive_ncs.end() &&
         nonexclusive_ncs.find(nid) == nonexclusive_ncs.end())) {
      any_ncs.push_back(nid);
    }
  }

  // Finally, allocate any_node workers
  AllocationHelper::alloc_anynode_workers(allocated_scenario,
    any_ncs, nonexclusive_ncs, scenario_prototype, worker_configs);

  char host[256];
  ACE_OS::hostname(host, sizeof(host));
  pid_t pid = ACE_OS::getpid();
  std::stringstream ss;
  ss << host << "_" << pid << std::flush;
  allocated_scenario.scenario_id = ss.str().c_str();
  allocated_scenario.launch_time = Builder::ZERO;

  return allocated_scenario;
}

void ScenarioManager::execute(const Bench::TestController::AllocatedScenario& allocated_scenario,
  Bench::TestController::Report& report)
{
  using namespace std::chrono;
  // Write Configs
  if (dds_entities_.scenario_writer_impl_->write(allocated_scenario, DDS::HANDLE_NIL) != DDS::RETCODE_OK) {
    throw std::runtime_error("Config Write Failed!");
  }

  DDS::Duration_t delay = { 3, 0 };
  if (dds_entities_.scenario_writer_impl_->wait_for_acknowledgments(delay) != DDS::RETCODE_OK) {
    throw std::runtime_error("Wait For Ack Failed");
  }

  AllocatedScenario temp = allocated_scenario;
  temp.configs.length(0);
  temp.launch_time = Builder::get_sys_time() + Builder::from_seconds(3);
  std::cout << "Setting scenario launch_time to be 3 seconds from now: "
            << iso8601(system_clock::now() + seconds(3)) << std::endl << std::endl;

  // Write Configs
  if (dds_entities_.scenario_writer_impl_->write(temp, DDS::HANDLE_NIL) != DDS::RETCODE_OK) {
    throw std::runtime_error("Config Write Failed!");
  }

  if (dds_entities_.scenario_writer_impl_->wait_for_acknowledgments(delay) != DDS::RETCODE_OK) {
    throw std::runtime_error("Wait For 'Launch Time' Ack Failed");
  }

  // Set up Waiting for Reading Reports or the Scenario Timeout
  DDS::WaitSet_var wait_set = new DDS::WaitSet;
  DDS::ReadCondition_var read_condition = dds_entities_.report_reader_impl_->create_readcondition(
    DDS::ANY_SAMPLE_STATE, DDS::ANY_VIEW_STATE, DDS::ANY_INSTANCE_STATE);
  wait_set->attach_condition(read_condition);
  DDS::GuardCondition_var guard_condition = new DDS::GuardCondition;
  wait_set->attach_condition(guard_condition);

  // Timeout Thread
  size_t reports_left = allocated_scenario.expected_process_reports;
  report.missing_reports = static_cast<CORBA::ULong>(reports_left);
  std::mutex reports_left_mutex;
  std::condition_variable timeout_cv;
  const std::chrono::seconds timeout(allocated_scenario.timeout + SCENARIO_TIMEOUT_GRACE_PERIOD);
  std::shared_ptr<std::thread> timeout_thread;
  if (timeout.count() > 0) {
    timeout_thread.reset(new std::thread([&] {
      std::unique_lock<std::mutex> lock(reports_left_mutex);
      if (!timeout_cv.wait_for(lock, timeout, [&] {return reports_left == 0;})) {
        guard_condition->set_trigger_value(true);
      }
    }));
  }

  // Wait for reports
  size_t process_report_count = 0;
  size_t parsed_worker_report_count = 0;
  size_t parse_failures = 0;
  size_t worker_failures = 0;
  while (true) {
    DDS::ReturnCode_t rc;

    while (!read_condition->get_trigger_value()) {
      DDS::ConditionSeq active;
      const DDS::Duration_t wake_interval = { 0, 500000000 };
      rc = wait_set->wait(active, wake_interval);
      if (rc != DDS::RETCODE_OK && rc != DDS::RETCODE_TIMEOUT) {
        throw std::runtime_error("Error while waiting for reports");
      }
      if (rc == DDS::RETCODE_OK) {
        for (unsigned i = 0; i < active.length(); i++) {
          if (active[i] == guard_condition) {
            timeout_cv.notify_all();
            if (timeout_thread) {
              timeout_thread->join();
            }
            throw std::runtime_error("Timedout waiting for the scenario to complete");
          }
        }
      }
    }

    NodeController::ReportSeq reports;
    DDS::SampleInfoSeq info;
    rc = dds_entities_.report_reader_impl_->take(
      reports, info,
      DDS::LENGTH_UNLIMITED,
      DDS::ANY_SAMPLE_STATE,
      DDS::ANY_VIEW_STATE,
      DDS::ANY_INSTANCE_STATE);
    if (rc != DDS::RETCODE_OK) {
      throw std::runtime_error("Take from report reader failed");
    }

    for (CORBA::ULong r = 0; r < reports.length(); r++) {
      if (info[r].valid_data) {
        const CORBA::ULong nr_idx = OpenDDS::DCPS::grow(report.node_reports) - 1;
        Bench::TestController::NodeReport& node_report = report.node_reports[nr_idx];
        const NodeController::SpawnedProcessReports& spawned_process_reports = reports[r].spawned_process_reports;
        for (CORBA::ULong wr = 0; wr < spawned_process_reports.length(); wr++) {
          ++process_report_count;
          const CORBA::ULong spi_idx = OpenDDS::DCPS::grow(node_report.spawned_process_ids) - 1;
          const CORBA::ULong lpi_idx = OpenDDS::DCPS::grow(node_report.local_process_ids) - 1;
          ACE_UNUSED_ARG(lpi_idx);
          OPENDDS_ASSERT(spi_idx == lpi_idx);
          node_report.spawned_process_ids[spi_idx] = spawned_process_reports[wr].spawned_process_id;
          node_report.local_process_ids[spi_idx] = spawned_process_reports[wr].pid;
          if (spawned_process_reports[wr].failed) {
            ++worker_failures;
            std::stringstream ss;
            ss << "Worker " << spawned_process_reports[wr].spawned_process_id << " of node "
              << reports[r].node_id << " failed with log:\n===\n"
              << std::string(spawned_process_reports[wr].log.in()) + "\n===\n";
            std::cerr << ss.str() << std::flush;
          } else {
            WorkerReport worker_report{};
            std::stringstream ss;
            ss << spawned_process_reports[wr].details << std::flush;
            if (!ss.str().empty()) {
              if (json_2_idl(ss, worker_report)) {
                const CORBA::ULong wr_idx = OpenDDS::DCPS::grow(node_report.worker_reports) - 1;
                node_report.worker_reports[wr_idx] = worker_report;
                ++parsed_worker_report_count;
              } else {
                ++parse_failures;
                std::stringstream ess;
                ess << "Error parsing report details from Worker " << spawned_process_reports[wr].spawned_process_id
                  << " of node " << reports[r].node_id;
                std::cerr << ess.str() + "\n" << std::flush;
              }
            }
            if (spawned_process_reports[wr].log.in() && spawned_process_reports[wr].log.in()[0]) {
              const CORBA::ULong spl_idx = OpenDDS::DCPS::grow(node_report.spawned_process_logs) - 1;
              node_report.spawned_process_logs[spl_idx] = spawned_process_reports[wr].log;
            }
          }
          std::stringstream ss;
          ss << "Got " << process_report_count << " out of "
            << allocated_scenario.expected_process_reports << " expected process reports";
          if (worker_failures != 0 || parse_failures != 0) {
            ss << " (with " << worker_failures << " worker failures and "
              << parse_failures << " parse failures)";
          }
          ss << std::endl;
          std::cerr << ss.str() << std::flush;
        }
        node_report.node_name = reports[r].node_name;
        node_report.node_id = reports[r].node_id;
        node_report.properties = reports[r].properties;
      }
    }
    {
      std::lock_guard<std::mutex> guard(reports_left_mutex);
      reports_left = static_cast<size_t>(allocated_scenario.expected_process_reports) - process_report_count;
      report.missing_reports = static_cast<CORBA::ULong>(reports_left + worker_failures + parse_failures);
      if (reports_left == 0) {
        break;
      }
    }
  }

  if (timeout.count() > 0) {
    timeout_cv.notify_all();
    if (timeout_thread) {
      timeout_thread->join();
    }
  }

  wait_set->detach_condition(read_condition);
  dds_entities_.report_reader_impl_->delete_readcondition(read_condition);
  wait_set->detach_condition(guard_condition);
}
