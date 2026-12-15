#ifdef OPENDDS_HAS_CXX11

#include <dds/rtpsrelaylib/PartitionIndex.h>

#include <dds/DCPS/DCPS_Utils.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace RtpsRelay;

void test_equal(const char*, const GuidSet& actual, const GuidSet& expected)
{
  EXPECT_TRUE(actual == expected);
}

TEST(tools_dds_rtpsrelaylib_PartitionIndex, maintest)
{
  // Literal test.
  OpenDDS::DCPS::GUID_t guid1 = make_part_guid(OpenDDS::DCPS::GUID_UNKNOWN);
  guid1.guidPrefix[0] = 1;
  OpenDDS::DCPS::GUID_t guid2 = make_part_guid(OpenDDS::DCPS::GUID_UNKNOWN);
  guid2.guidPrefix[0] = 2;
  OpenDDS::DCPS::GUID_t guid3 = make_part_guid(OpenDDS::DCPS::GUID_UNKNOWN);
  guid3.guidPrefix[0] = 3;
  OpenDDS::DCPS::GUID_t guid4 = make_part_guid(OpenDDS::DCPS::GUID_UNKNOWN);
  guid3.guidPrefix[0] = 4;

  {
    // Test the empty string.
    PartitionIndex<GuidSet, GuidToParticipantGuid> pi;
    pi.insert("", guid1);

    GuidSet expected;
    expected.insert(guid1);

    GuidSet actual;

    actual.clear();
    pi.lookup("", actual);
    test_equal("find '' with ''", actual, expected);

    actual.clear();
    pi.lookup("*", actual);
    test_equal("find '' with '*'", actual, expected);

    actual.clear();
    pi.lookup("**", actual);
    test_equal("find '' with '**'", actual, expected);

    actual.clear();
    pi.lookup("***", actual);
    test_equal("find '' with '***'", actual, expected);

    pi.remove("", guid1);

    actual.clear();
    pi.lookup("", actual);
    test_equal("remove ''", actual, GuidSet());
  }

  {
    // Test a literal.
    PartitionIndex<GuidSet, GuidToParticipantGuid> pi;
    pi.insert("apple", guid1);

    GuidSet expected;
    expected.insert(guid1);

    GuidSet actual;

    actual.clear();
    pi.lookup("apple", actual);
    test_equal("find 'apple' with 'apple'", actual, expected);

    actual.clear();
    pi.lookup("[ab]pple", actual);
    test_equal("find 'apple' with '[ab]pple'", actual, expected);

    actual.clear();
    pi.lookup("[!b]pple", actual);
    test_equal("find 'apple' with '[!b]pple'", actual, expected);

    actual.clear();
    pi.lookup("?pple", actual);
    test_equal("find 'apple' with '?pple'", actual, expected);

    actual.clear();
    pi.lookup("**a**p**p**l**e**", actual);
    test_equal("find 'apple' with '**a**p**p**l**e**'", actual, expected);

    pi.remove("apple", guid1);

    actual.clear();
    pi.lookup("apple", actual);
    test_equal("remove 'apple'", actual, GuidSet());
  }

  {
    // Test a pattern.
    PartitionIndex<GuidSet, GuidToParticipantGuid> pi;
    pi.insert("**a[pq][!rs]?**", guid1);

    GuidSet expected;
    expected.insert(guid1);

    GuidSet actual;

    actual.clear();
    pi.lookup("apple", actual);
    test_equal("find '**a[pq][!rs]?**' with 'apple'", actual, expected);

    actual.clear();
    pi.lookup("aqple", actual);
    test_equal("find '**a[pq][!rs]?**' with 'aqple'", actual, expected);

    actual.clear();
    pi.lookup("arple", actual);
    test_equal("don't find '**a[pq][!rs]?**' with 'arple'", actual, GuidSet());

    actual.clear();
    pi.lookup("aprle", actual);
    test_equal("don't find '**a[pq][!rs]?**' with 'aprle'", actual, GuidSet());

    actual.clear();
    pi.lookup("appl", actual);
    test_equal("find '**a[pq][!rs]?**' with 'apple'", actual, expected);

    pi.remove("**a[pq][!rs]?**", guid1);

    actual.clear();
    pi.lookup("apple", actual);
    test_equal("remove '**a[pq][!rs]?**'", actual, GuidSet());
  }

  {
    // Test multiple literals and patterns.
    PartitionIndex<GuidSet, GuidToParticipantGuid> pi;
    pi.insert("apple", guid1);
    pi.insert("avocado", guid1);
    pi.insert("orange", guid2);
    pi.insert("*a*e*", guid3);
    pi.insert("?pp[lmnop][!i]", guid4);

    GuidSet expected;
    GuidSet actual;

    expected.clear();
    expected.insert(guid1);
    expected.insert(guid3);
    expected.insert(guid4);
    actual.clear();

    pi.lookup("apple", actual);
    test_equal("general find 'apple'", actual, expected);

    // Again to hit cache.
    pi.lookup("apple", actual);
    test_equal("general find 'apple'", actual, expected);

    expected.erase(guid1);
    GuidSet limits;
    limits.insert(guid2);
    limits.insert(guid3);
    limits.insert(guid4);
    actual.clear();
    pi.lookup("apple", actual, &limits);
    test_equal("limited find 'apple'", actual, expected);

    expected.clear();
    expected.insert(guid2);
    expected.insert(guid3);
    actual.clear();

    pi.lookup("orange", actual);
    test_equal("general find 'orange'", actual, expected);

    expected.clear();
    expected.insert(guid1);
    expected.insert(guid2);
    actual.clear();

    pi.lookup("*a*e*", actual);
    test_equal("general find '*a*e*'", actual, expected);

    expected.clear();
    expected.insert(guid1);
    actual.clear();

    pi.lookup("?pp[lmnop][!i]", actual);
    test_equal("general find '?pp[lmnop][!i]'", actual, expected);

    // Ensure that lookup inserts.
    expected.clear();
    expected.insert(guid1);
    expected.insert(guid4);
    actual.clear();
    actual.insert(guid4);

    pi.lookup("avocado", actual);
    test_equal("insert find 'avocado'", actual, expected);

  }
}

TEST(tools_dds_rtpsrelaylib_PartitionIndex, Identity)
{
  Identity id;
  EXPECT_EQ(id("x"), "x");
}


// The relay must match partitions the way OpenDDS endpoints do
TEST(tools_dds_rtpsrelaylib_PartitionIndex, same_as_DCPS)
{
  static const char* const names[] = {
    "", "ab", "aab", "xaab", "!!", "a-", "-", "a", "c", "[s", "s", "[ab]", "b", "\\", "a\\", "\\?",
    "*ab", "*?", "[a-]", "[c-a]", "[\\]]", "]", "[!a]*", "a[[]b", "a[b", "[s", "[[:digit:]]", "5",
    "[^a]", "\\*", "*", "?", "a\\", "*\\", "[a-\x7f]", "\x7f"
  };
  const size_t count = sizeof names / sizeof names[0];

  PartitionIndex<std::set<std::string>, Identity> pi;
  for (size_t i = 0; i < count; ++i) {
    pi.insert(names[i], names[i]);
  }

  for (size_t i = 0; i < count; ++i) {
    const bool wildcard = OpenDDS::DCPS::is_wildcard(names[i]);
    std::set<std::string> expected;
    for (size_t j = 0; j < count; ++j) {
      const bool other_wildcard = OpenDDS::DCPS::is_wildcard(names[j]);
      if (wildcard && other_wildcard) {
        continue;
      }
      if (wildcard ? OpenDDS::DCPS::wild_match(names[j], names[i]) :
          other_wildcard ? OpenDDS::DCPS::wild_match(names[i], names[j]) :
          std::string(names[i]) == names[j]) {
        expected.insert(names[j]);
      }
    }
    std::set<std::string> actual;
    pi.lookup(names[i], actual);
    EXPECT_EQ(actual, expected) << names[i];
  }
}


TEST(tools_dds_rtpsrelaylib_PartitionIndex, many_globs)
{
  PartitionIndex<std::set<std::string>, Identity> pi;
  const std::string many_globs = "*a*a*a*a*a*a*a*a*a*a*b";
  const std::string many_as(1000, 'a');
  pi.insert(many_globs, many_globs);
  pi.insert(many_as, many_as);

  std::set<std::string> actual;
  pi.lookup(many_as, actual);
  EXPECT_EQ(actual, std::set<std::string>{many_as});
  actual.clear();
  pi.lookup(many_globs, actual);
  EXPECT_TRUE(actual.empty());
}

namespace {
  bool dcps_match(const std::string& a, const std::string& b)
  {
    const bool a_wildcard = OpenDDS::DCPS::is_wildcard(a.c_str());
    const bool b_wildcard = OpenDDS::DCPS::is_wildcard(b.c_str());
    if (a_wildcard && b_wildcard) {
      return false;
    }
    if (a_wildcard || b_wildcard) {
      return a_wildcard ? OpenDDS::DCPS::wild_match(b.c_str(), a.c_str()) : OpenDDS::DCPS::wild_match(a.c_str(), b.c_str());
    }
    return a == b;
  }
}

TEST(tools_dds_rtpsrelaylib_PartitionIndex, random_same_as_DCPS)
{
  std::mt19937 rng(5385);
  const std::string special = "*?[]!-\\";
  const auto random_name = [&](int max_length) {
    std::string name;
    const int length = std::uniform_int_distribution<int>(0, max_length)(rng);
    for (int i = 0; i < length; ++i) {
      const int r = std::uniform_int_distribution<int>(0, 9)(rng);
      name += r < 6 ? "ab"[r % 2] : special[std::uniform_int_distribution<std::size_t>(0, special.size() - 1)(rng)];
    }
    return name;
  };

  for (int round = 0; round < 300; ++round) {
    const int max_length = round % 3 ? 8 : 30;
    PartitionIndex<std::set<std::string>, Identity> pi;
    std::vector<std::string> stored;
    for (int i = 0; i < 30; ++i) {
      stored.push_back(random_name(max_length));
      pi.insert(stored.back(), stored.back());
    }
    for (int i = 0; i < 5; ++i) {
      const std::string removed = stored[std::uniform_int_distribution<std::size_t>(0, stored.size() - 1)(rng)];
      pi.remove(removed, removed);
      stored.erase(std::remove(stored.begin(), stored.end(), removed), stored.end());
    }
    for (int i = 0; i < 20; ++i) {
      const std::string name = random_name(max_length);
      std::set<std::string> expected;
      for (const auto& s : stored) {
        if (dcps_match(name, s)) {
          expected.insert(s);
        }
      }
      std::set<std::string> actual;
      pi.lookup(name, actual);
      EXPECT_EQ(actual, expected) << name;
    }
  }
}

// Not run by default: --gtest_also_run_disabled_tests --gtest_filter='*PartitionIndex*benchmark*'
TEST(tools_dds_rtpsrelaylib_PartitionIndex, DISABLED_benchmark)
{
  using Index = PartitionIndex<std::set<std::string>, Identity>;
  using Clock = std::chrono::steady_clock;

  // Best average of uncached lookups of each name
  const auto report = [](const char* label, Index& index, const std::vector<std::string>& names) {
    double best = 1e30;
    for (int run = 0; run < 5; ++run) {
      std::size_t lookups = 0;
      Clock::duration total{};
      do {
        // Any insert or remove clears the lookup cache
        index.insert("flush", "flush");
        index.remove("flush", "flush");
        const auto start = Clock::now();
        for (const auto& name : names) {
          std::set<std::string> result;
          index.lookup(name, result);
        }
        total += Clock::now() - start;
        lookups += names.size();
      } while (total < std::chrono::milliseconds(100));
      best = std::min(best, std::chrono::duration<double, std::nano>(total).count() / static_cast<double>(lookups));
    }
    std::printf("%-58s %12.0f ns/lookup\n", label, best);
  };

  const auto plain = [](int r, int s, int k) {
    return "region" + std::to_string(r) + "/site" + std::to_string(s) + "/sensor" + std::to_string(k);
  };

  std::vector<std::string> stored, missing, question, one_glob, two_globs;
  for (int r = 0; r < 4; ++r) {
    for (int s = 0; s < 8; ++s) {
      for (int k = 0; k < 16; ++k) {
        stored.push_back(plain(r, s, k));
        missing.push_back(plain(r, s, k + 100));
      }
      const std::string site = "region" + std::to_string(r) + "/site" + std::to_string(s);
      question.push_back(site + "/sensor1?");
      one_glob.push_back(site + "/*");
      two_globs.push_back("region*/site" + std::to_string(s) + "/sensor*" + std::to_string(r));
    }
  }
  const std::vector<std::string> broad = {"*", "region*", "*sensor1", "*/site3/*"};

  Index plain_index, mixed_index;
  for (const auto& name : stored) {
    plain_index.insert(name, name);
    mixed_index.insert(name, name);
  }
  for (int r = 0; r < 4; ++r) {
    const std::string region = "region" + std::to_string(r);
    mixed_index.insert(region + "/*", "p");
    mixed_index.insert(region + "/site[0-3]/sensor[0-9]", "p");
    mixed_index.insert("region*/site" + std::to_string(r) + "/*", "p");
    for (int s = 0; s < 8; ++s) {
      mixed_index.insert(region + "/site" + std::to_string(s) + "/sensor1?", "p");
    }
  }

  std::printf("512 plain partitions stored\n");
  report("  plain lookup, stored names", plain_index, stored);
  report("  plain lookup, missing names", plain_index, missing);
  report("  pattern lookup, ? only (region0/site0/sensor1?)", plain_index, question);
  report("  pattern lookup, one * (region0/site0/*)", plain_index, one_glob);
  report("  pattern lookup, two * (region*/site0/sensor*0)", plain_index, two_globs);
  report("  pattern lookup, broad (*, region*, *sensor1, */site3/*)", plain_index, broad);
  std::printf("512 plain + 52 patterns stored\n");
  report("  plain lookup, stored names", mixed_index, stored);
  report("  plain lookup, missing names", mixed_index, missing);

  std::printf("Stored *a*a...*b, plain lookup of a...a\n");
  for (int globs = 5; globs <= 1001; globs = globs * 4 + 1) {
    Index index;
    std::string pattern;
    for (int i = 1; i < globs; ++i) {
      pattern += "*a";
    }
    pattern += "*b";
    index.insert(pattern, pattern);
    const std::vector<std::string> names(1, std::string(pattern.size(), 'a'));
    char label[80];
    std::snprintf(label, sizeof label, "  %d globs, %d-character name", globs, static_cast<int>(names[0].size()));
    report(label, index, names);
  }
}

#endif
