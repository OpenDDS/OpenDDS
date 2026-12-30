/*
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#ifndef OPENDDS_DCPS_XTYPES_TYPE_LOOKUP_SERVICE_H
#define OPENDDS_DCPS_XTYPES_TYPE_LOOKUP_SERVICE_H

#include "TypeObject.h"
#include "DynamicTypeMemberImpl.h"
#include "MemberDescriptorImpl.h"
#include "TypeDescriptorImpl.h"
#include "DynamicTypeImpl.h"

#include <dds/DCPS/RcObject.h>
#include <dds/DCPS/GuidUtils.h>

#include <ace/Thread_Mutex.h>

#if !defined (ACE_LACKS_PRAGMA_ONCE)
#pragma once
#endif /* ACE_LACKS_PRAGMA_ONCE */

OPENDDS_BEGIN_VERSIONED_NAMESPACE_DECL

namespace OpenDDS {
namespace XTypes {

class OpenDDS_Dcps_Export TypeLookupService : public virtual DCPS::RcObject {
public:
  TypeLookupService();
  ~TypeLookupService();

  /// Defers removing TypeObjects received from peers while references to cached TypeObjects are in use
  class OpenDDS_Dcps_Export Pin {
  public:
    explicit Pin(const TypeLookupService* tls);
    Pin(const Pin& other);
    ~Pin();

  private:
    Pin& operator=(const Pin&);
    TypeLookupService* tls_;
  };

  /// For TypeAssignability
  const TypeObject& get_type_object(const TypeIdentifier& type_id) const;
  void add(const TypeIdentifier& ti, const TypeObject& tobj);

  /// For TypeLookup_getTypes
  void get_type_objects(const TypeIdentifierSeq& type_ids,
    TypeIdentifierTypeObjectPairSeq& types) const;
  /// Caches TypeObjects received from a peer that match their TypeIdentifiers.
  /// They are removed after every participant that sent them is removed.
  void add_type_objects_to_cache(const TypeIdentifierTypeObjectPairSeq& types,
                                 const DCPS::GUID_t& participant = DCPS::GUID_UNKNOWN);
  void remove_participant(const DCPS::GUID_t& participant);
  /// Keeps a TypeObject received from peers, and its dependencies, from being removed
  void retain(const TypeIdentifier& type_id);

  /// For converting between complete to minimal TypeObject of remote types
  ///@{
  void update_type_identifier_map(const TypeIdentifierPairSeq& tid_pairs);
  /// Adds pairs received from a peer that match converting the cached complete TypeObject
  void add_remote_type_identifier_map(const TypeIdentifierPairSeq& tid_pairs);
  bool get_minimal_type_identifier(const TypeIdentifier& complete_ti, TypeIdentifier& minimal_ti) const;
  bool complete_to_minimal_type_object(const TypeObject& cto, TypeObject& mto) const;
  ///@}

#ifndef OPENDDS_SAFETY_PROFILE
  typedef OPENDDS_MAP(TypeIdentifier, DDS::DynamicType_var) DynamicTypeMap;
  typedef OPENDDS_MAP(DCPS::GUID_t, DynamicTypeMap) GuidTypeMap;
  DDS::DynamicType_ptr complete_to_dynamic(const CompleteTypeObject& cto, const DCPS::GUID_t& guid);
  void remove_guid_from_dynamic_map(const DCPS::GUID_t& guid);
  void release_guid_from_dynamic_map(const DCPS::GUID_t& guid);

  bool has_complete(const TypeIdentifier& ti) const;
  DDS::DynamicType_ptr type_identifier_to_dynamic(const TypeIdentifier& ti, const DCPS::GUID_t& guid);
#endif // OPENDDS_SAFETY_PROFILE

  /// For TypeLookup_getTypeDependencies
  bool get_type_dependencies(const TypeIdentifier& type_id,
    TypeIdentifierWithSizeSeq& dependencies) const;
  void get_type_dependencies(const TypeIdentifierSeq& type_ids,
    TypeIdentifierWithSizeSeq& dependencies) const;
  void add_type_dependencies(const TypeIdentifier& type_id,
    const TypeIdentifierWithSizeSeq& dependencies);

  /// For adding local endpoint types
  void add(TypeMap::const_iterator begin, TypeMap::const_iterator end);

  bool type_object_in_cache(const TypeIdentifier& ti) const;

  /// For caching and retrieving TypeInformation of remote endpoints
  void cache_type_info(const DDS::BuiltinTopicKey_t& key, const TypeInformation& type_info);
  void clear_type_info(const DDS::BuiltinTopicKey_t& key);
  const TypeInformation& get_type_info(const DDS::BuiltinTopicKey_t& key) const;

private:
  const TypeObject& get_type_object_i(const TypeIdentifier& type_id) const;
  bool get_minimal_type_identifier_i(const TypeIdentifier& complete_ti, TypeIdentifier& minimal_ti) const;
  bool complete_to_minimal_type_object_i(const TypeObject& cto, TypeObject& mto) const;
  void get_type_dependencies_i(const TypeIdentifierSeq& type_ids,
    TypeIdentifierWithSizeSeq& dependencies) const;

  void unpin();
  void erase_type_i(const TypeIdentifier& type_id);
  void make_local_i(const TypeIdentifier& type_id);
  void retain_i(const TypeIdentifier& type_id);
  void credit_i(TypeIdentifierSet& sent, const TypeIdentifier& type_id);

  /// Contains both minimal and complete type mapping.
  TypeMap type_map_;

  /// Number of participants that sent each removable TypeObject
  typedef OPENDDS_MAP(TypeIdentifier, unsigned) RefCountMap;
  RefCountMap remote_refs_;
  typedef OPENDDS_MAP_CMP(DCPS::GUID_t, TypeIdentifierSet, DCPS::GUID_tKeyLessThan) ParticipantTypeMap;
  ParticipantTypeMap participant_types_;
  unsigned pins_;
  TypeIdentifierSet pending_erase_;
  /// Types passed to retain, kept when they or their dependencies arrive later
  TypeIdentifierSet retained_;

  /// For dependencies of local types
  typedef OPENDDS_MAP(TypeIdentifier, TypeIdentifierWithSizeSeq) TypeIdentifierWithSizeSeqMap;
  TypeIdentifierWithSizeSeqMap type_dependencies_map_;

  mutable ACE_Thread_Mutex mutex_;

  TypeObject to_empty_;

  /// Mapping from complete to minimal TypeIdentifiers of dependencies of remote types.
  typedef OPENDDS_MAP(TypeIdentifier, TypeIdentifier) TypeIdentifierMap;
  TypeIdentifierMap complete_to_minimal_ti_map_;

  // Initialize received TypeObjects to defaults.
  bool set_type_object_defaults(TypeObject& to);

  bool complete_to_minimal_struct(const CompleteStructType& ct, MinimalStructType& mt) const;
  bool complete_to_minimal_union(const CompleteUnionType& ct, MinimalUnionType& mt) const;
  bool complete_to_minimal_annotation(const CompleteAnnotationType& ct, MinimalAnnotationType& mt) const;
  bool complete_to_minimal_alias(const CompleteAliasType& ct, MinimalAliasType& mt) const;
  bool complete_to_minimal_sequence(const CompleteSequenceType& ct, MinimalSequenceType& mt) const;
  bool complete_to_minimal_array(const CompleteArrayType& ct, MinimalArrayType& mt) const;
  bool complete_to_minimal_map(const CompleteMapType& ct, MinimalMapType& mt) const;
  bool complete_to_minimal_enumerated(const CompleteEnumeratedType& ct, MinimalEnumeratedType& mt) const;
  bool complete_to_minimal_bitmask(const CompleteBitmaskType& ct, MinimalBitmaskType& mt) const;
  bool complete_to_minimal_bitset(const CompleteBitsetType& ct, MinimalBitsetType& mt) const;

#ifndef OPENDDS_SAFETY_PROFILE
  DDS::MemberDescriptor* complete_struct_member_to_member_descriptor(const CompleteStructMember& cm, const DCPS::GUID_t& guid, unsigned depth);
  DDS::MemberDescriptor* complete_union_member_to_member_descriptor(const CompleteUnionMember& cm, const DCPS::GUID_t& guid, unsigned depth);
  DDS::MemberDescriptor* complete_annotation_member_to_member_descriptor(const CompleteAnnotationParameter& cm, const DCPS::GUID_t& guid, unsigned depth);
  void complete_to_dynamic_i(DynamicTypeImpl* dt, const CompleteTypeObject& cto, const DCPS::GUID_t& guid, unsigned depth);
  DDS::DynamicType_ptr type_identifier_to_dynamic_i(const TypeIdentifier& ti, const DCPS::GUID_t& guid, unsigned depth);
  void remove_guid_from_dynamic_map_i(const DCPS::GUID_t& guid, bool clear);
  GuidTypeMap gt_map_;
#endif
  /// Map from BuiltinTopicKey_t of remote endpoint to its TypeInformation.
  typedef OPENDDS_MAP_CMP(DDS::BuiltinTopicKey_t, TypeInformation,
                          DCPS::BuiltinTopicKey_tKeyLessThan) TypeInformationMap;
  TypeInformationMap type_info_map_;
  TypeInformation type_info_empty_;
};

typedef DCPS::RcHandle<TypeLookupService> TypeLookupService_rch;

} // namespace XTypes
} // namespace OpenDDS

OPENDDS_END_VERSIONED_NAMESPACE_DECL


#endif /* ifndef OPENDDS_DCPS_XTYPES_TYPE_LOOKUP_SERVICE_H */
