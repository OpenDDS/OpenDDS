#include <dds/DCPS/DataWriterImpl.h>

#include <gtest/gtest.h>

using OpenDDS::DCPS::SerializedSizeBound;
using OpenDDS::DCPS::max_preallocated_sample_bound;
using OpenDDS::DCPS::preallocation_bound;

TEST(dds_DCPS_DataWriterImpl, preallocation_bound_keeps_small_bounds)
{
  EXPECT_EQ("100", preallocation_bound(SerializedSizeBound(100)).to_string());
  const SerializedSizeBound at_limit = preallocation_bound(SerializedSizeBound(max_preallocated_sample_bound));
  ASSERT_TRUE(at_limit);
  EXPECT_EQ(max_preallocated_sample_bound, at_limit.get());
}

TEST(dds_DCPS_DataWriterImpl, preallocation_bound_drops_large_bounds)
{
  EXPECT_FALSE(preallocation_bound(SerializedSizeBound(max_preallocated_sample_bound + 1)));
  EXPECT_FALSE(preallocation_bound(SerializedSizeBound(4000000)));
}

TEST(dds_DCPS_DataWriterImpl, preallocation_bound_keeps_unbounded)
{
  EXPECT_FALSE(preallocation_bound(SerializedSizeBound()));
}
