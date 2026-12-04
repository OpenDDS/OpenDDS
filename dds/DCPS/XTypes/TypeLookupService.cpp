/*
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */
#include <DCPS/DdsDcps_pch.h>

#include "TypeLookupService.h"

#include "../debug.h"
#include "../GuidConverter.h"
#include "../SafetyProfileStreams.h"
#include "../Service_Participant.h"

#include <cstring>
#include <sstream>

OPENDDS_BEGIN_VERSIONED_NAMESPACE_DECL

#ifndef OPENDDS_SAFETY_PROFILE
namespace {

using namespace OpenDDS::XTypes;
void handle_tryconstruct_flags(DDS::MemberDescriptor* md, MemberFlag mf)
{
  if (mf & TRY_CONSTRUCT1) {
    md->try_construct_kind((mf & TRY_CONSTRUCT2) ? DDS::TRIM : DDS::DISCARD);
  } else if (mf & TRY_CONSTRUCT2) {
    md->try_construct_kind(DDS::USE_DEFAULT);
  } else {
    ACE_ERROR((LM_ERROR, ACE_TEXT("(%P|%t) handle_tryconstruct_flags -")
               ACE_TEXT(" Invalid TryConstruct Kind\n")));
  }
}

}
#endif

namespace OpenDDS {
namespace XTypes {

namespace {
  DCPS::String hash_id_to_string(const TypeIdentifier& ti)
  {
    switch (ti.kind()) {
    case EK_MINIMAL:
    case EK_COMPLETE:
      return DCPS::String(ti.kind() == EK_MINIMAL ? "minimal " : "complete ") +
        equivalence_hash_to_string(ti.equivalence_hash());
    case TI_STRONGLY_CONNECTED_COMPONENT:
      return DCPS::String(ti.sc_component_id().sc_component_id.kind == EK_MINIMAL ? "minimal " : "complete ") +
        equivalence_hash_to_string(ti.sc_component_id().sc_component_id.hash) +
        " length " + DCPS::to_dds_string(static_cast<int>(ti.sc_component_id().scc_length));
    default:
      return "kind " + DCPS::to_dds_string(static_cast<unsigned>(ti.kind()));
    }
  }

  bool same_scc(const StronglyConnectedComponentId& a, const StronglyConnectedComponentId& b)
  {
    return a.sc_component_id.kind == b.sc_component_id.kind &&
      std::memcmp(a.sc_component_id.hash, b.sc_component_id.hash, sizeof(EquivalenceHash)) == 0 &&
      a.scc_length == b.scc_length;
  }

  bool hash_matches(const TypeIdentifier& ti, const TypeObject& to, bool old_format)
  {
    if ((ti.kind() != EK_MINIMAL && ti.kind() != EK_COMPLETE) || to.kind != ti.kind()) {
      return false;
    }
    if (makeTypeIdentifier(to) == ti) {
      return true;
    }
    if (!old_format) {
      return false;
    }
    DCPS::Encoding encoding = get_typeobject_encoding();
    encoding.skip_sequence_dheader(true);
    return makeTypeIdentifier(to, &encoding) == ti;
  }

  bool scc_hash_matches(const StronglyConnectedComponentId& scc, const TypeObjectSeq& members,
                        bool old_format)
  {
    for (ACE_CDR::ULong i = 0; i < members.length(); ++i) {
      if (members[i].kind != scc.sc_component_id.kind) {
        return false;
      }
    }
    EquivalenceHash hash;
    make_scc_hash(hash, scc, members);
    if (std::memcmp(hash, scc.sc_component_id.hash, sizeof hash) == 0) {
      return true;
    }
    if (!old_format) {
      return false;
    }
    DCPS::Encoding encoding = get_typeobject_encoding();
    encoding.skip_sequence_dheader(true);
    make_scc_hash(hash, scc, members, &encoding);
    return std::memcmp(hash, scc.sc_component_id.hash, sizeof hash) == 0;
  }
}

TypeLookupService::TypeLookupService()
  : pins_(0)
{
  to_empty_.minimal.kind = TK_NONE;
  to_empty_.complete.kind = TK_NONE;

  type_info_empty_.minimal.typeid_with_size.type_id = TypeIdentifier(TK_NONE);
  type_info_empty_.complete.typeid_with_size.type_id = TypeIdentifier(TK_NONE);
}

TypeLookupService::~TypeLookupService()
{
#ifndef OPENDDS_SAFETY_PROFILE
  for (GuidTypeMap::const_iterator pos = gt_map_.begin(), limit = gt_map_.end(); pos != limit; ++pos) {
    for (DynamicTypeMap::const_iterator pos2 = pos->second.begin(), limit2 = pos->second.end(); pos2 != limit2; ++pos2) {
      pos2->second->clear();
    }
  }
#endif
}

TypeLookupService::Pin::Pin(const TypeLookupService* tls)
  : tls_(const_cast<TypeLookupService*>(tls))
{
  if (tls_) {
    ACE_GUARD(ACE_Thread_Mutex, g, tls_->mutex_);
    ++tls_->pins_;
  }
}

TypeLookupService::Pin::Pin(const Pin& other)
  : tls_(other.tls_)
{
  if (tls_) {
    ACE_GUARD(ACE_Thread_Mutex, g, tls_->mutex_);
    ++tls_->pins_;
  }
}

TypeLookupService::Pin::~Pin()
{
  if (tls_) {
    tls_->unpin();
  }
}

void TypeLookupService::unpin()
{
  ACE_GUARD(ACE_Thread_Mutex, g, mutex_);
  if (--pins_ > 0) {
    return;
  }
  for (TypeIdentifierSet::const_iterator pos = pending_erase_.begin(); pos != pending_erase_.end(); ++pos) {
    const RefCountMap::const_iterator ref = remote_refs_.find(*pos);
    if (ref != remote_refs_.end() && ref->second == 0) {
      erase_type_i(*pos);
    }
  }
  pending_erase_.clear();
}

void TypeLookupService::erase_type_i(const TypeIdentifier& type_id)
{
  remote_refs_.erase(type_id);
  type_map_.erase(type_id);
  complete_to_minimal_ti_map_.erase(type_id);
}

void TypeLookupService::make_local_i(const TypeIdentifier& type_id)
{
  remote_refs_.erase(type_id);
}

void TypeLookupService::credit_i(TypeIdentifierSet& sent, const TypeIdentifier& type_id)
{
  OPENDDS_VECTOR(TypeIdentifier) ids;
  if (type_id.kind() == TI_STRONGLY_CONNECTED_COMPONENT) {
    // Every member of the component
    TypeIdentifier first(type_id);
    first.sc_component_id().scc_index = 1;
    for (TypeMap::const_iterator member = type_map_.lower_bound(first);
         member != type_map_.end() && member->first.kind() == TI_STRONGLY_CONNECTED_COMPONENT &&
           same_scc(member->first.sc_component_id(), type_id.sc_component_id()); ++member) {
      ids.push_back(member->first);
    }
  } else if (type_map_.count(type_id)) {
    ids.push_back(type_id);
  }
  for (size_t i = 0; i < ids.size(); ++i) {
    if (sent.insert(ids[i]).second) {
      const RefCountMap::iterator ref = remote_refs_.find(ids[i]);
      if (ref != remote_refs_.end()) {
        ++ref->second;
      }
    }
  }
}

void TypeLookupService::remove_participant(const DCPS::GUID_t& participant)
{
  ACE_GUARD(ACE_Thread_Mutex, g, mutex_);
  const ParticipantTypeMap::iterator pos = participant_types_.find(participant);
  if (pos == participant_types_.end()) {
    return;
  }
  for (TypeIdentifierSet::const_iterator ti = pos->second.begin(); ti != pos->second.end(); ++ti) {
    const RefCountMap::iterator ref = remote_refs_.find(*ti);
    if (ref == remote_refs_.end() || --ref->second > 0) {
      continue;
    }
    if (pins_) {
      pending_erase_.insert(*ti);
    } else {
      erase_type_i(*ti);
    }
  }
  participant_types_.erase(pos);
}

void TypeLookupService::retain(const TypeIdentifier& type_id)
{
  ACE_GUARD(ACE_Thread_Mutex, g, mutex_);
  retained_.insert(type_id);
  retain_i(type_id);
}

void TypeLookupService::retain_i(const TypeIdentifier& type_id)
{
  TypeIdentifierSet ids;
  compute_dependencies(type_map_, type_id, ids);
  ids.insert(type_id);
  for (TypeIdentifierSet::const_iterator pos = ids.begin(); pos != ids.end(); ++pos) {
    if (pos->kind() != TI_STRONGLY_CONNECTED_COMPONENT) {
      make_local_i(*pos);
      continue;
    }
    TypeIdentifier first(*pos);
    first.sc_component_id().scc_index = 1;
    for (TypeMap::const_iterator member = type_map_.lower_bound(first);
         member != type_map_.end() && member->first.kind() == TI_STRONGLY_CONNECTED_COMPONENT &&
           same_scc(member->first.sc_component_id(), pos->sc_component_id()); ++member) {
      make_local_i(member->first);
    }
  }
}

void TypeLookupService::get_type_objects(const TypeIdentifierSeq& type_ids,
                                         TypeIdentifierTypeObjectPairSeq& types) const
{
  ACE_GUARD(ACE_Thread_Mutex, g, mutex_);
  TypeIdentifierSet tids;

  for (unsigned i = 0; i < type_ids.length(); ++i) {
    const TypeIdentifier& tid = type_ids[i];
    if (tid.kind() != TI_STRONGLY_CONNECTED_COMPONENT) {
      tids.insert(tid);
      continue;
    }

    // Reply with all members of the SCC or none, walking the cache instead of trusting scc_length
    const ACE_CDR::Long length = tid.sc_component_id().scc_length;
    TypeIdentifier scc_id(tid);
    scc_id.sc_component_id().scc_index = 1;
    TypeIdentifierSet members;
    for (TypeMap::const_iterator pos = type_map_.lower_bound(scc_id);
         pos != type_map_.end() && pos->first.kind() == TI_STRONGLY_CONNECTED_COMPONENT; ++pos) {
      const StronglyConnectedComponentId& member = pos->first.sc_component_id();
      if (!same_scc(member, tid.sc_component_id()) ||
          member.scc_index != static_cast<ACE_CDR::Long>(members.size()) + 1) {
        break;
      }
      members.insert(pos->first);
    }
    if (length > 0 && members.size() == static_cast<size_t>(length)) {
      tids.insert(members.begin(), members.end());
    } else if (DCPS::log_level >= DCPS::LogLevel::Warning) {
      ACE_ERROR((LM_WARNING,
                 "(%P|%t) WARNING: TypeLookupService::get_type_objects: "
                 "unknown or incomplete strongly connected component\n"));
    }
  }

  for (TypeIdentifierSet::const_iterator pos = tids.begin(), limit = tids.end(); pos != limit; ++pos) {
    const TypeIdentifier& tid = *pos;
    TypeMap::const_iterator pos2 = type_map_.find(tid);
    if (pos2 != type_map_.end()) {
      types.append(TypeIdentifierTypeObjectPair(tid, pos2->second));
    } else if (DCPS::log_level >= DCPS::LogLevel::Warning) {
      ACE_ERROR((LM_WARNING,
                 "(%P|%t) WARNING: TypeLookupService::get_type_objects: "
                 "unknown type\n"));
    }
  }
}

const TypeObject& TypeLookupService::get_type_object(const TypeIdentifier& type_id) const
{
  ACE_GUARD_RETURN(ACE_Thread_Mutex, g, mutex_, to_empty_);
  return get_type_object_i(type_id);
}

const TypeObject& TypeLookupService::get_type_object_i(const TypeIdentifier& type_id) const
{
  const TypeMap::const_iterator pos = type_map_.find(type_id);
  if (pos != type_map_.end()) {
    return pos->second;
  }
  return to_empty_;
}

bool TypeLookupService::get_type_dependencies(const TypeIdentifier& type_id,
  TypeIdentifierWithSizeSeq& dependencies) const
{
  ACE_GUARD_RETURN(ACE_Thread_Mutex, g, mutex_, false);
  const TypeIdentifierWithSizeSeqMap::const_iterator it = type_dependencies_map_.find(type_id);
  if (it != type_dependencies_map_.end()) {
    dependencies = it->second;
    return true;
  }
  return false;
}

void TypeLookupService::get_type_dependencies(const TypeIdentifierSeq& type_ids,
  TypeIdentifierWithSizeSeq& dependencies) const
{
  ACE_GUARD(ACE_Thread_Mutex, g, mutex_);
  get_type_dependencies_i(type_ids, dependencies);
}

void TypeLookupService::get_type_dependencies_i(const TypeIdentifierSeq& type_ids,
  TypeIdentifierWithSizeSeq& dependencies) const
{
  for (unsigned i = 0; i < type_ids.length(); ++i) {
    const TypeIdentifier tid = make_scc_id_or_default(type_ids[i]);
    const TypeIdentifierWithSizeSeqMap::const_iterator it = type_dependencies_map_.find(tid);
    if (it != type_dependencies_map_.end()) {
      for (unsigned j = 0; j < it->second.length(); ++j) {
        const ACE_CDR::ULong idx = dependencies.length();
        dependencies.length(idx + 1);
        dependencies[idx] = it->second[j];
      }
    }
  }
}

void TypeLookupService::add_type_objects_to_cache(const TypeIdentifierTypeObjectPairSeq& types,
                                                  const DCPS::GUID_t& participant)
{
  const bool validate = TheServiceParticipant->validate_type_objects();
  const size_t max_per_participant = TheServiceParticipant->max_type_objects_per_participant();
  const bool old_format =
    TheServiceParticipant->type_object_encoding() != DCPS::Service_Participant::Encoding_Normal;

  // Members of each strongly connected component, by scc_index
  typedef OPENDDS_MAP(ACE_CDR::Long, const TypeObject*) SccMembers;
  typedef OPENDDS_MAP(TypeIdentifier, SccMembers) SccMap;
  SccMap sccs;
  TypeIdentifierSet invalid_sccs;
  TypeMap valid;

  for (unsigned i = 0; i < types.length(); ++i) {
    const TypeIdentifier& ti = types[i].type_identifier;
    const TypeObject& to = types[i].type_object;
    if (ti.kind() == TI_STRONGLY_CONNECTED_COMPONENT) {
      const StronglyConnectedComponentId& scc = ti.sc_component_id();
      const TypeIdentifier scc_id = make_scc_id_or_default(ti);
      if (scc.scc_index < 1 || scc.scc_index > scc.scc_length ||
          !sccs[scc_id].insert(std::make_pair(scc.scc_index, &to)).second) {
        invalid_sccs.insert(scc_id);
      }
    } else if (!validate || hash_matches(ti, to, old_format)) {
      TypeObject with_defaults(to);
      if (set_type_object_defaults(with_defaults)) {
        valid.insert(std::make_pair(ti, with_defaults));
      }
    } else if (DCPS::log_level >= DCPS::LogLevel::Warning) {
      ACE_ERROR((LM_WARNING, "(%P|%t) WARNING: TypeLookupService::add_type_objects_to_cache: "
                 "TypeObject doesn't match its TypeIdentifier %C\n",
                 hash_id_to_string(ti).c_str()));
    }
  }

  for (SccMap::const_iterator pos = sccs.begin(); pos != sccs.end(); ++pos) {
    const StronglyConnectedComponentId& scc = pos->first.sc_component_id();
    TypeObjectSeq members;
    if (invalid_sccs.count(pos->first) == 0 &&
        pos->second.size() == static_cast<size_t>(scc.scc_length)) {
      for (SccMembers::const_iterator m = pos->second.begin(); m != pos->second.end(); ++m) {
        members.append(*m->second);
      }
    }
    if (members.length() == 0 || (validate && !scc_hash_matches(scc, members, old_format))) {
      if (DCPS::log_level >= DCPS::LogLevel::Warning) {
        ACE_ERROR((LM_WARNING, "(%P|%t) WARNING: TypeLookupService::add_type_objects_to_cache: "
                   "strongly connected component %C is incomplete or doesn't match its TypeObjects\n",
                   hash_id_to_string(pos->first).c_str()));
      }
      continue;
    }
    // Members are cached together or not at all
    TypeMap scc_members;
    TypeIdentifier member_id(pos->first);
    for (SccMembers::const_iterator m = pos->second.begin(); m != pos->second.end(); ++m) {
      TypeObject with_defaults(*m->second);
      if (!set_type_object_defaults(with_defaults)) {
        scc_members.clear();
        break;
      }
      member_id.sc_component_id().scc_index = m->first;
      scc_members.insert(std::make_pair(member_id, with_defaults));
    }
    valid.insert(scc_members.begin(), scc_members.end());
  }

  ACE_GUARD(ACE_Thread_Mutex, g, mutex_);
  const bool track = participant != DCPS::GUID_UNKNOWN;
  TypeIdentifierSet* sent = 0;
  if (track) {
    sent = &participant_types_[participant];
    size_t added = 0;
    for (TypeMap::const_iterator pos = valid.begin(); pos != valid.end(); ++pos) {
      added += sent->count(pos->first) ? 0 : 1;
    }
    if (sent->size() + added > max_per_participant) {
      if (DCPS::log_level >= DCPS::LogLevel::Warning) {
        ACE_ERROR((LM_WARNING, "(%P|%t) WARNING: TypeLookupService::add_type_objects_to_cache: "
                   "%C would exceed the maximum of %B TypeObjects per participant\n",
                   DCPS::LogGuid(participant).c_str(), max_per_participant));
      }
      if (sent->empty()) {
        participant_types_.erase(participant);
      }
      return;
    }
  }

  for (TypeMap::iterator pos = valid.begin(); pos != valid.end(); ++pos) {
    if (type_map_.find(pos->first) == type_map_.end()) {
      type_map_.insert(*pos);
      if (track) {
        remote_refs_[pos->first] = 0;
      }
    }
    if (!track) {
      make_local_i(pos->first);
    } else {
      credit_i(*sent, pos->first);
    }
  }

  if (track) {
    // Also credit cached types these depend on, which a peer doesn't send again,
    // so they stay while this participant uses them
    TypeIdentifierSet deps;
    for (TypeMap::const_iterator pos = valid.begin(); pos != valid.end(); ++pos) {
      const TypeIdentifier root = make_scc_id_or_default(pos->first);
      if (deps.insert(root).second) {
        compute_dependencies(type_map_, root, deps);
      }
    }
    for (TypeIdentifierSet::const_iterator dep = deps.begin(); dep != deps.end(); ++dep) {
      credit_i(*sent, *dep);
    }
  }

  for (TypeMap::const_iterator pos = valid.begin(); pos != valid.end(); ++pos) {
    if (retained_.count(pos->first)) {
      retain_i(pos->first);
    }
  }
}

void TypeLookupService::add(TypeMap::const_iterator begin, TypeMap::const_iterator end)
{
  ACE_GUARD(ACE_Thread_Mutex, g, mutex_);
  type_map_.insert(begin, end);
  for (TypeMap::const_iterator pos = begin; pos != end; ++pos) {
    make_local_i(pos->first);
  }
}

void TypeLookupService::add(const TypeIdentifier& ti, const TypeObject& tobj)
{
  ACE_GUARD(ACE_Thread_Mutex, g, mutex_);
  TypeMap::const_iterator pos = type_map_.find(ti);
  if (pos == type_map_.end()) {
    type_map_.insert(std::make_pair(ti, tobj));
  }
  make_local_i(ti);
}

void TypeLookupService::update_type_identifier_map(const TypeIdentifierPairSeq& tid_pairs)
{
  ACE_GUARD(ACE_Thread_Mutex, g, mutex_);
  for (ACE_CDR::ULong i = 0; i < tid_pairs.length(); ++i) {
    const TypeIdentifierPair& pair = tid_pairs[i];
    complete_to_minimal_ti_map_[pair.type_identifier1] = pair.type_identifier2;
    make_local_i(pair.type_identifier1);
  }
}

namespace {
  typedef OPENDDS_VECTOR(TypeIdentifier) TypeIdentifierVec;
  typedef OPENDDS_MAP(TypeIdentifier, const TypeIdentifier*) PendingMap;

  struct Visit {
    PendingMap::const_iterator pair;
    TypeIdentifierVec deps;
    size_t next;
  };

  // Hashed complete identifiers in ti, including a plain collection's element and key
  void add_complete_deps(const TypeIdentifier& ti, TypeIdentifierVec& deps)
  {
    switch (ti.kind()) {
    case TI_PLAIN_SEQUENCE_SMALL:
      add_complete_deps(*ti.seq_sdefn().element_identifier, deps);
      break;
    case TI_PLAIN_SEQUENCE_LARGE:
      add_complete_deps(*ti.seq_ldefn().element_identifier, deps);
      break;
    case TI_PLAIN_ARRAY_SMALL:
      add_complete_deps(*ti.array_sdefn().element_identifier, deps);
      break;
    case TI_PLAIN_ARRAY_LARGE:
      add_complete_deps(*ti.array_ldefn().element_identifier, deps);
      break;
    case TI_PLAIN_MAP_SMALL:
      add_complete_deps(*ti.map_sdefn().element_identifier, deps);
      add_complete_deps(*ti.map_sdefn().key_identifier, deps);
      break;
    case TI_PLAIN_MAP_LARGE:
      add_complete_deps(*ti.map_ldefn().element_identifier, deps);
      add_complete_deps(*ti.map_ldefn().key_identifier, deps);
      break;
    case EK_COMPLETE:
      deps.push_back(ti);
      break;
    }
  }

  // The identifiers complete_to_minimal_type_object looks up for cto
  void complete_deps(const CompleteTypeObject& cto, TypeIdentifierVec& deps)
  {
    switch (cto.kind) {
    case TK_STRUCTURE:
      add_complete_deps(cto.struct_type.header.base_type, deps);
      for (CORBA::ULong i = 0; i < cto.struct_type.member_seq.length(); ++i) {
        add_complete_deps(cto.struct_type.member_seq[i].common.member_type_id, deps);
      }
      break;
    case TK_UNION:
      add_complete_deps(cto.union_type.discriminator.common.type_id, deps);
      for (CORBA::ULong i = 0; i < cto.union_type.member_seq.length(); ++i) {
        add_complete_deps(cto.union_type.member_seq[i].common.type_id, deps);
      }
      break;
    case TK_ANNOTATION:
      for (CORBA::ULong i = 0; i < cto.annotation_type.member_seq.length(); ++i) {
        add_complete_deps(cto.annotation_type.member_seq[i].common.member_type_id, deps);
      }
      break;
    case TK_ALIAS:
      add_complete_deps(cto.alias_type.body.common.related_type, deps);
      break;
    case TK_SEQUENCE:
      add_complete_deps(cto.sequence_type.element.common.type, deps);
      break;
    case TK_ARRAY:
      add_complete_deps(cto.array_type.element.common.type, deps);
      break;
    case TK_MAP:
      add_complete_deps(cto.map_type.key.common.type, deps);
      add_complete_deps(cto.map_type.element.common.type, deps);
      break;
    }
  }
}

void TypeLookupService::add_remote_type_identifier_map(const TypeIdentifierPairSeq& tid_pairs)
{
  const bool validate = TheServiceParticipant->validate_type_objects();
  const bool old_format =
    TheServiceParticipant->type_object_encoding() != DCPS::Service_Participant::Encoding_Normal;

  ACE_GUARD(ACE_Thread_Mutex, g, mutex_);
  PendingMap pending;
  for (ACE_CDR::ULong i = 0; i < tid_pairs.length(); ++i) {
    const TypeIdentifierPair& pair = tid_pairs[i];
    if (complete_to_minimal_ti_map_.count(pair.type_identifier1)) {
      continue;
    }
    if (!validate) {
      complete_to_minimal_ti_map_.insert(std::make_pair(pair.type_identifier1, pair.type_identifier2));
    } else if (pair.type_identifier1.kind() == EK_COMPLETE && pair.type_identifier2.kind() == EK_MINIMAL) {
      pending.insert(std::make_pair(pair.type_identifier1, &pair.type_identifier2));
    }
  }

  // Accept a pair only if converting the cached complete TypeObject gives the minimal TypeIdentifier.
  // Each pending dependency is tried first, without recursion, so each pair is tried once.
  OPENDDS_SET(TypeIdentifier) visited;
  for (PendingMap::const_iterator root = pending.begin(); root != pending.end(); ++root) {
    if (!visited.insert(root->first).second) {
      continue;
    }
    OPENDDS_VECTOR(Visit) stack(1);
    stack.back().pair = root;
    stack.back().next = 0;
    const TypeObject& root_to = get_type_object_i(root->first);
    if (root_to.kind == EK_COMPLETE) {
      complete_deps(root_to.complete, stack.back().deps);
    }
    while (!stack.empty()) {
      Visit& top = stack.back();
      if (top.next < top.deps.size()) {
        const PendingMap::const_iterator dep = pending.find(top.deps[top.next++]);
        if (dep != pending.end() && visited.insert(dep->first).second) {
          Visit visit;
          visit.pair = dep;
          visit.next = 0;
          const TypeObject& dep_to = get_type_object_i(dep->first);
          if (dep_to.kind == EK_COMPLETE) {
            complete_deps(dep_to.complete, visit.deps);
          }
          stack.push_back(visit);
        }
        continue;
      }
      // A dependency in a cycle or that failed isn't mapped, so this conversion fails too
      const TypeObject& cto = get_type_object_i(top.pair->first);
      TypeObject mto;
      if (cto.kind == EK_COMPLETE && complete_to_minimal_type_object_i(cto, mto) &&
          hash_matches(*top.pair->second, mto, old_format)) {
        complete_to_minimal_ti_map_.insert(std::make_pair(top.pair->first, *top.pair->second));
      }
      stack.pop_back();
    }
  }
}

void TypeLookupService::cache_type_info(const DDS::BuiltinTopicKey_t& key,
                                        const TypeInformation& type_info)
{
  ACE_GUARD(ACE_Thread_Mutex, g, mutex_);
  if (type_info_map_.find(key) == type_info_map_.end()) {
    type_info_map_.insert(std::make_pair(key, type_info));
  }
}

void TypeLookupService::clear_type_info(const DDS::BuiltinTopicKey_t& key)
{
  ACE_GUARD(ACE_Thread_Mutex, g, mutex_);
  type_info_map_.erase(key);
}

const TypeInformation& TypeLookupService::get_type_info(const DDS::BuiltinTopicKey_t& key) const
{
  ACE_GUARD_RETURN(ACE_Thread_Mutex, g, mutex_, type_info_empty_);
  const TypeInformationMap::const_iterator it = type_info_map_.find(key);
  if (it != type_info_map_.end()) {
    return it->second;
  }
  return type_info_empty_;
}

bool TypeLookupService::get_minimal_type_identifier(const TypeIdentifier& ct, TypeIdentifier& mt) const
{
  ACE_GUARD_RETURN(ACE_Thread_Mutex, g, mutex_, false);
  if (get_minimal_type_identifier_i(ct, mt)) {
    return true;
  }

  ACE_ERROR((LM_ERROR, ACE_TEXT("(%P|%t) TypeLookupService::get_minimal_type_identifier: ")
             ACE_TEXT("complete TypeIdentifier not found.\n")));
  if (ct.kind() == EK_COMPLETE) {
    ACE_ERROR((LM_ERROR, ACE_TEXT("(%P|%t) TypeLookupService::get_minimal_type_identifier: ")
               ACE_TEXT(" Kind: EK_COMPLETE. Hash: (%C)\n"),
               equivalence_hash_to_string(ct.equivalence_hash()).c_str()));
  } else if (ct.kind() == TI_STRONGLY_CONNECTED_COMPONENT) {
    const EquivalenceKind ek = ct.sc_component_id().sc_component_id.kind;
    if (ek == EK_MINIMAL) {
      ACE_ERROR((LM_ERROR, ACE_TEXT("(%P|%t) TypeLookupService::get_minimal_type_identifier: ")
                 ACE_TEXT("Expect EK_COMPLETE but received EK_MINIMAL.\n")));
    }
    const DCPS::String ek_str = ek == EK_COMPLETE ? "EK_COMPLETE" : "EK_MINIMAL";
    ACE_ERROR((LM_ERROR, ACE_TEXT("(%P|%t) TypeLookupService::get_minimal_type_identifier: ")
               ACE_TEXT("Kind: TI_STRONGLY_CONNECTED_COMPONENT. ")
               ACE_TEXT("Equivalence kind: %C. Hash: (%C). Scc length: %d. Scc index: %d\n"),
               ek_str.c_str(),
               equivalence_hash_to_string(ct.sc_component_id().sc_component_id.hash).c_str(),
               ct.sc_component_id().scc_length,
               ct.sc_component_id().scc_index));
  }
  return false;
}

bool TypeLookupService::get_minimal_type_identifier_i(const TypeIdentifier& ct, TypeIdentifier& mt) const
{
  if (ct.kind() == TK_NONE || is_fully_descriptive(ct)) {
    mt = ct;
    return true;
  }

  // Non-fully descriptive plain collection is a special case where we have to
  // get the minimal TypeIdentifier of the element type to create the TypeIdentifier
  // of the minimal collection type.
  if (is_plain_collection(ct)) {
    mt = ct;
    TypeIdentifier complete_elem_ti, minimal_elem_ti;
    switch (mt.kind()) {
    case TI_PLAIN_SEQUENCE_SMALL:
      mt.seq_sdefn().header.equiv_kind = EK_MINIMAL;
      complete_elem_ti = *ct.seq_sdefn().element_identifier;
      break;
    case TI_PLAIN_SEQUENCE_LARGE:
      mt.seq_ldefn().header.equiv_kind = EK_MINIMAL;
      complete_elem_ti = *ct.seq_ldefn().element_identifier;
      break;
    case TI_PLAIN_ARRAY_SMALL:
      mt.array_sdefn().header.equiv_kind = EK_MINIMAL;
      complete_elem_ti = *ct.array_sdefn().element_identifier;
      break;
    case TI_PLAIN_ARRAY_LARGE:
      mt.array_ldefn().header.equiv_kind = EK_MINIMAL;
      complete_elem_ti = *ct.array_ldefn().element_identifier;
      break;
    case TI_PLAIN_MAP_SMALL:
      mt.map_sdefn().header.equiv_kind = EK_MINIMAL;
      complete_elem_ti = *ct.map_sdefn().element_identifier;
      break;
    case TI_PLAIN_MAP_LARGE:
      mt.map_ldefn().header.equiv_kind = EK_MINIMAL;
      complete_elem_ti = *ct.map_ldefn().element_identifier;
      break;
    }
    if (!get_minimal_type_identifier_i(complete_elem_ti, minimal_elem_ti)) {
      mt = TypeIdentifier(TK_NONE);
      return false;
    }

    switch (mt.kind()) {
    case TI_PLAIN_SEQUENCE_SMALL:
      mt.seq_sdefn().element_identifier = minimal_elem_ti;
      break;
    case TI_PLAIN_SEQUENCE_LARGE:
      mt.seq_ldefn().element_identifier = minimal_elem_ti;
      break;
    case TI_PLAIN_ARRAY_SMALL:
      mt.array_sdefn().element_identifier = minimal_elem_ti;
      break;
    case TI_PLAIN_ARRAY_LARGE:
      mt.array_ldefn().element_identifier = minimal_elem_ti;
      break;
    case TI_PLAIN_MAP_SMALL:
      {
        mt.map_sdefn().element_identifier = minimal_elem_ti;
        TypeIdentifier minimal_key_ti;
        if (!get_minimal_type_identifier_i(*ct.map_sdefn().key_identifier, minimal_key_ti)) {
          mt = TypeIdentifier(TK_NONE);
          return false;
        }
        mt.map_sdefn().key_identifier = minimal_key_ti;
        break;
      }
    case TI_PLAIN_MAP_LARGE:
      {
        mt.map_ldefn().element_identifier = minimal_elem_ti;
        TypeIdentifier minimal_key_ti;
        if (!get_minimal_type_identifier_i(*ct.map_ldefn().key_identifier, minimal_key_ti)) {
          mt = TypeIdentifier(TK_NONE);
          return false;
        }
        mt.map_ldefn().key_identifier = minimal_key_ti;
        break;
      }
    }

    return true;
  }

  // Mapping for the remaining type kinds should be provided by the remote endpoint.
  const TypeIdentifierMap::const_iterator pos = complete_to_minimal_ti_map_.find(ct);
  if (pos == complete_to_minimal_ti_map_.end()) {
    mt = TypeIdentifier(TK_NONE);
    return false;
  }
  mt = pos->second;
  return true;
}

bool TypeLookupService::set_type_object_defaults(TypeObject& to)
{
  switch (to.minimal.kind) {
  case TK_STRUCTURE:
    {
      const TypeFlag flags = to.minimal.struct_type.struct_flags & TypeFlagMinimalMask;
      if (!(flags == IS_FINAL || flags == IS_APPENDABLE || flags == IS_MUTABLE)) {
        if (DCPS::log_level >= DCPS::LogLevel::Error) {
          ACE_ERROR((LM_ERROR,
                     "(%P|%t) ERROR: TypeLookupService::set_type_object_defaults: "
                     "Invalid extensibility kind in TK_STRUCTURE\n"));
        }
        return false;
      }
    }
    break;
  case TK_UNION:
    {
      const TypeFlag flags = to.minimal.union_type.union_flags & TypeFlagMinimalMask;
      if (!(flags == IS_FINAL || flags == IS_APPENDABLE || flags == IS_MUTABLE)) {
        if (DCPS::log_level >= DCPS::LogLevel::Error) {
          ACE_ERROR((LM_ERROR,
                     "(%P|%t) ERROR: TypeLookupService::set_type_object_defaults: "
                     "Invalid extensibility kind in TK_UNION\n"));
        }
        return false;
      }
    }
    break;
  case TK_ENUM:
    {
      const TypeFlag flags = to.minimal.enumerated_type.enum_flags & TypeFlagMinimalMask;
      // flags == 0 is for backwards compatibility.
      if (!(flags == 0 || flags == IS_FINAL || flags == IS_APPENDABLE)) {
        if (DCPS::log_level >= DCPS::LogLevel::Error) {
          ACE_ERROR((LM_ERROR,
                     "(%P|%t) ERROR: TypeLookupService::set_type_object_defaults: "
                     "Invalid extensibility kind in TK_ENUM\n"));
        }
        return false;
      }
      if (flags == 0 && DCPS::log_level >= DCPS::LogLevel::Warning) {
        ACE_ERROR((LM_WARNING,
                   "(%P|%t) WARNING: TypeLookupService::set_type_object_defaults: "
                   "Zero extensibility flags in TK_ENUM\n"));
      }
    }
    break;
  case TK_BITMASK:
    {
      // No flags means appendable (XTypes 1.4)
      const TypeFlag flags = to.minimal.bitmask_type.bitmask_flags & TypeFlagMinimalMask;
      if (!(flags == 0 || flags == IS_FINAL || flags == IS_APPENDABLE)) {
        if (DCPS::log_level >= DCPS::LogLevel::Error) {
          ACE_ERROR((LM_ERROR,
                     "(%P|%t) ERROR: TypeLookupService::set_type_object_defaults: "
                     "Invalid extensibility kind in TK_BITMASK\n"));
        }
        return false;
      }
    }
    break;
  default:
    break;
  }

  switch (to.complete.kind) {
  case TK_STRUCTURE:
    {
      const TypeFlag flags = to.complete.struct_type.struct_flags & TypeFlagMinimalMask;
      if (!(flags == IS_FINAL || flags == IS_APPENDABLE || flags == IS_MUTABLE)) {
        if (DCPS::log_level >= DCPS::LogLevel::Error) {
          ACE_ERROR((LM_ERROR,
                     "(%P|%t) ERROR: TypeLookupService::set_type_object_defaults: "
                     "Invalid extensibility kind in TK_STRUCTURE\n"));
        }
        return false;
      }
    }
    break;
  case TK_UNION:
    {
      const TypeFlag flags = to.complete.union_type.union_flags & TypeFlagMinimalMask;
      if (!(flags == IS_FINAL || flags == IS_APPENDABLE || flags == IS_MUTABLE)) {
        if (DCPS::log_level >= DCPS::LogLevel::Error) {
          ACE_ERROR((LM_ERROR,
                     "(%P|%t) ERROR: TypeLookupService::set_type_object_defaults: "
                     "Invalid extensibility kind in TK_UNION\n"));
        }
        return false;
      }
    }
    break;
  case TK_ENUM:
    {
      const TypeFlag flags = to.complete.enumerated_type.enum_flags & TypeFlagMinimalMask;
      // flags == 0 is for backwards compatibility.
      if (!(flags == 0 || flags == IS_FINAL || flags == IS_APPENDABLE)) {
        if (DCPS::log_level >= DCPS::LogLevel::Error) {
          ACE_ERROR((LM_ERROR,
                     "(%P|%t) ERROR: TypeLookupService::set_type_object_defaults: "
                     "Invalid extensibility kind in TK_ENUM\n"));
        }
        return false;
      }
      if (flags == 0 && DCPS::log_level >= DCPS::LogLevel::Warning) {
        ACE_ERROR((LM_WARNING,
                   "(%P|%t) WARNING: TypeLookupService::set_type_object_defaults: "
                   "Zero extensibility flags in TK_ENUM\n"));
      }
    }
    break;
  case TK_BITMASK:
    {
      // No flags means appendable (XTypes 1.4)
      const TypeFlag flags = to.complete.bitmask_type.bitmask_flags & TypeFlagMinimalMask;
      if (!(flags == 0 || flags == IS_FINAL || flags == IS_APPENDABLE)) {
        if (DCPS::log_level >= DCPS::LogLevel::Error) {
          ACE_ERROR((LM_ERROR,
                     "(%P|%t) ERROR: TypeLookupService::set_type_object_defaults: "
                     "Invalid extensibility kind in TK_BITMASK\n"));
        }
        return false;
      }
    }
    break;
  default:
    break;
  }

  return true;
}

bool TypeLookupService::complete_to_minimal_struct(const CompleteStructType& ct,
                                                   MinimalStructType& mt) const
{
  mt.struct_flags = ct.struct_flags;
  if (!get_minimal_type_identifier_i(ct.header.base_type, mt.header.base_type)) {
    return false;
  }
  mt.member_seq.length(ct.member_seq.length());

  for (ACE_CDR::ULong i = 0; i < ct.member_seq.length(); ++i) {
    mt.member_seq[i].common.member_id = ct.member_seq[i].common.member_id;
    mt.member_seq[i].common.member_flags = ct.member_seq[i].common.member_flags;
    if (!get_minimal_type_identifier_i(ct.member_seq[i].common.member_type_id,
                                     mt.member_seq[i].common.member_type_id)) {
      return false;
    }
    hash_member_name(mt.member_seq[i].detail.name_hash, ct.member_seq[i].detail.name);
  }
  return true;
}

bool TypeLookupService::complete_to_minimal_union(const CompleteUnionType& ct,
                                                  MinimalUnionType& mt) const
{
  mt.union_flags = ct.union_flags;
  mt.header = MinimalUnionHeader();
  mt.discriminator.common.member_flags = ct.discriminator.common.member_flags;
  if (!get_minimal_type_identifier_i(ct.discriminator.common.type_id,
                                   mt.discriminator.common.type_id)) {
    return false;
  }
  mt.member_seq.length(ct.member_seq.length());

  for (ACE_CDR::ULong i = 0; i < ct.member_seq.length(); ++i) {
    mt.member_seq[i].common.member_id = ct.member_seq[i].common.member_id;
    mt.member_seq[i].common.member_flags = ct.member_seq[i].common.member_flags;
    if (!get_minimal_type_identifier_i(ct.member_seq[i].common.type_id,
                                     mt.member_seq[i].common.type_id)) {
      return false;
    }
    mt.member_seq[i].common.label_seq = ct.member_seq[i].common.label_seq;
    hash_member_name(mt.member_seq[i].detail.name_hash, ct.member_seq[i].detail.name);
  }
  return true;
}

bool TypeLookupService::complete_to_minimal_annotation(const CompleteAnnotationType& ct,
                                                       MinimalAnnotationType& mt) const
{
  mt.annotation_flag = ct.annotation_flag;
  mt.member_seq.length(ct.member_seq.length());

  for (ACE_CDR::ULong i = 0; i < ct.member_seq.length(); ++i) {
    mt.member_seq[i].common.member_flags = ct.member_seq[i].common.member_flags;
    if (!get_minimal_type_identifier_i(ct.member_seq[i].common.member_type_id,
                                     mt.member_seq[i].common.member_type_id)) {
      return false;
    }
    hash_member_name(mt.member_seq[i].name_hash, ct.member_seq[i].name);
    mt.member_seq[i].default_value = ct.member_seq[i].default_value;
  }
  return true;
}

bool TypeLookupService::complete_to_minimal_alias(const CompleteAliasType& ct,
                                                  MinimalAliasType& mt) const
{
  mt.alias_flags = ct.alias_flags;
  mt.body.common.related_flags = ct.body.common.related_flags;
  if (!get_minimal_type_identifier_i(ct.body.common.related_type,
                                   mt.body.common.related_type)) {
    return false;
  }
  return true;
}

bool TypeLookupService::complete_to_minimal_sequence(const CompleteSequenceType& ct,
                                                     MinimalSequenceType& mt) const
{
  mt.collection_flag = ct.collection_flag;
  mt.header.common = ct.header.common;
  mt.element.common.element_flags = ct.element.common.element_flags;
  if (!get_minimal_type_identifier_i(ct.element.common.type, mt.element.common.type)) {
    return false;
  }
  return true;
}

bool TypeLookupService::complete_to_minimal_array(const CompleteArrayType& ct,
                                                  MinimalArrayType& mt) const
{
  mt.collection_flag = ct.collection_flag;
  mt.header.common = ct.header.common;
  mt.element.common.element_flags = ct.element.common.element_flags;
  if (!get_minimal_type_identifier_i(ct.element.common.type, mt.element.common.type)) {
    return false;
  }
  return true;
}

bool TypeLookupService::complete_to_minimal_map(const CompleteMapType& ct,
                                                MinimalMapType& mt) const
{
  mt.collection_flag = ct.collection_flag;
  mt.header.common = ct.header.common;
  mt.key.common.element_flags = ct.key.common.element_flags;
  if (!get_minimal_type_identifier_i(ct.key.common.type, mt.key.common.type)) {
    return false;
  }
  mt.element.common.element_flags = ct.element.common.element_flags;
  if (!get_minimal_type_identifier_i(ct.element.common.type, mt.element.common.type)) {
    return false;
  }
  return true;
}

bool TypeLookupService::complete_to_minimal_enumerated(const CompleteEnumeratedType& ct,
                                                       MinimalEnumeratedType& mt) const
{
  mt.enum_flags = ct.enum_flags;
  mt.header.common = ct.header.common;
  mt.literal_seq.length(ct.literal_seq.length());
  for (ACE_CDR::ULong i = 0; i < ct.literal_seq.length(); ++i) {
    mt.literal_seq[i].common = ct.literal_seq[i].common;
    hash_member_name(mt.literal_seq[i].detail.name_hash, ct.literal_seq[i].detail.name);
  }
  return true;
}

bool TypeLookupService::complete_to_minimal_bitmask(const CompleteBitmaskType& ct,
                                                    MinimalBitmaskType& mt) const
{
  mt.bitmask_flags = ct.bitmask_flags;
  mt.header.common = ct.header.common;
  mt.flag_seq.length(ct.flag_seq.length());
  for (ACE_CDR::ULong i = 0; i < ct.flag_seq.length(); ++i) {
    mt.flag_seq[i].common = ct.flag_seq[i].common;
    hash_member_name(mt.flag_seq[i].detail.name_hash, ct.flag_seq[i].detail.name);
  }
  return true;
}

bool TypeLookupService::complete_to_minimal_bitset(const CompleteBitsetType& ct,
                                                   MinimalBitsetType& mt) const
{
  mt.bitset_flags = ct.bitset_flags;
  mt.field_seq.length(ct.field_seq.length());
  for (ACE_CDR::ULong i = 0; i < ct.field_seq.length(); ++i) {
    mt.field_seq[i].common = ct.field_seq[i].common;
    hash_member_name(mt.field_seq[i].name_hash, ct.field_seq[i].detail.name);
  }
  return true;
}

bool TypeLookupService::complete_to_minimal_type_object(const TypeObject& cto, TypeObject& mto) const
{
  ACE_GUARD_RETURN(ACE_Thread_Mutex, g, mutex_, false);
  return complete_to_minimal_type_object_i(cto, mto);
}

bool TypeLookupService::complete_to_minimal_type_object_i(const TypeObject& cto, TypeObject& mto) const
{
  mto.kind = EK_MINIMAL;
  mto.minimal.kind = cto.complete.kind;

  switch (cto.complete.kind) {
  case TK_ALIAS:
    return complete_to_minimal_alias(cto.complete.alias_type, mto.minimal.alias_type);
  case TK_ANNOTATION:
    return complete_to_minimal_annotation(cto.complete.annotation_type, mto.minimal.annotation_type);
  case TK_STRUCTURE:
    return complete_to_minimal_struct(cto.complete.struct_type, mto.minimal.struct_type);
  case TK_UNION:
    return complete_to_minimal_union(cto.complete.union_type, mto.minimal.union_type);
  case TK_BITSET:
    return complete_to_minimal_bitset(cto.complete.bitset_type, mto.minimal.bitset_type);
  case TK_SEQUENCE:
    return complete_to_minimal_sequence(cto.complete.sequence_type, mto.minimal.sequence_type);
  case TK_ARRAY:
    return complete_to_minimal_array(cto.complete.array_type, mto.minimal.array_type);
  case TK_MAP:
    return complete_to_minimal_map(cto.complete.map_type, mto.minimal.map_type);
  case TK_ENUM:
    return complete_to_minimal_enumerated(cto.complete.enumerated_type, mto.minimal.enumerated_type);
  case TK_BITMASK:
    return complete_to_minimal_bitmask(cto.complete.bitmask_type, mto.minimal.bitmask_type);
  default:
    return false;
  }
}

#ifndef OPENDDS_SAFETY_PROFILE
DDS::MemberDescriptor* TypeLookupService::complete_struct_member_to_member_descriptor(
  const CompleteStructMember& cm, const DCPS::GUID_t& guid)
{
  DDS::MemberDescriptor_var md = new MemberDescriptorImpl();
  md->name(cm.detail.name.c_str());
  md->id(cm.common.member_id);
  DDS::DynamicType_var dt = type_identifier_to_dynamic(cm.common.member_type_id, guid);
  md->type(dt);
  handle_tryconstruct_flags(md, cm.common.member_flags);
  md->is_key(cm.common.member_flags & IS_KEY);
  md->is_optional(cm.common.member_flags & IS_OPTIONAL);
  md->is_must_understand(cm.common.member_flags & IS_MUST_UNDERSTAND);
  md->is_shared(cm.common.member_flags & IS_EXTERNAL);
  md->is_default_label(false);
  return md._retn();
}

DDS::MemberDescriptor* TypeLookupService::complete_union_member_to_member_descriptor(
  const CompleteUnionMember& cm, const DCPS::GUID_t& guid)
{
  DDS::MemberDescriptor_var md = new MemberDescriptorImpl();
  md->name(cm.detail.name.c_str());
  md->id(cm.common.member_id);
  DDS::DynamicType_var dt = type_identifier_to_dynamic(cm.common.type_id, guid);
  md->type(dt);
  // Make a copy.
  // FUTURE:  Have the TypeObject code use DDS::UnionCaseLabelSeq
  DDS::UnionCaseLabelSeq labels;
  labels.length(cm.common.label_seq.length());
  for (unsigned int idx = 0; idx != labels.length(); ++idx) {
    labels[idx] = cm.common.label_seq[idx];
  }
  md->label(labels);
  handle_tryconstruct_flags(md, cm.common.member_flags);
  md->is_key(false);
  md->is_optional(false);
  md->is_must_understand(false);
  md->is_shared(cm.common.member_flags & IS_EXTERNAL);
  md->is_default_label(cm.common.member_flags & IS_DEFAULT);
  return md._retn();
}

DDS::MemberDescriptor* TypeLookupService::complete_annotation_member_to_member_descriptor(
  const CompleteAnnotationParameter& cm, const DCPS::GUID_t& guid)
{
  DDS::MemberDescriptor_var md = new MemberDescriptorImpl();
  md->name(cm.name.c_str());
  DDS::DynamicType_var dt = type_identifier_to_dynamic(cm.common.member_type_id, guid);
  md->type(dt);
  md->try_construct_kind(DDS::DISCARD);
  md->is_key(false);
  md->is_optional(false);
  md->is_must_understand(false);
  md->is_shared(false);
  md->is_default_label(false);
  return md._retn();
}

DDS::DynamicType_ptr TypeLookupService::complete_to_dynamic(const CompleteTypeObject& cto, const DCPS::GUID_t& guid)
{
  DynamicTypeImpl* dt = new DynamicTypeImpl();
  DDS::DynamicType_var dt_var = dt;
  complete_to_dynamic_i(dt, cto, guid);
  return dt_var._retn();
}

namespace {

  DDS::ExtensibilityKind type_flags_to_extensibility(TypeFlag flags)
  {
    if (flags & IS_MUTABLE) {
      return DDS::MUTABLE;
    }
    if (flags & IS_APPENDABLE) {
      return DDS::APPENDABLE;
    }
    return DDS::FINAL;
  }

}

void TypeLookupService::complete_to_dynamic_i(DynamicTypeImpl* dt,
                                              const CompleteTypeObject& cto,
                                              const DCPS::GUID_t& guid)
{
  DDS::TypeDescriptor_var td = new TypeDescriptorImpl();
  switch (cto.kind) {
  case TK_ALIAS: {
    td->kind(TK_ALIAS);
    td->name(cto.alias_type.header.detail.type_name.c_str());
    const DDS::DynamicType_var temp = type_identifier_to_dynamic(cto.alias_type.body.common.related_type, guid);
    td->base_type(temp);
    // The spec says that Alias DynamicTypes should have DynamicTypeMembers, but that leads to redundancy
    }
    break;
  case TK_ENUM:
    td->kind(TK_ENUM);
    td->name(cto.enumerated_type.header.detail.type_name.c_str());
    if ((cto.enumerated_type.enum_flags & TypeFlagMinimalMask) == 0) {
      td->extensibility_kind(DDS::APPENDABLE);
    } else {
      td->extensibility_kind(type_flags_to_extensibility(cto.enumerated_type.enum_flags));
    }
    td->bound().length(1);
    td->bound()[0] = cto.enumerated_type.header.common.bit_bound;
    for (ACE_CDR::ULong i = 0; i < cto.enumerated_type.literal_seq.length(); ++i) {
      DynamicTypeMemberImpl* dtm = new DynamicTypeMemberImpl();
      DDS::DynamicTypeMember_var dtm_var = dtm;
      MemberDescriptorImpl* md = new MemberDescriptorImpl();
      DDS::MemberDescriptor_var md_var = md;
      md->name(cto.enumerated_type.literal_seq[i].detail.name.c_str());
      // Use Id to convey the value of the enumerator.
      md->id(static_cast<DDS::MemberId>(cto.enumerated_type.literal_seq[i].common.value));
      md->type(dt);
      md->is_default_label(cto.enumerated_type.literal_seq[i].common.flags & IS_DEFAULT);
      md->index(i);
      dtm->set_descriptor(md);
      dt->insert_dynamic_member(dtm);
    }
    break;
  case TK_BITMASK: {
    td->kind(TK_BITMASK);
    td->name(cto.bitmask_type.header.detail.type_name.c_str());
    // No flags means appendable (XTypes 1.4)
    td->extensibility_kind((cto.bitmask_type.bitmask_flags & IS_FINAL) ? DDS::FINAL : DDS::APPENDABLE);
    td->bound().length(1);
    td->bound()[0] = cto.bitmask_type.header.common.bit_bound;
    const DDS::DynamicType_var temp = type_identifier_to_dynamic(TypeIdentifier(TK_BOOLEAN), guid);
    td->element_type(temp);
    for (ACE_CDR::ULong i = 0; i < cto.bitmask_type.flag_seq.length(); ++i) {
      DynamicTypeMemberImpl* dtm = new DynamicTypeMemberImpl();
      DDS::DynamicTypeMember_var dtm_var = dtm;
      MemberDescriptorImpl* md = new MemberDescriptorImpl();
      DDS::MemberDescriptor_var md_var = md;
      md->name(cto.bitmask_type.flag_seq[i].detail.name.c_str());
      // Use Id to convey the position of bit flag.
      md->id(cto.bitmask_type.flag_seq[i].common.position);
      const DDS::DynamicType_var temp2 = type_identifier_to_dynamic(TypeIdentifier(TK_BOOLEAN), guid);
      md->type(temp2);
      md->index(i);
      dtm->set_descriptor(md);
      dt->insert_dynamic_member(dtm);
    }
    }
    break;
  case TK_ANNOTATION:
    td->kind(TK_ANNOTATION);
    td->name(cto.annotation_type.header.annotation_name.c_str());
    for (ACE_CDR::ULong i = 0; i < cto.annotation_type.member_seq.length(); ++i) {
      DDS::MemberDescriptor_var md = complete_annotation_member_to_member_descriptor(cto.annotation_type.member_seq[i], guid);
      md->index(i);
      md->id(i);
      DynamicTypeMemberImpl* dtm = new DynamicTypeMemberImpl();
      DDS::DynamicTypeMember_var dtm_var = dtm;
      dtm->set_descriptor(md);
      dt->insert_dynamic_member(dtm);
    }
    break;
  case TK_STRUCTURE: {
    td->kind(TK_STRUCTURE);
    td->name(cto.struct_type.header.detail.type_name.c_str());
    if (cto.struct_type.header.base_type.kind() != TK_NONE) {
      const DDS::DynamicType_var base = type_identifier_to_dynamic(cto.struct_type.header.base_type, guid);
      td->base_type(base);
    }
    td->extensibility_kind(type_flags_to_extensibility(cto.struct_type.struct_flags));
    td->is_nested(cto.struct_type.struct_flags & IS_NESTED);
    for (ACE_CDR::ULong i = 0; i < cto.struct_type.member_seq.length(); ++i) {
      DynamicTypeMemberImpl* dtm = new DynamicTypeMemberImpl();
      DDS::DynamicTypeMember_var dtm_var = dtm;
      DDS::MemberDescriptor_var md = complete_struct_member_to_member_descriptor(cto.struct_type.member_seq[i], guid);
      md->index(i);
      dtm->set_descriptor(md);
      dt->insert_dynamic_member(dtm);
    }
    }
    break;
  case TK_UNION: {
    td->kind(TK_UNION);
    td->name(cto.union_type.header.detail.type_name.c_str());
    td->extensibility_kind(type_flags_to_extensibility(cto.union_type.union_flags));
    td->is_nested(cto.union_type.union_flags & IS_NESTED);

    const DDS::DynamicType_var disc_type =
      type_identifier_to_dynamic(cto.union_type.discriminator.common.type_id, guid);
    td->discriminator_type(disc_type);
    DDS::MemberDescriptor_var disc_md = new MemberDescriptorImpl();
    disc_md->name("discriminator");
    handle_tryconstruct_flags(disc_md, cto.union_type.discriminator.common.member_flags);
    disc_md->is_key(cto.union_type.discriminator.common.member_flags & IS_KEY);
    disc_md->type(disc_type);
    disc_md->id(DISCRIMINATOR_ID);
    disc_md->index(DISCRIMINATOR_ID);
    DynamicTypeMemberImpl* disc_dtm = new DynamicTypeMemberImpl();
    DDS::DynamicTypeMember_var disc_dtm_var = disc_dtm;
    disc_dtm->set_descriptor(disc_md);
    dt->insert_dynamic_member(disc_dtm);

    for (ACE_CDR::ULong i = 0; i < cto.union_type.member_seq.length(); ++i) {
      DDS::MemberDescriptor_var md = complete_union_member_to_member_descriptor(cto.union_type.member_seq[i], guid);
      md->index(i);
      DynamicTypeMemberImpl* dtm = new DynamicTypeMemberImpl();
      DDS::DynamicTypeMember_var dtm_var = dtm;
      dtm->set_descriptor(md);
      dt->insert_dynamic_member(dtm);
    }
    }
    break;
  case TK_BITSET:
    td->kind(TK_BITSET);
    td->name(cto.bitset_type.header.detail.type_name.c_str());
    break;
  case TK_SEQUENCE: {
    td->kind(TK_SEQUENCE);
    if (cto.sequence_type.header.detail) {
      td->name(cto.sequence_type.header.detail.value().type_name.c_str());
    }
    td->bound().length(1);
    td->bound()[0] = cto.sequence_type.header.common.bound;
    const DDS::DynamicType_var temp = type_identifier_to_dynamic(cto.sequence_type.element.common.type, guid);
    td->element_type(temp);
    }
    break;
  case TK_ARRAY: {
    td->kind(TK_ARRAY);
    td->name(cto.array_type.header.detail.type_name.c_str());
    // FUTURE:  Have the TypeObject code use DDS::BoundSeq
    DDS::BoundSeq bounds;
    bounds.length(cto.array_type.header.common.bound_seq.length());
    for (unsigned int idx = 0; idx != bounds.length(); ++idx) {
      bounds[idx] = cto.array_type.header.common.bound_seq[idx];
    }
    td->bound(bounds);
    const DDS::DynamicType_var temp = type_identifier_to_dynamic(cto.array_type.element.common.type, guid);
    td->element_type(temp);
    }
    break;
  case TK_MAP: {
    td->kind(TK_MAP);
    if (cto.map_type.header.detail) {
      td->name(cto.map_type.header.detail.value().type_name.c_str());
    }
    td->bound().length(1);
    td->bound()[0] = cto.map_type.header.common.bound;
    const DDS::DynamicType_var el_temp = type_identifier_to_dynamic(cto.map_type.element.common.type, guid);
    td->element_type(el_temp);
    const DDS::DynamicType_var key_temp = type_identifier_to_dynamic(cto.map_type.key.common.type, guid);
    td->key_element_type(key_temp);
    }
    break;
  }
  dt->set_descriptor(td);
}

DDS::DynamicType_ptr TypeLookupService::type_identifier_to_dynamic(const TypeIdentifier& ti, const DCPS::GUID_t& guid)
{
  if (ti.kind() == TK_NONE) {
    if (DCPS::DCPS_debug_level >= 1) {
      ACE_DEBUG((LM_WARNING, ACE_TEXT("(%P|%t) TypeLookupService::type_identifier_to_dynamic -")
                 ACE_TEXT(" Encountered TK_NONE: returning nil Dynamic Type\n")));
    }
    return 0;
  }
  DynamicTypeImpl* dt = new DynamicTypeImpl();
  DDS::DynamicType_var dt_var = dt;
  DDS::TypeDescriptor_var td = new TypeDescriptorImpl();
  {
    ACE_Guard<ACE_Thread_Mutex> guard(mutex_);
    const GuidTypeMap::iterator guid_found = gt_map_.find(guid);
    if (guid_found != gt_map_.end()) {
      const DynamicTypeMap::const_iterator ti_found = guid_found->second.find(ti);
      if (ti_found != guid_found->second.end()) {
        return DDS::DynamicType::_duplicate(ti_found->second);
      } else {
        guid_found->second.insert(std::make_pair(ti, dt_var));
      }
    } else {
      DynamicTypeMap dt_map;
      dt_map.insert(std::make_pair(ti, dt_var));
      gt_map_.insert(std::make_pair(guid, dt_map));
    }
  }

  switch (ti.kind()) {
  case TK_BOOLEAN:
    td->kind(TK_BOOLEAN);
    td->name("Boolean");
    dt->set_descriptor(td);
    break;
  case TK_BYTE:
    td->kind(TK_BYTE);
    td->name("Byte");
    dt->set_descriptor(td);
    break;
  case TK_INT16:
    td->kind(TK_INT16);
    td->name("Int16");
    dt->set_descriptor(td);
    break;
  case TK_INT32:
    td->kind(TK_INT32);
    td->name("Int32");
    dt->set_descriptor(td);
    break;
  case TK_INT64:
    td->kind(TK_INT64);
    td->name("Int64");
    dt->set_descriptor(td);
    break;
  case TK_UINT16:
    td->kind(TK_UINT16);
    td->name("UInt16");
    dt->set_descriptor(td);
    break;
  case TK_UINT32:
    td->kind(TK_UINT32);
    td->name("UInt32");
    dt->set_descriptor(td);
    break;
  case TK_UINT64:
    td->kind(TK_UINT64);
    td->name("UInt64");
    dt->set_descriptor(td);
    break;
  case TK_FLOAT32:
    td->kind(TK_FLOAT32);
    td->name("Float32");
    dt->set_descriptor(td);
    break;
  case TK_FLOAT64:
    td->kind(TK_FLOAT64);
    td->name("Float64");
    dt->set_descriptor(td);
    break;
  case TK_FLOAT128:
    td->kind(TK_FLOAT128);
    td->name("Float128");
    dt->set_descriptor(td);
    break;
  case TK_INT8:
    td->kind(TK_INT8);
    td->name("Int8");
    dt->set_descriptor(td);
    break;
  case TK_UINT8:
    td->kind(TK_UINT8);
    td->name("UInt8");
    dt->set_descriptor(td);
    break;
  case TK_CHAR8:
    td->kind(TK_CHAR8);
    td->name("Char8");
    dt->set_descriptor(td);
    break;
  case TK_CHAR16:
    td->kind(TK_CHAR16);
    td->name("Char16");
    dt->set_descriptor(td);
    break;
  case TI_STRING8_SMALL: {
    td->kind(TK_STRING8);
    td->name("String8");
    td->bound().length(1);
    td->bound()[0] = ti.string_sdefn().bound;
    const DDS::DynamicType_var temp = type_identifier_to_dynamic(TypeIdentifier(TK_CHAR8), guid);
    td->element_type(temp);
    dt->set_descriptor(td);
    }
    break;
  case TI_STRING8_LARGE: {
    td->kind(TK_STRING8);
    td->name("String8");
    td->bound().length(1);
    td->bound()[0] = ti.string_ldefn().bound;
    const DDS::DynamicType_var temp = type_identifier_to_dynamic(TypeIdentifier(TK_CHAR8), guid);
    td->element_type(temp);
    dt->set_descriptor(td);
    }
    break;
  case TI_STRING16_SMALL: {
    td->kind(TK_STRING16);
    td->name("WString16");
    td->bound().length(1);
    td->bound()[0] = ti.string_sdefn().bound;
    const DDS::DynamicType_var temp = type_identifier_to_dynamic(TypeIdentifier(TK_CHAR16), guid);
    td->element_type(temp);
    dt->set_descriptor(td);
    }
    break;
  case TI_STRING16_LARGE: {
    td->kind(TK_STRING16);
    td->name("WString16");
    td->bound().length(1);
    td->bound()[0] = ti.string_ldefn().bound;
    const DDS::DynamicType_var temp = type_identifier_to_dynamic(TypeIdentifier(TK_CHAR16), guid);
    td->element_type(temp);
    dt->set_descriptor(td);
    }
    break;
  case TI_PLAIN_SEQUENCE_SMALL: {
    td->kind(TK_SEQUENCE);
    td->name("Sequence");
    td->bound().length(1);
    td->bound()[0] = ti.seq_sdefn().bound;
    const DDS::DynamicType_var temp = type_identifier_to_dynamic(*ti.seq_sdefn().element_identifier, guid);
    td->element_type(temp);
    dt->set_descriptor(td);
    }
    break;
  case TI_PLAIN_SEQUENCE_LARGE: {
    td->kind(TK_SEQUENCE);
    td->name("Sequence");
    td->bound().length(1);
    td->bound()[0] = ti.seq_ldefn().bound;
    const DDS::DynamicType_var temp = type_identifier_to_dynamic(*ti.seq_ldefn().element_identifier, guid);
    td->element_type(temp);
    dt->set_descriptor(td);
    }
    break;
  case TI_PLAIN_ARRAY_SMALL: {
    td->kind(TK_ARRAY);
    td->name("Array");
    td->bound().length(ti.array_sdefn().array_bound_seq.length());
    for (ACE_CDR::ULong i = 0; i< td->bound().length(); ++i) {
      td->bound()[i] = ti.array_sdefn().array_bound_seq[i];
    }
    const DDS::DynamicType_var temp = type_identifier_to_dynamic(*ti.array_sdefn().element_identifier, guid);
    td->element_type(temp);
    dt->set_descriptor(td);
    }
    break;
  case TI_PLAIN_ARRAY_LARGE: {
    td->kind(TK_ARRAY);
    td->name("Array");
    DDS::BoundSeq bounds;
    bounds.length(ti.array_ldefn().array_bound_seq.length());
    for (unsigned int idx = 0; idx != bounds.length(); ++idx) {
      bounds[idx] = ti.array_ldefn().array_bound_seq[idx];
    }
    td->bound(bounds);
    const DDS::DynamicType_var temp = type_identifier_to_dynamic(*ti.array_ldefn().element_identifier, guid);
    td->element_type(temp);
    dt->set_descriptor(td);
    }
    break;
  case TI_PLAIN_MAP_SMALL: {
    td->kind(TK_MAP);
    td->name("Map");
    td->bound().length(1);
    td->bound()[0] = ti.map_sdefn().bound;
    const DDS::DynamicType_var el_temp = type_identifier_to_dynamic(*ti.map_sdefn().element_identifier, guid);
    td->element_type(el_temp);
    const DDS::DynamicType_var key_temp = type_identifier_to_dynamic(*ti.map_sdefn().key_identifier, guid);
    td->key_element_type(key_temp);
    dt->set_descriptor(td);
    }
    break;
  case TI_PLAIN_MAP_LARGE: {
    td->kind(TK_MAP);
    td->name("Map");
    td->bound().length(1);
    td->bound()[0] = ti.map_ldefn().bound;
    const DDS::DynamicType_var el_temp = type_identifier_to_dynamic(*ti.map_ldefn().element_identifier, guid);
    td->element_type(el_temp);
    const DDS::DynamicType_var key_temp = type_identifier_to_dynamic(*ti.map_ldefn().key_identifier, guid);
    td->key_element_type(key_temp);
    dt->set_descriptor(td);
    }
    break;
  case TI_STRONGLY_CONNECTED_COMPONENT:
  case EK_COMPLETE:
    {
      TypeObject to;
      {
        ACE_Guard<ACE_Thread_Mutex> guard(mutex_);
        to = get_type_object_i(ti);
      }
      if (to.kind == TK_NONE) {
        ACE_ERROR((LM_ERROR, ACE_TEXT("(%P|%t) TypeLookupService::type_identifier_to_dynamic -")
                   ACE_TEXT(" get_type_object_i returned TK_NONE\n")));
      } else {
        complete_to_dynamic_i(dt, to.complete, guid);
      }
    }
    break;
  case EK_MINIMAL:
    if (DCPS::DCPS_debug_level >= 1) {
      ACE_DEBUG((LM_WARNING, ACE_TEXT("(%P|%t) TypeLookupService::type_identifier_to_dynamic -")
                 ACE_TEXT(" Encountered EK_MINIMAL: returning nil Dynamic Type\n")));
    }
    break;
  case TK_ANNOTATION:
    td->kind(TK_ANNOTATION);
    td->name("Annotation");
    dt->set_descriptor(td);
    break;
  }

  return dt_var._retn();
}
#endif // OPENDDS_SAFETY_PROFILE

void TypeLookupService::add_type_dependencies(const TypeIdentifier& type_id,
  const TypeIdentifierWithSizeSeq& dependencies)
{
  ACE_GUARD(ACE_Thread_Mutex, g, mutex_);
  if (type_dependencies_map_.find(type_id) == type_dependencies_map_.end()) {
    type_dependencies_map_.insert(std::make_pair(type_id, dependencies));
  }
}

bool TypeLookupService::type_object_in_cache(const TypeIdentifier& ti) const
{
  ACE_GUARD_RETURN(ACE_Thread_Mutex, g, mutex_, false);
  return type_map_.find(ti) != type_map_.end();
}

bool TypeLookupService::extensibility(TypeFlag extensibility_mask, const TypeIdentifier& type_id) const
{
  ACE_GUARD_RETURN(ACE_Thread_Mutex, g, mutex_, false);
  bool result = false;
  const TypeObject& to = get_type_object_i(type_id);
  TypeKind tk = to.kind == EK_MINIMAL ? to.minimal.kind : to.complete.kind;

  if (TK_UNION == tk) {
    result = to.kind == EK_MINIMAL ?
      (to.minimal.union_type.union_flags & extensibility_mask) :
      (to.complete.union_type.union_flags & extensibility_mask);
  } else if (TK_STRUCTURE == tk) {
    result = to.kind == EK_MINIMAL ?
      (to.minimal.struct_type.struct_flags & extensibility_mask) :
      (to.complete.struct_type.struct_flags & extensibility_mask);
  }

  if (result) {
    return true;
  }

  TypeIdentifierWithSizeSeq dependencies;
  TypeIdentifierSeq type_ids;
  type_ids.append(type_id);
  get_type_dependencies_i(type_ids, dependencies);

  for (unsigned i = 0; i < dependencies.length(); ++i) {
    const TypeObject& dep_to = get_type_object_i(dependencies[i].type_id);
    tk = dep_to.kind == EK_MINIMAL ? dep_to.minimal.kind : dep_to.complete.kind;

    if (TK_UNION == tk) {
      result = dep_to.kind == EK_MINIMAL ?
        (dep_to.minimal.union_type.union_flags & extensibility_mask) :
        (dep_to.complete.union_type.union_flags & extensibility_mask);
    } else if (TK_STRUCTURE == tk) {
      result = dep_to.kind == EK_MINIMAL ?
        (dep_to.minimal.struct_type.struct_flags & extensibility_mask) :
        (dep_to.complete.struct_type.struct_flags & extensibility_mask);
    }
    if (result) {
      return true;
    }
  }
  return false;
}

#ifndef OPENDDS_SAFETY_PROFILE
void TypeLookupService::remove_guid_from_dynamic_map(const DCPS::GUID_t& guid)
{
  ACE_Guard<ACE_Thread_Mutex> guard(mutex_);
  remove_guid_from_dynamic_map_i(guid, true);
}

void TypeLookupService::release_guid_from_dynamic_map(const DCPS::GUID_t& guid)
{
  ACE_Guard<ACE_Thread_Mutex> guard(mutex_);
  remove_guid_from_dynamic_map_i(guid, false);
}

void TypeLookupService::remove_guid_from_dynamic_map_i(const DCPS::GUID_t& guid, bool clear)
{
  const GuidTypeMap::iterator g_found = gt_map_.find(guid);
  if (g_found != gt_map_.end()) {
    if (clear) {
      for (DynamicTypeMap::const_iterator pos2 = g_found->second.begin(), limit2 = g_found->second.end(); pos2 != limit2; ++pos2) {
        pos2->second->clear();
      }
    }
    gt_map_.erase(g_found);
    if (DCPS::DCPS_debug_level >= 4) {
      ACE_DEBUG((LM_DEBUG, "(%P|%t) TypeLookupService::remove_guid_from_dynamic_map: ",
        "Alerted to removal of %C, removing GUID from GuidTypeMap.\n", DCPS::to_string(guid).c_str()));
    }
  }
}

bool TypeLookupService::has_complete(const TypeIdentifier& ti) const
{
  ACE_GUARD_RETURN(ACE_Thread_Mutex, g, mutex_, false);
  return ti.kind() == EK_COMPLETE && type_map_.count(ti);
}
#endif

} // namespace XTypes
} // namespace OpenDDS

OPENDDS_END_VERSIONED_NAMESPACE_DECL
