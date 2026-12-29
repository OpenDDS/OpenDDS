#include "all_but_one_u8TypeSupportImpl.h"
#include "eight_bit_unionsTypeSupportImpl.h"
#include "union_defaultsTypeSupportImpl.h"

#include <dds/DCPS/JsonValueReader.h>
#include <dds/DCPS/JsonValueWriter.h>

#include <gtest/gtest.h>

#include <cstring>
#include <new>
#include <string>
#include <utility>

namespace {
  const OpenDDS::DCPS::Encoding xcdr2(OpenDDS::DCPS::Encoding::KIND_XCDR2, OpenDDS::DCPS::ENDIAN_BIG);

  void set_sequence(Unions::KU& ku)
  {
    ku.dsequence(Unions::dummy_sequence(2));
  }

  bool val_is_empty(const Unions::KU& ku)
  {
    return ku.val().empty();
  }

  Unions::KU& ks_u(Unions::KS& ks)
  {
    return ks.u();
  }
}

TEST(UnionDefault, no_default)
{
  Unions::Z z;
  OpenDDS::DCPS::set_default(z);
  EXPECT_TRUE(z._d() == 0);
}

TEST(UnionDefault, string)
{
  Unions::Y y;
  OpenDDS::DCPS::set_default(y);
  EXPECT_TRUE(y._d() == 0);
}

TEST(UnionDefault, Z)
{
  Unions::X x;
  OpenDDS::DCPS::set_default(x);
  EXPECT_TRUE(x._d() == 0);
}

TEST(UnionDefault, dummy)
{
  Unions::V v;
  OpenDDS::DCPS::set_default(v);
  EXPECT_TRUE(v._d() == 0);
}

TEST(UnionDefault, dummy_sequence)
{
  Unions::U u;
  OpenDDS::DCPS::set_default(u);
  EXPECT_TRUE(u._d() == 0);
}

TEST(UnionDefault, dummy_array)
{
  Unions::T t;
  OpenDDS::DCPS::set_default(t);
  EXPECT_TRUE(t._d() == 0);
}

TEST(UnionDefault, default_branch_from_other_member)
{
  Unions::W w;
  w.val("abc");
  OpenDDS::DCPS::set_default(w);
  EXPECT_TRUE(w._d() == 0);
  EXPECT_EQ(0u, w.dsequence().size());
}

TEST(UnionDefault, implicit_default_from_other_member)
{
  Unions::N n;
  n.val("abc");
  OpenDDS::DCPS::set_default(n);
  EXPECT_TRUE(n._d() == 0);
}

TEST(UnionDefault, implicit_default_equality)
{
  Unions::N a;
  a._default();
  a._d(5);
  EXPECT_TRUE(a == a);
  Unions::N b;
  b._default();
  b._d(5);
  EXPECT_TRUE(a == b);
  EXPECT_FALSE(a != b);
  b._d(6);
  EXPECT_FALSE(a == b);
  b.val("abc");
  EXPECT_FALSE(a == b);
  a.val("abd");
  EXPECT_FALSE(a == b);
  a.val("abc");
  EXPECT_TRUE(a == b);
}

TEST(UnionDefault, boolean_implicit_default_equality)
{
  Unions::BN a;
  a._default();
  EXPECT_TRUE(a == a);
  Unions::BN b;
  b._default();
  EXPECT_TRUE(a == b);
  b.val("abc");
  EXPECT_FALSE(a == b);
}

template <typename Union, typename Disc>
void check_implicit_default_read(Disc disc)
{
  using namespace OpenDDS::DCPS;
  Union sent;
  sent._default();
  sent._d(disc);
  Message_Block_Ptr data(new ACE_Message_Block(serialized_size(xcdr2, sent)));
  {
    Serializer serializer(data.get(), xcdr2);
    ASSERT_TRUE(serializer << sent);
  }

  Union received;
  received.val("abc");
  {
    Serializer serializer(data.get(), xcdr2);
    ASSERT_TRUE(serializer >> received);
  }
  EXPECT_TRUE(received._d() == disc);
}

TEST(UnionDefault, deserialize_implicit_default_into_other_member)
{
  check_implicit_default_read<Unions::N>(5);
}

TEST(UnionDefault, deserialize_boolean_implicit_default_into_other_member)
{
  check_implicit_default_read<Unions::BN>(false);
}

TEST(UnionDefault, deserialize_mutable_implicit_default_into_other_member)
{
  check_implicit_default_read<Unions::MN>(5);
}

TEST(UnionDefault, deserialize_mutable_boolean_implicit_default_into_other_member)
{
  check_implicit_default_read<Unions::MBN>(false);
}

TEST(UnionDefault, u8_implicit_default_for_only_value_without_label)
{
  Unions::U8AllButOne u;
  u._default();
  EXPECT_EQ(100, u._d());
  check_implicit_default_read<Unions::U8AllButOne, uint8_t>(100);
}

TEST(UnionDefault, char_implicit_default_for_only_value_without_label)
{
  Unions::CharAllButOne u;
  u._default();
  EXPECT_EQ('\x80', u._d());
  check_implicit_default_read<Unions::CharAllButOne>('\x80');
}

TEST(UnionDefault, i8_implicit_default_for_only_value_without_label)
{
  Unions::I8AllButNeg1 u;
  u._default();
  EXPECT_EQ(-1, u._d());
  check_implicit_default_read<Unions::I8AllButNeg1, int8_t>(-1);
}

TEST(UnionDefault, u8_implicit_default_over_127)
{
  Unions::U8AllBut200 u;
  u._default();
  EXPECT_EQ(200, u._d());
  check_implicit_default_read<Unions::U8AllBut200, uint8_t>(200);
}

TEST(UnionDefault, i8_default_branch_with_over_127_labels)
{
  using namespace OpenDDS::DCPS;
  Unions::I8Default sent;
  sent.other("abc");
  EXPECT_EQ(72, sent._d());
  Message_Block_Ptr data(new ACE_Message_Block(serialized_size(xcdr2, sent)));
  {
    Serializer serializer(data.get(), xcdr2);
    ASSERT_TRUE(serializer << sent);
  }

  Unions::I8Default received;
  received.val("xyz");
  {
    Serializer serializer(data.get(), xcdr2);
    ASSERT_TRUE(serializer >> received);
  }
  EXPECT_EQ(72, received._d());
  EXPECT_EQ("abc", received.other());
}

TEST(UnionDefault, key_only_read_into_other_member)
{
  using namespace OpenDDS::DCPS;
  Unions::KU sent;
  sent.val("abc");
  const KeyOnly<const Unions::KU> sent_key(sent);
  Message_Block_Ptr data(new ACE_Message_Block(serialized_size(xcdr2, sent_key)));
  {
    Serializer serializer(data.get(), xcdr2);
    ASSERT_TRUE(serializer << sent_key);
  }

  Unions::KU received;
  set_sequence(received);
  const KeyOnly<Unions::KU> received_key(received);
  {
    Serializer serializer(data.get(), xcdr2);
    ASSERT_TRUE(serializer >> received_key);
  }
  EXPECT_TRUE(received._d() == 1);
  EXPECT_TRUE(val_is_empty(received));
}

TEST(UnionDefault, nested_key_only_read_into_other_member)
{
  using namespace OpenDDS::DCPS;
  Unions::KS sent;
  ks_u(sent).val("abc");
  const KeyOnly<const Unions::KS> sent_key(sent);
  Message_Block_Ptr data(new ACE_Message_Block(serialized_size(xcdr2, sent_key)));
  {
    Serializer serializer(data.get(), xcdr2);
    ASSERT_TRUE(serializer << sent_key);
  }

  Unions::KS received;
  set_sequence(ks_u(received));
  const KeyOnly<Unions::KS> received_key(received);
  {
    Serializer serializer(data.get(), xcdr2);
    ASSERT_TRUE(serializer >> received_key);
  }
  EXPECT_TRUE(ks_u(received)._d() == 1);
  EXPECT_TRUE(val_is_empty(ks_u(received)));
}

#if OPENDDS_HAS_JSON_VALUE_READER && OPENDDS_HAS_JSON_VALUE_WRITER
template <typename T>
std::string to_key_only_json(const T& sample)
{
  rapidjson::StringBuffer buffer;
  rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
  OpenDDS::DCPS::JsonValueWriter<rapidjson::Writer<rapidjson::StringBuffer> > jvw(writer);
  const OpenDDS::DCPS::KeyOnly<const T> key(sample);
  EXPECT_TRUE(vwrite(jvw, key));
  return buffer.GetString();
}

template <typename T>
bool from_key_only_json(const std::string& json, T& sample)
{
  rapidjson::StringStream stream(json.c_str());
  OpenDDS::DCPS::JsonValueReader<> jvr(stream);
  const OpenDDS::DCPS::KeyOnly<T> key(sample);
  return vread(jvr, key);
}

TEST(UnionDefault, key_only_vread_into_other_member)
{
  Unions::KU sent;
  sent.val("abc");
  Unions::KU received;
  set_sequence(received);
  ASSERT_TRUE(from_key_only_json(to_key_only_json(sent), received));
  EXPECT_TRUE(received._d() == 1);
  EXPECT_TRUE(val_is_empty(received));
}

TEST(UnionDefault, nested_key_only_vread_into_other_member)
{
  Unions::KS sent;
  ks_u(sent).val("abc");
  Unions::KS received;
  set_sequence(ks_u(received));
  ASSERT_TRUE(from_key_only_json(to_key_only_json(sent), received));
  EXPECT_TRUE(ks_u(received)._d() == 1);
  EXPECT_TRUE(val_is_empty(ks_u(received)));
}
#endif

#ifndef OPENDDS_SAFETY_PROFILE
TEST(UnionDefault, wstring)
{
  Unions::S s;
  OpenDDS::DCPS::set_default(s);
  EXPECT_TRUE(s._d() == 0);
}

TEST(UnionDefault, wchar)
{
  Unions::R r;
  OpenDDS::DCPS::set_default(r);
  EXPECT_TRUE(r._d() == 0);
}
#endif

TEST(UnionDefault, long_double)
{
  Unions::Q q;
  OpenDDS::DCPS::set_default(q);
  EXPECT_TRUE(q._d() == 0);
}

TEST(UnionDefault, boolean)
{
  Unions::P p;
  OpenDDS::DCPS::set_default(p);
  EXPECT_TRUE(p._d() == 0);
}

TEST(UnionDefault, enum)
{
  Unions::O o;
  OpenDDS::DCPS::set_default(o);
  EXPECT_TRUE(o._d() == Unions::Dog::Mastiff);
}

namespace {
  // Strings are longer than the small-string buffer so leaked members are heap allocations.
  // Some leaks are only reported by LeakSanitizer (the ASan CI build).
  const std::string long_a(512, 'a');
  const std::string long_b(768, 'b');
  const std::string long_c(512, 'c');

  // Constructs a union in storage that held nonzero bytes.
  template <typename Union>
  class InDirtyStorage {
  public:
    InDirtyStorage()
    {
      std::memset(storage_, 0xa5, sizeof storage_);
      union_ = new(storage_) Union;
    }

    InDirtyStorage(const InDirtyStorage&) = delete;
    InDirtyStorage& operator=(const InDirtyStorage&) = delete;

    ~InDirtyStorage() { union_->~Union(); }

    Union& get() { return *union_; }

  private:
    alignas(Union) unsigned char storage_[sizeof(Union)];
    Union* union_;
  };
}

TEST(UnionLifetime, default_constructor_value_initializes_member)
{
  InDirtyStorage<Unions::LongDefault> l;
  EXPECT_EQ(0, l.get().lval());
  const Unions::LongDefault l_copy(l.get());
  EXPECT_EQ(0, l_copy.lval());

  InDirtyStorage<Unions::EnumDefault> e;
  EXPECT_EQ(Unions::Dog::Mastiff, e.get().dval());

  InDirtyStorage<Unions::O> o;
  EXPECT_EQ(0.0f, o.get().mval());

  // Compare the bytes because reading a bool that isn't 0 or 1 is undefined.
  InDirtyStorage<Unions::BooleanMemberDefault> b;
  unsigned char bval_byte = 1;
  std::memcpy(&bval_byte, &b.get().bval(), 1);
  EXPECT_EQ(0, bval_byte);

  InDirtyStorage<Unions::ValuedDefault> v;
  EXPECT_EQ(Unions::Valued::NINETY_NINE, v.get().vval());
}

TEST(UnionLifetime, default_enum_member_round_trips)
{
  using namespace OpenDDS::DCPS;
  const Unions::ValuedDefault sent;
  Message_Block_Ptr data(new ACE_Message_Block(serialized_size(xcdr2, sent)));
  {
    Serializer serializer(data.get(), xcdr2);
    ASSERT_TRUE(serializer << sent);
  }
  Unions::ValuedDefault received;
  received.val(long_a);
  {
    Serializer serializer(data.get(), xcdr2);
    ASSERT_TRUE(serializer >> received);
  }
  EXPECT_EQ(Unions::Valued::NINETY_NINE, received.vval());
}

TEST(UnionLifetime, repeated_modifier_keeps_member)
{
  Unions::SharedLabels u;
  u.val(long_a);
  u.val(u.val());
  EXPECT_EQ(long_a, u.val());
  u.val(u.val(), 2);
  EXPECT_EQ(2, u._d());
  EXPECT_EQ(long_a, u.val());
  u.val(long_b, 1);
  EXPECT_EQ(1, u._d());
  EXPECT_EQ(long_b, u.val());
  u.dsequence(Unions::dummy_sequence(2));
  u.dsequence(u.dsequence());
  EXPECT_EQ(2u, u.dsequence().size());
  u.fallback(long_c, 9);
  u.fallback(u.fallback(), 10);
  EXPECT_EQ(10, u._d());
  EXPECT_EQ(long_c, u.fallback());
}

TEST(UnionMemberIndex, discriminator_and_access_checks)
{
  Unions::SharedLabels u;
  u.val(long_a);
  EXPECT_NO_THROW(u._d(2));
  EXPECT_EQ(long_a, u.val());
  EXPECT_THROW(u._d(3), CORBA::BAD_PARAM);
  EXPECT_THROW(u.dsequence(), CORBA::BAD_PARAM);
  EXPECT_THROW(u.val("invalid", 3), CORBA::BAD_PARAM);
  EXPECT_EQ(long_a, u.val());

  u.fallback(long_b, 9);
  EXPECT_NO_THROW(u._d(10));
  EXPECT_EQ(long_b, u.fallback());
  EXPECT_THROW(u._d(1), CORBA::BAD_PARAM);
  EXPECT_THROW(u.fallback("invalid", 1), CORBA::BAD_PARAM);
  EXPECT_EQ(10, u._d());
  EXPECT_EQ(long_b, u.fallback());
}

TEST(UnionMemberIndex, discriminator_rejects_member_change)
{
  Unions::LongDefault u;
  u.val("short");
  EXPECT_THROW(u._d(5), CORBA::BAD_PARAM);
  EXPECT_THROW(u.lval(), CORBA::BAD_PARAM);
  EXPECT_EQ("short", u.val());

  u.lval(0x12345678);
  EXPECT_EQ(0x12345678, u.lval());
  u.val(long_a);
  EXPECT_THROW(u._d(6), CORBA::BAD_PARAM);
  EXPECT_THROW(u.lval(), CORBA::BAD_PARAM);
  u.lval(1);
  EXPECT_THROW(u._d(1), CORBA::BAD_PARAM);
  EXPECT_THROW(u.val(), CORBA::BAD_PARAM);
  u.val(long_b);
  EXPECT_EQ(long_b, u.val());
}

TEST(UnionMemberIndex, copy_after_rejected_discriminator)
{
  Unions::SharedLabels u;
  u.val(long_a);
  EXPECT_THROW(u._d(3), CORBA::BAD_PARAM);
  EXPECT_THROW(u.dsequence(), CORBA::BAD_PARAM);
  u.dsequence(Unions::dummy_sequence(2));
  const Unions::SharedLabels copy(u);
  EXPECT_EQ(3, copy._d());
  EXPECT_EQ(2u, copy.dsequence().size());
  Unions::SharedLabels assigned;
  assigned.fallback(long_b);
  assigned = u;
  EXPECT_EQ(3, assigned._d());
  EXPECT_EQ(2u, assigned.dsequence().size());
}

TEST(UnionLifetime, copy_and_move_shared_label)
{
  Unions::SharedLabels source;
  source.val(long_a, 2);
  Unions::SharedLabels copy(source);
  EXPECT_EQ(2, copy._d());
  EXPECT_EQ(source.val(), copy.val());
  Unions::SharedLabels moved(std::move(copy));
  EXPECT_EQ(2, moved._d());
  EXPECT_EQ(source.val(), moved.val());

  Unions::SharedLabels assigned;
  assigned.fallback(long_b);
  assigned = source;
  EXPECT_EQ(2, assigned._d());
  EXPECT_EQ(source.val(), assigned.val());
  assigned.val(long_c, 1);
  assigned = source; // Same member, different label
  EXPECT_EQ(2, assigned._d());
  EXPECT_EQ(source.val(), assigned.val());
  assigned = std::move(moved);
  EXPECT_EQ(2, assigned._d());
  EXPECT_EQ(source.val(), assigned.val());
  Unions::SharedLabels& self = assigned;
  assigned = self;
  assigned = std::move(self);
  EXPECT_EQ(source.val(), assigned.val());
}

TEST(UnionLifetime, copy_and_move_explicit_default)
{
  Unions::SharedLabels source;
  source.fallback(long_a, 9);
  Unions::SharedLabels copy(source);
  EXPECT_EQ(9, copy._d());
  EXPECT_EQ(source.fallback(), copy.fallback());
  Unions::SharedLabels assigned;
  assigned.val(long_b);
  assigned = source;
  EXPECT_EQ(9, assigned._d());
  EXPECT_EQ(source.fallback(), assigned.fallback());
  assigned = std::move(copy);
  EXPECT_EQ(9, assigned._d());
  EXPECT_EQ(source.fallback(), assigned.fallback());
}

TEST(UnionLifetime, assign_implicit_default_releases_member)
{
  Unions::N source;
  source._default();
  source._d(5);
  Unions::N copy(source);
  EXPECT_EQ(5, copy._d());
  Unions::N moved(std::move(copy));
  EXPECT_EQ(5, moved._d());

  Unions::N assigned;
  assigned.val(long_a);
  assigned = source;
  EXPECT_EQ(5, assigned._d());
  assigned.val(long_b);
  EXPECT_EQ(long_b, assigned.val());
  assigned = std::move(moved);
  EXPECT_EQ(5, assigned._d());
  assigned.val(long_c);
  EXPECT_EQ(long_c, assigned.val());
}

TEST(UnionLifetime, boolean_shared_labels)
{
  Unions::BooleanSharedLabels u;
  u.val(long_a, true);
  u._d(false);
  EXPECT_EQ(long_a, u.val());
  u.val(u.val(), true);
  EXPECT_TRUE(u._d());
  EXPECT_EQ(long_a, u.val());
  Unions::BooleanSharedLabels copy(u);
  EXPECT_TRUE(copy._d());
  EXPECT_EQ(u.val(), copy.val());
  copy.val(long_b, false);
  u = copy;
  EXPECT_FALSE(u._d());
  EXPECT_EQ(long_b, u.val());
}

TEST(UnionLifetime, boolean_explicit_default)
{
  Unions::BooleanDefault u;
  u.val(long_a);
  u.dsequence(Unions::dummy_sequence(2));
  EXPECT_FALSE(u._d());
  Unions::BooleanDefault copy(u);
  EXPECT_EQ(2u, copy.dsequence().size());
  u.val(long_b);
  u = copy;
  EXPECT_FALSE(u._d());
  EXPECT_EQ(2u, u.dsequence().size());
}

TEST(UnionLifetime, boolean_implicit_default)
{
  Unions::BooleanFalse source;
  source._default();
  EXPECT_TRUE(source._d());
  Unions::BooleanFalse u;
  u.val(long_a);
  u = source;
  EXPECT_TRUE(u._d());
  u.val(long_b);
  EXPECT_FALSE(u._d());
  EXPECT_EQ(long_b, u.val());
  u = std::move(source);
  EXPECT_TRUE(u._d());
}

TEST(UnionLifetime, enum_shared_labels)
{
  Unions::EnumSharedLabels u;
  u.val(long_a, Unions::Dog::Mastiff);
  u._d(Unions::Dog::St_Bernard);
  EXPECT_EQ(long_a, u.val());
  u.val(long_b, Unions::Dog::Mastiff);
  EXPECT_EQ(Unions::Dog::Mastiff, u._d());
  Unions::EnumSharedLabels copy(u);
  EXPECT_EQ(Unions::Dog::Mastiff, copy._d());
  EXPECT_EQ(long_b, copy.val());
}

int main(int argc, char* argv[])
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
