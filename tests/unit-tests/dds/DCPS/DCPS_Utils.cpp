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
  EXPECT_TRUE(wild_match("[a-c", "[a-c"));
  EXPECT_FALSE(wild_match("x", "[!]"));
  EXPECT_TRUE(wild_match("[!]", "[!]"));
  EXPECT_TRUE(wild_match("][", "]["));
  EXPECT_TRUE(wild_match("[a[b", "[a[b"));
  // Other classes in the pattern still work.
  EXPECT_TRUE(wild_match("b[a", "[ab]\\[a"));
  EXPECT_TRUE(wild_match("b[", "[ab]["));
  EXPECT_FALSE(wild_match("[ab][", "[ab]["));
  EXPECT_TRUE(wild_match("ax[", "[ab]x["));
  EXPECT_TRUE(wild_match("p1[", "p[0-9]["));
  EXPECT_FALSE(wild_match("px[", "p[0-9]["));
  EXPECT_TRUE(wild_match("[", "[[]"));
  EXPECT_FALSE(wild_match("a", "a\\"));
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

TEST(dds_DCPS_DCPS_Utils, matching_partitions_fnmatch)
{
  DDS::PartitionQosPolicy pub;
  DDS::PartitionQosPolicy sub;
  pub.name.length(1);
  sub.name.length(1);

  pub.name[0] = "*ab";
  sub.name[0] = "aab";
  EXPECT_TRUE(matching_partitions(pub, sub));

  // Names that aren't patterns are compared as is
  pub.name[0] = "[s";
  sub.name[0] = "[s";
  EXPECT_TRUE(matching_partitions(pub, sub));
  pub.name[0] = "a\\";
  sub.name[0] = "a\\";
  EXPECT_TRUE(matching_partitions(pub, sub));

  // Two patterns never match
  pub.name[0] = "a*";
  sub.name[0] = "a*";
  EXPECT_FALSE(matching_partitions(pub, sub));
}
