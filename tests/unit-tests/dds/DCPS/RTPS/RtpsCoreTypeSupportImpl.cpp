/*
 *
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#include <dds/DdsDcpsCoreTypeSupportImpl.h>

#include <dds/DCPS/Serializer.h>

#include <dds/DCPS/RTPS/RtpsCoreC.h>
#include <dds/DCPS/RTPS/RtpsCoreTypeSupportImpl.h>

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace OpenDDS::DCPS;
using namespace OpenDDS::RTPS;

TEST(RtpsCoreTypeSupportImpl, PropertyQosPolicy)
{
  DDS::PropertySeq pseq(1);
  pseq.length(1);
  pseq[0].name = "test";
  pseq[0].value = "test";
  pseq[0].propagate = true;

  DDS::BinaryPropertySeq bseq(1);
  bseq.length(1);
  bseq[0].name = "test";
  bseq[0].value.length(1);
  bseq[0].value[0] = 99;
  bseq[0].propagate = true;

  const DDS::PropertyQosPolicy pqos = {pseq, bseq};
  Parameter param;
  param.property(pqos);

  static const Encoding enc(Encoding::KIND_XCDR1);
  const size_t size = serialized_size(enc, param) + 3 /*serializer may add padding*/;

  {
    ACE_Message_Block mb_property_qos_security(size);
    Serializer ser_in(&mb_property_qos_security, enc);
    ASSERT_TRUE(ser_in << param);

    Serializer ser_out(&mb_property_qos_security, enc);
    Parameter out_param;
    ASSERT_TRUE(ser_out >> out_param);
    ASSERT_EQ(out_param._d(), PID_PROPERTY_LIST);
    const DDS::PropertyQosPolicy& out_qos = out_param.property();
    ASSERT_EQ(out_qos.value.length(), 1u);
    ASSERT_STREQ(out_qos.value[0].name, "test");
    ASSERT_STREQ(out_qos.value[0].value, "test");
    ASSERT_EQ(out_qos.binary_value.length(), 1u);
    ASSERT_STREQ(out_qos.binary_value[0].name, "test");
    ASSERT_EQ(out_qos.binary_value[0].value.length(), 1u);
    ASSERT_EQ(out_qos.binary_value[0].value[0], 99);
  }

  // In the RTPS spec, PropertyQosPolicy has just the PropertySeq
  // (doesn't have the BinaryPropertySeq), so serializing the PropertySeq
  // is equivalent to that definition of the PropertyQosPolicy
  {
    ACE_Message_Block mb_property_qos_rtps(size);
    Serializer ser(&mb_property_qos_rtps, enc);
    ASSERT_TRUE(ser << param._d());
    const size_t size_in_param = serialized_size(enc, pseq);
    const size_t post_pad = 4 - (size_in_param % 4);
    const size_t total_size = size_in_param + ((post_pad < 4) ? post_pad : 0);
    ASSERT_TRUE(ser << ACE_CDR::UShort(total_size));
    ASSERT_TRUE(ser << pseq);
    if (post_pad < 4) {
      static const ACE_CDR::Octet padding[3] = {0};
      ASSERT_TRUE(ser.write_octet_array(padding, ACE_CDR::ULong(post_pad)));
    }

    Serializer ser_out(&mb_property_qos_rtps, enc);
    Parameter out_param;
    ASSERT_TRUE(ser_out >> out_param);
    ASSERT_EQ(out_param._d(), PID_PROPERTY_LIST);
    const DDS::PropertyQosPolicy& out_qos = out_param.property();
    ASSERT_EQ(out_qos.value.length(), 1u);
    ASSERT_STREQ(out_qos.value[0].name, "test");
    ASSERT_STREQ(out_qos.value[0].value, "test");
    ASSERT_EQ(out_qos.binary_value.length(), 0u);
  }
}


// ---------- ---------- ---------- ---------- ----------
void set_Parameter_user_data(Parameter& p, const std::string& user_data)
{
  DDS::UserDataQosPolicy ud_qos;
  ud_qos.value.length(static_cast<CORBA::ULong>(user_data.length()));
  for (CORBA::ULong i = 0; i < ud_qos.value.length(); ++i) {
    ud_qos.value[i] = user_data[i];
  }
  p.user_data(ud_qos);
}

bool insert_Parameter_user_data(Serializer& s, const std::string& user_data)
{
  Parameter p;
  set_Parameter_user_data(p, user_data);
  return s << p;
}

void extract_Parameter_user_data(const std::string& user_data)
{
  const CORBA::ULong length = static_cast<CORBA::ULong>(user_data.length());
  ACE_Message_Block mb(length + 128);
  Serializer s(&mb, Encoding(Encoding::KIND_XCDR1));
  ASSERT_TRUE(insert_Parameter_user_data(s, user_data));

  Parameter p;
  ASSERT_TRUE(s >> p);

  ASSERT_EQ(p._d(), PID_USER_DATA);
  DDS::UserDataQosPolicy ud_qos = p.user_data();
  ASSERT_EQ(ud_qos.value.length(), length);
  for (CORBA::ULong i = 0; i < length; ++i) {
    EXPECT_EQ(ud_qos.value[i], user_data[i]);
  }
}

// ---------- ---------- ---------- ---------- ----------
template <typename Seq, typename Element>
bool insert_sequence(Serializer& s, const std::vector<Element>& v)
{
  const CORBA::ULong length = static_cast<CORBA::ULong>(v.size());
  Seq seq;
  seq.length(length);
  for (CORBA::ULong i = 0; i < length; ++i) {
    seq[i] = v[i];
  }
  return s << seq;
}

template <typename Seq, typename Element>
void extract_sequence(Serializer& s, const std::vector<Element>& v)
{
  const CORBA::ULong length = static_cast<CORBA::ULong>(v.size());
  Seq seq;
  ASSERT_TRUE(s >> seq);
  ASSERT_EQ(seq.length(), length);
  for (CORBA::ULong i = 0; i < length; ++i) {
    EXPECT_EQ(seq[i], v[i]);
  }
}

template <typename Seq>
bool extract_sequence_with_unverified_length(const CORBA::ULong length = 0)
{
  const CORBA::ULong data[] = {length, 1000};
  ACE_Message_Block mb(512);
  mb.copy((const char*)data, sizeof(data));
  Serializer s(&mb, Encoding(Encoding::KIND_XCDR1));

  Seq seq;
  return s >> seq;
}

// ---------- ---------- ---------- ---------- ----------
void extract_FilterResult_t(const std::vector<CORBA::Long>& v)
{
  ACE_Message_Block mb(1024);
  Serializer s(&mb, Encoding(Encoding::KIND_XCDR1));
  ASSERT_TRUE((insert_sequence<FilterResult_t, CORBA::Long>(s, v)));

  extract_sequence<FilterResult_t, CORBA::Long>(s, v);
}

// ---------- ---------- ---------- ---------- ----------
TEST(RtpsCoreTypeSupportImpl, InsertParameter)
{
  ACE_Message_Block mb(512);
  Serializer s(&mb, Encoding(Encoding::KIND_XCDR1));
  EXPECT_TRUE(insert_Parameter_user_data(s, ""));
  EXPECT_TRUE(insert_Parameter_user_data(s, "insert_Parameter_user_data"));
}

TEST(RtpsCoreTypeSupportImpl, ExtractParameter)
{
  extract_Parameter_user_data("");
  extract_Parameter_user_data("extract_Parameter_user_data");
}

// ---------- ---------- ---------- ---------- ----------
TEST(RtpsCoreTypeSupportImpl, InsertFilterResult_t)
{
  std::vector<CORBA::Long> v;
  ACE_Message_Block mb(512);
  Serializer s(&mb, Encoding(Encoding::KIND_XCDR1));
  EXPECT_TRUE((insert_sequence<FilterResult_t, CORBA::Long>(s, v)));
  v.push_back(3);
  v.push_back(5);
  EXPECT_TRUE((insert_sequence<FilterResult_t, CORBA::Long>(s, v)));
}

TEST(RtpsCoreTypeSupportImpl, ExtractFilterResult_t)
{
  std::vector<CORBA::Long> v;
  extract_FilterResult_t(v);
  v.push_back(3);
  v.push_back(5);
  v.push_back(7);
  extract_FilterResult_t(v);
}

TEST(RtpsCoreTypeSupportImpl, ExtractSequenceWithUnverifiedLength)
{
  EXPECT_TRUE(extract_sequence_with_unverified_length<FilterResult_t>());
  EXPECT_FALSE(extract_sequence_with_unverified_length<FilterResult_t>(10));
}

TEST(RtpsCoreTypeSupportImpl, Serializer_test_issue4105)
{
  static const ACE_CDR::Octet x[] = {
    0x59,0x00,0x1c,0x00, // PID, length
    0x01,0x00,0x00,0x00, // # of Properties
    0x02,0x00,0x00,0x00, // prop[0].name.length
    0x69,0x6e,0x00,0x00, // prop[0].name characters + padding (invalid)
    0x00,0x00,0x00,0x00, // prop[0].value.length (invalid, treat as "")
    0x00,0x00,0x00,0x00, // # of Binary Properties
    0x00,0x00,0x00,0x00, // skipped
    0x00,0x00,0x00,0x00, // skipped
    0x01,0x4c,0x00,0x00, // PID, length
  };
  Message_Block_Ptr amb(new ACE_Message_Block(sizeof x));
  const Encoding enc(Encoding::KIND_XCDR1, ENDIAN_LITTLE);
  Serializer ser_w(amb.get(), enc);
  ASSERT_TRUE(ser_w.write_octet_array(x, sizeof x));

  Serializer ser(amb.get(), enc);
  ParameterList plist;
  ASSERT_FALSE(ser >> plist);
}

TEST(RtpsCoreTypeSupportImpl, Serializer_test_parameterlist)
{
  static const ACE_CDR::Octet x[] = {
    0x14,0x40,0x0c,0x00, // PID, length
    0x0d,0x00,0x00,0x00, // string length (invalid)
    0x00,0x00,0x00,0x00, // string contents (invalid)
    0x00,0x00,0x00,0x00,
    0x01,0xa7,0x00,0x00, // PID, length
  };
  Message_Block_Ptr amb(new ACE_Message_Block(sizeof x));
  const Encoding enc(Encoding::KIND_XCDR1, ENDIAN_LITTLE);
  Serializer ser_w(amb.get(), enc);
  ASSERT_TRUE(ser_w.write_octet_array(x, sizeof x));

  Serializer ser(amb.get(), enc);
  ParameterList plist;
  ASSERT_FALSE(ser >> plist);
}

TEST(RtpsCoreTypeSupportImpl, Serializer_test_parameterlist_invalid)
{
  static const ACE_CDR::Octet x[] = {
    0x14,0x40,0x08,0x00, // PID, length
    0x01,0x00,0x00,0x00, // string length
    0x00,0x00,0x00,0x00, // string contents
    0x00,0x00,0x00,0x00, // invalid termination, 0 is PID_PAD; no PID_SENTINEL
  };
  Message_Block_Ptr amb(new ACE_Message_Block(sizeof x));
  const Encoding enc(Encoding::KIND_XCDR1, ENDIAN_LITTLE);
  Serializer ser_w(amb.get(), enc);
  ASSERT_TRUE(ser_w.write_octet_array(x, sizeof x));

  Serializer ser(amb.get(), enc);
  ParameterList plist;
  ASSERT_FALSE(ser >> plist);
}

// ---------- ---------- ---------- ---------- ----------
template <typename Set>
bool extract_rtps_set(const std::vector<ACE_CDR::Octet>& bytes, Set& set)
{
  Message_Block_Ptr amb(new ACE_Message_Block(bytes.size()));
  const Encoding enc(Encoding::KIND_XCDR1, ENDIAN_LITTLE);
  Serializer ser_w(amb.get(), enc);
  if (!ser_w.write_octet_array(&bytes[0], ACE_CDR::ULong(bytes.size()))) {
    return false;
  }

  Serializer ser(amb.get(), enc);
  return ser >> set;
}

// bitmapBase of base_size octets, then numBits, then 8 bitmap longs
std::vector<ACE_CDR::Octet> rtps_set_bytes(size_t base_size, ACE_CDR::ULong num_bits)
{
  std::vector<ACE_CDR::Octet> bytes(base_size, 0);
  for (size_t i = 0; i < 4; ++i) {
    bytes.push_back(ACE_CDR::Octet((num_bits >> (8 * i)) & 0xff));
  }
  bytes.resize(bytes.size() + 8 * 4, 0xff);
  return bytes;
}

TEST(RtpsCoreTypeSupportImpl, Serializer_test_SequenceNumberSet_numBits)
{
  SequenceNumberSet set;
  EXPECT_TRUE(extract_rtps_set(rtps_set_bytes(8, 256), set));
  EXPECT_EQ(set.numBits, 256u);
  EXPECT_EQ(set.bitmap.length(), 8u);

  EXPECT_FALSE(extract_rtps_set(rtps_set_bytes(8, 257), set));
  // numBits + 31 overflows, so the bitmap length must not be derived from it
  EXPECT_FALSE(extract_rtps_set(rtps_set_bytes(8, 0xffffffe1), set));
  EXPECT_FALSE(extract_rtps_set(rtps_set_bytes(8, 0xffffffff), set));
}

TEST(RtpsCoreTypeSupportImpl, Serializer_test_FragmentNumberSet_numBits)
{
  FragmentNumberSet set;
  EXPECT_TRUE(extract_rtps_set(rtps_set_bytes(4, 256), set));
  EXPECT_EQ(set.numBits, 256u);
  EXPECT_EQ(set.bitmap.length(), 8u);

  EXPECT_FALSE(extract_rtps_set(rtps_set_bytes(4, 257), set));
  EXPECT_FALSE(extract_rtps_set(rtps_set_bytes(4, 0xffffffe1), set));
  EXPECT_FALSE(extract_rtps_set(rtps_set_bytes(4, 0xffffffff), set));
}

namespace {
  // Deserializes a set whose bitmapBase is base_longs Longs, followed by numBits and 8 bitmap Longs.
  template <typename Set>
  bool extract_rtps_set_longs(ACE_CDR::ULong base_longs, ACE_CDR::ULong num_bits, Set& set)
  {
    const Encoding enc(Encoding::KIND_XCDR1);
    ACE_Message_Block mb(64);
    Serializer ser_w(&mb, enc);
    for (ACE_CDR::ULong i = 0; i < base_longs; ++i) {
      EXPECT_TRUE(ser_w << ACE_CDR::ULong(1));
    }
    EXPECT_TRUE(ser_w << num_bits);
    for (int i = 0; i < 8; ++i) {
      EXPECT_TRUE(ser_w << ACE_CDR::Long(-1));
    }
    Serializer ser_r(&mb, enc);
    return ser_r >> set;
  }

  template <typename Set>
  void check_rtps_set_num_bits(ACE_CDR::ULong base_longs)
  {
    static const ACE_CDR::ULong valid[] = {0, 1, 32, 33, 255, 256};
    for (size_t i = 0; i < sizeof valid / sizeof valid[0]; ++i) {
      Set set;
      EXPECT_TRUE(extract_rtps_set_longs(base_longs, valid[i], set)) << valid[i];
      EXPECT_EQ(valid[i], set.numBits);
      EXPECT_EQ((valid[i] + 31) / 32, set.bitmap.length());
    }

    static const ACE_CDR::ULong invalid[] = {257, 288, 0xFFFFFFE0, 0xFFFFFFE1, 0xFFFFFFFF};
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
      Set set;
      EXPECT_FALSE(extract_rtps_set_longs(base_longs, invalid[i], set)) << invalid[i];

      set.numBits = invalid[i];
      ACE_Message_Block mb(64);
      Serializer ser(&mb, Encoding(Encoding::KIND_XCDR1));
      EXPECT_FALSE(ser << set) << invalid[i];
    }
  }
}

TEST(RtpsCoreTypeSupportImpl, SequenceNumberSet_numBits)
{
  check_rtps_set_num_bits<SequenceNumberSet>(2);
}

TEST(RtpsCoreTypeSupportImpl, FragmentNumberSet_numBits)
{
  check_rtps_set_num_bits<FragmentNumberSet>(1);
}
