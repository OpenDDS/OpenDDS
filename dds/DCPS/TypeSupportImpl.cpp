/*
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#include <DCPS/DdsDcps_pch.h> // Only the _pch include should start with DCPS/

#include "TypeSupportImpl.h"

#include "Registered_Data_Types.h"
#include "Service_Participant.h"
#include "XTypes/TypeLookupService.h"

OPENDDS_BEGIN_VERSIONED_NAMESPACE_DECL

namespace OpenDDS {
namespace DCPS {

const ACE_CDR::Long TypeSupportImpl::TYPE_INFO_DEPENDENT_COUNT_NOT_PROVIDED = -1;
const ACE_CDR::ULong TypeSupportImpl::TYPE_INFO_MAX_DEPENDENT_TYPEIDS = 32;

TypeSupportImpl::~TypeSupportImpl()
{}

DDS::ReturnCode_t
TypeSupportImpl::register_type(DDS::DomainParticipant_ptr participant,
                               const char* type_name)
{
  const char* const type =
    (!type_name || !type_name[0]) ? name() : type_name;
  return Registered_Data_Types->register_type(participant, type, this);
}

DDS::ReturnCode_t
TypeSupportImpl::unregister_type(DDS::DomainParticipant_ptr participant,
    const char* type_name)
{
  if (type_name == 0 || type_name[0] == '\0') {
    return DDS::RETCODE_BAD_PARAMETER;
  } else {
    return Registered_Data_Types->unregister_type(participant, type_name, this);
  }
}

char*
TypeSupportImpl::get_type_name()
{
  CORBA::String_var type = name();
  return type._retn();
}

namespace {
  // False if ti, or a plain collection's element or key, is still pending conversion
  bool complete_ti_ready(const XTypes::TypeIdentifier& ti, const XTypes::TypeIdentifierSet& pending)
  {
    switch (ti.kind()) {
    case XTypes::TI_PLAIN_SEQUENCE_SMALL:
      return complete_ti_ready(*ti.seq_sdefn().element_identifier, pending);
    case XTypes::TI_PLAIN_SEQUENCE_LARGE:
      return complete_ti_ready(*ti.seq_ldefn().element_identifier, pending);
    case XTypes::TI_PLAIN_ARRAY_SMALL:
      return complete_ti_ready(*ti.array_sdefn().element_identifier, pending);
    case XTypes::TI_PLAIN_ARRAY_LARGE:
      return complete_ti_ready(*ti.array_ldefn().element_identifier, pending);
    case XTypes::TI_PLAIN_MAP_SMALL:
      return complete_ti_ready(*ti.map_sdefn().element_identifier, pending) &&
        complete_ti_ready(*ti.map_sdefn().key_identifier, pending);
    case XTypes::TI_PLAIN_MAP_LARGE:
      return complete_ti_ready(*ti.map_ldefn().element_identifier, pending) &&
        complete_ti_ready(*ti.map_ldefn().key_identifier, pending);
    default:
      return !pending.count(ti);
    }
  }

  // True if every identifier complete_to_minimal_type_object looks up has been converted
  bool minimal_dependencies_ready(const XTypes::CompleteTypeObject& cto,
                                  const XTypes::TypeIdentifierSet& pending)
  {
    switch (cto.kind) {
    case XTypes::TK_STRUCTURE:
      if (!complete_ti_ready(cto.struct_type.header.base_type, pending)) {
        return false;
      }
      for (CORBA::ULong i = 0; i < cto.struct_type.member_seq.length(); ++i) {
        if (!complete_ti_ready(cto.struct_type.member_seq[i].common.member_type_id, pending)) {
          return false;
        }
      }
      return true;
    case XTypes::TK_UNION:
      if (!complete_ti_ready(cto.union_type.discriminator.common.type_id, pending)) {
        return false;
      }
      for (CORBA::ULong i = 0; i < cto.union_type.member_seq.length(); ++i) {
        if (!complete_ti_ready(cto.union_type.member_seq[i].common.type_id, pending)) {
          return false;
        }
      }
      return true;
    case XTypes::TK_ANNOTATION:
      for (CORBA::ULong i = 0; i < cto.annotation_type.member_seq.length(); ++i) {
        if (!complete_ti_ready(cto.annotation_type.member_seq[i].common.member_type_id, pending)) {
          return false;
        }
      }
      return true;
    case XTypes::TK_ALIAS:
      return complete_ti_ready(cto.alias_type.body.common.related_type, pending);
    case XTypes::TK_SEQUENCE:
      return complete_ti_ready(cto.sequence_type.element.common.type, pending);
    case XTypes::TK_ARRAY:
      return complete_ti_ready(cto.array_type.element.common.type, pending);
    case XTypes::TK_MAP:
      return complete_ti_ready(cto.map_type.key.common.type, pending) &&
        complete_ti_ready(cto.map_type.element.common.type, pending);
    default:
      return true;
    }
  }

  String complete_type_name(const XTypes::CompleteTypeObject& cto)
  {
    switch (cto.kind) {
    case XTypes::TK_STRUCTURE:
      return cto.struct_type.header.detail.type_name.c_str();
    case XTypes::TK_UNION:
      return cto.union_type.header.detail.type_name.c_str();
    case XTypes::TK_ALIAS:
      return cto.alias_type.header.detail.type_name.c_str();
    case XTypes::TK_ENUM:
      return cto.enumerated_type.header.detail.type_name.c_str();
    case XTypes::TK_BITMASK:
      return cto.bitmask_type.header.detail.type_name.c_str();
    case XTypes::TK_ANNOTATION:
      return cto.annotation_type.header.annotation_name.c_str();
    default:
      return "";
    }
  }

  void log_ti_not_found(const char* method_name, const char* name, const XTypes::TypeIdentifier& ti)
  {
    if (log_level >= LogLevel::Error) {
      const XTypes::EquivalenceKind ek = ti.kind();
      String str;
      if (ek == XTypes::EK_COMPLETE || ek == XTypes::EK_MINIMAL) {
        str = ek == XTypes::EK_MINIMAL ? "minimal " : "complete ";
        str += XTypes::equivalence_hash_to_string(ti.equivalence_hash());
      } else {
        str = "not an equivalence hash";
      }
      ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: TypeSupportImpl::%C: "
                 "TypeIdentifier \"%C\" of topic type \"%C\" not found in local type map.\n",
                 method_name, str.c_str(), name));
    }
  }

  // Returns false if a dependency's TypeObject isn't in type_map
  bool dependencies_with_size(XTypes::TypeIdentifierWithSizeSeq& deps_with_size,
                              const XTypes::TypeIdentifier& type_id,
                              const XTypes::TypeMap& type_map,
                              const char* name,
                              bool log)
  {
    OPENDDS_SET(XTypes::TypeIdentifier) dependencies;
    XTypes::compute_dependencies(type_map, type_id, dependencies);

    bool all_found = true;
    OPENDDS_SET(XTypes::TypeIdentifier)::const_iterator it = dependencies.begin();
    for (; it != dependencies.end(); ++it) {
      XTypes::TypeMap::const_iterator iter = type_map.find(*it);
      if (iter != type_map.end()) {
        const size_t tobj_size = serialized_size(XTypes::get_typeobject_encoding(), iter->second);
        XTypes::TypeIdentifierWithSize ti_with_size(*it, static_cast<ACE_CDR::ULong>(tobj_size));
        deps_with_size.append(ti_with_size);
      } else if (it->kind() == XTypes::TI_STRONGLY_CONNECTED_COMPONENT) {
        XTypes::TypeIdentifier scc_id(*it);
        XTypes::TypeObjectSeq seq;
        seq.length(static_cast<DDS::UInt32>(scc_id.sc_component_id().scc_length));
        for (ACE_CDR::Long i = 1; i <= scc_id.sc_component_id().scc_length; ++i) {
          scc_id.sc_component_id().scc_index = i;
          XTypes::TypeMap::const_iterator pos = type_map.find(scc_id);
          if (pos != type_map.end()) {
            seq[static_cast<DDS::UInt32>(i - 1)] = pos->second;
          } else {
            all_found = false;
            if (log) {
              log_ti_not_found("populate_dependencies_i", name, scc_id);
            }
          }
        }
        scc_id.sc_component_id().scc_index = 0;
        const size_t tobj_size = serialized_size(XTypes::get_typeobject_encoding(), seq);
        XTypes::TypeIdentifierWithSize ti_with_size(scc_id, static_cast<ACE_CDR::ULong>(tobj_size));
        deps_with_size.append(ti_with_size);
      } else if (XTypes::has_type_object(*it)) {
        all_found = false;
        if (log) {
          log_ti_not_found("populate_dependencies_i", name, *it);
        }
      }
    }
    return all_found;
  }

  void add_complete_to_minimal_type_identifier_map(
    const XTypes::TypeLookupService_rch& tls,
    const XTypes::TypeMap& complete_type_map,
    const char* topic_type_name)
  {
    if (complete_type_map.empty()) {
      return;
    }

    XTypes::TypeLookupService converter;
    converter.add(complete_type_map.begin(), complete_type_map.end());

    XTypes::TypeIdentifierSet pending;
    for (XTypes::TypeMap::const_iterator pos = complete_type_map.begin();
         pos != complete_type_map.end(); ++pos) {
      pending.insert(pos->first);
    }

    XTypes::TypeIdentifierPairSeq pairs;
    while (!pending.empty()) {
      bool progress = false;

      for (XTypes::TypeIdentifierSet::iterator pos = pending.begin();
           pos != pending.end(); ) {
        const XTypes::TypeMap::const_iterator complete = complete_type_map.find(*pos);
        if (complete == complete_type_map.end()) {
          pending.erase(pos++);
          continue;
        }

        if (!minimal_dependencies_ready(complete->second.complete, pending)) {
          ++pos;
          continue;
        }

        XTypes::TypeObject minimal;
        if (!converter.complete_to_minimal_type_object(complete->second, minimal)) {
          ++pos;
          continue;
        }

        const XTypes::TypeIdentifier minimal_ti = XTypes::makeTypeIdentifier(minimal);
        XTypes::TypeIdentifierPairSeq pair;
        pair.length(1);
        pair[0] = XTypes::TypeIdentifierPair(complete->first, minimal_ti);
        converter.update_type_identifier_map(pair);

        const CORBA::ULong length = pairs.length();
        pairs.length(length + 1);
        pairs[length] = pair[0];

        pending.erase(pos++);
        progress = true;
      }

      if (!progress) {
        // Keep the mappings converted so far; recursive types can't be converted yet
        if (log_level >= LogLevel::Warning) {
          String names;
          unsigned anonymous = 0;
          for (XTypes::TypeIdentifierSet::const_iterator pos = pending.begin();
               pos != pending.end(); ++pos) {
            const String name = complete_type_name(complete_type_map.find(*pos)->second.complete);
            if (name.empty()) {
              ++anonymous;
            } else {
              names += (names.empty() ? "" : ", ") + name;
            }
          }
          ACE_ERROR((LM_WARNING, "(%P|%t) WARNING: TypeSupportImpl::add_types: "
                     "could not convert complete TypeObjects to minimal for topic type \"%C\": "
                     "%C and %u anonymous types\n",
                     topic_type_name, names.c_str(), anonymous));
        }
        break;
      }
    }

    tls->update_type_identifier_map(pairs);
  }
}

void TypeSupportImpl::to_type_info_i(XTypes::TypeIdentifierWithDependencies& ti_with_deps,
                                     const XTypes::TypeIdentifier& ti,
                                     const XTypes::TypeMap& type_map) const
{
  const XTypes::TypeMap::const_iterator pos = type_map.find(ti);

  if (pos == type_map.end()) {
    log_ti_not_found("to_type_info_i", name(), ti);
    ti_with_deps.typeid_with_size.type_id = XTypes::TypeIdentifier::None;
    ti_with_deps.typeid_with_size.typeobject_serialized_size = 0;
  } else if (TheServiceParticipant->type_object_encoding() == Service_Participant::Encoding_WriteOldFormat) {
    Encoding encoding = XTypes::get_typeobject_encoding();
    encoding.skip_sequence_dheader(true);
    const XTypes::TypeObject& to = pos->second;
    ti_with_deps.typeid_with_size.type_id = makeTypeIdentifier(to, &encoding);
    const size_t sz = serialized_size(encoding, to);
    ti_with_deps.typeid_with_size.typeobject_serialized_size = static_cast<unsigned>(sz);
  } else {
    ti_with_deps.typeid_with_size.type_id = ti;
    const XTypes::TypeObject& to = pos->second;
    const size_t sz = serialized_size(XTypes::get_typeobject_encoding(), to);
    ti_with_deps.typeid_with_size.typeobject_serialized_size = static_cast<unsigned>(sz);
  }

  ti_with_deps.dependent_typeid_count = TYPE_INFO_DEPENDENT_COUNT_NOT_PROVIDED;
  ti_with_deps.dependent_typeids.length(0);
  XTypes::TypeIdentifierWithSizeSeq deps;
  if (pos != type_map.end() &&
      TheServiceParticipant->type_object_encoding() != Service_Participant::Encoding_WriteOldFormat &&
      dependencies_with_size(deps, ti, type_map, name(), false)) {
    ti_with_deps.dependent_typeid_count = static_cast<ACE_CDR::Long>(deps.length());
    // A shorter list makes peers get the rest with getTypeDependencies
    if (deps.length() > TYPE_INFO_MAX_DEPENDENT_TYPEIDS) {
      deps.length(TYPE_INFO_MAX_DEPENDENT_TYPEIDS);
    }
    ti_with_deps.dependent_typeids = deps;
  }
}

void TypeSupportImpl::to_type_info(TypeInformation& type_info) const
{
  XTypes::TypeInformation& xtypeinfo = type_info.xtypes_type_info_;
  type_info.flags_ = TypeInformation::Flags_None;

  const XTypes::TypeInformation* const preset = preset_type_info();
  if (preset) {
    xtypeinfo = *preset;
    return;
  }

  to_type_info_i(xtypeinfo.minimal, getMinimalTypeIdentifier(), getMinimalTypeMap());

  // Properly populate the complete member if complete TypeObjects are generated.
  const XTypes::TypeIdentifier& complete_ti = getCompleteTypeIdentifier();
  if (complete_ti.kind() != XTypes::TK_NONE) {
    to_type_info_i(xtypeinfo.complete, complete_ti, getCompleteTypeMap());
  } else {
    xtypeinfo.complete = XTypes::TypeIdentifierWithDependencies();
  }
}

void TypeSupportImpl::add_types(const XTypes::TypeLookupService_rch& tls) const
{
  using namespace XTypes;
  if (preset_type_info()) {
    // In the case where TypeInformation was pre-set, the participant's TypeLookupService
    // already has the types and dependencies based on responses to RPC requests.
    return;
  }
  const TypeMap& minTypeMap = getMinimalTypeMap();
  tls->add(minTypeMap.begin(), minTypeMap.end());
  const TypeMap& comTypeMap = getCompleteTypeMap();
  tls->add(comTypeMap.begin(), comTypeMap.end());
  add_complete_to_minimal_type_identifier_map(tls, comTypeMap, name());

  if (TheServiceParticipant->type_object_encoding() != Service_Participant::Encoding_Normal) {
    // In this mode we need to be able to recognize TypeIdentifiers received over the network
    // by peers that may have encoded them incorrectly.  Populate the TypeLookupService with
    // additional entries that map the alternate (wrong) TypeIdentifiers to the same TypeObjects.
    Encoding encoding = get_typeobject_encoding();
    encoding.skip_sequence_dheader(true);
    TypeMap altMinMap;
    for (TypeMap::const_iterator iter = minTypeMap.begin(); iter != minTypeMap.end(); ++iter) {
      const TypeObject& minTypeObject = iter->second;
      const TypeIdentifier typeId = makeTypeIdentifier(minTypeObject, &encoding);
      altMinMap[typeId] = minTypeObject;
    }
    tls->add(altMinMap.begin(), altMinMap.end());

    TypeMap altComMap;
    for (TypeMap::const_iterator iter = comTypeMap.begin(); iter != comTypeMap.end(); ++iter) {
      const TypeObject& comTypeObject = iter->second;
      const TypeIdentifier typeId = makeTypeIdentifier(comTypeObject, &encoding);
      altComMap[typeId] = comTypeObject;
    }
    tls->add(altComMap.begin(), altComMap.end());
  }
  populate_dependencies_i(tls, XTypes::EK_MINIMAL);
  populate_dependencies_i(tls, XTypes::EK_COMPLETE);
}

void TypeSupportImpl::populate_dependencies_i(const XTypes::TypeLookupService_rch& tls,
                                              XTypes::EquivalenceKind ek) const
{
  if (ek != XTypes::EK_MINIMAL && ek != XTypes::EK_COMPLETE) {
    return;
  }

  const XTypes::TypeIdentifier& type_id = ek == XTypes::EK_MINIMAL ?
    getMinimalTypeIdentifier() : getCompleteTypeIdentifier();
  const XTypes::TypeMap& type_map = ek == XTypes::EK_MINIMAL ?
    getMinimalTypeMap() : getCompleteTypeMap();

  XTypes::TypeIdentifierWithSizeSeq deps_with_size;
  dependencies_with_size(deps_with_size, type_id, type_map, name(), true);
  tls->add_type_dependencies(type_id, deps_with_size);
}


#ifndef OPENDDS_SAFETY_PROFILE
void TypeSupportImpl::get_type_from_type_lookup_service()
{
  if (!type_) {
    if (!type_lookup_service_) {
      type_lookup_service_ = make_rch<XTypes::TypeLookupService>();
      add_types(type_lookup_service_);
    }

    const XTypes::TypeIdentifier& cti = getCompleteTypeIdentifier();
    const XTypes::TypeMap& ctm = getCompleteTypeMap();
    const XTypes::TypeIdentifier& mti = getMinimalTypeIdentifier();
    const XTypes::TypeMap& mtm = getMinimalTypeMap();
    XTypes::DynamicTypeImpl* dt = dynamic_cast<XTypes::DynamicTypeImpl*>(
      type_lookup_service_->type_identifier_to_dynamic(cti, GUID_UNKNOWN));
    if (dt) {
      dt->set_complete_type_identifier(cti);
      dt->set_complete_type_map(ctm);
      dt->set_minimal_type_identifier(mti);
      dt->set_minimal_type_map(mtm);
    }
    type_ = dt;
  }
}
#endif

struct JsonRepresentationFormatImpl
  : JsonRepresentationFormat, PoolAllocationBase {
};

struct CdrRepresentationFormatImpl
  : CdrRepresentationFormat, PoolAllocationBase {
  CdrRepresentationFormatImpl(DDS::DataRepresentationId_t)
  {}
};

RepresentationFormat* TypeSupportImpl::make_format(DDS::DataRepresentationId_t representation)
{
  switch (representation) {
  case JSON_DATA_REPRESENTATION:
    return new JsonRepresentationFormatImpl;
  case DDS::XCDR_DATA_REPRESENTATION:
  case DDS::XCDR2_DATA_REPRESENTATION:
  case UNALIGNED_CDR_DATA_REPRESENTATION:
    return new CdrRepresentationFormatImpl(representation);
  default:
    return 0;
  }
}


}
}

OPENDDS_END_VERSIONED_NAMESPACE_DECL
