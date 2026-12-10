/*
 *
 *
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#include <dds/DCPS/XTypes/TypeLookupService.h>
#include <dds/DCPS/debug.h>
#include <dds/DCPS/SafetyProfileStreams.h>
#ifndef OPENDDS_SAFETY_PROFILE
#  include <DynamicDataXcdrReadImplTypeSupportImpl.h>
#  include <dds/DCPS/Service_Participant.h>
#endif

#include <gtest/gtest.h>

#include <cstring>
#include <vector>

using namespace OpenDDS;
using namespace OpenDDS::XTypes;

namespace {

TypeObject minimal_bitmask(BitmaskTypeFlag flags)
{
  MinimalBitmaskType bitmask;
  bitmask.bitmask_flags = flags;
  bitmask.header.common.bit_bound = 8;
  MinimalBitflag flag;
  flag.detail = MinimalMemberDetail("FLAG_0");
  bitmask.flag_seq.append(flag);
  return TypeObject(MinimalTypeObject(bitmask));
}

TypeObject complete_bitmask(BitmaskTypeFlag flags)
{
  CompleteBitmaskType bitmask;
  bitmask.bitmask_flags = flags;
  bitmask.header.common.bit_bound = 8;
  bitmask.header.detail.type_name = "TypeLookupServiceTest::Flags";
  CompleteBitflag flag;
  flag.detail.name = "FLAG_0";
  bitmask.flag_seq.append(flag);
  return TypeObject(CompleteTypeObject(bitmask));
}

bool added_to_cache(const TypeObject& to)
{
  TypeLookupService tls;
  TypeIdentifierTypeObjectPairSeq types;
  types.append(TypeIdentifierTypeObjectPair(makeTypeIdentifier(to), to));
  tls.add_type_objects_to_cache(types);
  return tls.type_object_in_cache(types[0].type_identifier);
}

} // namespace

TEST(dds_DCPS_XTypes_TypeLookupService, AddBitmaskTypeObjectFlags)
{
  OpenDDS::DCPS::LogRestore restore;
  OpenDDS::DCPS::log_level.set(OpenDDS::DCPS::LogLevel::None);

  // No flags means appendable (XTypes 1.4)
  EXPECT_TRUE(added_to_cache(minimal_bitmask(0)));
  EXPECT_TRUE(added_to_cache(complete_bitmask(0)));

  EXPECT_TRUE(added_to_cache(minimal_bitmask(IS_FINAL)));
  EXPECT_TRUE(added_to_cache(complete_bitmask(IS_FINAL)));
  EXPECT_TRUE(added_to_cache(minimal_bitmask(IS_APPENDABLE)));
  EXPECT_TRUE(added_to_cache(complete_bitmask(IS_APPENDABLE)));

  EXPECT_FALSE(added_to_cache(minimal_bitmask(IS_MUTABLE)));
  EXPECT_FALSE(added_to_cache(complete_bitmask(IS_MUTABLE)));
}

#ifndef OPENDDS_SAFETY_PROFILE

namespace {
  // Members of the generated SCC for Node and NodeSeq, in scc_index order
  TypeIdentifierTypeObjectPairSeq node_scc(EquivalenceKind ek)
  {
    const TypeMap& type_map = ek == EK_MINIMAL ?
      DCPS::getMinimalTypeMap<DCPS::Node_xtag>() : DCPS::getCompleteTypeMap<DCPS::Node_xtag>();
    const TypeIdentifier& node = ek == EK_MINIMAL ?
      DCPS::getMinimalTypeIdentifier<DCPS::Node_xtag>() : DCPS::getCompleteTypeIdentifier<DCPS::Node_xtag>();
    TypeIdentifierTypeObjectPairSeq pairs;
    for (TypeMap::const_iterator pos = type_map.begin(); pos != type_map.end(); ++pos) {
      if (pos->first.kind() == TI_STRONGLY_CONNECTED_COMPONENT &&
          make_scc_id_or_default(pos->first) == make_scc_id_or_default(node)) {
        pairs.append(TypeIdentifierTypeObjectPair(pos->first, pos->second));
      }
    }
    return pairs;
  }

  TypeIdentifierTypeObjectPair struct_pair(EquivalenceKind ek)
  {
    const TypeMap& type_map = ek == EK_MINIMAL ?
      DCPS::getMinimalTypeMap<DCPS::MutableArrayStruct_xtag>() :
      DCPS::getCompleteTypeMap<DCPS::MutableArrayStruct_xtag>();
    const TypeIdentifier& ti = ek == EK_MINIMAL ?
      DCPS::getMinimalTypeIdentifier<DCPS::MutableArrayStruct_xtag>() :
      DCPS::getCompleteTypeIdentifier<DCPS::MutableArrayStruct_xtag>();
    return TypeIdentifierTypeObjectPair(ti, type_map.find(ti)->second);
  }

  void add_pair(TypeIdentifierTypeObjectPairSeq& seq, const TypeIdentifierTypeObjectPair& pair)
  {
    seq.append(pair);
  }

  struct ValidateTypeObjects {
    explicit ValidateTypeObjects(bool flag)
      : prev(TheServiceParticipant->validate_type_objects())
    {
      TheServiceParticipant->validate_type_objects(flag);
    }
    ~ValidateTypeObjects()
    {
      TheServiceParticipant->validate_type_objects(prev);
    }
    const bool prev;
  };
}

TEST(dds_DCPS_XTypes_TypeLookupService, SccHashMatchesGenerated)
{
  const EquivalenceKind kinds[] = {EK_MINIMAL, EK_COMPLETE};
  for (size_t k = 0; k < 2; ++k) {
    const TypeIdentifierTypeObjectPairSeq pairs = node_scc(kinds[k]);
    ASSERT_GT(pairs.length(), 1u);
    TypeObjectSeq members;
    for (ACE_CDR::ULong i = 0; i < pairs.length(); ++i) {
      EXPECT_EQ(static_cast<ACE_CDR::Long>(i + 1), pairs[i].type_identifier.sc_component_id().scc_index);
      members.append(pairs[i].type_object);
    }
    const StronglyConnectedComponentId& scc = pairs[0].type_identifier.sc_component_id();
    EquivalenceHash hash;
    make_scc_hash(hash, scc, members);
    EXPECT_EQ(0, std::memcmp(hash, scc.sc_component_id.hash, sizeof hash));
  }
}

TEST(dds_DCPS_XTypes_TypeLookupService, AddTypeObjectsValidatesHash)
{
  const ValidateTypeObjects validate(true);
  const TypeIdentifierTypeObjectPair good = struct_pair(EK_MINIMAL);

  TypeIdentifierTypeObjectPair bad = good;
  bad.type_identifier.equivalence_hash()[0] ^= 1;
  TypeIdentifierTypeObjectPair wrong_kind(struct_pair(EK_COMPLETE).type_identifier, good.type_object);

  TypeIdentifierTypeObjectPairSeq types;
  add_pair(types, good);
  add_pair(types, bad);
  add_pair(types, wrong_kind);

  TypeLookupService tls;
  tls.add_type_objects_to_cache(types);
  EXPECT_TRUE(tls.type_object_in_cache(good.type_identifier));
  EXPECT_FALSE(tls.type_object_in_cache(bad.type_identifier));
  EXPECT_FALSE(tls.type_object_in_cache(wrong_kind.type_identifier));
}

TEST(dds_DCPS_XTypes_TypeLookupService, AddTypeObjectsWithoutValidation)
{
  const ValidateTypeObjects validate(false);
  TypeIdentifierTypeObjectPair bad = struct_pair(EK_MINIMAL);
  bad.type_identifier.equivalence_hash()[0] ^= 1;
  TypeIdentifierTypeObjectPairSeq types;
  add_pair(types, bad);

  TypeLookupService tls;
  tls.add_type_objects_to_cache(types);
  EXPECT_TRUE(tls.type_object_in_cache(bad.type_identifier));
}

TEST(dds_DCPS_XTypes_TypeLookupService, AddTypeObjectsDoesNotReplace)
{
  const ValidateTypeObjects validate(false);
  const TypeIdentifierTypeObjectPair good = struct_pair(EK_MINIMAL);
  TypeIdentifierTypeObjectPairSeq types;
  add_pair(types, TypeIdentifierTypeObjectPair(good.type_identifier, struct_pair(EK_COMPLETE).type_object));

  TypeLookupService tls;
  tls.add(good.type_identifier, good.type_object);
  tls.add_type_objects_to_cache(types);
  EXPECT_EQ(EK_MINIMAL, tls.get_type_object(good.type_identifier).kind);
}

namespace {
  TypeObject scc_struct(TypeFlag flags, const TypeIdentifier& member_type)
  {
    MinimalStructType st;
    st.struct_flags = flags;
    st.header.base_type = TypeIdentifier(TK_NONE);
    MinimalStructMember m;
    m.common.member_id = 0;
    m.common.member_flags = IS_OPTIONAL;
    m.common.member_type_id = member_type;
    st.member_seq.append(m);
    return TypeObject(MinimalTypeObject(st));
  }
}

TEST(dds_DCPS_XTypes_TypeLookupService, AddSccOnlyWhenComplete)
{
  OpenDDS::DCPS::LogRestore restore;
  OpenDDS::DCPS::log_level.set(OpenDDS::DCPS::LogLevel::None);
  const ValidateTypeObjects validate(true);
  const TypeIdentifierTypeObjectPairSeq scc = node_scc(EK_MINIMAL);

  {
    TypeLookupService tls;
    tls.add_type_objects_to_cache(scc);
    for (ACE_CDR::ULong i = 0; i < scc.length(); ++i) {
      EXPECT_TRUE(tls.type_object_in_cache(scc[i].type_identifier));
    }
  }

  {
    // Missing a member
    TypeIdentifierTypeObjectPairSeq partial;
    for (ACE_CDR::ULong i = 1; i < scc.length(); ++i) {
      add_pair(partial, scc[i]);
    }
    TypeLookupService tls;
    tls.add_type_objects_to_cache(partial);
    for (ACE_CDR::ULong i = 0; i < scc.length(); ++i) {
      EXPECT_FALSE(tls.type_object_in_cache(scc[i].type_identifier));
    }
  }

  {
    // Members swapped
    TypeIdentifierTypeObjectPairSeq swapped(scc);
    swapped[0].type_object = scc[1].type_object;
    swapped[1].type_object = scc[0].type_object;
    TypeLookupService tls;
    tls.add_type_objects_to_cache(swapped);
    for (ACE_CDR::ULong i = 0; i < scc.length(); ++i) {
      EXPECT_FALSE(tls.type_object_in_cache(scc[i].type_identifier));
    }
  }

  {
    // Index out of range
    TypeIdentifierTypeObjectPairSeq extra(scc);
    TypeIdentifierTypeObjectPair beyond = scc[0];
    beyond.type_identifier.sc_component_id().scc_index = scc[0].type_identifier.sc_component_id().scc_length + 1;
    add_pair(extra, beyond);
    TypeLookupService tls;
    tls.add_type_objects_to_cache(extra);
    for (ACE_CDR::ULong i = 0; i < scc.length(); ++i) {
      EXPECT_FALSE(tls.type_object_in_cache(scc[i].type_identifier));
    }
  }

  {
    // A correctly hashed member that set_type_object_defaults rejects
    TypeIdentifier id(TI_STRONGLY_CONNECTED_COMPONENT);
    id.sc_component_id().sc_component_id.kind = EK_MINIMAL;
    std::memset(id.sc_component_id().sc_component_id.hash, 0, sizeof(EquivalenceHash));
    id.sc_component_id().scc_length = 2;
    TypeIdentifier first = id, second = id;
    first.sc_component_id().scc_index = 1;
    second.sc_component_id().scc_index = 2;
    TypeObjectSeq members;
    members.append(scc_struct(0, second));
    members.append(scc_struct(IS_FINAL, first));
    EquivalenceHash hash;
    make_scc_hash(hash, id.sc_component_id(), members);
    std::memcpy(id.sc_component_id().sc_component_id.hash, hash, sizeof hash);
    first = id;
    first.sc_component_id().scc_index = 1;
    second = id;
    second.sc_component_id().scc_index = 2;
    TypeIdentifierTypeObjectPairSeq bad_flags;
    bad_flags.append(TypeIdentifierTypeObjectPair(first, scc_struct(0, second)));
    bad_flags.append(TypeIdentifierTypeObjectPair(second, scc_struct(IS_FINAL, first)));
    TypeLookupService tls;
    tls.add_type_objects_to_cache(bad_flags);
    EXPECT_FALSE(tls.type_object_in_cache(first));
    EXPECT_FALSE(tls.type_object_in_cache(second));
  }
}

TEST(dds_DCPS_XTypes_TypeLookupService, GetTypeObjectsScc)
{
  const TypeIdentifierTypeObjectPairSeq scc = node_scc(EK_MINIMAL);
  const TypeIdentifier scc_id = make_scc_id_or_default(scc[0].type_identifier);

  TypeLookupService tls;
  for (ACE_CDR::ULong i = 0; i < scc.length(); ++i) {
    tls.add(scc[i].type_identifier, scc[i].type_object);
  }

  TypeIdentifierSeq request;
  request.append(scc_id);
  TypeIdentifierTypeObjectPairSeq reply;
  tls.get_type_objects(request, reply);
  EXPECT_EQ(scc.length(), reply.length());

  // A huge scc_length doesn't match the cached component
  TypeIdentifier huge = scc_id;
  huge.sc_component_id().scc_length = 0x7fffffff;
  request[0] = huge;
  reply.length(0);
  tls.get_type_objects(request, reply);
  EXPECT_EQ(0u, reply.length());

  // Incomplete components are not sent
  TypeLookupService partial;
  partial.add(scc[0].type_identifier, scc[0].type_object);
  request[0] = scc_id;
  partial.get_type_objects(request, reply);
  EXPECT_EQ(0u, reply.length());
}

TEST(dds_DCPS_XTypes_TypeLookupService, RemoteTypeIdentifierMap)
{
  const ValidateTypeObjects validate(true);
  const TypeIdentifierTypeObjectPair minimal = struct_pair(EK_MINIMAL);
  const TypeIdentifierTypeObjectPair complete = struct_pair(EK_COMPLETE);

  TypeLookupService tls;
  tls.add(complete.type_identifier, complete.type_object);

  TypeIdentifierPairSeq pairs;
  TypeIdentifier wrong = minimal.type_identifier;
  wrong.equivalence_hash()[0] ^= 1;
  pairs.append(TypeIdentifierPair(complete.type_identifier, wrong));
  tls.add_remote_type_identifier_map(pairs);
  TypeIdentifier result;
  EXPECT_FALSE(tls.get_minimal_type_identifier(complete.type_identifier, result));

  pairs[0].type_identifier2 = minimal.type_identifier;
  tls.add_remote_type_identifier_map(pairs);
  EXPECT_TRUE(tls.get_minimal_type_identifier(complete.type_identifier, result));
  EXPECT_EQ(minimal.type_identifier, result);
}

namespace {
  TypeObject chain_struct(int i, const TypeIdentifier& member_type)
  {
    CompleteStructType st;
    st.struct_flags = IS_FINAL;
    st.header.base_type = TypeIdentifier(TK_NONE);
    st.header.detail.type_name = ("S" + DCPS::to_dds_string(i)).c_str();
    CompleteStructMember m;
    m.common.member_id = 0;
    m.common.member_flags = 0;
    m.common.member_type_id = member_type;
    m.detail.name = "m";
    st.member_seq.append(m);
    return TypeObject(CompleteTypeObject(st));
  }
}

TEST(dds_DCPS_XTypes_TypeLookupService, RemoteTypeIdentifierMapChain)
{
  const ValidateTypeObjects validate(true);

  // S_i has a member of type S_{i+1}, and the pairs are sent with dependents first.
  // Converting each pair once keeps this linear; retrying the list was quadratic.
  const int n = 5000;
  std::vector<TypeIdentifier> complete(n), minimal(n);
  TypeIdentifierTypeObjectPairSeq types;
  types.length(n);
  TypeLookupService helper;
  for (int i = n - 1; i >= 0; --i) {
    const TypeObject cto = chain_struct(i, i == n - 1 ? TypeIdentifier(TK_INT32) : complete[i + 1]);
    complete[i] = makeTypeIdentifier(cto);
    TypeObject mto;
    ASSERT_TRUE(helper.complete_to_minimal_type_object(cto, mto));
    minimal[i] = makeTypeIdentifier(mto);
    TypeIdentifierPairSeq one;
    one.append(TypeIdentifierPair(complete[i], minimal[i]));
    helper.update_type_identifier_map(one);
    types[i] = TypeIdentifierTypeObjectPair(complete[i], cto);
  }

  TypeLookupService tls;
  tls.add_type_objects_to_cache(types);
  TypeIdentifierPairSeq pairs;
  for (int i = 0; i < n; ++i) {
    pairs.append(TypeIdentifierPair(complete[i], minimal[i]));
  }
  pairs[n - 2].type_identifier2.equivalence_hash()[0] ^= 1;
  tls.add_remote_type_identifier_map(pairs);

  // Everything that depends on the wrong pair is rejected
  TypeIdentifier result;
  EXPECT_TRUE(tls.get_minimal_type_identifier(complete[n - 1], result));
  for (int i = 0; i < n - 1; ++i) {
    EXPECT_FALSE(tls.get_minimal_type_identifier(complete[i], result));
  }

  pairs[n - 2].type_identifier2 = minimal[n - 2];
  tls.add_remote_type_identifier_map(pairs);
  for (int i = 0; i < n; ++i) {
    EXPECT_TRUE(tls.get_minimal_type_identifier(complete[i], result));
    EXPECT_EQ(minimal[i], result);
  }
}

namespace {
  DCPS::GUID_t participant(unsigned char id)
  {
    DCPS::GUID_t guid = DCPS::GUID_UNKNOWN;
    guid.guidPrefix[0] = id;
    guid.entityId = DCPS::ENTITYID_PARTICIPANT;
    return guid;
  }

  TypeIdentifierTypeObjectPairSeq struct_types()
  {
    TypeIdentifierTypeObjectPairSeq types;
    add_pair(types, struct_pair(EK_MINIMAL));
    add_pair(types, struct_pair(EK_COMPLETE));
    return types;
  }

  TypeIdentifierTypeObjectPair chain_pair(int i, const TypeIdentifier& member_type)
  {
    const TypeObject to = chain_struct(i, member_type);
    return TypeIdentifierTypeObjectPair(makeTypeIdentifier(to), to);
  }

  struct MaxTypeObjects {
    explicit MaxTypeObjects(DDS::UInt32 max)
      : prev(TheServiceParticipant->max_type_objects_per_participant())
    {
      TheServiceParticipant->max_type_objects_per_participant(max);
    }

    ~MaxTypeObjects()
    {
      TheServiceParticipant->max_type_objects_per_participant(prev);
    }

    const DDS::UInt32 prev;
  };
}

TEST(dds_DCPS_XTypes_TypeLookupService, RemoveParticipant)
{
  const TypeIdentifierTypeObjectPairSeq types = struct_types();
  const TypeIdentifier& ti = types[0].type_identifier;
  const TypeIdentifier& complete = types[1].type_identifier;
  TypeIdentifierPairSeq pairs;
  pairs.append(TypeIdentifierPair(complete, ti));

  TypeLookupService tls;
  tls.add_type_objects_to_cache(types, participant(1));
  tls.add_type_objects_to_cache(types, participant(2));
  tls.add_remote_type_identifier_map(pairs);

  tls.remove_participant(participant(1));
  EXPECT_TRUE(tls.type_object_in_cache(ti));
  tls.remove_participant(participant(2));
  EXPECT_FALSE(tls.type_object_in_cache(ti));
  EXPECT_FALSE(tls.type_object_in_cache(complete));

  // The complete-to-minimal mapping goes with the complete TypeObject
  tls.add(complete, types[1].type_object);
  TypeIdentifier result;
  EXPECT_FALSE(tls.get_minimal_type_identifier(complete, result));
}

TEST(dds_DCPS_XTypes_TypeLookupService, LocalTypesNotRemoved)
{
  const TypeIdentifierTypeObjectPairSeq types = struct_types();
  const TypeIdentifier& ti = types[0].type_identifier;

  {
    // Added locally after a peer sent it
    TypeLookupService tls;
    tls.add_type_objects_to_cache(types, participant(1));
    tls.add(ti, types[0].type_object);
    tls.remove_participant(participant(1));
    EXPECT_TRUE(tls.type_object_in_cache(ti));
    EXPECT_FALSE(tls.type_object_in_cache(types[1].type_identifier));
  }

  {
    // Added locally before a peer sent it
    TypeLookupService tls;
    tls.add(ti, types[0].type_object);
    tls.add_type_objects_to_cache(types, participant(1));
    tls.remove_participant(participant(1));
    EXPECT_TRUE(tls.type_object_in_cache(ti));
  }

  {
    // Retained for a DynamicType
    TypeLookupService tls;
    tls.add_type_objects_to_cache(types, participant(1));
    tls.retain(ti);
    tls.remove_participant(participant(1));
    EXPECT_TRUE(tls.type_object_in_cache(ti));
    EXPECT_FALSE(tls.type_object_in_cache(types[1].type_identifier));
  }
}

TEST(dds_DCPS_XTypes_TypeLookupService, SharedDependencyKept)
{
  // A and B both use D, but participant 2 doesn't send D because it's already cached
  const TypeIdentifierTypeObjectPair d = chain_pair(1, TypeIdentifier(TK_INT32));
  const TypeIdentifierTypeObjectPair a = chain_pair(0, d.type_identifier);
  const TypeIdentifierTypeObjectPair b = chain_pair(2, d.type_identifier);
  TypeIdentifierTypeObjectPairSeq from1;
  add_pair(from1, a);
  add_pair(from1, d);
  TypeIdentifierTypeObjectPairSeq from2;
  add_pair(from2, b);

  TypeLookupService tls;
  tls.add_type_objects_to_cache(from1, participant(1));
  tls.add_type_objects_to_cache(from2, participant(2));
  tls.remove_participant(participant(1));
  EXPECT_FALSE(tls.type_object_in_cache(a.type_identifier));
  EXPECT_TRUE(tls.type_object_in_cache(d.type_identifier));
  tls.remove_participant(participant(2));
  EXPECT_FALSE(tls.type_object_in_cache(b.type_identifier));
  EXPECT_FALSE(tls.type_object_in_cache(d.type_identifier));
}

TEST(dds_DCPS_XTypes_TypeLookupService, RetainBeforeReceived)
{
  const TypeIdentifierTypeObjectPair d = chain_pair(1, TypeIdentifier(TK_INT32));
  const TypeIdentifierTypeObjectPair a = chain_pair(0, d.type_identifier);
  TypeIdentifierTypeObjectPairSeq types;
  add_pair(types, a);
  add_pair(types, d);

  TypeLookupService tls;
  tls.retain(a.type_identifier);
  tls.add_type_objects_to_cache(types, participant(1));
  tls.remove_participant(participant(1));
  EXPECT_TRUE(tls.type_object_in_cache(a.type_identifier));
  EXPECT_TRUE(tls.type_object_in_cache(d.type_identifier));
}

TEST(dds_DCPS_XTypes_TypeLookupService, RetainBounded)
{
  // A reference to a component claiming 2^31-1 members doesn't look each one up
  TypeIdentifier scc(TI_STRONGLY_CONNECTED_COMPONENT);
  scc.sc_component_id().sc_component_id.kind = EK_MINIMAL;
  std::memset(scc.sc_component_id().sc_component_id.hash, 1, sizeof(EquivalenceHash));
  scc.sc_component_id().scc_length = 0x7fffffff;
  scc.sc_component_id().scc_index = 1;
  const TypeObject huge = scc_struct(IS_FINAL, scc);
  TypeIdentifierTypeObjectPairSeq types;
  add_pair(types, TypeIdentifierTypeObjectPair(makeTypeIdentifier(huge), huge));

  // A long chain is walked without recursion
  const int n = 50000;
  TypeIdentifier next(TK_INT32);
  for (int i = n - 1; i >= 0; --i) {
    const TypeIdentifierTypeObjectPair link = chain_pair(i, next);
    add_pair(types, link);
    next = link.type_identifier;
  }

  const MaxTypeObjects max(n + 1);
  TypeLookupService tls;
  tls.add_type_objects_to_cache(types, participant(1));
  tls.retain(types[0].type_identifier);
  tls.retain(next);
  tls.remove_participant(participant(1));
  EXPECT_TRUE(tls.type_object_in_cache(types[0].type_identifier));
  EXPECT_TRUE(tls.type_object_in_cache(types[n].type_identifier));
}

TEST(dds_DCPS_XTypes_TypeLookupService, RetainScc)
{
  const TypeIdentifierTypeObjectPairSeq scc = node_scc(EK_MINIMAL);
  TypeLookupService tls;
  tls.add_type_objects_to_cache(scc, participant(1));
  tls.retain(DCPS::getMinimalTypeIdentifier<DCPS::Node_xtag>());
  tls.remove_participant(participant(1));
  for (ACE_CDR::ULong i = 0; i < scc.length(); ++i) {
    EXPECT_TRUE(tls.type_object_in_cache(scc[i].type_identifier));
  }
}

TEST(dds_DCPS_XTypes_TypeLookupService, PinDefersRemoval)
{
  const TypeIdentifierTypeObjectPairSeq types = struct_types();
  const TypeIdentifier& ti = types[0].type_identifier;

  TypeLookupService tls;
  tls.add_type_objects_to_cache(types, participant(1));
  {
    const TypeLookupService::Pin pin(&tls);
    const TypeObject& to = tls.get_type_object(ti);
    tls.remove_participant(participant(1));
    EXPECT_EQ(EK_MINIMAL, to.kind);
    EXPECT_TRUE(tls.type_object_in_cache(ti));
  }
  EXPECT_FALSE(tls.type_object_in_cache(ti));

  // Sent again while removal was deferred
  tls.add_type_objects_to_cache(types, participant(1));
  {
    const TypeLookupService::Pin pin(&tls);
    tls.remove_participant(participant(1));
    tls.add_type_objects_to_cache(types, participant(2));
  }
  EXPECT_TRUE(tls.type_object_in_cache(ti));
}

TEST(dds_DCPS_XTypes_TypeLookupService, MaxTypeObjectsPerParticipant)
{
  const TypeIdentifierTypeObjectPairSeq types = struct_types();
  TypeIdentifierTypeObjectPairSeq one;
  add_pair(one, types[0]);
  TypeIdentifierTypeObjectPairSeq other;
  add_pair(other, types[1]);

  {
    const MaxTypeObjects max(1);
    TypeLookupService tls;
    tls.add_type_objects_to_cache(types, participant(1));
    EXPECT_FALSE(tls.type_object_in_cache(types[0].type_identifier));
    EXPECT_FALSE(tls.type_object_in_cache(types[1].type_identifier));
    tls.add_type_objects_to_cache(one, participant(1));
    EXPECT_TRUE(tls.type_object_in_cache(types[0].type_identifier));
  }

  {
    // Sending the same one again doesn't count twice
    const MaxTypeObjects max(2);
    TypeLookupService tls;
    tls.add_type_objects_to_cache(one, participant(1));
    tls.add_type_objects_to_cache(one, participant(1));
    tls.add_type_objects_to_cache(other, participant(1));
    EXPECT_TRUE(tls.type_object_in_cache(types[1].type_identifier));
  }
}

#endif // OPENDDS_SAFETY_PROFILE
