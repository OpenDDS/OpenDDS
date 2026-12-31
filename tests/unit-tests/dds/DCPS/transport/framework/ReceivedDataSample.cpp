/*
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#include <gtest/gtest.h>

#include "dds/DCPS/transport/framework/ReceivedDataSample.h"

#include <ace/Malloc_Allocator.h>

#include <cstring>

using namespace OpenDDS::DCPS;

TEST(dds_DCPS_transport_framework_ReceivedDataSample, defctor)
{
  ReceivedDataSample rds;
  EXPECT_FALSE(rds.has_data());
  EXPECT_EQ(0u, rds.data_length());
}

namespace {
  template<size_t N>
  void fill(char (&buffer)[N], char start = 0)
  {
    for (size_t i = 0; i < N; ++i) {
      buffer[i] = start + static_cast<char>(i);
    }
  }

  bool check(const char* data, size_t length, size_t expected)
  {
    if (length != expected) {
      return false;
    }
    for (size_t i = 0; i < length; ++i) {
      if (data[i] != static_cast<char>(i)) {
        return false;
      }
    }
    return true;
  }
}

TEST(dds_DCPS_transport_framework_ReceivedDataSample, msgblock)
{
  char buffer[32];
  fill(buffer);
  ACE_Message_Block mb(buffer, sizeof buffer);
  mb.wr_ptr(sizeof buffer);
  ReceivedDataSample rds(mb);
  EXPECT_TRUE(rds.has_data());
  EXPECT_EQ(sizeof buffer, rds.data_length());

  Message_Block_Ptr data(rds.data());
  EXPECT_TRUE(check(data->rd_ptr(), data->length(), sizeof buffer));

  ReceivedDataSample rds2(rds);
  rds2.clear();
  EXPECT_FALSE(rds2.has_data());
  EXPECT_EQ(0u, rds2.data_length());

  rds = rds2;
  EXPECT_FALSE(rds.has_data());
  EXPECT_EQ(0u, rds.data_length());
}

TEST(dds_DCPS_transport_framework_ReceivedDataSample, alloc)
{
  char buffer[32];
  fill(buffer);
  ACE_Message_Block mb(buffer, sizeof buffer);
  mb.wr_ptr(sizeof buffer);

  ReceivedDataSample rds(mb);
  EXPECT_TRUE(rds.has_data());
  EXPECT_EQ(sizeof buffer, rds.data_length());

  ACE_New_Allocator alloc;
  Message_Block_Ptr data(rds.data(&alloc));
  EXPECT_TRUE(check(data->rd_ptr(), data->length(), sizeof buffer));
  ACE_Allocator* allocators[3];
  data->access_allocators(allocators[0], allocators[1], allocators[2]);
  EXPECT_EQ(static_cast<ACE_Allocator*>(&alloc), allocators[2]);
}

TEST(dds_DCPS_transport_framework_ReceivedDataSample, cont)
{
  char buffer1[32], buffer2[64];
  fill(buffer1);
  fill(buffer2);
  ACE_Message_Block mb1(buffer1, sizeof buffer1);
  mb1.wr_ptr(sizeof buffer1);
  ACE_Message_Block mb2(buffer2, sizeof buffer2);
  mb2.wr_ptr(sizeof buffer2);
  mb1.cont(&mb2);

  ReceivedDataSample rds(mb1);
  EXPECT_TRUE(rds.has_data());
  EXPECT_EQ(sizeof buffer1 + sizeof buffer2, rds.data_length());

  Message_Block_Ptr data(rds.data());
  EXPECT_TRUE(check(data->rd_ptr(), data->length(), sizeof buffer1));
  const ACE_Message_Block* const c = data->cont();
  EXPECT_TRUE(c);
  EXPECT_TRUE(check(c->rd_ptr(), c->length(), sizeof buffer2));
}

TEST(dds_DCPS_transport_framework_ReceivedDataSample, ser_copy_peek)
{
  char buffer1[32], buffer2[64];
  fill(buffer1);
  fill(buffer2, sizeof buffer1);
  ACE_Message_Block mb1(buffer1, sizeof buffer1);
  mb1.wr_ptr(sizeof buffer1);
  ACE_Message_Block mb2(buffer2, sizeof buffer2);
  mb2.wr_ptr(sizeof buffer2);
  mb1.cont(&mb2);

  ReceivedDataSample rds(mb1);
  EXPECT_TRUE(rds.has_data());
  EXPECT_EQ(sizeof buffer1 + sizeof buffer2, rds.data_length());

  ACE_Message_Block mb_out(rds.data_length());
  Serializer ser(&mb_out, Encoding::KIND_XCDR2);
  EXPECT_TRUE(rds.write_data(ser));
  EXPECT_TRUE(check(mb_out.rd_ptr(), mb_out.length(), rds.data_length()));

  const DDS::OctetSeq seq(rds.copy_data());
  EXPECT_EQ(rds.data_length(), seq.length());
  EXPECT_EQ(0, std::memcmp(mb_out.rd_ptr(), seq.get_buffer(), seq.length()));

  EXPECT_EQ(1u, rds.peek(1));
  EXPECT_EQ(32u, rds.peek(32));
}

TEST(dds_DCPS_transport_framework_ReceivedDataSample, modifiers)
{
  char buffer1[32];
  fill(buffer1);
  ACE_Message_Block mb1(buffer1, sizeof buffer1);
  mb1.wr_ptr(sizeof buffer1);
  ReceivedDataSample rds1(mb1);

  char buffer2[32];
  fill(buffer2);
  ACE_Message_Block mb2(buffer2, sizeof buffer2);
  mb2.wr_ptr(sizeof buffer2);
  ReceivedDataSample rds2(mb2);

  ReceivedDataSample rds1a(rds1);
  ReceivedDataSample rds2a(rds2);
  rds2a.prepend(rds1a);
  EXPECT_TRUE(rds2a.has_data());
  EXPECT_EQ(sizeof buffer1 + sizeof buffer2, rds2a.data_length());
  EXPECT_FALSE(rds1a.has_data());
  {
    Message_Block_Ptr data(rds2a.data());
    EXPECT_TRUE(check(data->rd_ptr(), data->length(), sizeof buffer1));
    const ACE_Message_Block* const c = data->cont();
    EXPECT_TRUE(c);
    EXPECT_TRUE(check(c->rd_ptr(), c->length(), sizeof buffer2));
  }

  ReceivedDataSample rds1b(rds1);
  ReceivedDataSample rds2b(rds2);
  rds1b.append(rds2b);
  EXPECT_TRUE(rds1b.has_data());
  EXPECT_EQ(sizeof buffer1 + sizeof buffer2, rds1b.data_length());
  EXPECT_FALSE(rds2b.has_data());
  {
    Message_Block_Ptr data(rds1b.data());
    EXPECT_TRUE(check(data->rd_ptr(), data->length(), sizeof buffer1));
    const ACE_Message_Block* const c = data->cont();
    EXPECT_TRUE(c);
    EXPECT_TRUE(check(c->rd_ptr(), c->length(), sizeof buffer2));
  }

  rds1.append(buffer2, sizeof buffer2);
  {
    Message_Block_Ptr data(rds1.data());
    EXPECT_TRUE(check(data->rd_ptr(), data->length(), sizeof buffer1));
    const ACE_Message_Block* const c = data->cont();
    EXPECT_TRUE(c);
    EXPECT_TRUE(check(c->rd_ptr(), c->length(), sizeof buffer2));
  }

  rds2.replace(buffer1, sizeof buffer1);
  Message_Block_Ptr data(rds2.data());
  EXPECT_TRUE(check(data->rd_ptr(), data->length(), sizeof buffer1));
}

TEST(dds_DCPS_transport_framework_ReceivedDataSample, truncate)
{
  Message_Block_Ptr mb(new ACE_Message_Block(8));
  mb->copy("abcdefgh", 8);
  mb->rd_ptr(2);
  ReceivedDataSample rds(*mb);
  const ReceivedDataSample original(rds);
  EXPECT_FALSE(rds.truncate(7));
  EXPECT_EQ(6u, rds.data_length());
  EXPECT_TRUE(rds.truncate(6));
  EXPECT_TRUE(rds.truncate(3));
  EXPECT_EQ(3u, rds.data_length());
  EXPECT_EQ('c', rds.peek(0));
  EXPECT_EQ('e', rds.peek(2));
  EXPECT_EQ(6u, original.data_length());
  EXPECT_EQ(mb->base() + 2, mb->rd_ptr());
  EXPECT_EQ(mb->base() + 8, mb->wr_ptr());
  mb.reset();
  EXPECT_EQ('e', rds.peek(2));
  EXPECT_TRUE(rds.truncate(0));
  EXPECT_FALSE(rds.has_data());
}

TEST(dds_DCPS_transport_framework_ReceivedDataSample, truncateChain)
{
  Message_Block_Ptr mb(new ACE_Message_Block(4));
  mb->copy("abcd", 4);
  mb->cont(new ACE_Message_Block(4));
  mb->cont()->copy("efgh", 4);
  mb->cont()->cont(new ACE_Message_Block(size_t(0)));
  ReceivedDataSample rds(*mb);
  EXPECT_TRUE(rds.truncate(6));
  EXPECT_EQ(6u, rds.data_length());
  EXPECT_EQ('f', rds.peek(5));
  EXPECT_TRUE(rds.truncate(4));
  Message_Block_Ptr data(rds.data());
  ASSERT_TRUE(data.get());
  EXPECT_EQ(4u, data->length());
  EXPECT_FALSE(data->cont());
  EXPECT_EQ(8u, mb->total_length());
  EXPECT_TRUE(rds.truncate(2));
  EXPECT_EQ('b', rds.peek(1));
}

TEST(dds_DCPS_transport_framework_ReceivedDataSample, truncateEmpty)
{
  ReceivedDataSample rds;
  EXPECT_FALSE(rds.truncate(1));
  EXPECT_TRUE(rds.truncate(0));
  EXPECT_FALSE(rds.has_data());
  ACE_Message_Block mb(size_t(0));
  rds = ReceivedDataSample(mb);
  EXPECT_TRUE(rds.has_data());
  EXPECT_TRUE(rds.truncate(0));
  EXPECT_FALSE(rds.has_data());
}

namespace {
  // The payload of a sample that was filled by fill(), so byte i of the whole
  // payload is char(i), checked starting at the given offset into it.
  bool check_range(const ReceivedDataSample& rds, size_t expected_length, size_t offset)
  {
    if (rds.data_length() != expected_length) {
      return false;
    }
    for (size_t i = 0; i < expected_length; ++i) {
      if (rds.peek(i) != static_cast<unsigned char>(offset + i)) {
        return false;
      }
    }
    return true;
  }
}

TEST(dds_DCPS_transport_framework_ReceivedDataSample, fragmentRange)
{
  char buffer[1000];
  fill(buffer);
  ACE_Message_Block mb(buffer, sizeof buffer);
  mb.wr_ptr(sizeof buffer);

  ReceivedDataSample rds(mb);
  rds.fragment_size_ = 100;

  ReceivedDataSample head(rds.get_fragment_range(0, 4));
  EXPECT_EQ(100u, head.fragment_size_);
  EXPECT_TRUE(check_range(head, 500, 0));
  ReceivedDataSample tail(rds.get_fragment_range(5));
  EXPECT_TRUE(check_range(tail, 500, 500));
  ReceivedDataSample middle(rds.get_fragment_range(3, 6));
  EXPECT_TRUE(check_range(middle, 400, 300));
  ReceivedDataSample all(rds.get_fragment_range(0, 9));
  EXPECT_TRUE(check_range(all, sizeof buffer, 0));
  ReceivedDataSample rest(rds.get_fragment_range(0));
  EXPECT_TRUE(check_range(rest, sizeof buffer, 0));
  ReceivedDataSample none(rds.get_fragment_range(5, 2));
  EXPECT_FALSE(none.has_data());
}

TEST(dds_DCPS_transport_framework_ReceivedDataSample, fragmentRangeChain)
{
  char buffer[1000];
  fill(buffer);
  ACE_Message_Block mb1(buffer, 300);
  mb1.wr_ptr(300);
  ACE_Message_Block mb2(buffer + 300, sizeof buffer - 300);
  mb2.wr_ptr(sizeof buffer - 300);
  mb1.cont(&mb2);

  ReceivedDataSample rds(mb1);
  rds.fragment_size_ = 100;

  // The range ends in the second block
  ReceivedDataSample head(rds.get_fragment_range(0, 4));
  EXPECT_TRUE(check_range(head, 500, 0));
  // The range ends on the block boundary
  ReceivedDataSample first(rds.get_fragment_range(0, 2));
  EXPECT_TRUE(check_range(first, 300, 0));
  // The range starts and ends in the second block
  ReceivedDataSample late(rds.get_fragment_range(4, 5));
  EXPECT_TRUE(check_range(late, 200, 400));
  ReceivedDataSample tail(rds.get_fragment_range(4));
  EXPECT_TRUE(check_range(tail, 600, 400));

  // fragment_size_ is carried over, so a piece can be split again
  ReceivedDataSample again(head.get_fragment_range(2));
  EXPECT_TRUE(check_range(again, 300, 200));
}
