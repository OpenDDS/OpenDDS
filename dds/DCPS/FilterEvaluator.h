/*
 *
 *
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#ifndef OPENDDS_DCPS_FILTER_EVALUATOR_H
#define OPENDDS_DCPS_FILTER_EVALUATOR_H

#include "Definitions.h"

#ifndef OPENDDS_NO_CONTENT_SUBSCRIPTION_PROFILE

#include "dds/DdsDcpsInfrastructureC.h"
#include "PoolAllocator.h"
#include "Comparator_T.h"
#include "RcObject.h"
#include "Atomic.h"
#include "optional.h"

#include <dds/DdsDynamicDataC.h>

#include <exception>
#include <string>

OPENDDS_BEGIN_VERSIONED_NAMESPACE_DECL

namespace OpenDDS {
namespace DCPS {

class MetaStruct;
class TypeSupportImpl;

template<typename T>
const MetaStruct& getMetaStruct();

template<typename T>
struct MarshalTraits;

struct OpenDDS_Dcps_Export Value {
  Value(bool b, bool conversion_preferred = false);
  Value(int i, bool conversion_preferred = false);
  Value(unsigned int u, bool conversion_preferred = false);
  Value(ACE_INT64 l, bool conversion_preferred = false);
  Value(ACE_UINT64 m, bool conversion_preferred = false);
  Value(char c, bool conversion_preferred = false);
  Value(double f, bool conversion_preferred = false);
  Value(ACE_CDR::LongDouble ld, bool conversion_preferred = false);
#ifdef NONNATIVE_LONGDOUBLE
  Value(long double ld, bool conversion_preferred = false);
#endif
  Value(const char* s, bool conversion_preferred = false);
  Value(const std::string& s, bool conversion_preferred = false);
#ifdef DDS_HAS_WCHAR
  Value(ACE_OutputCDR::from_wchar wc, bool conversion_preferred = false);
  Value(const std::wstring& s, bool conversion_preferred = false);
#endif
  Value(const TAO::String_Manager& s, bool conversion_preferred = false);
  Value(const TAO::WString_Manager& s, bool conversion_preferred = false);

  ~Value();
  Value(const Value& v);
  Value& operator=(const Value& v);
  void swap(Value& other);

  bool operator==(const Value& v) const;
  bool operator<(const Value& v) const;
  bool like(const Value& v, bool char_classes) const;
  Value operator%(const Value& v) const;

  enum Type {VAL_BOOL, VAL_INT, VAL_UINT, VAL_I64, VAL_UI64, VAL_FLOAT,
             VAL_LNGDUB, VAL_LARGEST_NUMERIC = VAL_LNGDUB,
             VAL_CHAR, VAL_STRING};
  bool convert(Type t);
  static void conversion(Value& lhs, Value& rhs);
  template<typename T> T& get();
  template<typename T> const T& get() const;

  Type type_;
  union {
    bool b_;
    int i_;
    unsigned int u_;
    ACE_INT64 l_;
    ACE_UINT64 m_;
    char c_;
    double f_;
    ACE_CDR::LongDouble ld_;
    char* s_;
  };
  bool conversion_preferred_;
};

class OpenDDS_Dcps_Export FilterEvaluator : public RcObject {
public:

  struct AstNodeWrapper;

  FilterEvaluator(const char* filter, bool allowOrderBy);

  explicit FilterEvaluator(const AstNodeWrapper& yardNode);

  ~FilterEvaluator();

  OPENDDS_VECTOR(OPENDDS_STRING) getOrderBys() const;

  bool hasFilter() const;

  bool usesExtendedGrammar() const { return extended_grammar_; }

  size_t number_parameters() const { return number_parameters_; }

  /// Whether a parameter used as a LIKE pattern has a character class
  bool like_param_has_char_class(const DDS::StringSeq& params) const;

  bool has_non_key_fields(const TypeSupportImpl& ts) const;

  /// Returns true if the filter uses a field that the type doesn't have or that can't be compared.
  bool has_unknown_fields(TypeSupportImpl& ts) const;

  /**
   * Returns true if the unserialized sample matches the filter.
   * A sample that can't be evaluated, for example because the filter uses an
   * absent optional member, doesn't match. The first other failure is logged.
   */
  template<typename T>
  bool eval(const T& sample, const DDS::StringSeq& params, bool like_char_classes = true) const
  {
    try {
      DeserializedForEval data(&sample, getMetaStruct<T>(), params, like_char_classes);
      return eval_i(data);
    } catch (const OPENDDS_OPTIONAL_NS::bad_optional_access&) {
      return false;
    } catch (const std::exception& e) {
      eval_failed(e);
      return false;
    }
  }

  /**
   * Returns true if the serialized sample matches the filter.
   */
  bool eval(ACE_Message_Block* serializedSample, Encoding encoding,
            TypeSupportImpl& typeSupport,
            const DDS::StringSeq& params, bool like_char_classes = true) const
  {
    SerializedForEval data(serializedSample, typeSupport, params, encoding, like_char_classes);
    return eval_i(data);
  }

  class EvalNode;
  class Operand;

  struct OpenDDS_Dcps_Export DataForEval {
    DataForEval(const MetaStruct& meta, const DDS::StringSeq& params, bool like_char_classes)
      : meta_(meta), params_(params), like_char_classes_(like_char_classes) {}
    virtual ~DataForEval();
    virtual Value lookup(const char* field) const = 0;
    const MetaStruct& meta_;
    const DDS::StringSeq& params_;
    const bool like_char_classes_;
  private:
    DataForEval(const DataForEval&);
    DataForEval& operator=(const DataForEval&);
  };

private:
  FilterEvaluator(const FilterEvaluator&);
  FilterEvaluator& operator=(const FilterEvaluator&);

  EvalNode* walkAst(const AstNodeWrapper& node);
  Operand* walkOperand(const AstNodeWrapper& node);

  struct OpenDDS_Dcps_Export DeserializedForEval : DataForEval {
    DeserializedForEval(const void* data, const MetaStruct& meta,
                        const DDS::StringSeq& params, bool like_char_classes)
      : DataForEval(meta, params, like_char_classes), deserialized_(data) {}
    virtual ~DeserializedForEval();
    Value lookup(const char* field) const;
    const void* const deserialized_;
  };

  struct SerializedForEval : DataForEval {
    SerializedForEval(ACE_Message_Block* data, TypeSupportImpl& type_support,
                      const DDS::StringSeq& params, Encoding encoding,
                      bool like_char_classes);
    Value lookup(const char* field) const;
    ACE_Message_Block* serialized_;
    Encoding encoding_;
    TypeSupportImpl& type_support_;
    mutable OPENDDS_MAP(OPENDDS_STRING, Value) cache_;
    Extensibility exten_;
  };

  bool eval_i(DataForEval& data) const;
  void eval_failed(const std::exception& e) const;

  // walkAst sets these, so they're declared before filter_root_
  bool extended_grammar_;
  /// Number of parameters used in the filter, this should
  /// match the number of values passed when evaluating the filter
  size_t number_parameters_;
  /// Parameters used as LIKE patterns
  OPENDDS_VECTOR(size_t) like_params_;
  EvalNode* filter_root_;
  OPENDDS_VECTOR(OPENDDS_STRING) order_bys_;
  const OPENDDS_STRING filter_;
  mutable Atomic<bool> eval_failure_logged_;
};

class OpenDDS_Dcps_Export MetaStruct {
public:
  virtual ~MetaStruct();

  virtual Value getValue(const void* stru, const char* fieldSpec) const = 0;
  virtual Value getValue(Serializer& ser, const char* fieldSpec, TypeSupportImpl* ts = 0) const = 0;

  virtual ComparatorBase::Ptr create_qc_comparator(const char* fieldSpec,
    ComparatorBase::Ptr next) const = 0;

  ComparatorBase::Ptr create_qc_comparator(const char* fieldSpec) const
  { return create_qc_comparator(fieldSpec, ComparatorBase::Ptr()); }

#ifndef OPENDDS_NO_MULTI_TOPIC
  virtual size_t numDcpsKeys() const = 0;

  virtual bool compare(const void* lhs, const void* rhs,
                       const char* fieldSpec) const = 0;

  virtual const char** getFieldNames() const = 0;

  virtual void assign(void* lhs, const char* lhsFieldSpec,
                      const void* rhs, const char* rhsFieldSpec,
                      const MetaStruct& rhsMeta) const = 0;

  virtual const void* getRawField(const void* stru,
                                  const char* fieldSpec) const = 0;

  virtual void* allocate() const = 0;
  virtual void deallocate(void* stru) const = 0;
#endif /* OPENDDS_NO_MULTI_TOPIC */
};

/// Each user-defined struct type will have an instantiation of this template
/// generated by opendds_idl.
template<typename T>
struct MetaStructImpl;

}  }

OPENDDS_END_VERSIONED_NAMESPACE_DECL

#endif // OPENDDS_NO_CONTENT_SUBSCRIPTION_PROFILE
#endif
