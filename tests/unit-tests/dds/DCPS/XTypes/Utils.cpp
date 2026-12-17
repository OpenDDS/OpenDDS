#ifndef OPENDDS_SAFETY_PROFILE
#  include <XTypesUtilsTypeSupportImpl.h>
#  include <key_annotationTypeSupportImpl.h>
#  include <DynamicDataImplTypeSupportImpl.h>

#  include <tests/Utils/GtestRc.h>
#  include <tests/Utils/DataView.h>

#  include <dds/DCPS/XTypes/Utils.h>
#  include <dds/DCPS/XTypes/TypeLookupService.h>
#  include <dds/DCPS/XTypes/DynamicDataAdapter.h>
#  include <dds/DCPS/XTypes/DynamicDataFactory.h>
#  include <dds/DCPS/XTypes/DynamicDataImpl.h>

#  include <gtest/gtest.h>

using namespace OpenDDS::DCPS;
using namespace OpenDDS::XTypes;
using namespace XTypesUtils;
using namespace key_annotation;

class dds_DCPS_XTypes_Utils : public testing::Test {
public:
  TypeLookupService_rch tls_;

  template<typename TopicType>
  void add_type()
  {
    TypeIdentifierPairSeq tid_pairs;
    TypeIdentifierPair tid_pair;
    typedef typename DDSTraits<TopicType>::XtagType Xtag;
    tid_pair.type_identifier1 = getCompleteTypeIdentifier<Xtag>();
    tid_pair.type_identifier2 = getMinimalTypeIdentifier<Xtag>();
    tid_pairs.append(tid_pair);
    tls_->update_type_identifier_map(tid_pairs);

    typename DDSTraits<TopicType>::TypeSupportImplType tsi;
    tsi.add_types(tls_);
  }

  void SetUp()
  {
    tls_ = make_rch<TypeLookupService>();
  }

  template<typename TopicType>
  DDS::DynamicType_var get_dynamic_type()
  {
    typedef typename DDSTraits<TopicType>::XtagType Xtag;
    const TypeIdentifier& com_ti = getCompleteTypeIdentifier<Xtag>();
    const TypeMap& com_map = getCompleteTypeMap<Xtag>();
    TypeMap::const_iterator pos = com_map.find(com_ti);
    EXPECT_TRUE(pos != com_map.end());
    const TypeObject& com_to = pos->second;
    return tls_->complete_to_dynamic(com_to.complete, GUID_UNKNOWN);
  }

  template<typename TopicType>
  void expect_ext(Extensibility expected)
  {
    add_type<TopicType>();
    DDS::DynamicType_var dt = get_dynamic_type<TopicType>();
    CORBA::String_var name = dt->get_name();
    Extensibility actual;
    EXPECT_RC_OK(extensibility(dt.in(), actual)) << "Happend in type " << name.in();
    EXPECT_EQ(expected, actual) << "Happend in type " << name.in();
  }

  template<typename TopicType>
  void expect_maxext(Extensibility expected)
  {
    add_type<TopicType>();
    DDS::DynamicType_var dt = get_dynamic_type<TopicType>();
    CORBA::String_var name = dt->get_name();
    Extensibility actual;
    EXPECT_RC_OK(max_extensibility(dt.in(), actual))
      << "Happend in type " << name.in();
    EXPECT_EQ(expected, actual) << "Happend in type " << name.in();
  }
};

TEST_F(dds_DCPS_XTypes_Utils, extensibility)
{
  expect_ext<FinalStruct>(FINAL);
  expect_ext<AppendableUnion>(APPENDABLE);
  expect_ext<MutableStruct>(MUTABLE);
  expect_ext<FinalMaxFinalStruct>(FINAL);
  expect_ext<FinalMaxAppendableStruct>(FINAL);
  expect_ext<FinalMaxMutableStruct>(FINAL);
  expect_ext<AppendableMaxAppendableStruct>(APPENDABLE);
  expect_ext<AppendableMaxMutableUnion>(APPENDABLE);
  expect_ext<MutableMaxMutableStruct>(MUTABLE);
}

TEST_F(dds_DCPS_XTypes_Utils, max_extensibility)
{
  expect_maxext<FinalStruct>(FINAL);
  expect_maxext<AppendableUnion>(APPENDABLE);
  expect_maxext<MutableStruct>(MUTABLE);
  expect_maxext<FinalMaxFinalStruct>(FINAL);
  expect_maxext<FinalMaxAppendableStruct>(APPENDABLE);
  expect_maxext<FinalMaxMutableStruct>(MUTABLE);
  expect_maxext<AppendableMaxAppendableStruct>(APPENDABLE);
  expect_maxext<AppendableMaxMutableUnion>(MUTABLE);
  expect_maxext<MutableMaxMutableStruct>(MUTABLE);
}

namespace {
  struct GetKeysCheck {
    dds_DCPS_XTypes_Utils& t;
    MemberPathVec expected;

    GetKeysCheck(dds_DCPS_XTypes_Utils& testsuite)
      : t(testsuite)
    {
    }

    MemberPath& new_key()
    {
      expected.push_back(MemberPath());
      return expected.back();
    }

    template <typename TopicType>
    void check()
    {
      t.add_type<TopicType>();
      DDS::DynamicType_var dt = t.get_dynamic_type<TopicType>();
      CORBA::String_var name = dt->get_name();
      MemberPathVec actual;
      EXPECT_RC_OK(get_keys(dt, actual))
        << "Happend in type " << name.in();
      const size_t count = std::min(expected.size(), actual.size());
      for (size_t i = 0; i < count; ++i) {
        EXPECT_EQ(expected[i].ids, actual[i].ids)
          << "both with i == " << i << " for type "  << name.in();
      }
      EXPECT_EQ(expected.size(), actual.size()) << "Happend in type " << name.in();
    }
  };
}

TEST_F(dds_DCPS_XTypes_Utils, get_keys)
{
  GetKeysCheck(*this).check<UnkeyedStruct>();

  {
    GetKeysCheck c(*this);
    c.new_key().id(10);
    c.check<SimpleKeyStruct>();
  }

  {
    GetKeysCheck c(*this);
    c.new_key().id(20);
    c.new_key().id(21).id(10);
    c.check<NestedKeyStruct>();
  }

  {
    GetKeysCheck c(*this);
    c.new_key().id(30);
    // TODO: Using typedef seems to result in a broken DynamicType that doesn't
    // have any members, so this key doesn't appear in the results.
    /*
    c.new_key().id(31).id(10);
    */
    c.check<TypedefStructKeyStruct>();
  }

  // NOTE: Array counts are different from the ones in the key_annotation test
  // because we're only counting arrays as 1 key field.
  {
    GetKeysCheck c(*this);
    c.new_key().id(40);
    c.check<LongArrayStruct>();
  }

  {
    GetKeysCheck c(*this);
    c.new_key().id(50);
    c.check<SimpleKeyArray>();
  }

  GetKeysCheck(*this).check<UnkeyedUnion>();

  {
    GetKeysCheck c(*this);
    c.new_key().id(DISCRIMINATOR_ID);
    c.check<KeyedUnion>();
  }

  {
    GetKeysCheck c(*this);
    c.new_key().id(60).id(DISCRIMINATOR_ID);
    c.new_key().id(62).id(DISCRIMINATOR_ID);
    c.new_key().id(63);
    c.check<KeyedUnionStruct>();
  }

  {
    GetKeysCheck c(*this);
    c.new_key().id(70);
    c.new_key().id(71);
    c.check<MultidimensionalArrayStruct>();
  }

  {
    GetKeysCheck c(*this);
    c.new_key().id(100).id(80);
    c.new_key().id(100).id(81);
    c.new_key().id(100).id(82);
    c.new_key().id(101).id(90);
    c.new_key().id(102);
    c.check<ImpliedKeys::StructA>();
  }

  {
    GetKeysCheck c(*this);
    c.new_key().id(110).id(100).id(80);
    c.new_key().id(110).id(100).id(81);
    c.new_key().id(110).id(100).id(82);
    c.new_key().id(110).id(101).id(90);
    c.new_key().id(110).id(102);
    c.new_key().id(111);
    c.check<ImpliedKeys::StructB>();
  }

  /* TODO: Need to support @key(FALSE) to do this
  {
    GetKeysCheck c(*this);
    c.new_key().id(130).id(120);
    c.new_key().id(130).id(121);
    c.check<ImpliedKeys::StructC>();
  }
  */
}

TEST_F(dds_DCPS_XTypes_Utils, member_path_resolve_string_path)
{
  add_type<AppendableMaxAppendableStruct>();
  DDS::DynamicType_var dt = get_dynamic_type<AppendableMaxAppendableStruct>();

  {
    MemberPath path;
    EXPECT_RC_OK(path.resolve_string_path(dt, "fmas.fs.value"));
    EXPECT_EQ(path.level(), 3u);
    EXPECT_EQ(path.ids[0], 0u);
    EXPECT_EQ(path.ids[1], 0u);
    EXPECT_EQ(path.ids[2], 0u);
  }
  {
    MemberPath path;
    EXPECT_RC_OK(path.resolve_string_path(dt, "fmas.au.value"));
    EXPECT_EQ(path.level(), 3u);
    EXPECT_EQ(path.ids[0], 0u);
    EXPECT_EQ(path.ids[1], 1u);
    EXPECT_EQ(path.ids[2], 1u);
  }
  {
    MemberPath path;
    EXPECT_RC_EQ(path.resolve_string_path(dt, "fmas."), DDS::RETCODE_BAD_PARAMETER);
  }
  {
    MemberPath path;
    EXPECT_RC_EQ(path.resolve_string_path(dt, "fmas.fs.invalid"), DDS::RETCODE_ERROR);
  }

  // TODO: path with subscript is not supported. Add these when it is supported.
  add_type<SimpleKeyArray>();
  DDS::DynamicType_var dt2 = get_dynamic_type<SimpleKeyArray>();

  {
    MemberPath path;
    EXPECT_RC_EQ(path.resolve_string_path(dt2, "values[0].key"), DDS::RETCODE_UNSUPPORTED);
  }
}

TEST_F(dds_DCPS_XTypes_Utils, member_path_get_member_from_type)
{
  add_type<KeyedUnionStruct>();
  DDS::DynamicType_var dt = get_dynamic_type<KeyedUnionStruct>();
  MemberPathVec keys;
  EXPECT_RC_OK(get_keys(dt, keys));
  std::vector<std::string> expected_names;
  expected_names.push_back("discriminator");
  expected_names.push_back("discriminator");
  expected_names.push_back("another_key");
  std::vector<std::string> actual_names;
  for (MemberPathVec::iterator it = keys.begin(); it != keys.end(); ++it) {
    DDS::DynamicTypeMember_var member;
    EXPECT_RC_OK(it->get_member_from_type(dt, member));
    CORBA::String_var name = member->get_name();
    actual_names.push_back(name.in());
  }
  EXPECT_EQ(expected_names, actual_names);
}

#  if OPENDDS_HAS_DYNAMIC_DATA_ADAPTER
TEST_F(dds_DCPS_XTypes_Utils, member_path_get_member_from_data)
{
  // TODO: More complex test when DynamicDataAdapter can handle it
  add_type<SimpleKeyStruct>();
  DDS::DynamicType_var dt = get_dynamic_type<SimpleKeyStruct>();
  MemberPathVec keys;
  ASSERT_RC_OK(get_keys(dt, keys));

  SimpleKeyStruct sample;
  sample.key = 10;
  sample.value = 20;
  DDS::DynamicData_var dda = get_dynamic_data_adapter<SimpleKeyStruct>(dt, sample);

  std::vector<ACE_CDR::Long> expected_values;
  expected_values.push_back(10);
  std::vector<ACE_CDR::Long> actual_values;
  for (MemberPathVec::iterator it = keys.begin(); it != keys.end(); ++it) {
    DDS::DynamicData_var container;
    DDS::MemberId id;
    ASSERT_RC_OK(it->get_member_from_data(dda, container, id));
    ACE_CDR::Long value;
    ASSERT_RC_OK(container->get_int32_value(value, id));
    actual_values.push_back(value);
  }
  ASSERT_EQ(expected_values, actual_values);
}
#  endif

TEST_F(dds_DCPS_XTypes_Utils, less_than)
{
  using namespace DynamicDataImpl;
  add_type<LessThanStruct>();
  DDS::DynamicType_var dt = get_dynamic_type<LessThanStruct>();
  DDS::DynamicData_var a = DDS::DynamicDataFactory::get_instance()->create_data(dt);
  DDS::DynamicData_var b = DDS::DynamicDataFactory::get_instance()->create_data(dt);

  bool is_less_than = false;
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  DDS::MemberId id = 0;

  // byte
  ASSERT_RC_OK(b->set_byte_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_byte_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // bool
  ++id;
  ASSERT_RC_OK(b->set_boolean_value(id, true));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_boolean_value(id, true));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // uint_8
  ++id;
  ASSERT_RC_OK(b->set_uint8_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_uint8_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // uint_16
  ++id;
  ASSERT_RC_OK(b->set_uint16_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_uint16_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // uint_32
  ++id;
  ASSERT_RC_OK(b->set_uint32_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_uint32_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // uint_64
  ++id;
  ASSERT_RC_OK(b->set_uint64_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_uint64_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // int_8
  ++id;
  ASSERT_RC_OK(b->set_int8_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_int8_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // int_16
  ++id;
  ASSERT_RC_OK(b->set_int16_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_int16_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // int_32
  ++id;
  ASSERT_RC_OK(b->set_int32_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_int32_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // int_64
  ++id;
  ASSERT_RC_OK(b->set_int64_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_int64_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // float_32
  ++id;
  ASSERT_RC_OK(b->set_float32_value(id, 1.0f));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_float32_value(id, 1.0f));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // float_64
  ++id;
  ASSERT_RC_OK(b->set_float64_value(id, 1.0));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_float64_value(id, 1.0));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // float_128
  ++id;
  ACE_CDR::LongDouble ld1;
  ACE_CDR_LONG_DOUBLE_ASSIGNMENT(ld1, 1.0);
  ASSERT_RC_OK(b->set_float128_value(id, ld1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_float128_value(id, ld1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // char_8
  ++id;
  ASSERT_RC_OK(b->set_char8_value(id, '1'));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_char8_value(id, '1'));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // char_16
  ++id;
  ASSERT_RC_OK(b->set_char16_value(id, L'1'));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_char16_value(id, L'1'));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // str_8
  ++id;
  ASSERT_RC_OK(b->set_string_value(id, "1"));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_string_value(id, "1"));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // str_16
  ++id;
  ASSERT_RC_OK(b->set_wstring_value(id, L"1"));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_wstring_value(id, L"1"));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // enu
  ++id;
  ASSERT_RC_OK(b->set_int32_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a->set_int32_value(id, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // nested_struct.value
  ++id;
  DDS::DynamicData_var a_nested_struct;
  ASSERT_RC_OK(a->get_complex_value(a_nested_struct, id));
  DDS::DynamicData_var b_nested_struct;
  ASSERT_RC_OK(b->get_complex_value(b_nested_struct, id));
  ASSERT_RC_OK(b_nested_struct->set_int32_value(0, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a_nested_struct->set_int32_value(0, 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // nested_union
  ++id;
  DDS::DynamicData_var a_nested_union;
  ASSERT_RC_OK(a->get_complex_value(a_nested_union, id));
  DDS::DynamicData_var b_nested_union;
  ASSERT_RC_OK(b->get_complex_value(b_nested_union, id));
  ASSERT_RC_OK(b_nested_union->set_char8_value(2, 'x'));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a_nested_union->set_char8_value(2, 'x'));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // uint32_array
  ++id;
  DDS::DynamicData_var a_uint32_array;
  ASSERT_RC_OK(a->get_complex_value(a_uint32_array, id));
  DDS::DynamicData_var b_uint32_array;
  ASSERT_RC_OK(b->get_complex_value(b_uint32_array, id));
  ASSERT_RC_OK(b_uint32_array->set_uint32_value(b_uint32_array->get_member_id_at_index(0), 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  ASSERT_RC_OK(a_uint32_array->set_uint32_value(a_uint32_array->get_member_id_at_index(0), 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);

  // uint32_seq
  ++id;
  DDS::DynamicData_var a_uint32_seq;
  ASSERT_RC_OK(a->get_complex_value(a_uint32_seq, id));
  DDS::DynamicData_var b_uint32_seq;
  ASSERT_RC_OK(b->get_complex_value(b_uint32_seq, id));
  // a = {} b = {1}
  ASSERT_RC_OK(b_uint32_seq->set_uint32_value(b_uint32_seq->get_member_id_at_index(0), 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  // a = {0} b = {1}
  ASSERT_RC_OK(a_uint32_seq->set_uint32_value(a_uint32_seq->get_member_id_at_index(0), 0));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_TRUE(is_less_than);
  // a = {1} b = {1}
  ASSERT_RC_OK(a_uint32_seq->set_uint32_value(a_uint32_seq->get_member_id_at_index(0), 1));
  ASSERT_RC_OK(less_than(is_less_than, a, b, Filter_All));
  ASSERT_FALSE(is_less_than);
}

namespace {
  DDS::DynamicData_var new_data(DDS::DynamicType_ptr type)
  {
    return DDS::DynamicDataFactory::get_instance()->create_data(type);
  }

  // Makes a sample whose key collection (member 0) has elements built by set_elem
  template <typename SetElem>
  DDS::DynamicData_var make_sample(DDS::DynamicType_ptr type, const ACE_CDR::Long* values,
    ACE_CDR::ULong count, SetElem set_elem)
  {
    DDS::DynamicData_var sample = new_data(type);
    DDS::DynamicData_var collection;
    EXPECT_RC_OK(sample->get_complex_value(collection, 0));
    DDS::DynamicType_var collection_type = collection->type();
    DDS::TypeDescriptor_var td;
    EXPECT_RC_OK(collection_type->get_descriptor(td));
    DDS::DynamicType_var elem_type = get_base_type(td->element_type());
    for (ACE_CDR::ULong i = 0; i < count; ++i) {
      DDS::DynamicData_var elem = new_data(elem_type);
      set_elem(elem, values[2 * i], values[2 * i + 1]);
      EXPECT_RC_OK(collection->set_complex_value(collection->get_member_id_at_index(i), elem));
    }
    EXPECT_RC_OK(sample->set_complex_value(0, collection));
    return sample;
  }

  // KeyElem: key id, then the non-key other
  void set_key_elem(DDS::DynamicData_ptr elem, ACE_CDR::Long id, ACE_CDR::Long other)
  {
    EXPECT_RC_OK(elem->set_int32_value(0, id));
    EXPECT_RC_OK(elem->set_int32_value(1, other));
  }

  // KeyUnionElem: discriminator, then the selected branch's value (branch ids start at 1)
  void set_key_union_elem(DDS::DynamicData_ptr elem, ACE_CDR::Long disc, ACE_CDR::Long value)
  {
    if (disc == 0) {
      EXPECT_RC_OK(elem->set_int32_value(1, value));
    } else {
      EXPECT_RC_OK(elem->set_int16_value(2, static_cast<ACE_CDR::Short>(value)));
    }
    ACE_CDR::Long actual = -1;
    EXPECT_RC_OK(elem->get_int32_value(actual, DISCRIMINATOR_ID));
    EXPECT_EQ(disc, actual);
  }

  void expect_key_order(DDS::DynamicData_ptr a, DDS::DynamicData_ptr b, bool a_less, bool b_less)
  {
    bool result = false;
    EXPECT_RC_OK(key_less_than(result, a, b));
    EXPECT_EQ(a_less, result);
    EXPECT_RC_OK(key_less_than(result, b, a));
    EXPECT_EQ(b_less, result);
  }
}

TEST_F(dds_DCPS_XTypes_Utils, key_less_than_struct_sequence_elements)
{
  add_type<StructSeqKey>();
  DDS::DynamicType_var dt = get_dynamic_type<StructSeqKey>();
  const ACE_CDR::Long base[] = {1, 10};
  const ACE_CDR::Long other_differs[] = {1, 20};
  const ACE_CDR::Long key_differs[] = {2, 10};
  DDS::DynamicData_var a = make_sample(dt, base, 1, set_key_elem);
  DDS::DynamicData_var b = make_sample(dt, other_differs, 1, set_key_elem);
  DDS::DynamicData_var c = make_sample(dt, key_differs, 1, set_key_elem);
  expect_key_order(a, b, false, false);
  expect_key_order(a, c, true, false);
}

TEST_F(dds_DCPS_XTypes_Utils, key_less_than_struct_array_elements)
{
  add_type<StructArrayKey>();
  DDS::DynamicType_var dt = get_dynamic_type<StructArrayKey>();
  const ACE_CDR::Long base[] = {1, 10, 2, 10};
  const ACE_CDR::Long other_differs[] = {1, 10, 2, 20};
  const ACE_CDR::Long key_differs[] = {1, 10, 3, 10};
  DDS::DynamicData_var a = make_sample(dt, base, 2, set_key_elem);
  DDS::DynamicData_var b = make_sample(dt, other_differs, 2, set_key_elem);
  DDS::DynamicData_var c = make_sample(dt, key_differs, 2, set_key_elem);
  expect_key_order(a, b, false, false);
  expect_key_order(c, a, false, true);
}

TEST_F(dds_DCPS_XTypes_Utils, key_less_than_union_sequence_elements)
{
  add_type<UnionSeqKey>();
  DDS::DynamicType_var dt = get_dynamic_type<UnionSeqKey>();
  const ACE_CDR::Long base[] = {0, 5};
  const ACE_CDR::Long value_differs[] = {0, 6};
  const ACE_CDR::Long disc_differs[] = {1, 5};
  DDS::DynamicData_var a = make_sample(dt, base, 1, set_key_union_elem);
  DDS::DynamicData_var b = make_sample(dt, value_differs, 1, set_key_union_elem);
  DDS::DynamicData_var c = make_sample(dt, disc_differs, 1, set_key_union_elem);
  // Only the discriminator is part of the key
  expect_key_order(a, b, false, false);
  expect_key_order(a, c, true, false);
}

TEST_F(dds_DCPS_XTypes_Utils, MemberPathParser)
{

  {
    MemberPathParser mpp("");
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_TRUE(mpp.error);
  }

  // Invalid paths at start
  {
    MemberPathParser mpp(".");
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_TRUE(mpp.error);
  }

  {
    MemberPathParser mpp("[.");
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_TRUE(mpp.error);
  }

  {
    MemberPathParser mpp("[[");
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_TRUE(mpp.error);
  }

  {
    MemberPathParser mpp("[]");
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_TRUE(mpp.error);
  }

  // Invalid paths after member name
  {
    MemberPathParser mpp("m.");
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("m", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_TRUE(mpp.error);
  }

  {
    MemberPathParser mpp("m[.");
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("m", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_TRUE(mpp.error);
  }

  {
    MemberPathParser mpp("m[[");
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("m", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_TRUE(mpp.error);
  }

  {
    MemberPathParser mpp("m[]");
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("m", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_TRUE(mpp.error);
  }

  // Valid paths
  {
    MemberPathParser mpp("eins");
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("eins", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.in_subscript);
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_FALSE(mpp.error);
  }

  {
    MemberPathParser mpp("eins.zwei");
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("eins", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("zwei", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.in_subscript);
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_FALSE(mpp.error);
  }

  {
    MemberPathParser mpp("eins.zwei.drei");
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("eins", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("zwei", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("drei", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.in_subscript);
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_FALSE(mpp.error);
  }

  {
    MemberPathParser mpp("eins[1]");
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("eins", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("1", mpp.subpath.c_str());
    ASSERT_TRUE(mpp.in_subscript);
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_FALSE(mpp.error);
  }

  {
    MemberPathParser mpp("eins[1].zwei[2][2]");
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("eins", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("1", mpp.subpath.c_str());
    ASSERT_TRUE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("zwei", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("2", mpp.subpath.c_str());
    ASSERT_TRUE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("2", mpp.subpath.c_str());
    ASSERT_TRUE(mpp.in_subscript);
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_FALSE(mpp.error);
  }

  {
    MemberPathParser mpp("eins[1].zwei[2][2].drei[3][3][3]");
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("eins", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("1", mpp.subpath.c_str());
    ASSERT_TRUE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("zwei", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("2", mpp.subpath.c_str());
    ASSERT_TRUE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("2", mpp.subpath.c_str());
    ASSERT_TRUE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("drei", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("3", mpp.subpath.c_str());
    ASSERT_TRUE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("3", mpp.subpath.c_str());
    ASSERT_TRUE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("3", mpp.subpath.c_str());
    ASSERT_TRUE(mpp.in_subscript);
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_FALSE(mpp.error);
  }

  {
    MemberPathParser mpp("[1]");
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("1", mpp.subpath.c_str());
    ASSERT_TRUE(mpp.in_subscript);
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_FALSE(mpp.error);
  }

  {
    MemberPathParser mpp("[1].nested[22].more_nested[-14]");
    CORBA::UInt32 index;
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("1", mpp.subpath.c_str());
    ASSERT_TRUE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_index(index));
    ASSERT_EQ(CORBA::UInt32(1), index);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("nested", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("22", mpp.subpath.c_str());
    ASSERT_TRUE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_index(index));
    ASSERT_EQ(CORBA::UInt32(22), index);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("more_nested", mpp.subpath.c_str());
    ASSERT_FALSE(mpp.in_subscript);
    ASSERT_TRUE(mpp.get_next_subpath());
    ASSERT_STREQ("-14", mpp.subpath.c_str());
    ASSERT_TRUE(mpp.in_subscript);
    ASSERT_FALSE(mpp.get_index(index)); // Could be a valid key to a map, but isn't a valid index.
    ASSERT_FALSE(mpp.get_next_subpath());
    ASSERT_FALSE(mpp.error);
  }
}

TEST_F(dds_DCPS_XTypes_Utils, MultidimArray)
{
  add_type<MultidimArrayStruct>();
  DDS::DynamicType_var dt = get_dynamic_type<MultidimArrayStruct>();
  OpenDDS::XTypes::DynamicDataImpl data(dt);
  DDS::DynamicData_var arr_dd;
  EXPECT_EQ(DDS::RETCODE_OK, data.get_complex_value(arr_dd, 0));
  DDS::DynamicType_var arr_type = arr_dd->type();
  DDS::TypeDescriptor_var arr_td;
  EXPECT_EQ(DDS::RETCODE_OK, arr_type->get_descriptor(arr_td));

  MultidimArrayStruct mdim_struct;
  mdim_struct.arr[0][0] = 10;
  mdim_struct.arr[0][1] = 20;
  mdim_struct.arr[0][2] = 30;
  mdim_struct.arr[1][0] = 40;
  mdim_struct.arr[1][1] = 50;
  mdim_struct.arr[1][2] = 60;
  DDS::BoundSeq idx_vec;
  idx_vec.length(2);
  for (CORBA::ULong i = 0; i < arr_td->bound()[0]; ++i) {
    idx_vec[0] = i;
    for (CORBA::ULong j = 0; j < arr_td->bound()[1]; ++j) {
      idx_vec[1] = j;
      CORBA::ULong flat_idx;
      EXPECT_EQ(DDS::RETCODE_OK, OpenDDS::XTypes::flat_index(flat_idx, idx_vec, arr_td->bound()));
      EXPECT_EQ(i * arr_td->bound()[1] + j, flat_idx);
      EXPECT_EQ(DDS::RETCODE_OK, arr_dd->set_int32_value(arr_dd->get_member_id_at_index(flat_idx),
                                                         mdim_struct.arr[i][j]));
    }
  }

  const unsigned char expected_cdr[] = {
    0x00,0x00,0x00,0x18,
    0x00,0x00,0x00,10, 0x00,0x00,0x00,20, 0x00,0x00,0x00,30,
    0x00,0x00,0x00,40, 0x00,0x00,0x00,50, 0x00,0x00,0x00,60
  };
  ACE_Message_Block buffer(64);
  OpenDDS::DCPS::Encoding xcdr2(OpenDDS::DCPS::Encoding::KIND_XCDR2, OpenDDS::DCPS::ENDIAN_BIG);
  OpenDDS::DCPS::Serializer ser(&buffer, xcdr2);
  ASSERT_TRUE(ser << &data);
  EXPECT_PRED_FORMAT2(assert_DataView, expected_cdr, buffer);
}

void nameMatches(const MinimalMemberDetail& mmd, const char* name)
{
  NameHash nh;
  hash_member_name(nh, name);
  EXPECT_TRUE(name_hash_equal(mmd.name_hash, nh));
}

void nameMatches(const CompleteMemberDetail& cmd, const char* name)
{
  EXPECT_EQ(cmd.name, name);
}

template <typename MCTO> // Minimal/Complete TypeObject
void checkTO(const MCTO& mcto)
{
  EXPECT_EQ(mcto.kind, TK_ENUM);
  EXPECT_EQ(mcto.enumerated_type.literal_seq.length(), 2u);
  EXPECT_EQ(mcto.enumerated_type.literal_seq[0].common.value, 0);
  nameMatches(mcto.enumerated_type.literal_seq[0].detail, "X");
  EXPECT_EQ(mcto.enumerated_type.literal_seq[1].common.value, 1);
  nameMatches(mcto.enumerated_type.literal_seq[1].detail, "Z");
}

void checkTI(const TypeIdentifier& ti, const TypeMap& map)
{
  const TypeMap::const_iterator it = map.find(ti);
  EXPECT_NE(it, map.end());
  switch (it->second.kind) {
  case EK_MINIMAL:
    checkTO(it->second.minimal);
    break;
  case EK_COMPLETE:
    checkTO(it->second.complete);
    break;
  }
}

template <typename CMSMS> // Complete/Minimal StructMemberSeq
void checkStructMembers(const CMSMS& cmsms, const TypeMap& map)
{
  if (cmsms.length() == 1) {
    return; // nested struct UsesEnumS
  }
  EXPECT_EQ(8u, cmsms.length());
  for (DDS::UInt32 i = 0; i < cmsms.length(); ++i) {
    const TypeIdentifier& ti = cmsms[i].common.member_type_id;
    switch (ti.kind()) {
    case EK_MINIMAL:
    case EK_COMPLETE:
      EXPECT_EQ(1u, map.count(ti));
      break;
    case TI_PLAIN_SEQUENCE_SMALL:
      EXPECT_EQ(1u, map.count(*ti.seq_sdefn().element_identifier));
      break;
    case TI_PLAIN_ARRAY_SMALL:
      EXPECT_EQ(1u, map.count(*ti.array_sdefn().element_identifier));
      break;
    default:
      EXPECT_TRUE(false);
    }
  }
}

void checkStruct(const TypeObject& to, const TypeMap& map)
{
  switch (to.kind) {
  case EK_MINIMAL:
    checkStructMembers(to.minimal.struct_type.member_seq, map);
    break;
  case EK_COMPLETE:
    checkStructMembers(to.complete.struct_type.member_seq, map);
    break;
  }
}

void checkAdded(const TypeMap& map)
{
  size_t enums = 0, aliases = 0, structs = 0, unions = 0;
  for (TypeMap::const_iterator it = map.begin(); it != map.end(); ++it) {
    TypeKind kind = TK_NONE;
    switch (it->second.kind) {
    case EK_MINIMAL:
      kind = it->second.minimal.kind;
      break;
    case EK_COMPLETE:
      kind = it->second.complete.kind;
      break;
    }
    switch (kind) {
    case TK_ENUM: ++enums; break;
    case TK_ALIAS: ++aliases; break;
    case TK_UNION: ++unions; break;
    case TK_STRUCTURE:
      ++structs;
      checkStruct(it->second, map);
      break;
    }
  }
  EXPECT_EQ(1u, enums); // Enu_t
  EXPECT_EQ(2u, aliases); // UsesEnumA, EnuSeq
  EXPECT_EQ(2u, structs); // UsesEnumS, TestEnums
  EXPECT_EQ(1u, unions); // UsesEnumU
}

TEST_F(dds_DCPS_XTypes_Utils, remove_enumerators)
{
  const TypeMap& minimalTM = getMinimalTypeMap<XTypesUtils_TestEnums_xtag>();
  const TypeMap& completeTM = getCompleteTypeMap<XTypesUtils_TestEnums_xtag>();
  tls_->add(minimalTM.begin(), minimalTM.end());
  tls_->add(completeTM.begin(), completeTM.end());

  Sequence<DDS::Int32> values_to_remove;
  values_to_remove.append(1);
  // Original: enum Enu_t { X, Y, Z };
  // Modified: enum Enu_t { X, Z };

  TypeMap miniAdded, compAdded;
  TypeIdentifier newEnumM, newEnumC;
  const TypeIdentifier newStructM = remove_enumerators(getMinimalTypeIdentifier<XTypesUtils_TestEnums_xtag>(),
                                                       getMinimalTypeIdentifier<XTypesUtils_Enu_t_xtag>(),
                                                       values_to_remove, *tls_, miniAdded, &newEnumM);
  EXPECT_NE(newStructM, TypeIdentifier::None);
  checkTI(newEnumM, miniAdded);
  EXPECT_EQ(miniAdded.size(), 6u);
  checkAdded(miniAdded);
  const TypeIdentifier newStructC = remove_enumerators(getCompleteTypeIdentifier<XTypesUtils_TestEnums_xtag>(),
                                                       getCompleteTypeIdentifier<XTypesUtils_Enu_t_xtag>(),
                                                       values_to_remove, *tls_, compAdded, &newEnumC);
  EXPECT_NE(newStructC, TypeIdentifier::None);
  checkTI(newEnumC, compAdded);
  EXPECT_EQ(compAdded.size(), 6u);
  checkAdded(compAdded);
}

namespace {
  DynamicTypeImpl* make_type(TypeKind kind, const char* name)
  {
    DynamicTypeImpl* const type = new DynamicTypeImpl;
    DDS::TypeDescriptor_var td = new TypeDescriptorImpl;
    td->kind(kind);
    td->name(name);
    type->set_descriptor(td);
    return type;
  }

  void add_member(DynamicTypeImpl* type, DDS::DynamicType_ptr member_type, bool optional = false)
  {
    DynamicTypeMemberImpl* const member = new DynamicTypeMemberImpl;
    DDS::DynamicTypeMember_var member_var = member;
    DDS::MemberDescriptor_var md = new MemberDescriptorImpl;
    md->name("m");
    md->id(type->get_member_count());
    md->index(type->get_member_count());
    md->type(member_type);
    md->is_optional(optional);
    member->set_descriptor(md);
    type->insert_dynamic_member(member);
  }

  DDS::DynamicType_var node_type(TypeLookupService& tls, const GUID_t& guid = GUID_UNKNOWN)
  {
    const TypeIdentifier& ti = getCompleteTypeIdentifier<DynamicDataImpl_Node_xtag>();
    const TypeMap& type_map = getCompleteTypeMap<DynamicDataImpl_Node_xtag>();
    tls.add(type_map.begin(), type_map.end());
    return tls.type_identifier_to_dynamic(ti, guid);
  }
}

TEST(dds_DCPS_XTypes_Utils_DynamicTypeIsValid, Recursive)
{
  TypeLookupService tls;
  const DDS::DynamicType_var node = node_type(tls);
  EXPECT_TRUE(dynamic_type_is_valid(node));
}

TEST(dds_DCPS_XTypes_Utils_DynamicTypeIsValid, Cycles)
{
  // struct S { S s; };
  DynamicTypeImpl* const s = make_type(TK_STRUCTURE, "S");
  DDS::DynamicType_var s_var = s;
  add_member(s, s);
  EXPECT_FALSE(dynamic_type_is_valid(s));
  s->clear();

  // struct O { @optional O o; };
  DynamicTypeImpl* const o = make_type(TK_STRUCTURE, "O");
  DDS::DynamicType_var o_var = o;
  add_member(o, o, true);
  EXPECT_TRUE(dynamic_type_is_valid(o));
  o->clear();

  // struct B : B {};
  DynamicTypeImpl* const b = make_type(TK_STRUCTURE, "B");
  DDS::DynamicType_var b_var = b;
  DDS::TypeDescriptor_var b_td;
  b->get_descriptor(b_td);
  b_td->base_type(b);
  EXPECT_FALSE(dynamic_type_is_valid(b));
  b_td->base_type(0);

  // struct A { A_array a; }; through an array
  DynamicTypeImpl* const a = make_type(TK_STRUCTURE, "A");
  DDS::DynamicType_var a_var = a;
  DynamicTypeImpl* const arr = make_type(TK_ARRAY, "A_array");
  DDS::DynamicType_var arr_var = arr;
  DDS::TypeDescriptor_var arr_td;
  arr->get_descriptor(arr_td);
  arr_td->element_type(a);
  add_member(a, arr);
  EXPECT_FALSE(dynamic_type_is_valid(a));
  a->clear();
  arr_td->element_type(0);
}

TEST(dds_DCPS_XTypes_Utils_DynamicTypeIsValid, Incomplete)
{
  DynamicTypeImpl* const s = make_type(TK_STRUCTURE, "S");
  DDS::DynamicType_var s_var = s;
  DDS::DynamicType_var no_descriptor = new DynamicTypeImpl;
  add_member(s, no_descriptor);
  EXPECT_FALSE(dynamic_type_is_valid(s));
  EXPECT_FALSE(dynamic_type_is_valid(0));
}

TEST(dds_DCPS_XTypes_Utils_DynamicTypeIsValid, Depth)
{
  const unsigned prev_max = Serializer::max_nesting_depth();
  Serializer::max_nesting_depth(3);

  // Structs nested by value: 3 levels pass, 4 fail. Primitives and aliases aren't levels.
  DDS::DynamicType_var int32 = make_type(TK_INT32, "Int32");
  DynamicTypeImpl* const inner = make_type(TK_STRUCTURE, "Inner");
  DDS::DynamicType_var inner_var = inner;
  add_member(inner, int32);
  DynamicTypeImpl* const alias = make_type(TK_ALIAS, "InnerAlias");
  DDS::DynamicType_var alias_var = alias;
  DDS::TypeDescriptor_var alias_td;
  alias->get_descriptor(alias_td);
  alias_td->base_type(inner);
  DynamicTypeImpl* const middle = make_type(TK_STRUCTURE, "Middle");
  DDS::DynamicType_var middle_var = middle;
  add_member(middle, alias);
  DynamicTypeImpl* const outer = make_type(TK_STRUCTURE, "Outer");
  DDS::DynamicType_var outer_var = outer;
  add_member(outer, middle);
  EXPECT_TRUE(dynamic_type_is_valid(outer));
  DynamicTypeImpl* const top = make_type(TK_STRUCTURE, "Top");
  DDS::DynamicType_var top_var = top;
  add_member(top, outer);
  EXPECT_FALSE(dynamic_type_is_valid(top));
  inner->clear();
  alias_td->base_type(0);
  middle->clear();
  outer->clear();
  top->clear();

  // Building a remote DynamicType counts every type reference, including through
  // sequences. Node is 1 level by value, but its sequence is 3 references deep.
  Serializer::max_nesting_depth(2);
  {
    TypeLookupService tls;
    GUID_t remote = GUID_UNKNOWN;
    remote.guidPrefix[0] = 1;
    EXPECT_FALSE(dynamic_type_is_valid(node_type(tls, remote)));
    EXPECT_TRUE(dynamic_type_is_valid(node_type(tls)));
  }
  Serializer::max_nesting_depth(3);
  {
    TypeLookupService tls;
    GUID_t remote = GUID_UNKNOWN;
    remote.guidPrefix[0] = 1;
    EXPECT_TRUE(dynamic_type_is_valid(node_type(tls, remote)));
  }

  Serializer::max_nesting_depth(prev_max);
}

#endif // OPENDDS_SAFETY_PROFILE
