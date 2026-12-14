/*
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

/**
 * @file Serializer.h
 *
 * The serialization interface for a C++ type called Type consists of the
 * following overloads:
 *
 *   void serialized_size(
 *       const Encoding& encoding, size_t& size, const Type& value);
 *     Get the size (in bytes) of the encoded representation of value.
 *
 *   bool operator<<(Serializer& serializer, const Type& value);
 *     Tries to encode value into the stream of the serializer. Returns true if
 *     successful, else false.
 *
 *   bool operator>>(Serializer& serializer, Type& value);
 *     Tries to decode a representation of Type located at the current
 *     position of the stream and use that to set value. Returns true if
 *     successful, else false.
 */

#ifndef OPENDDS_DCPS_SERIALIZER_H
#define OPENDDS_DCPS_SERIALIZER_H

#include <ace/config-macros.h>
#ifndef ACE_LACKS_PRAGMA_ONCE
#  pragma once
#endif /* ACE_LACKS_PRAGMA_ONCE */

#include "Definitions.h"
#include "Message_Block_Ptr.h"
#include "PoolAllocator.h"
#include "Util.h"
#include "dcps_export.h"

#include <ace/CDR_Base.h>
#include <ace/CDR_Stream.h>

#include <cfloat>
#include <cstring>
#include <limits>
#include <string>

// OPENDDS_X87_LONG_DOUBLE: ACE_CDR::LongDouble is x87 extended precision, converted to and from binary128 (CDR float128)
// OPENDDS_DOUBLE_DOUBLE_LONG_DOUBLE: ACE_CDR::LongDouble is IBM double-double, which is sent unconverted
#if LDBL_MANT_DIG == 64 && !defined ACE_BIG_ENDIAN
#  if !defined NONNATIVE_LONGDOUBLE || !defined ACE_CDR_IMPLEMENT_WITH_NATIVE_DOUBLE
#    define OPENDDS_X87_LONG_DOUBLE
#  elif ACE_CDR_IMPLEMENT_WITH_NATIVE_DOUBLE != 1
#    define OPENDDS_X87_LONG_DOUBLE
#  endif
#elif LDBL_MANT_DIG == 106 && ACE_SIZEOF_LONG_DOUBLE == 16
#  define OPENDDS_DOUBLE_DOUBLE_LONG_DOUBLE
#endif

ACE_BEGIN_VERSIONED_NAMESPACE_DECL
class ACE_Message_Block;
ACE_END_VERSIONED_NAMESPACE_DECL

OPENDDS_BEGIN_VERSIONED_NAMESPACE_DECL

namespace OpenDDS {
namespace DCPS {

enum Endianness {
  ENDIAN_BIG = 0,
  ENDIAN_LITTLE = 1,
#ifdef ACE_LITTLE_ENDIAN
  ENDIAN_NATIVE = ENDIAN_LITTLE,
  ENDIAN_NONNATIVE = ENDIAN_BIG
#else
  ENDIAN_NATIVE = ENDIAN_BIG,
  ENDIAN_NONNATIVE = ENDIAN_LITTLE
#endif
};

OpenDDS_Dcps_Export
String endianness_to_string(Endianness endianness);

enum Extensibility {
  FINAL,
  APPENDABLE,
  MUTABLE
};

inline const char* ext_to_string(Extensibility ext)
{
  switch (ext) {
  case FINAL:
    return "final";
  case APPENDABLE:
    return "appendable";
  case MUTABLE:
    return "mutable";
  default:
    return "invalid";
  }
}

const size_t boolean_cdr_size = 1;
const size_t byte_cdr_size = 1;
const size_t int8_cdr_size = 1;
const size_t uint8_cdr_size = 1;
const size_t int16_cdr_size = 2;
const size_t uint16_cdr_size = 2;
const size_t int32_cdr_size = 4;
const size_t uint32_cdr_size = 4;
const size_t int64_cdr_size = 8;
const size_t uint64_cdr_size = 8;
const size_t float32_cdr_size = 4;
const size_t float64_cdr_size = 8;
const size_t float128_cdr_size = 16;
const size_t char8_cdr_size = 1;
const size_t char16_cdr_size = 2;
const size_t xcdr1_pid_alignment = 4;
const size_t xcdr1_max_align = 8;

/// Align "value" by "by" if it's not already
OpenDDS_Dcps_Export
void align(size_t& value, size_t by);

/// Convert to and from IEEE 754 binary128 (the CDR float128 format) in host byte order
OpenDDS_Dcps_Export
void longdouble_to_binary128(const ACE_CDR::LongDouble& value, char* bytes);

OpenDDS_Dcps_Export
void binary128_to_longdouble(const char* bytes, ACE_CDR::LongDouble& value);

/// The CDR bytes of a float128 in host byte order (binary128, except with IBM double-double),
/// which keep precision ACE_CDR::LongDouble may lack
struct Binary128 {
  char bytes[float128_cdr_size];
};

inline Binary128 to_binary128(const ACE_CDR::LongDouble& value)
{
  Binary128 result;
  longdouble_to_binary128(value, result.bytes);
  return result;
}

inline ACE_CDR::LongDouble to_longdouble(const Binary128& value)
{
  ACE_CDR::LongDouble result = ACE_CDR_LONG_DOUBLE_INITIALIZER;
  binary128_to_longdouble(value.bytes, result);
  return result;
}

inline bool operator==(const Binary128& a, const Binary128& b)
{
  return std::memcmp(a.bytes, b.bytes, float128_cdr_size) == 0;
}

/**
 * Represents the serialization rules. Used to construct a
 * Serializer and to pass to functions that are used without
 * a Serializer like serialized_size() and max_serialized_size()
 */
class OpenDDS_Dcps_Export Encoding {
public:
  /**
   * Kinds are the overall algorithm for serialization.
   * A Kind value along with other details like alignment and endianness
   * comprise an Encoding.
   */
  enum Kind {
    /**
     * Extensible CDR version 1 from XTypes.
     * This represents standard non-XTypes CDR if the type is final.
     */
    KIND_XCDR1,
    /**
     * Extensible CDR version 2 from XTypes.
     */
    KIND_XCDR2,
    /**
     * This is the classic encoding of OpenDDS used when there is no RTPS
     * transport being used. It has no padding bytes and no XCDR behavior.
     */
    KIND_UNALIGNED_CDR
  };

  enum Alignment {
    ALIGN_NONE = 0, ///< No Alignment Needed
    ALIGN_CDR = 8, ///< Align for CDR and XCDR1
    ALIGN_XCDR2 = 4, ///< Align for XCDR2
    ALIGN_MAX = ALIGN_CDR ///< Maximum alignment that could be used
  };

  /**
   * XCDR version derived from the Encoding kind.
   */
  enum XcdrVersion {
    XCDR_VERSION_NONE,
    XCDR_VERSION_1,
    XCDR_VERSION_2
  };

  /// Encoding with KIND_XCDR1 and ENDIAN_NATIVE
  Encoding();

  explicit Encoding(Kind kind, Endianness endianness = ENDIAN_NATIVE);

  Encoding(Kind kind, bool swap_bytes);

  Kind kind() const;
  void kind(Kind value);

  Endianness endianness() const;
  void endianness(Endianness value);

  Alignment alignment() const;
  void alignment(Alignment value);

  ///@{
  /**
   * Should the padding bytes being inserted into the stream be zero
   * initialized?
   */
  bool zero_init_padding() const;
  void zero_init_padding(bool value);
  ///@}

  ///@{
  /**
   * Should the XCDR2 sequence DHEADER be skipped?
   * This is not spec compliant -- used for compatibility with earlier
   * OpenDDS versions that had a bug.
   * Only used for XTypes::TypeObject and related structs.
   */
  bool skip_sequence_dheader() const;
  void skip_sequence_dheader(bool value);
  ///@}

  /// Return the maximum alignment dictated by the alignment policy.
  size_t max_align() const;

  /// Align "value" to "by" and according to the stream's alignment.
  void align(size_t& value, size_t by = (std::numeric_limits<size_t>::max)()) const;

  XcdrVersion xcdr_version() const;
  void xcdr_version(XcdrVersion value);

  ///@{
  /**
   * Returns true if the encoding kind is excepted to have a header for RTPS
   * serialized data payloads.
   */
  static bool is_encapsulated(Kind kind);
  bool is_encapsulated() const;
  ///@}

  String to_string() const;
  static String kind_to_string(Kind value);

private:
  Kind kind_;
  Endianness endianness_;
  Alignment alignment_;
  bool zero_init_padding_;
  bool skip_sequence_dheader_;
  XcdrVersion xcdr_version_;
};

/**
 * Convenience function for the serialized_size of a single value with no
 * alignment needed.
 */
template <typename T>
size_t serialized_size(const Encoding& encoding, const T& value)
{
  size_t size = 0;
  serialized_size(encoding, size, value);
  return size;
}

/**
 * This helper class can be used to construct ACE message blocks from
 * IDL sequences of octet (or compatible substitutes) and be used with
 * the Serializer to serialize/deserialize directly into the byte
 * buffer.  The sequence must have its length set before constructing
 * this object.  T should provide a length() method which is the size
 * of the buffer and get_buffer() which returns a pointer to the
 * underlying byte sequence.
 */
template <typename T>
class MessageBlockHelper {
public:
  /**
   * This constructor receives an already populated OctetSeq so the write pointer is advanced
   */
  explicit MessageBlockHelper(const T& seq)
    : db_(seq.length(), ACE_Message_Block::MB_DATA,
          reinterpret_cast<const char*>(seq.get_buffer()),
          0 /*alloc*/, 0 /*lock*/, ACE_Message_Block::DONT_DELETE, 0 /*db_alloc*/)
    , mb_(&db_, ACE_Message_Block::DONT_DELETE, 0 /*mb_alloc*/)
  {
    mb_.wr_ptr(mb_.space());
  }

  explicit MessageBlockHelper(T& seq)
    : db_(seq.length(), ACE_Message_Block::MB_DATA,
          reinterpret_cast<const char*>(seq.get_buffer()),
          0 /*alloc*/, 0 /*lock*/, ACE_Message_Block::DONT_DELETE, 0 /*db_alloc*/)
    , mb_(&db_, ACE_Message_Block::DONT_DELETE, 0 /*mb_alloc*/)
  {}

  operator ACE_Message_Block*() { return &mb_; }

private:
  ACE_Data_Block db_;
  ACE_Message_Block mb_;
};

/**
 * @class Serializer
 *
 * @brief Class to serialize and deserialize data for DDS.
 *
 * This class provides a mechanism to insert and extract data to and
 * from an ACE_Message_Block chain that represents the data which
 * can be transported on the wire to other DDS service participants.
 */
class OpenDDS_Dcps_Export Serializer {
public:
  /// Flags and reserved ids used in parameter list ids.
  ///@{
  static const ACE_CDR::UShort pid_extended = 0x3f01;
  /**
   * Note that this is different than OpenDDS::RTPS::PID_SENTINEL(0x0001). See
   * XTypes 1.3 Table 34 for details.
   */
  static const ACE_CDR::UShort pid_list_end = 0x3f02;
  static const ACE_CDR::UShort pid_impl_extension = 0x8000;
  static const ACE_CDR::UShort pid_must_understand = 0x4000;
  ///@}

  // XCDR1 extended member header must understand flag
  static const ACE_CDR::ULong xcdr1_emheader_must_understand = 1U << 30U;

  // XCDR2 EMHEADER must understand flag
  static const ACE_CDR::ULong xcdr2_emheader_must_understand = 1U << 31U;

  /// Maximum value for member id.
  static const ACE_CDR::ULong MEMBER_ID_MAX = 0x0FFFFFFF;
  static const ACE_CDR::ULong MEMBER_ID_MASK = MEMBER_ID_MAX;

  /**
   * Constructor with a message block chain.  This installs the
   * message block chain and sets the current block to the first in
   * the chain.  Memory management is the responsibility of the owner
   * of this object, and is not performed internally.  Ownership of
   * the message block chain is retained by the owner of this object
   * and the lifetime of the chain must be longer than the use of
   * this object.
   *
   * This constructor is meant for using a specific predefined encoding scheme.
   */
  Serializer(ACE_Message_Block* chain, const Encoding& encoding);

  /**
   * More convenient version of the constructor above if you don't need to
   * reuse the Encoding object.
   */
  Serializer(ACE_Message_Block* chain, Encoding::Kind kind,
    Endianness endianness = ENDIAN_NATIVE);

  /**
   * Equivalent to: Serializer(chain, kind, swap_bytes ? ENDIAN_NONNATIVE : ENDIAN_NATIVE)
   */
  Serializer(ACE_Message_Block* chain, Encoding::Kind kind, bool swap_bytes);

  virtual ~Serializer();

  const Encoding& encoding() const;
  void encoding(const Encoding& value);

  void swap_bytes(bool do_swap);
  bool swap_bytes() const;

  Endianness endianness() const;
  void endianness(Endianness value);

  Encoding::Alignment alignment() const;
  void alignment(Encoding::Alignment value);

  /// Reset alignment as if a new instance were created
  void reset_alignment();

  bool good_bit() const;

  /// Number of bytes left to read in message block chain
  size_t length() const;

  /**
   * Verify that an array-like value fits in the remaining input before its
   * destination container is allocated.  This accounts for the alignment of
   * the first element and rejects size_t multiplication overflow.
   */
  bool check_size(size_t count, size_t element_size, size_t element_alignment = 1);

  /**
   * Narrow the active read region to @a size bytes starting at the current
   * position.  Unlike ScopedReadLimit this is not restored automatically: the
   * limit stays in effect until it is widened by a later rdstate() restore or
   * the Serializer is re-initialized.  Callers that narrow the limit for a
   * self-contained read and then continue reading the enclosing object are
   * responsible for saving and restoring rdstate() themselves.
   */
  bool set_read_limit(size_t size);

  typedef ACE_CDR::Char* (*StrAllocate)(ACE_CDR::ULong);
  typedef void (*StrFree)(ACE_CDR::Char*);
  typedef ACE_CDR::WChar* (*WStrAllocate)(ACE_CDR::ULong);
  typedef void (*WStrFree)(ACE_CDR::WChar*);

  size_t read_string(ACE_CDR::Char*& dest,
                     StrAllocate str_alloc = 0,
                     StrFree str_free = 0);

  void free_string(ACE_CDR::Char* str,
                   StrFree str_free = 0);

  size_t read_string(ACE_CDR::WChar*& dest,
                     WStrAllocate str_alloc = 0,
                     WStrFree str_free = 0);

  void free_string(ACE_CDR::WChar* str,
                   WStrFree str_free = 0);

  /// Skip the logical rd_ptr() over a given number of bytes = n * size.
  /// If alignment is enabled, skips any padding to align to 'size' before
  /// skipping the n * size bytes.
  /// This is used by the RTPS protocol to allow reading messages from
  /// future versions of the spec which may have additional optional fields.
  bool skip(size_t n, int size = 1);

  /// Return a duplicated Message Block (chain) which starts at the current
  /// read position (rpos) and extends for n bytes.
  /// This can be used to treat a subset of the original message as if it
  /// was itself a full message, for example the SerializedPayload or the
  /// Parameter value inside a ParameterList.
  /// The returned object should be release()'d (use Message_Block_Ptr)
  ACE_Message_Block* trim(size_t n) const;

  const char* pos_rd() const { return current_ ? current_->rd_ptr() : 0; }
  const char* pos_wr() const { return current_ ? current_->wr_ptr() : 0; }

  /// Examine the logical reading position of the stream.
  size_t rpos() const { return rpos_; }

  /// Examine the logical writing position of the stream.
  size_t wpos() const { return wpos_; }

  ACE_Message_Block* current() const
  {
    return current_;
  }

  /**
   * Read basic IDL types arrays
   * The buffer @a x must be large enough to contain @a length
   * elements.
   * Return @c false on failure and @c true on success.
   */
  ///@{
  bool read_boolean_array(ACE_CDR::Boolean* x, ACE_CDR::ULong length);
  bool read_char_array(ACE_CDR::Char* x, ACE_CDR::ULong length);
  bool read_wchar_array(ACE_CDR::WChar* x, ACE_CDR::ULong length);
  bool read_octet_array(ACE_CDR::Octet* x, ACE_CDR::ULong length);
#if OPENDDS_HAS_EXPLICIT_INTS
  bool read_int8_array(ACE_CDR::Int8* x, ACE_CDR::ULong length);
  bool read_uint8_array(ACE_CDR::UInt8* x, ACE_CDR::ULong length);
#endif
  bool read_short_array(ACE_CDR::Short* x, ACE_CDR::ULong length);
  bool read_ushort_array(ACE_CDR::UShort* x, ACE_CDR::ULong length);
  bool read_long_array(ACE_CDR::Long* x, ACE_CDR::ULong length);
  bool read_ulong_array(ACE_CDR::ULong* x, ACE_CDR::ULong length);
  bool read_longlong_array(ACE_CDR::LongLong* x, ACE_CDR::ULong length);
  bool read_ulonglong_array(ACE_CDR::ULongLong* x, ACE_CDR::ULong length);
  bool read_float_array(ACE_CDR::Float* x, ACE_CDR::ULong length);
  bool read_double_array(ACE_CDR::Double* x, ACE_CDR::ULong length);
  bool read_longdouble_array(ACE_CDR::LongDouble* x, ACE_CDR::ULong length);
  ///@}

  /// Array write operations
  /// Note: the portion written starts at x and ends
  ///    at x + length.
  /// The length is *NOT* stored into the CDR stream.
  ///@{
  bool write_boolean_array(const ACE_CDR::Boolean* x, ACE_CDR::ULong length);
  bool write_char_array(const ACE_CDR::Char* x, ACE_CDR::ULong length);
  bool write_wchar_array(const ACE_CDR::WChar* x, ACE_CDR::ULong length);
  bool write_octet_array(const ACE_CDR::Octet* x, ACE_CDR::ULong length);
#if OPENDDS_HAS_EXPLICIT_INTS
  bool write_int8_array(const ACE_CDR::Int8* x, ACE_CDR::ULong length);
  bool write_uint8_array(const ACE_CDR::UInt8* x, ACE_CDR::ULong length);
#endif
  bool write_short_array(const ACE_CDR::Short* x, ACE_CDR::ULong length);
  bool write_ushort_array(const ACE_CDR::UShort* x, ACE_CDR::ULong length);
  bool write_long_array(const ACE_CDR::Long* x, ACE_CDR::ULong length);
  bool write_ulong_array(const ACE_CDR::ULong* x, ACE_CDR::ULong length);
  bool write_longlong_array(const ACE_CDR::LongLong* x, ACE_CDR::ULong length);
  bool write_ulonglong_array(const ACE_CDR::ULongLong* x, ACE_CDR::ULong length);
  bool write_float_array(const ACE_CDR::Float* x, ACE_CDR::ULong length);
  bool write_double_array(const ACE_CDR::Double* x, ACE_CDR::ULong length);
  bool write_longdouble_array(const ACE_CDR::LongDouble* x, ACE_CDR::ULong length);
  ///@}

  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_CDR::Char x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_CDR::Short x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_CDR::UShort x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_CDR::Long x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_CDR::ULong x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_CDR::LongLong x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_CDR::ULongLong x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_CDR::Float x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_CDR::Double x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_CDR::LongDouble x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, const Binary128& x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, const ACE_CDR::Char* x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, const ACE_CDR::WChar* x);

#ifdef NONNATIVE_LONGDOUBLE
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, long double x);
#endif

  // Using the ACE CDR Stream disambiguators.
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_OutputCDR::from_boolean x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_OutputCDR::from_char x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_OutputCDR::from_wchar x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_OutputCDR::from_octet x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_OutputCDR::from_string x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_OutputCDR::from_wstring x);
#if OPENDDS_HAS_EXPLICIT_INTS
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_OutputCDR::from_uint8 x);
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, ACE_OutputCDR::from_int8 x);
#endif

  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, const String& x);

  template <typename CharT>
  struct FromBoundedString {
    typedef std::basic_string<CharT, std::char_traits<CharT>,
                              OPENDDS_ALLOCATOR(CharT) > string_t;
    FromBoundedString(const string_t& str, ACE_CDR::ULong bound)
      : str_(str), bound_(bound) {}
    const string_t& str_;
    const ACE_CDR::ULong bound_;
  };

  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, FromBoundedString<char> x);

#ifdef DDS_HAS_WCHAR
  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, const WString& x);

  friend OpenDDS_Dcps_Export
  bool operator<<(Serializer& s, FromBoundedString<wchar_t> x);
#endif /* DDS_HAS_WCHAR */

  // Extraction operators.
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_CDR::Char& x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_CDR::Short& x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_CDR::UShort& x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_CDR::Long& x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_CDR::ULong& x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_CDR::LongLong& x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_CDR::ULongLong& x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_CDR::Float& x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_CDR::Double& x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_CDR::LongDouble& x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, Binary128& x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_CDR::Char*& x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_CDR::WChar*& x);

#ifdef NONNATIVE_LONGDOUBLE
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, long double& x);
#endif

  // Using the ACE CDR Stream disambiguators.
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_InputCDR::to_boolean x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_InputCDR::to_char x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_InputCDR::to_wchar x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_InputCDR::to_octet x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_InputCDR::to_string x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_InputCDR::to_wstring x);
#if OPENDDS_HAS_EXPLICIT_INTS
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_InputCDR::to_uint8 x);
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ACE_InputCDR::to_int8 x);
#endif

  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, String& x);

  template <typename CharT>
  struct ToBoundedString {
    typedef std::basic_string<CharT, std::char_traits<CharT>,
                              OPENDDS_ALLOCATOR(CharT) > string_t;
    ToBoundedString(string_t& str, ACE_CDR::ULong bound)
      : str_(str), bound_(bound) {}
    string_t& str_;
    const ACE_CDR::ULong bound_;
  };

  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ToBoundedString<char> x);

#ifdef DDS_HAS_WCHAR
  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, WString& x);

  friend OpenDDS_Dcps_Export
  bool operator>>(Serializer& s, ToBoundedString<wchar_t> x);
#endif /* DDS_HAS_WCHAR */

  /// Read from the chain into a destination buffer.
  // This method doesn't respect alignment, so use with care.
  // Any of the other public methods (which know the type) are preferred.
  void buffer_read(char* dest, size_t size, bool swap);

  /// Align for reading: moves current_->rd_ptr() past the alignment padding.
  /// Alignments of 2, 4, or 8 are supported by CDR and this implementation.
  bool align_r(size_t alignment);

  /// Align for writing: moves current_->wr_ptr() past the padding, possibly
  /// zero-filling the pad bytes (based on the alignment_ setting).
  /// Alignments of 2, 4, or 8 are supported by CDR and this implementation.
  bool align_w(size_t alignment);

  /**
   * Read a XCDR parameter ID used in XCDR parameter lists.
   *
   * Returns true if successful.
   */
  bool read_parameter_id(unsigned& id, size_t& size, bool& must_understand);

  /**
   * Write a XCDR parameter ID used in XCDR parameter lists.
   *
   * Returns true if successful.
   */
  bool write_parameter_id(const unsigned id, size_t size, bool must_understand = false);

  /// Where an XCDR1 parameter length was written, so it can be set later
  struct ParameterLength {
    ParameterLength() : count(0), start(0)
    {
      for (size_t i = 0; i < uint32_cdr_size; ++i) {
        bytes[i] = 0;
      }
    }
    char* bytes[uint32_cdr_size];
    unsigned char count;
    size_t start;
  };

  /**
   * Like write_parameter_id, but for XCDR1 size only has to be an upper bound
   * and write_parameter_length must be called after writing the value.
   */
  bool write_parameter_id(unsigned id, size_t size, bool must_understand,
    ParameterLength& length);

  /// Set an XCDR1 parameter length to the size of what was written since
  bool write_parameter_length(const ParameterLength& length);

  /**
   * Write the parameter ID that marks the end of XCDR1 parameter lists.
   *
   * Returns true if successful.
   */
  bool write_list_end_parameter_id();

  /// Read and validate the XCDR1 parameter-list sentinel.  XCDR2 parameter
  /// lists are delimited by a DHEADER, so this is a no-op for XCDR2.
  bool read_list_end_parameter_id();

  /**
   * Skip a delimiter used for XCDR2 delimited data.
   *
   * Returns true if successful
   */
  bool skip_delimiter();

  /**
   * Read a delimiter used for XCDR2 delimited data.
   *
   * Returns true if successful and size will be set to the size of the CDR
   * value excluding the delimiter.
   */
  bool read_delimiter(size_t& size);

  /**
   * Write a delimiter used for XCDR2 delimited data.
   *
   * Size is assumed to include the delimiter as serialized_size would return.
   * Returns true if successful.
   */
  bool write_delimiter(size_t size);

  enum ConstructionStatus {
    ConstructionSuccessful,
    ElementConstructionFailure,
    BoundConstructionFailure
  };

  ConstructionStatus get_construction_status() const;

  void set_construction_status(ConstructionStatus cs);

  struct OpenDDS_Dcps_Export ScopedAlignmentContext {
    explicit ScopedAlignmentContext(Serializer& ser, size_t min_read = 0);
    virtual ~ScopedAlignmentContext() { restore(ser_); }

    void restore(Serializer& ser) const;

    Serializer& ser_;
    const size_t max_align_;
    const size_t start_rpos_;
    const size_t rblock_;
    const size_t min_read_;
    const size_t start_wpos_;
    const size_t wblock_;
  };

  /**
   * Restrict reads to a nested region of the input stream.  The limit starts
   * at the current read position and is restored when this object is
   * destroyed.  Reads, skips, and alignment cannot cross the active limit.
   *
   * With @c skip_remainder, any bytes left in the region are consumed when the
   * object is destroyed (or by an explicit finish()), leaving the stream
   * positioned just past the region; this is how appendable/mutable trailing
   * data is tolerated.  With @c enabled false the object is an inert pass-
   * through, for call sites that only sometimes have a delimited region.
   * finish() applies the skip and restores the limit early, before the caller
   * reads whatever follows the region (such as a parameter-list sentinel).
   */
  class OpenDDS_Dcps_Export ScopedReadLimit {
  public:
    ScopedReadLimit(Serializer& ser, size_t size, bool enabled = true,
                    bool skip_remainder = false);

    /**
     * Read an XCDR2 delimiter (DHEADER) from @a ser and restrict subsequent
     * reads to the region it describes.  Equivalent to reading the delimiter
     * and then constructing with skip_remainder enabled: any bytes left in the
     * region when this object is destroyed are skipped, leaving the stream
     * positioned after the delimited object.  valid() is false if the delimiter
     * could not be read or its size exceeds the remaining input.
     */
    explicit ScopedReadLimit(Serializer& ser);

    ~ScopedReadLimit();

    bool valid() const { return valid_; }
    size_t remaining() const;
    bool skip_to_end();
    bool finish();

    /**
     * (Re)arm the limit to @a size bytes starting at the current position,
     * discarding any narrowing this object had already applied.  Intended for
     * "construct inert, then bound once the member size is known" flows: build
     * with enabled == false, read the parameter-id/length, then call reset().
     * Returns valid().
     */
    bool reset(size_t size);

  private:
    ScopedReadLimit(const ScopedReadLimit&);
    ScopedReadLimit& operator=(const ScopedReadLimit&);

    /// Bound reads to @a size bytes starting at the current position, or clear
    /// the stream's good bit if that does not fit in the remaining input.
    void install(size_t size);

    Serializer& ser_;
    const size_t previous_limit_;
    size_t end_;
    bool enabled_;
    const bool skip_remainder_;
    bool valid_;
    bool finished_;
  };

  /// Default for max_nesting_depth(), see DCPSMaxNestingDepth
  static const unsigned DEFAULT_MAX_NESTING_DEPTH = 256;

  /// Process-wide limit on nested reads, enforced by ScopedNesting
  static unsigned max_nesting_depth();
  static void max_nesting_depth(unsigned depth);

  /// Number of ScopedNesting objects currently active on this stream
  unsigned nesting_depth() const { return nesting_depth_; }

  /// Start counting from @a depth, for a stream that continues a nested read
  void nesting_depth(unsigned depth) { nesting_depth_ = depth; }

  /**
   * Count one level of a nested (possibly recursive) read.  If that exceeds
   * max_nesting_depth(), the stream's good bit is cleared and valid() is false.
   */
  class OpenDDS_Dcps_Export ScopedNesting {
  public:
    explicit ScopedNesting(Serializer& ser);
    ~ScopedNesting() { --ser_.nesting_depth_; }

    bool valid() const { return valid_; }

  private:
    ScopedNesting(const ScopedNesting&);
    ScopedNesting& operator=(const ScopedNesting&);

    Serializer& ser_;
    bool valid_;
  };

  template <typename T>
  bool peek_helper(ACE_Message_Block* const block, size_t bytes, T& t)
  {
    if (!block) {
      return false;
    }

    bool result = false;
    char* const rd_ptr = block->rd_ptr();
    const size_t length = block->length();
    if (!block->cont() || length == 0 || (bytes != 0 && bytes <= length)) {
      result = *this >> t;
    } else {
      result = peek_helper(block->cont(), bytes - length, t);
    }
    block->rd_ptr(rd_ptr);
    return result;
  }

  template <typename T>
  bool peek(T& t)
  {
    // save
    const size_t rpos = rpos_;
    const unsigned char align_rshift = align_rshift_;
    ACE_Message_Block* const current = current_;

    // read
    if (!peek_helper(current_, 0, t)) {
      return false;
    }

    // reset
    current_ = current;
    align_rshift_ = align_rshift;
    rpos_ = rpos;
    return true;
  }

  bool peek(ACE_CDR::ULong& t);

  // This is used by DynamicData and must have all reading-related members of
  // of Serializer for DynamicData to work correctly.
  struct RdState {
    explicit RdState(unsigned char shift = 0, size_t pos = 0,
                     size_t limit = (std::numeric_limits<size_t>::max)())
      : align_rshift(shift), rpos(pos), read_limit(limit) {}
    unsigned char align_rshift;
    size_t rpos;
    size_t read_limit;
  };

  RdState rdstate() const;
  void rdstate(const RdState& state);

private:
  ///@{
  /// Read an array of values from the chain.
  /// NOTE: This assumes that the buffer contains elements that are
  ///       properly aligned.  The buffer must have padding if the
  ///       elements are not naturally aligned; or this routine should
  ///       not be used.
  void read_array(char* x, size_t size, ACE_CDR::ULong length);
  void read_array(char* x, size_t size, ACE_CDR::ULong length, bool swap);
  ///@}

  /// Write to the chain from a source buffer.
  void buffer_write(const char* src, size_t size, bool swap);

  ///@{
  /// Write an array of values to the chain.
  /// NOTE: This assumes that there is _no_ padding between the array
  ///       elements.  If this is not the case, do not use this
  ///       method.  If padding exists in the array, it will be
  ///       written when _not_ swapping, and will _not_ be written
  ///       when swapping, resulting in corrupted data.
  void write_array(const char* x, size_t size, ACE_CDR::ULong length);
  void write_array(const char* x, size_t size, ACE_CDR::ULong length, bool swap);
  ///@}

  bool write_parameter_id_i(unsigned id, size_t size, bool must_understand,
    ParameterLength* length);
  bool write_length_bytes(ACE_CDR::ULong value, unsigned char count,
    ParameterLength& length);

  /// Efficient straight copy for quad words and shorter.  This is
  /// an instance method to match the swapcpy semantics.
  void smemcpy(char* to, const char* from, size_t n);

  /// Efficient swapping copy for quad words and shorter.  This is an
  /// instance method to allow clearing the good_bit_ on error.
  void swapcpy(char* to, const char* from, size_t n);

  /// Implementation of the actual read from the chain.
  size_t doread(char* dest, size_t size, bool swap, size_t offset);

  /// Implementation of the actual write to the chain.
  size_t dowrite(const char* dest, size_t size, bool swap, size_t offset);

  /// Update alignment state when a cont() chain is followed during a read.
  void align_cont_r();

  /// Update alignment state when a cont() chain is followed during a write.
  void align_cont_w();

  static unsigned char offset(char* index, size_t start, size_t align);

  /// Currently active message block in chain.
  ACE_Message_Block* current_;

  /// Encoding Settings
  Encoding encoding_;

  /// Indicates whether bytes will be swapped for this stream.
  bool swap_bytes_;

  /// Indicates the current state of the stream abstraction.
  bool good_bit_;

  /// The way to judge whether tryconstruct trim is able to be properly done
  ConstructionStatus construction_status_;

  /**
   * Number of bytes off of max alignment that the current_ block's rd_ptr()
   * started at.
   */
  unsigned char align_rshift_;

  /**
   * Number of bytes off of max alignment that the current_ block's wr_ptr()
   * started at.
   */
  unsigned char align_wshift_;

  /// Logical reading position of the stream.
  size_t rpos_;

  /// Absolute logical position beyond which reads are not permitted.
  size_t read_limit_;

  /// Logical writing position of the stream.
  size_t wpos_;

  /// Current depth of nested reads, see ScopedNesting.
  unsigned nesting_depth_;

  static unsigned max_nesting_depth_;

  /// Buffer that is copied for zero padding
  static const char ALIGN_PAD[Encoding::ALIGN_MAX];
};

template<typename Type>
struct KeyOnly {
  explicit KeyOnly(Type& a_value)
    : value(a_value)
  {
  }

  operator Type&() const
  {
    return value;
  }

  Type& value;
};

template<typename Type>
struct NestedKeyOnly {
  explicit NestedKeyOnly(Type& a_value)
    : value(a_value)
  {
  }

  operator Type&() const
  {
    return value;
  }

  Type& value;
};

namespace IDL {
  // Although similar to C++11 reference_wrapper, this template has the
  // additional Tag parameter to allow the IDL compiler to generate distinct
  // overloads for sequence/array/map typedefs that map to the same C++ types.
  template <typename T, typename /*Tag*/>
  struct DistinctType {
    typedef T value_type;
    T* val_;
    DistinctType(T& val) : val_(&val) {}
    operator T&() const { return *val_; }
    T& get() const { return *val_; }
  };
}

template<typename Type>
void set_default(Type&)
{
  OPENDDS_ASSERT(false);
}

template<typename Type, typename Tag>
void set_default(IDL::DistinctType<Type, Tag>)
{
  OPENDDS_ASSERT(false);
}

// predefined type methods
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size, const ACE_CDR::Short& value,
  size_t count = 1);
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size, const ACE_CDR::UShort& value,
  size_t count = 1);
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size, const ACE_CDR::Long& value,
  size_t count = 1);
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size, const ACE_CDR::ULong& value,
  size_t count = 1);
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size, const ACE_CDR::LongLong& value,
  size_t count = 1);
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size, const ACE_CDR::ULongLong& value,
  size_t count = 1);
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size, const ACE_CDR::Float& value,
  size_t count = 1);
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size, const ACE_CDR::Double& value,
  size_t count = 1);
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size, const ACE_CDR::LongDouble& value,
  size_t count = 1);
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size, const Binary128& value,
  size_t count = 1);

// predefined type method disambiguators.
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size,
  const ACE_OutputCDR::from_boolean value, size_t count = 1);
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size,
  const ACE_OutputCDR::from_char value, size_t count = 1);
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size,
  const ACE_OutputCDR::from_wchar value, size_t count = 1);
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size,
  const ACE_OutputCDR::from_octet value, size_t count = 1);
#if OPENDDS_HAS_EXPLICIT_INTS
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size,
  const ACE_OutputCDR::from_uint8 value, size_t count = 1);
OpenDDS_Dcps_Export
bool primitive_serialized_size(
  const Encoding& encoding, size_t& size,
  const ACE_OutputCDR::from_int8 value, size_t count = 1);
#endif

// predefined type method explicit disambiguators.
OpenDDS_Dcps_Export
void primitive_serialized_size_boolean(const Encoding& encoding, size_t& size,
  size_t count = 1);
OpenDDS_Dcps_Export
void primitive_serialized_size_char(const Encoding& encoding, size_t& size,
  size_t count = 1);
OpenDDS_Dcps_Export
void primitive_serialized_size_wchar(const Encoding& encoding, size_t& size,
  size_t count = 1);
OpenDDS_Dcps_Export
void primitive_serialized_size_octet(const Encoding& encoding, size_t& size,
  size_t count = 1);
OpenDDS_Dcps_Export
void primitive_serialized_size_ulong(const Encoding& encoding, size_t& size,
  size_t count = 1);
#if OPENDDS_HAS_EXPLICIT_INTS
OpenDDS_Dcps_Export
void primitive_serialized_size_uint8(const Encoding& encoding, size_t& size,
  size_t count = 1);
OpenDDS_Dcps_Export
void primitive_serialized_size_int8(const Encoding& encoding, size_t& size,
  size_t count = 1);
#endif

/// Add delimiter to the size of a serialized size if the encoding has them.
OpenDDS_Dcps_Export
void serialized_size_delimiter(const Encoding& encoding, size_t& size);

OpenDDS_Dcps_Export
void serialized_size_parameter_id(
  const Encoding& encoding, size_t& size, size_t& running_size,
  unsigned id, bool& previous_header_extended);

OpenDDS_Dcps_Export
void serialized_size_list_end_parameter_id(
  const Encoding& encoding, size_t& size, size_t& running_size,
  bool previous_header_extended);

/// An XCDR1 optional member of a final or appendable type: its header, then
/// value_size bytes measured from after the header (0 if absent)
OpenDDS_Dcps_Export
void serialized_size_xcdr1_optional_member(
  const Encoding& encoding, size_t& size, unsigned id, size_t value_size);

} // namespace DCPS
} // namespace OpenDDS

OPENDDS_END_VERSIONED_NAMESPACE_DECL

#ifdef __ACE_INLINE__
#  include "Serializer.inl"
#endif

#endif /* OPENDDS_DCPS_SERIALIZER_H */
