/*
 *
 *
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#include "HostNetworkStatsCollector.h"
#include "util.h"

#include <ace/config-all.h>
#include <ace/OS_NS_sys_stat.h>
#include <ace/OS_NS_unistd.h>

#include <gtest/gtest.h>

#include <fstream>
#include <sstream>
#include <vector>

using Bench::HostNetworkStatsCollector;

namespace {

const char* const net_dev_sample =
  "Inter-|   Receive                                                |  Transmit\n"
  " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed\n"
  "    lo: 1000 10 7 7 0 0 0 0 1000 10 7 7 0 0 0 0\n"
  "  eth0: 5000 50 1 2 0 0 0 3 6000 60 3 4 0 0 0 0\n"
  "docker0:7000 70 5 6 0 0 0 0 8000 80 7 8 0 0 0 0\n";

const char* const no_sysfs = "no-such-sysfs-net-dir";

// Fake /sys/class/net tree, removed on destruction
class FakeSysfs {
public:
  FakeSysfs()
    : root_(Bench::create_temp_dir("bench_fake_sysfs"))
  {
  }

  ~FakeSysfs()
  {
    for (auto it = created_.rbegin(); it != created_.rend(); ++it) {
      if (it->second) {
        ACE_OS::rmdir(it->first.c_str());
      } else {
        ACE_OS::unlink(it->first.c_str());
      }
    }
    if (!root_.empty()) {
      ACE_OS::rmdir(root_.c_str());
    }
  }

  const std::string& root() const { return root_; }

  void add(const std::string& name, const std::string& flags,
           const char* subdir = 0, const char* file = 0)
  {
    const std::string dir = Bench::join_path(root_, name);
    mkdir(dir);
    write(Bench::join_path(dir, "flags"), flags + "\n");
    if (subdir) {
      mkdir(Bench::join_path(dir, subdir));
    }
    if (file) {
      write(Bench::join_path(dir, file), "");
    }
  }

  void add_rx_missed(const std::string& name, const std::string& value)
  {
    const std::string dir = Bench::join_path(Bench::join_path(root_, name), "statistics");
    mkdir(dir);
    write(Bench::join_path(dir, "rx_missed_errors"), value + "\n");
  }

private:
  void mkdir(const std::string& path)
  {
    ASSERT_EQ(ACE_OS::mkdir(path.c_str(), S_IRWXU), 0);
    created_.push_back(std::make_pair(path, true));
  }

  void write(const std::string& path, const std::string& contents)
  {
    std::ofstream file(path.c_str());
    file << contents;
    created_.push_back(std::make_pair(path, false));
  }

  const std::string root_;
  std::vector<std::pair<std::string, bool> > created_;
};

HostNetworkStatsCollector::CounterMap make_counters(uint64_t rx_err, uint64_t rx_drop, uint64_t tx_err, uint64_t tx_drop)
{
  HostNetworkStatsCollector::CounterMap result;
  result["network_receive_errors"] = rx_err;
  result["network_receive_dropped"] = rx_drop;
  result["network_transmit_errors"] = tx_err;
  result["network_transmit_dropped"] = tx_drop;
  return result;
}

}

TEST(bench_host_network_stats_collector, parse_linux_net_dev)
{
  std::istringstream input(net_dev_sample);
  HostNetworkStatsCollector::InterfaceCounterMap counters;
  ASSERT_TRUE(HostNetworkStatsCollector::parse_linux_net_dev(input, no_sysfs, counters));

  ASSERT_EQ(counters.size(), 2u);
  EXPECT_EQ(counters.count("lo"), 0u);
  EXPECT_EQ(counters["eth0"], make_counters(1, 2, 3, 4));
  EXPECT_EQ(counters["docker0"], make_counters(5, 6, 7, 8));
}

TEST(bench_host_network_stats_collector, parse_linux_net_dev_only_loopback)
{
  std::istringstream input("    lo: 1000 10 7 7 0 0 0 0 1000 10 7 7 0 0 0 0\n");
  HostNetworkStatsCollector::InterfaceCounterMap counters;
  EXPECT_TRUE(HostNetworkStatsCollector::parse_linux_net_dev(input, no_sysfs, counters));
  EXPECT_TRUE(counters.empty());
}

TEST(bench_host_network_stats_collector, parse_linux_net_dev_garbage)
{
  std::istringstream input("not the expected: format\n");
  HostNetworkStatsCollector::InterfaceCounterMap counters;
  EXPECT_FALSE(HostNetworkStatsCollector::parse_linux_net_dev(input, no_sysfs, counters));
  EXPECT_TRUE(counters.empty());
}

TEST(bench_host_network_stats_collector, parse_linux_net_dev_sysfs_filtering)
{
  FakeSysfs sysfs;
  ASSERT_FALSE(sysfs.root().empty());
  sysfs.add("lo", "0x9");
  sysfs.add("lback", "0x49");
  sysfs.add("eth0", "0x1003");
  sysfs.add("br0", "0x1003", "bridge");
  sysfs.add("bond0", "0x1403", "bonding");
  sysfs.add("eth1", "0x1803", 0, "master");
  sysfs.add("eth2", "0x1803", 0, "bonding_slave");
  sysfs.add("veth0", "0x1003");
  sysfs.add("veth1", "0x1003", 0, "master");

  std::istringstream input(
    "    lo: 1000 10 1 1 0 0 0 0 1000 10 1 1 0 0 0 0\n"
    " lback: 1000 10 1 1 0 0 0 0 1000 10 1 1 0 0 0 0\n"
    "  eth0: 1000 10 1 1 0 0 0 0 1000 10 1 1 0 0 0 0\n"
    "   br0: 1000 10 1 1 0 0 0 0 1000 10 1 1 0 0 0 0\n"
    " bond0: 1000 10 1 1 0 0 0 0 1000 10 1 1 0 0 0 0\n"
    "  eth1: 1000 10 1 1 0 0 0 0 1000 10 1 1 0 0 0 0\n"
    "  eth2: 1000 10 1 1 0 0 0 0 1000 10 1 1 0 0 0 0\n"
    " veth0: 1000 10 1 1 0 0 0 0 1000 10 1 1 0 0 0 0\n"
    " veth1: 1000 10 1 1 0 0 0 0 1000 10 1 1 0 0 0 0\n"
    "nosysfs: 1000 10 1 1 0 0 0 0 1000 10 1 1 0 0 0 0\n");
  HostNetworkStatsCollector::InterfaceCounterMap counters;
  ASSERT_TRUE(HostNetworkStatsCollector::parse_linux_net_dev(input, sysfs.root(), counters));

  // Bridge ports are kept, bond members aren't
  ASSERT_EQ(counters.size(), 7u);
  EXPECT_EQ(counters.count("eth0"), 1u);
  EXPECT_EQ(counters.count("br0"), 1u);
  EXPECT_EQ(counters.count("bond0"), 1u);
  EXPECT_EQ(counters.count("eth1"), 1u);
  EXPECT_EQ(counters.count("veth0"), 1u);
  EXPECT_EQ(counters.count("veth1"), 1u);
  EXPECT_EQ(counters.count("nosysfs"), 1u);
}

TEST(bench_host_network_stats_collector, parse_linux_net_dev_rx_missed)
{
  FakeSysfs sysfs;
  ASSERT_FALSE(sysfs.root().empty());
  sysfs.add("eth0", "0x1003");
  sysfs.add_rx_missed("eth0", "7");
  sysfs.add("eth1", "0x1003");

  std::istringstream input(
    "  eth0: 1000 10 1 2 0 0 0 0 1000 10 3 4 0 0 0 0\n"
    "  eth1: 1000 10 1 2 0 0 0 0 1000 10 3 4 0 0 0 0\n");
  HostNetworkStatsCollector::InterfaceCounterMap counters;
  ASSERT_TRUE(HostNetworkStatsCollector::parse_linux_net_dev(input, sysfs.root(), counters));
  ASSERT_EQ(counters.size(), 2u);
  EXPECT_EQ(counters["eth0"]["network_receive_missed"], 7u);
  EXPECT_EQ(counters["eth0"]["network_receive_dropped"], 2u);
  EXPECT_EQ(counters["eth1"].count("network_receive_missed"), 0u);
}

TEST(bench_host_network_stats_collector, counts_as_warning)
{
  EXPECT_FALSE(HostNetworkStatsCollector::counts_as_warning("network_receive_dropped"));
  EXPECT_TRUE(HostNetworkStatsCollector::counts_as_warning("network_receive_errors"));
  EXPECT_TRUE(HostNetworkStatsCollector::counts_as_warning("network_transmit_errors"));
  EXPECT_TRUE(HostNetworkStatsCollector::counts_as_warning("network_transmit_dropped"));
  EXPECT_TRUE(HostNetworkStatsCollector::counts_as_warning("network_receive_missed"));
}

TEST(bench_host_network_stats_collector, compute_deltas_sums_interfaces)
{
  HostNetworkStatsCollector::InterfaceCounterMap before, after;
  before["a"] = make_counters(1, 2, 3, 4);
  before["b"] = make_counters(10, 20, 30, 40);
  after["a"] = make_counters(2, 4, 6, 8);
  after["b"] = make_counters(11, 21, 31, 41);

  EXPECT_EQ(HostNetworkStatsCollector::compute_deltas(before, after, 64), make_counters(2, 3, 4, 5));
}

TEST(bench_host_network_stats_collector, compute_deltas_skips_interfaces_not_in_both)
{
  HostNetworkStatsCollector::InterfaceCounterMap before, after;
  before["a"] = make_counters(1, 1, 1, 1);
  before["gone"] = make_counters(100, 100, 100, 100);
  after["a"] = make_counters(2, 2, 2, 2);
  after["new"] = make_counters(100, 100, 100, 100);

  EXPECT_EQ(HostNetworkStatsCollector::compute_deltas(before, after, 64), make_counters(1, 1, 1, 1));
}

TEST(bench_host_network_stats_collector, compute_deltas_omits_missing_counters)
{
  HostNetworkStatsCollector::InterfaceCounterMap before, after;
  before["a"]["network_receive_errors"] = 1;
  after["a"]["network_receive_errors"] = 3;

  const HostNetworkStatsCollector::CounterMap deltas = HostNetworkStatsCollector::compute_deltas(before, after, 64);
  ASSERT_EQ(deltas.size(), 1u);
  EXPECT_EQ(deltas.at("network_receive_errors"), 2u);
}

TEST(bench_host_network_stats_collector, compute_deltas_32_bit_wrap)
{
  HostNetworkStatsCollector::InterfaceCounterMap before, after;
  before["a"]["network_receive_errors"] = 0xFFFFFFFEu;
  after["a"]["network_receive_errors"] = 3;

  EXPECT_EQ(HostNetworkStatsCollector::compute_deltas(before, after, 32).at("network_receive_errors"), 5u);
}

TEST(bench_host_network_stats_collector, compute_deltas_32_bit_reset)
{
  HostNetworkStatsCollector::InterfaceCounterMap before, after;
  before["a"]["network_receive_errors"] = 1000;
  before["b"]["network_receive_errors"] = 0xFFFFFFF0u;
  after["a"]["network_receive_errors"] = 3; // reset, skipped
  after["b"]["network_receive_errors"] = 0x10; // wrapped

  EXPECT_EQ(HostNetworkStatsCollector::compute_deltas(before, after, 32).at("network_receive_errors"), 0x20u);
}

TEST(bench_host_network_stats_collector, compute_deltas_64_bit_reset)
{
  HostNetworkStatsCollector::InterfaceCounterMap before, after;
  before["a"]["network_receive_errors"] = 10;
  before["b"]["network_receive_errors"] = 10;
  after["a"]["network_receive_errors"] = 3; // reset, skipped
  after["b"]["network_receive_errors"] = 12;

  EXPECT_EQ(HostNetworkStatsCollector::compute_deltas(before, after, 64).at("network_receive_errors"), 2u);
}

TEST(bench_host_network_stats_collector, live_counters)
{
  HostNetworkStatsCollector collector;
  HostNetworkStatsCollector::CounterMap deltas;
#if defined ACE_LINUX || defined ACE_WIN32 || defined ACE_HAS_MAC_OSX
  EXPECT_TRUE(collector.deltas(deltas));
#else
  EXPECT_FALSE(collector.deltas(deltas));
#endif
}
