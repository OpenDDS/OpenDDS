#include <dds/DCPS/DCPS_Utils.h>

#include <gtest/gtest.h>

using namespace OpenDDS::DCPS;

TEST(dds_DCPS_DCPS_Utils, wild_match_classes)
{
  EXPECT_TRUE(wild_match("abc", "a?c"));
  EXPECT_TRUE(wild_match("b", "[abc]"));
  EXPECT_FALSE(wild_match("d", "[abc]"));
  EXPECT_TRUE(wild_match("d", "[!abc]"));
  EXPECT_TRUE(wild_match("b", "[a-c]"));
  EXPECT_TRUE(wild_match("-", "[a-]"));
  EXPECT_TRUE(wild_match("]", "[]]"));
  EXPECT_TRUE(wild_match("x", "[!]]"));
  EXPECT_FALSE(wild_match("]", "[!]]"));
  EXPECT_TRUE(wild_match("[s", "\\[s"));
}

TEST(dds_DCPS_DCPS_Utils, wild_match_unclosed_class)
{
  // Without a closing ']', '[' is a plain character.
  EXPECT_FALSE(wild_match("s", "[s"));
  EXPECT_TRUE(wild_match("[s", "[s"));
  EXPECT_FALSE(wild_match("x", "[!"));
  EXPECT_TRUE(wild_match("[!", "[!"));
  EXPECT_FALSE(wild_match("]", "[]"));
  EXPECT_TRUE(wild_match("[]", "[]"));
  EXPECT_FALSE(wild_match("b", "[a-c"));
  EXPECT_FALSE(wild_match("secret", "[s*"));
  EXPECT_TRUE(wild_match("[secret", "[s*"));
  EXPECT_TRUE(wild_match("b[a", "[ab]\\[a"));
  EXPECT_FALSE(wild_match("b", "[ab]["));
  EXPECT_TRUE(wild_match("[ab][", "[ab]["));
}

TEST(dds_DCPS_DCPS_Utils, matching_partitions_unclosed_class)
{
  DDS::PartitionQosPolicy pub;
  DDS::PartitionQosPolicy sub;
  pub.name.length(1);
  sub.name.length(1);

  pub.name[0] = "[ab]c";
  sub.name[0] = "bc";
  EXPECT_TRUE(matching_partitions(pub, sub));

  pub.name[0] = "[!";
  sub.name[0] = "x";
  EXPECT_FALSE(matching_partitions(pub, sub));
  EXPECT_FALSE(matching_partitions(sub, pub));

  pub.name[0] = "[s*";
  sub.name[0] = "secret";
  EXPECT_FALSE(matching_partitions(pub, sub));
}
