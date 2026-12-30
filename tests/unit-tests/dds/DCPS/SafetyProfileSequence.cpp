/*
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#include <gtest/gtest.h>

#include <dds/DCPS/SafetyProfileSequence.h>

#include <tao/CORBA_String.h>

#include <algorithm>
#include <cstring>

namespace {
  typedef CORBA::Long LongArray[4];
  typedef CORBA::Long LongArray_slice;
  struct LongArray_tag {};
  typedef TAO_Array_Forany_T<LongArray, LongArray_slice, LongArray_tag> LongArray_forany;

  typedef CORBA::Long LongArray2D[2][3];
  typedef CORBA::Long LongArray2D_slice[3];
  struct LongArray2D_tag {};
  typedef TAO_Array_Forany_T<LongArray2D, LongArray2D_slice, LongArray2D_tag> LongArray2D_forany;
}

TAO_BEGIN_VERSIONED_NAMESPACE_DECL
namespace TAO {
  template <>
  struct Array_Traits<LongArray_forany> {
    static void copy(LongArray_slice* dst, const LongArray_slice* src)
    {
      std::copy(src, src + 4, dst);
    }
    static void zero(LongArray_slice* slice) { std::fill(slice, slice + 4, 0); }
    static void construct(LongArray_slice* slice) { zero(slice); }
    static void destroy(LongArray_slice*) {}
  };

  template <>
  struct Array_Traits<LongArray2D_forany> {
    static void copy(LongArray2D_slice* dst, const LongArray2D_slice* src)
    {
      std::memcpy(dst, src, sizeof(LongArray2D));
    }
    static void zero(LongArray2D_slice* slice) { std::memset(slice, 0, sizeof(LongArray2D)); }
    static void construct(LongArray2D_slice* slice) { zero(slice); }
    static void destroy(LongArray2D_slice*) {}
  };
}
TAO_END_VERSIONED_NAMESPACE_DECL

namespace {
  using OpenDDS::SafetyProfile::Sequence;
  using OpenDDS::SafetyProfile::Unbounded;
  using OpenDDS::SafetyProfile::Bounded;
  using OpenDDS::SafetyProfile::ArrayEltPolicy;
  using OpenDDS::SafetyProfile::StringEltPolicy;

  struct Point {
    CORBA::Long x;
    CORBA::Long y;
    bool operator==(const Point& rhs) const { return x == rhs.x && y == rhs.y; }
  };

  template <typename T, typename Bounds, typename Elts = OpenDDS::SafetyProfile::DefaultEltPolicy<T> >
  class Seq : public Sequence<T, Bounds, Elts> {
    typedef Sequence<T, Bounds, Elts> Base;
  public:
    Seq() : Base() {}
    Seq(const Seq& other) : Base(other) {}
  };

  typedef Seq<CORBA::Long, Unbounded> LongSeq;
  typedef Seq<Point, Unbounded> PointSeq;
  typedef Seq<CORBA::Char*, Unbounded, StringEltPolicy<CORBA::Char> > StringSeq;
  typedef Seq<LongArray, Unbounded, ArrayEltPolicy<LongArray_forany> > LongArraySeq;
  typedef Seq<LongArray, Bounded<3>, ArrayEltPolicy<LongArray_forany> > BoundedLongArraySeq;
  typedef Seq<LongArray2D, Unbounded, ArrayEltPolicy<LongArray2D_forany> > LongArray2DSeq;

  void fill(LongArray& arr, CORBA::Long base)
  {
    for (int i = 0; i < 4; ++i) {
      arr[i] = base + i;
    }
  }

  void fill(LongArray2D& arr, CORBA::Long base)
  {
    for (int i = 0; i < 2; ++i) {
      for (int j = 0; j < 3; ++j) {
        arr[i][j] = base + 3 * i + j;
      }
    }
  }

  template <typename SeqType>
  void fill_seq(SeqType& seq)
  {
    seq.length(2);
    fill(seq[0], 10);
    fill(seq[1], 20);
  }
}

TEST(dds_DCPS_SafetyProfileSequence, scalar_equality)
{
  LongSeq a, b;
  EXPECT_TRUE(a == b);
  a.length(2);
  b.length(2);
  a[0] = b[0] = 1;
  a[1] = b[1] = 2;
  EXPECT_TRUE(a == b);
  b[1] = 3;
  EXPECT_FALSE(a == b);
  EXPECT_TRUE(a != b);
}

TEST(dds_DCPS_SafetyProfileSequence, struct_equality)
{
  PointSeq a, b;
  a.length(1);
  b.length(1);
  a[0].x = b[0].x = 1;
  a[0].y = b[0].y = 2;
  EXPECT_TRUE(a == b);
  b[0].y = 3;
  EXPECT_FALSE(a == b);
}

TEST(dds_DCPS_SafetyProfileSequence, string_equality)
{
  StringSeq a, b;
  a.length(2);
  b.length(2);
  a[0] = "alpha";
  b[0] = "alpha";
  a[1] = "beta";
  b[1] = "beta";
  const StringSeq& ca = a;
  const StringSeq& cb = b;
  ASSERT_TRUE(ca[0] != cb[0]);
  EXPECT_TRUE(a == b);
  EXPECT_FALSE(a != b);
  EXPECT_TRUE(a == StringSeq(a));

  b[1] = "gamma";
  EXPECT_FALSE(a == b);
  EXPECT_TRUE(a != b);
}

TEST(dds_DCPS_SafetyProfileSequence, null_string_equality)
{
  StringSeq a, b;
  a.length(1);
  b.length(1);
  a[0] = static_cast<CORBA::Char*>(0);
  b[0] = static_cast<CORBA::Char*>(0);
  EXPECT_TRUE(a == b);

  b[0] = "";
  EXPECT_FALSE(a == b);
  EXPECT_FALSE(b == a);

  b[0] = "a";
  EXPECT_FALSE(a == b);
  EXPECT_FALSE(b == a);
}

TEST(dds_DCPS_SafetyProfileSequence, array_equality)
{
  LongArraySeq a, b;
  fill_seq(a);
  fill_seq(b);
  EXPECT_TRUE(a == b);
  EXPECT_FALSE(a != b);
  EXPECT_TRUE(a == LongArraySeq(a));

  b[1][3] = 0;
  EXPECT_FALSE(a == b);
  EXPECT_TRUE(a != b);

  b.length(1);
  EXPECT_FALSE(a == b);
}

TEST(dds_DCPS_SafetyProfileSequence, bounded_array_equality)
{
  BoundedLongArraySeq a, b;
  fill_seq(a);
  fill_seq(b);
  EXPECT_TRUE(a == b);
  b[0][0] = 0;
  EXPECT_FALSE(a == b);
}

TEST(dds_DCPS_SafetyProfileSequence, multidimensional_array_equality)
{
  LongArray2DSeq a, b;
  fill_seq(a);
  fill_seq(b);
  EXPECT_TRUE(a == b);
  EXPECT_FALSE(a != b);

  b[1][1][2] = 0;
  EXPECT_FALSE(a == b);
  EXPECT_TRUE(a != b);
}
