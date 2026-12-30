/*
 *
 *
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#include <gtest/gtest.h>

#include <dds/DCPS/transport/rtps_udp/RtpsSampleHeader.h>

#include <dds/DCPS/Message_Block_Ptr.h>
#include <dds/DCPS/transport/framework/ReceivedDataSample.h>

#include <cstring>

using namespace OpenDDS::DCPS;

namespace {
  template <std::size_t N>
  ACE_Message_Block* array_to_mb(const unsigned char (&array)[N])
  {
    ACE_Message_Block* mb = new ACE_Message_Block(reinterpret_cast<const char*>(array), N);
    mb->wr_ptr(N);
    return mb;
  }
}

TEST(dds_DCPS_transport_rtps_udp_RtpsSampleHeader, DataFragValid)
{
  static const unsigned char x[] = {
    0x16,0x01,0x00,0x00, // Submessage Header: DATA_FRAG, FLAG_E, 0 octets to next hdr
    0x00,0x00,0x1c,0x00, // extraFlags, octetsToInlineQoS
    0x00,0x00,0x00,0x00, // readerId
    0x00,0x01,0x02,0x03, // writerId
    0x00,0x00,0x00,0x00, // seq#-high
    0x01,0x00,0x00,0x00, // seq#-low
    0x01,0x00,0x00,0x00, // frag#-start
    0x01,0x00,0x00,0x04, // numFrags, fragSize
    0x99,0x00,0x00,0x00, // sampleSize
  };
  Message_Block_Ptr mb(array_to_mb(x));
  RtpsSampleHeader rsh;
  rsh.pdu_remaining(0x99 + sizeof x);
  rsh = *mb;
  ASSERT_TRUE(rsh.valid());
}

TEST(dds_DCPS_transport_rtps_udp_RtpsSampleHeader, DataFragInvalidSize)
{
  static const unsigned char x[] = {
    0x16,0x01,0x00,0x00, // Submessage Header: DATA_FRAG, FLAG_E, 0 octets to next hdr
    0x00,0x00,0x1c,0x00, // extraFlags, octetsToInlineQoS
    0x00,0x00,0x00,0x00, // readerId
    0x00,0x01,0x02,0x03, // writerId
    0x00,0x00,0x00,0x00, // seq#-high
    0x01,0x00,0x00,0x00, // seq#-low
    0x01,0x00,0x00,0x00, // frag#-start
    0x01,0x00,0x00,0x00, // numFrags, fragSize
    0x99,0x00,0x00,0x00, // sampleSize
  };
  Message_Block_Ptr mb(array_to_mb(x));
  RtpsSampleHeader rsh;
  rsh.pdu_remaining(0x99 + sizeof x);
  rsh = *mb;
  ASSERT_FALSE(rsh.valid());
}

TEST(dds_DCPS_transport_rtps_udp_RtpsSampleHeader, DataFragInvalidStart)
{
  static const unsigned char x[] = {
    0x16,0x01,0x00,0x00, // Submessage Header: DATA_FRAG, FLAG_E, 0 octets to next hdr
    0x00,0x00,0x1c,0x00, // extraFlags, octetsToInlineQoS
    0x00,0x00,0x00,0x00, // readerId
    0x00,0x01,0x02,0x03, // writerId
    0x00,0x00,0x00,0x00, // seq#-high
    0x01,0x00,0x00,0x00, // seq#-low
    0x00,0x00,0x00,0x00, // frag#-start
    0x01,0x00,0x00,0x04, // numFrags, fragSize
    0x99,0x00,0x00,0x00, // sampleSize
  };
  Message_Block_Ptr mb(array_to_mb(x));
  RtpsSampleHeader rsh;
  rsh.pdu_remaining(0x99 + sizeof x);
  rsh = *mb;
  ASSERT_FALSE(rsh.valid());
}

TEST(dds_DCPS_transport_rtps_udp_RtpsSampleHeader, DataFragInvalidEnd)
{
  static const unsigned char x[] = {
    0x16,0x01,0x00,0x00, // Submessage Header: DATA_FRAG, FLAG_E, 0 octets to next hdr
    0x00,0x00,0x1c,0x00, // extraFlags, octetsToInlineQoS
    0x00,0x00,0x00,0x00, // readerId
    0x00,0x01,0x02,0x03, // writerId
    0x00,0x00,0x00,0x00, // seq#-high
    0x01,0x00,0x00,0x00, // seq#-low
    0x00,0x00,0x00,0x00, // frag#-start
    0x02,0x00,0x00,0x04, // numFrags, fragSize
    0x99,0x00,0x00,0x00, // sampleSize
  };
  Message_Block_Ptr mb(array_to_mb(x));
  RtpsSampleHeader rsh;
  rsh.pdu_remaining(0x99 + sizeof x);
  rsh = *mb;
  ASSERT_FALSE(rsh.valid());
}

TEST(dds_DCPS_transport_rtps_udp_RtpsSampleHeader, DataFragStartNumOverflow)
{
  static const unsigned char x[] = {
    0x16,0x01,0x00,0x00, // Submessage Header: DATA_FRAG, FLAG_E, 0 octets to next hdr
    0x00,0x00,0x1c,0x00, // extraFlags, octetsToInlineQoS
    0x00,0x00,0x00,0x00, // readerId
    0x00,0x01,0x02,0x03, // writerId
    0x00,0x00,0x00,0x00, // seq#-high
    0x01,0x00,0x00,0x00, // seq#-low
    0xff,0xff,0xff,0xff, // frag#-start
    0x02,0x00,0x00,0x04, // numFrags, fragSize
    0x99,0x00,0x00,0x00, // sampleSize
  };
  Message_Block_Ptr mb(array_to_mb(x));
  RtpsSampleHeader rsh;
  rsh.pdu_remaining(0x99 + sizeof x);
  rsh = *mb;
  ASSERT_FALSE(rsh.valid());
}

TEST(dds_DCPS_transport_rtps_udp_RtpsSampleHeader, DataFragInvalidEndAfterStart)
{
  static const unsigned char x[] = {
    0x16,0x01,0x00,0x00, // Submessage Header: DATA_FRAG, FLAG_E, 0 octets to next hdr
    0x00,0x00,0x1c,0x00, // extraFlags, octetsToInlineQoS
    0x00,0x00,0x00,0x00, // readerId
    0x00,0x01,0x02,0x03, // writerId
    0x00,0x00,0x00,0x00, // seq#-high
    0x01,0x00,0x00,0x00, // seq#-low
    0x01,0x00,0x00,0x00, // frag#-start
    0x02,0x00,0x00,0x04, // numFrags, fragSize
    0x99,0x00,0x00,0x00, // sampleSize
  };
  Message_Block_Ptr mb(array_to_mb(x));
  RtpsSampleHeader rsh;
  rsh.pdu_remaining(0x99 + sizeof x);
  rsh = *mb;
  ASSERT_FALSE(rsh.valid());
}

TEST(dds_DCPS_transport_rtps_udp_RtpsSampleHeader, DataFragValidLastFragmentAtMax)
{
  static const unsigned char x[] = {
    0x16,0x01,0x00,0x00, // Submessage Header: DATA_FRAG, FLAG_E, 0 octets to next hdr
    0x00,0x00,0x1c,0x00, // extraFlags, octetsToInlineQoS
    0x00,0x00,0x00,0x00, // readerId
    0x00,0x01,0x02,0x03, // writerId
    0x00,0x00,0x00,0x00, // seq#-high
    0x01,0x00,0x00,0x00, // seq#-low
    0xff,0xff,0xff,0xff, // frag#-start
    0x01,0x00,0x01,0x00, // numFrags, fragSize
    0xff,0xff,0xff,0xff, // sampleSize
  };
  Message_Block_Ptr mb(array_to_mb(x));
  RtpsSampleHeader rsh;
  rsh.pdu_remaining(1 + sizeof x);
  rsh = *mb;
  ASSERT_TRUE(rsh.valid());
}

TEST(dds_DCPS_transport_rtps_udp_RtpsSampleHeader, DataFragLastFragmentSizeOverflow)
{
  static const unsigned char x[] = {
    0x16,0x01,0x22,0x00, // DATA_FRAG, FLAG_E, 34 octets to next header
    0x00,0x00,0x1c,0x00, // extraFlags, octetsToInlineQoS
    0x00,0x00,0x00,0x00, // readerId
    0x00,0x01,0x02,0x03, // writerId
    0x00,0x00,0x00,0x00, // seq#-high
    0x01,0x00,0x00,0x00, // seq#-low
    0x00,0x00,0x00,0x80, // frag#-start
    0x01,0x00,0x02,0x00, // numFrags, fragSize
    0xff,0xff,0xff,0xff, // sampleSize
    0x01,0x02,           // fragment payload
  };
  Message_Block_Ptr mb(array_to_mb(x));
  RtpsSampleHeader rsh(*mb);
  ASSERT_TRUE(rsh.valid());
  ReceivedDataSample rds(*mb);
  ASSERT_TRUE(rsh.into_received_data_sample(rds));
  // Fragment 2^31 of size 2 ends at 2^32, so it's the last fragment.
  EXPECT_FALSE(rds.header_.more_fragments_);
}

TEST(dds_DCPS_transport_rtps_udp_RtpsSampleHeader, SubmessageHeaderTooShort)
{
  static const unsigned char x[] = {
    0x15, 0x05, 0x28 // less than an RTPS submessage header
  };
  Message_Block_Ptr mb(array_to_mb(x));
  RtpsSampleHeader rsh;
  rsh.pdu_remaining(sizeof x);
  rsh = *mb;
  EXPECT_FALSE(rsh.valid());
  EXPECT_EQ(0u, rsh.get_serialized_size());
}

TEST(dds_DCPS_transport_rtps_udp_RtpsSampleHeader, ReadPointerPastWritePointer)
{
  static const unsigned char valid[] = {
    0x16,0x01,0x00,0x00, // Submessage Header: DATA_FRAG, FLAG_E, 0 octets to next hdr
    0x00,0x00,0x1c,0x00, // extraFlags, octetsToInlineQoS
    0x00,0x00,0x00,0x00, // readerId
    0x00,0x01,0x02,0x03, // writerId
    0x00,0x00,0x00,0x00, // seq#-high
    0x01,0x00,0x00,0x00, // seq#-low
    0x01,0x00,0x00,0x00, // frag#-start
    0x01,0x00,0x00,0x04, // numFrags, fragSize
    0x99,0x00,0x00,0x00, // sampleSize
  };
  Message_Block_Ptr valid_mb(array_to_mb(valid));
  RtpsSampleHeader rsh;
  rsh.pdu_remaining(0x99 + sizeof valid);
  rsh = *valid_mb;
  ASSERT_TRUE(rsh.valid());
  ASSERT_LT(0u, rsh.get_serialized_size());

  ACE_Message_Block invalid_mb(8);
  std::memcpy(invalid_mb.wr_ptr(), valid, 4);
  invalid_mb.wr_ptr(4);
  invalid_mb.rd_ptr(invalid_mb.wr_ptr() + 1);
  ASSERT_GT(invalid_mb.rd_ptr(), invalid_mb.wr_ptr());

  rsh.pdu_remaining(4);
  rsh = invalid_mb;
  EXPECT_FALSE(rsh.valid());
  EXPECT_EQ(0u, rsh.get_serialized_size());
}

TEST(dds_DCPS_transport_rtps_udp_RtpsSampleHeader, DataFragConversionBoundsPayload)
{
  static const unsigned char x[] = {
    0x16,0x01,0x28,0x00, // DATA_FRAG, FLAG_E, 40 octets to next header
    0x00,0x00,0x1c,0x00, // extraFlags, octetsToInlineQoS
    0x00,0x00,0x00,0x00, // readerId
    0x00,0x01,0x02,0x03, // writerId
    0x00,0x00,0x00,0x00, // seq#-high
    0x01,0x00,0x00,0x00, // seq#-low
    0x01,0x00,0x00,0x00, // frag#-start
    0x01,0x00,0x08,0x00, // numFrags, fragSize
    0x10,0x00,0x00,0x00, // sampleSize
    0x00,0x01,0x00,0x00, // CDR encapsulation
    0x01,0x02,0x03,0x04, // fragment payload
    0x01,0x01,0x04,0x00, // PAD submessage
    0x00,0x00,0x00,0x00,
  };
  Message_Block_Ptr mb(array_to_mb(x));
  RtpsSampleHeader rsh(*mb);
  ASSERT_TRUE(rsh.valid());
  ASSERT_EQ(8u, rsh.message_length());
  char* const rd = mb->rd_ptr();
  char* const wr = mb->wr_ptr();
  ReceivedDataSample rds(*mb);
  ASSERT_TRUE(rsh.into_received_data_sample(rds));
  EXPECT_EQ(8u, rds.data_length());
  EXPECT_EQ(8u, rds.header_.message_length_);
  EXPECT_EQ(4, rds.peek(7));
  EXPECT_EQ(rd, mb->rd_ptr());
  EXPECT_EQ(wr, mb->wr_ptr());

  ReceivedDataSample short_sample(*mb);
  ASSERT_TRUE(short_sample.truncate(7));
  EXPECT_FALSE(rsh.into_received_data_sample(short_sample));
  EXPECT_EQ(7u, short_sample.data_length());
}
