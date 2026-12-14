#ifdef OPENDDS_HAS_CXX11

#include <dds/rtpsrelaylib/PartitionIndex.h>

#include <dds/DCPS/DCPS_Utils.h>

#include <gtest/gtest.h>

#include <set>
#include <string>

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

#endif
