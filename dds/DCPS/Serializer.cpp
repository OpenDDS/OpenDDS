/*
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#include <DCPS/DdsDcps_pch.h> // Only the _pch include should start with DCPS/

#include "Serializer.h"

#if !defined (__ACE_INLINE__)
# include "Serializer.inl"
#endif /* !__ACE_INLINE__ */

#include "SafetyProfileStreams.h"
#include "debug.h"

#ifndef OPENDDS_UTIL_BUILD
#  include <tao/String_Alloc.h>
#endif

#include <ace/OS_NS_string.h>
#include <ace/OS_Memory.h>
#include <ace/Log_Msg.h>

#include <cstdlib>
#include <cstring>
#include <limits>

OPENDDS_BEGIN_VERSIONED_NAMESPACE_DECL

namespace OpenDDS {
namespace DCPS {

#ifdef OPENDDS_UTIL_BUILD
namespace {

ACE_CDR::Char* string_alloc(ACE_CDR::ULong size)
{
  return static_cast<ACE_CDR::Char*>(std::malloc(size + 1));
}

void string_free(ACE_CDR::Char* ptr)
{
  std::free(ptr);
}

ACE_CDR::WChar* wstring_alloc(ACE_CDR::ULong size)
{
  return static_cast<ACE_CDR::WChar*>(std::malloc(sizeof(ACE_CDR::WChar) * (size + 1)));
}

void wstring_free(ACE_CDR::WChar* ptr)
{
  std::free(ptr);
}

}
#endif

#ifdef OPENDDS_X87_LONG_DOUBLE
namespace {

const ACE_UINT64 low48 = (ACE_UINT64_LITERAL(1) << 48) - 1;
const ACE_UINT64 x87_integer_bit = ACE_UINT64_LITERAL(1) << 63;
const ACE_UINT64 x87_quiet_bit = ACE_UINT64_LITERAL(1) << 62;

// x87 extended precision and binary128 share the sign, exponent, and bias;
// x87 has an explicit integer bit, set for normal numbers, infinity, and NaN.
void x87_to_binary128(const ACE_CDR::LongDouble& value, char* bytes)
{
  const unsigned char* const src = reinterpret_cast<const unsigned char*>(&value);
  ACE_UINT64 sig;
  std::memcpy(&sig, src, 8);
  const ACE_UINT64 sign = src[9] >> 7;
  ACE_UINT64 exp = src[8] | ((src[9] & 0x7f) << 8);
  if (exp == 0 && (sig & x87_integer_bit)) {
    exp = 1; // Pseudo-denormal, same value as with the minimum normal exponent
  } else if (exp != 0 && !(sig & x87_integer_bit)) {
    // Unnormal, pseudo-infinity, or pseudo-NaN: x87 treats these as invalid
    exp = 0x7fff;
    sig = x87_quiet_bit;
  }
  // Little-endian binary128: 64 low fraction bits, then sign, exponent, and 48 high fraction bits
  const ACE_UINT64 frac = sig & ~x87_integer_bit;
  const ACE_UINT64 lo = frac << 49;
  const ACE_UINT64 hi = (sign << 63) | (exp << 48) | (frac >> 15);
  std::memcpy(bytes, &lo, 8);
  std::memcpy(bytes + 8, &hi, 8);
}

void binary128_to_x87(const char* bytes, ACE_CDR::LongDouble& value)
{
  ACE_UINT64 lo, hi;
  std::memcpy(&lo, bytes, 8);
  std::memcpy(&hi, bytes + 8, 8);
  const unsigned int sign = static_cast<unsigned int>(hi >> 63);
  unsigned int exp = static_cast<unsigned int>(hi >> 48) & 0x7fff;
  // The top 63 of the 112 fraction bits, and the 49 below them
  ACE_UINT64 sig = ((hi & low48) << 15) | (lo >> 49);
  const ACE_UINT64 rest = lo & ((ACE_UINT64_LITERAL(1) << 49) - 1);
  const ACE_UINT64 half = ACE_UINT64_LITERAL(1) << 48;

  if (exp == 0x7fff) {
    // Inf/NaN: truncate the payload and quiet any NaN
    if (sig || rest) {
      sig |= x87_quiet_bit;
    }
    sig |= x87_integer_bit;
  } else {
    // Round to x87's 63 fraction bits, ties to even
    if (rest > half || (rest == half && (sig & 1))) {
      ++sig;
    }
    if (sig == x87_integer_bit) {
      ++exp; // Rounding carried into the exponent
    } else if (exp != 0) {
      sig |= x87_integer_bit;
    }
  }

  unsigned char* const dst = reinterpret_cast<unsigned char*>(&value);
  std::memset(dst, 0, sizeof value);
  std::memcpy(dst, &sig, 8);
  dst[8] = static_cast<unsigned char>(exp & 0xff);
  dst[9] = static_cast<unsigned char>((sign << 7) | ((exp >> 8) & 0x7f));
}

}
#endif

void longdouble_to_binary128(const ACE_CDR::LongDouble& value, char* bytes)
{
#ifdef OPENDDS_X87_LONG_DOUBLE
  x87_to_binary128(value, bytes);
#else
  std::memcpy(bytes, &value, float128_cdr_size);
#endif
}

void binary128_to_longdouble(const char* bytes, ACE_CDR::LongDouble& value)
{
#ifdef OPENDDS_X87_LONG_DOUBLE
  binary128_to_x87(bytes, value);
#else
  std::memcpy(&value, bytes, float128_cdr_size);
#endif
}

String endianness_to_string(Endianness endianness)
{
  switch (endianness) {
  case ENDIAN_BIG:
    return "big-endian ("
#ifdef ACE_LITTLE_ENDIAN
      "non-"
#endif
      "native)";
  case ENDIAN_LITTLE:
    return "little-endian ("
#ifndef ACE_LITTLE_ENDIAN
      "non-"
#endif
      "native)";
  default:
    return "invalid endianness";
  }
}

Encoding::Encoding()
  : endianness_(ENDIAN_NATIVE)
  , skip_sequence_dheader_(false)
{
  kind(KIND_XCDR1);
}

Encoding::Encoding(Kind k, Endianness endianness)
  : endianness_(endianness)
  , skip_sequence_dheader_(false)
{
  kind(k);
}

Encoding::Encoding(Kind k, bool swap_bytes)
  : endianness_(swap_bytes ? ENDIAN_NONNATIVE : ENDIAN_NATIVE)
  , skip_sequence_dheader_(false)
{
  kind(k);
}

String Encoding::kind_to_string(Kind value)
{
  switch (value) {
  case KIND_XCDR1:
    return "CDR/XCDR1";
  case KIND_XCDR2:
    return "XCDR2";
  case KIND_UNALIGNED_CDR:
    return "Unaligned CDR";
  default:
    return "Unknown: 0x" + to_dds_string(static_cast<unsigned>(value), true);
  }
}

String Encoding::to_string() const
{
  String rv = Encoding::kind_to_string(kind_) + ", " +
    endianness_to_string(endianness_);
  if (!zero_init_padding_) {
    rv += ", non-initialized padding";
  }
  return rv;
}

const char Serializer::ALIGN_PAD[] = {0};

Serializer::Serializer(ACE_Message_Block* chain, const Encoding& enc)
  : current_(chain)
  , good_bit_(true)
  , construction_status_(ConstructionSuccessful)
  , align_rshift_(0)
  , align_wshift_(0)
  , rpos_(0)
  , read_limit_((std::numeric_limits<size_t>::max)())
  , wpos_(0)
  , nesting_depth_(0)
{
  encoding(enc);
  reset_alignment();
}

Serializer::Serializer(ACE_Message_Block* chain, Encoding::Kind kind,
  Endianness endianness)
  : current_(chain)
  , good_bit_(true)
  , construction_status_(ConstructionSuccessful)
  , align_rshift_(0)
  , align_wshift_(0)
  , rpos_(0)
  , read_limit_((std::numeric_limits<size_t>::max)())
  , wpos_(0)
  , nesting_depth_(0)
{
  encoding(Encoding(kind, endianness));
  reset_alignment();
}

Serializer::Serializer(ACE_Message_Block* chain,
  Encoding::Kind kind, bool swap_bytes)
  : current_(chain)
  , good_bit_(true)
  , construction_status_(ConstructionSuccessful)
  , align_rshift_(0)
  , align_wshift_(0)
  , rpos_(0)
  , read_limit_((std::numeric_limits<size_t>::max)())
  , wpos_(0)
  , nesting_depth_(0)
{
  encoding(Encoding(kind, swap_bytes));
  reset_alignment();
}

Serializer::~Serializer()
{
}

unsigned Serializer::max_nesting_depth_ = Serializer::DEFAULT_MAX_NESTING_DEPTH;

unsigned Serializer::max_nesting_depth()
{
  return max_nesting_depth_;
}

void Serializer::max_nesting_depth(unsigned depth)
{
  max_nesting_depth_ = depth;
}

Serializer::ScopedNesting::ScopedNesting(Serializer& ser)
  : ser_(ser)
  , valid_(++ser.nesting_depth_ <= max_nesting_depth_ && ser.good_bit_)
{
  if (!valid_ && ser.good_bit_) {
    ser.good_bit_ = false;
    if (DCPS_debug_level >= 1) {
      ACE_DEBUG((LM_DEBUG, "(%P|%t) Serializer::ScopedNesting: "
                 "input exceeds the maximum nesting depth of %u\n", max_nesting_depth_));
    }
  }
}

Serializer::ScopedReadLimit::ScopedReadLimit(Serializer& ser, size_t size,
                                             bool enabled, bool skip_remainder)
  : ser_(ser)
  , previous_limit_(ser.read_limit_)
  , end_(ser.rpos_)
  , enabled_(enabled)
  , skip_remainder_(skip_remainder)
  , valid_(false)
  , finished_(false)
{
  if (!enabled_) {
    valid_ = ser.good_bit_;
    return;
  }
  install(size);
}

Serializer::ScopedReadLimit::ScopedReadLimit(Serializer& ser)
  : ser_(ser)
  , previous_limit_(ser.read_limit_)
  , end_(ser.rpos_)
  , enabled_(true)
  , skip_remainder_(true)
  , valid_(false)
  , finished_(false)
{
  size_t size = 0;
  if (ser.read_delimiter(size)) {
    install(size);
  }
}

void Serializer::ScopedReadLimit::install(size_t size)
{
  const size_t max = (std::numeric_limits<size_t>::max)();
  if (ser_.good_bit_ && size <= ser_.length() && size <= max - ser_.rpos_) {
    end_ = ser_.rpos_ + size;
    ser_.read_limit_ = end_;
    valid_ = true;
  } else {
    ser_.good_bit_ = false;
  }
}

Serializer::ScopedReadLimit::~ScopedReadLimit()
{
  if (!finished_ && enabled_ && skip_remainder_ && valid_ && ser_.good_bit_) {
    skip_to_end();
  }
  ser_.read_limit_ = previous_limit_;
}

size_t Serializer::ScopedReadLimit::remaining() const
{
  return enabled_ && valid_ && ser_.rpos_ <= end_ ? end_ - ser_.rpos_ : 0;
}

bool Serializer::ScopedReadLimit::skip_to_end()
{
  return enabled_ && valid_ && ser_.good_bit_ && ser_.skip(remaining());
}

bool Serializer::ScopedReadLimit::finish()
{
  if (finished_) {
    return valid_ && ser_.good_bit_;
  }
  const bool result = valid_ && ser_.good_bit_ &&
    (!enabled_ || !skip_remainder_ || skip_to_end());
  ser_.read_limit_ = previous_limit_;
  finished_ = true;
  return result;
}

bool Serializer::ScopedReadLimit::reset(size_t size)
{
  if (finished_) {
    return false;
  }
  ser_.read_limit_ = previous_limit_;
  enabled_ = true;
  end_ = ser_.rpos_;
  valid_ = false;
  install(size);
  return valid_;
}

Serializer::ScopedAlignmentContext::ScopedAlignmentContext(Serializer& ser, size_t min_read)
  : ser_(ser)
  , max_align_(ser.encoding().max_align())
  , start_rpos_(ser.rpos())
  , rblock_((max_align_ && ser.current_) ? (reinterpret_cast<size_t>(ser.current_->rd_ptr()) - ser.align_rshift_) % max_align_ : 0)
  , min_read_(min_read)
  , start_wpos_(ser.wpos())
  , wblock_((max_align_ && ser.current_) ? (reinterpret_cast<size_t>(ser.current_->wr_ptr()) - ser.align_wshift_) % max_align_ : 0)
{
  ser_.reset_alignment();
}

void
Serializer::ScopedAlignmentContext::restore(Serializer& ser) const
{
  if (min_read_ != 0 && (ser.rpos() - start_rpos_) < min_read_) {
    ser.skip(min_read_ - (ser.rpos() - start_rpos_));
  }

  if (ser.current_ && max_align_) {
    ser.align_rshift_ = offset(ser.current_->rd_ptr(), ser.rpos() - start_rpos_ + rblock_, max_align_);
    ser.align_wshift_ = offset(ser.current_->wr_ptr(), ser.wpos() - start_wpos_ + wblock_, max_align_);
  }
}

bool
Serializer::peek(ACE_CDR::ULong& t)
{
  // save
  const size_t rpos = rpos_;
  const unsigned char align_rshift = align_rshift_;
  ACE_Message_Block* const current = current_;

  // read
  if (!peek_helper(current_, 2 * uint32_cdr_size, t)) {
    return false;
  }

  // reset
  current_ = current;
  align_rshift_ = align_rshift;
  rpos_ = rpos;
  return true;
}

void
Serializer::reset_alignment()
{
  const size_t align = encoding().max_align();
  if (current_ && align) {
    align_rshift_ = offset(current_->rd_ptr(), 0, align);
    align_wshift_ = offset(current_->wr_ptr(), 0, align);
  }
}

void
Serializer::smemcpy(char* to, const char* from, size_t n)
{
  OPENDDS_ASSERT(from);
  (void) ACE_OS::memcpy(to, from, n);
}

void
Serializer::swapcpy(char* to, const char* from, size_t n)
{
  // Unroll the loop...
  switch (n) {               // 2   4   8   16
  case 16:
    to[ 15] = from[ n - 16]; // x   x   x    0
    // fallthrough
  case 15:
    to[ 14] = from[ n - 15]; // x   x   x    1
    // fallthrough
  case 14:
    to[ 13] = from[ n - 14]; // x   x   x    2
    // fallthrough
  case 13:
    to[ 12] = from[ n - 13]; // x   x   x    3
    // fallthrough
  case 12:
    to[ 11] = from[ n - 12]; // x   x   x    4
    // fallthrough
  case 11:
    to[ 10] = from[ n - 11]; // x   x   x    5
    // fallthrough
  case 10:
    to[  9] = from[ n - 10]; // x   x   x    6
    // fallthrough
  case  9:
    to[  8] = from[ n -  9]; // x   x   x    7
    // fallthrough
  case  8:
    to[  7] = from[ n -  8]; // x   x   0    8
    // fallthrough
  case  7:
    to[  6] = from[ n -  7]; // x   x   1    9
    // fallthrough
  case  6:
    to[  5] = from[ n -  6]; // x   x   2   10
    // fallthrough
  case  5:
    to[  4] = from[ n -  5]; // x   x   3   11
    // fallthrough
  case  4:
    to[  3] = from[ n -  4]; // x   0   4   12
    // fallthrough
  case  3:
    to[  2] = from[ n -  3]; // x   1   5   13
    // fallthrough
  case  2:
    to[  1] = from[ n -  2]; // 0   2   6   14
    // fallthrough
  case  1:
    to[  0] = from[ n -  1]; // 1   3   7   15
    // fallthrough
  case  0:
    return;
  default:
    good_bit_ = false;
  }
}

size_t
Serializer::read_string(ACE_CDR::Char*& dest,
                        StrAllocate str_alloc,
                        StrFree str_free)
{
  if (str_alloc == 0) {
#ifdef OPENDDS_UTIL_BUILD
    str_alloc = string_alloc;
#else
    str_alloc = CORBA::string_alloc;
#endif
  }

  //
  // Ensure no bad values leave the routine.
  //
  free_string(dest, str_free);
  dest = 0;

  //
  // Extract the string length.
  //
  ACE_CDR::ULong length; // includes the null
  if (!(*this >> length)) {
    return 0;
  }

  if (length == 0) {
    // not legal CDR, but we need to accept it since other implementations may generate this
    dest = str_alloc(0);
    return 0;
  }

  //
  // NOTE: Maintain the ACE implementation where the length check is
  //       done here before the allocation even though it will be
  //       checked during the actual read as well.  Bound by length()
  //       (not total_length()) so an oversized length inside a
  //       read-limited region is rejected before allocating.
  //
  if (current_ && length <= this->length()) {

    dest = str_alloc(length - 1);

    if (dest == 0) {
      good_bit_ = false;

    } else {
      //
      // Extract the string.
      //
      read_char_array(dest, length);

      if (good_bit_ && dest[length - 1]) {
        // If the last byte was not a 0 it's not a valid CDR string
        good_bit_ = false;
      }
    }

    if (!good_bit_) {
      free_string(dest, str_free);
      dest = 0;
    }

  } else {
    good_bit_ = false;
  }

  return length - 1;
}

void
Serializer::free_string(ACE_CDR::Char* str,
                        StrFree str_free)
{
  if (str_free == 0) {
#ifdef OPENDDS_UTIL_BUILD
    str_free = string_free;
#else
    str_free = CORBA::string_free;
#endif
  }
  str_free(str);
}

size_t
Serializer::read_string(ACE_CDR::WChar*& dest,
                        WStrAllocate str_alloc,
                        WStrFree str_free)
{
  if (str_alloc == 0) {
#ifdef OPENDDS_UTIL_BUILD
    str_alloc = wstring_alloc;
#else
    str_alloc = CORBA::wstring_alloc;
#endif
  }

  //
  // Ensure no bad values leave the routine.
  //
  free_string(dest, str_free);
  dest = 0;

  //
  // Extract the string size.
  //
  ACE_CDR::ULong bytecount;
  if (!(*this >> bytecount)) {
    return 0;
  }

  //
  // NOTE: Maintain the ACE implementation where the length check is
  //       done here before the allocation even though it will be
  //       checked during the actual read as well.
  //
  ACE_CDR::ULong length = 0;
  if (current_ && bytecount <= this->length()) {
    if (bytecount % char16_cdr_size) {
      good_bit_ = false;
      return 0;
    }
    length = bytecount / char16_cdr_size;
    dest = str_alloc(length);

    if (dest == 0) {
      good_bit_ = false;
      return 0;
    }

#if ACE_SIZEOF_WCHAR == 2
    read_array(reinterpret_cast<char*>(dest), char16_cdr_size, length, swap_bytes());
#else
    for (size_t i = 0; i < length && good_bit_; ++i) {
      ACE_UINT16 as_utf16;
      buffer_read(reinterpret_cast<char*>(&as_utf16), char16_cdr_size, swap_bytes());
      if (good_bit_) {
        dest[i] = as_utf16;
      }
    }
#endif

    if (good_bit_) {
      //
      // Null terminate the string.
      //
      dest[length] = L'\0';
    } else {
      free_string(dest, str_free);
      dest = 0;
      length = 0;
    }

  } else {
    good_bit_ = false;
  }

  return length;
}

void
Serializer::free_string(ACE_CDR::WChar* str,
                        WStrFree str_free)
{
  if (str_free == 0) {
#ifdef OPENDDS_UTIL_BUILD
    str_free = wstring_free;
#else
    str_free = CORBA::wstring_free;
#endif
  }
  str_free(str);
}

ACE_Message_Block* Serializer::trim(size_t n) const
{
  if (!good_bit() || !current_ || n > length()) {
    return 0;
  }
  Message_Block_Ptr dup(current_->duplicate());
  ACE_Message_Block* i = dup.get();
  for (size_t remain = n; i && remain; i = i->cont()) {
    if (i->length() >= remain) {
      i->wr_ptr(i->rd_ptr() + remain);
      ACE_Message_Block::release(i->cont());
      i->cont(0);
      break;
    }
    remain -= i->length();
  }
  return dup.release();
}

bool Serializer::read_parameter_id(unsigned& id, size_t& size, bool& must_understand)
{
  id = 0;
  size = 0;
  must_understand = false;
  const Encoding::XcdrVersion xcdr = encoding().xcdr_version();
  if (xcdr == Encoding::XCDR_VERSION_1) {
    // Get the "short" id and size
    if (!align_r(xcdr1_pid_alignment)) {
      return false;
    }
    ACE_CDR::UShort pid;
    if (!(*this >> pid)) {
      return false;
    }
    const ACE_CDR::UShort short_id = pid & 0x3fff;
    ACE_CDR::UShort short_size;
    if (!(*this >> short_size)) {
      return false;
    }

    // If extended, get the "long" id and size
    if (short_id == pid_extended) {
      if (short_size < 8u) {
        good_bit_ = false;
        return false;
      }
      ACE_CDR::ULong emheader, long_size;
      if (!(*this >> emheader) || !(*this >> long_size)) {
        return false;
      }
      const unsigned short_size_left = short_size - 8u;
      if (short_size_left && !skip(short_size_left)) {
        return false;
      }
      id = emheader & MEMBER_ID_MASK;
      size = long_size;
      must_understand = emheader & xcdr1_emheader_must_understand;
    } else {
      id = short_id;
      size = short_size;
      must_understand = pid & pid_must_understand;
    }

    // The writer doesn't reset the origin after the list end
    if (id != pid_list_end) {
      reset_alignment();
    }
  } else if (xcdr == Encoding::XCDR_VERSION_2) {
    ACE_CDR::ULong emheader;
    if (!(*this >> emheader)) {
      return false;
    }

    must_understand = emheader & xcdr2_emheader_must_understand;

    // Get Size
    const unsigned short lc = (emheader >> 28) & 0x7;
    if (lc < 4) {
      size = size_t(1) << lc;
    } else {
      ACE_CDR::ULong next_int;
      if (lc == 4 ? !(*this >> next_int) : !peek(next_int)) {
        return false;
      }
      switch (lc) {
      case 4:
        size = next_int;
        break;
      case 5:
      case 6:
      case 7:
        {
          const size_t multiplier = lc == 5 ? 1u : lc == 6 ? 4u : 8u;
          const size_t next = next_int;
          const size_t max = (std::numeric_limits<size_t>::max)();
          if (next > (max - uint32_cdr_size) / multiplier) {
            good_bit_ = false;
            return false;
          }
          size = uint32_cdr_size + next * multiplier;
        }
        break;
      }
    }
    id = emheader & 0xfffffff;
  }

  return true;
}

bool Serializer::write_parameter_id(const unsigned id, const size_t size, const bool must_understand)
{
  return write_parameter_id_i(id, size, must_understand, 0);
}

bool Serializer::write_parameter_id(const unsigned id, const size_t size, const bool must_understand,
  ParameterLength& length)
{
  length.count = 0;
  return write_parameter_id_i(id, size, must_understand, &length);
}

bool Serializer::write_length_bytes(ACE_CDR::ULong value, unsigned char count,
  ParameterLength& length)
{
  // Write a byte at a time to record where each one is, even across blocks
  const bool big = encoding().endianness() == ENDIAN_BIG;
  const unsigned n = count;
  for (unsigned i = 0; i < n; ++i) {
    while (current_ && current_->space() == 0) {
      if (encoding().alignment()) {
        align_cont_w();
      } else {
        current_ = current_->cont();
      }
    }
    if (!current_) {
      good_bit_ = false;
      return false;
    }
    length.bytes[i] = current_->wr_ptr();
    const unsigned shift = 8 * (big ? n - 1 - i : i);
    const char byte = static_cast<char>((value >> shift) & 0xff);
    buffer_write(&byte, 1, false);
  }
  length.count = count;
  return good_bit_;
}

bool Serializer::write_parameter_length(const ParameterLength& length)
{
  if (!length.count) {
    return true;
  }
  const size_t size = wpos_ - length.start;
  if (size > (length.count == uint16_cdr_size ? 0xffffu : 0xffffffffu)) {
    good_bit_ = false;
    return false;
  }
  const bool big = encoding().endianness() == ENDIAN_BIG;
  const unsigned n = length.count;
  for (unsigned i = 0; i < n; ++i) {
    const unsigned shift = 8 * (big ? n - 1 - i : i);
    *length.bytes[i] = static_cast<char>((size >> shift) & 0xff);
  }
  return true;
}

bool Serializer::write_parameter_id_i(const unsigned id, const size_t size, const bool must_understand,
  ParameterLength* length)
{
  if (static_cast<ACE_CDR::ULong>(id) > MEMBER_ID_MAX) {
    return false;
  }

  const Encoding::XcdrVersion xcdr = encoding().xcdr_version();
  if (xcdr == Encoding::XCDR_VERSION_1) {
    if (!align_w(xcdr1_pid_alignment)) {
      return false;
    }

    // Determine if we need to use a short or long PID
    const bool long_pid = id >= (1 << 14) || size >= (1 << 16);

    // Write the short part of the PID.  PID_EXTENDED is always marked as must
    // understand so a reader that doesn't support extended PIDs rejects it.
    const ACE_CDR::UShort pid_id =
      (long_pid || must_understand ? pid_must_understand : 0) +
      (long_pid ? pid_extended : static_cast<ACE_CDR::UShort>(id));
    if (!(*this << pid_id)) {
      return false;
    }
    const ACE_CDR::UShort pid_size = long_pid ? 8 : ACE_CDR::UShort(size);
    if (length && !long_pid) {
      if (!write_length_bytes(pid_size, uint16_cdr_size, *length)) {
        return false;
      }
    } else if (!(*this << pid_size)) {
      return false;
    }

    // If PID is long, write the extended/long part.
    if (long_pid) {
      if (!(*this << static_cast<ACE_CDR::ULong>(id |
            (must_understand ? xcdr1_emheader_must_understand : 0)))) {
        return false;
      }
      if (length) {
        if (!write_length_bytes(static_cast<ACE_CDR::ULong>(size), uint32_cdr_size, *length)) {
          return false;
        }
      } else if (!(*this << static_cast<ACE_CDR::ULong>(size))) {
        return false;
      }
    }

    reset_alignment();
    if (length) {
      length->start = wpos_;
    }
  } else if (xcdr == Encoding::XCDR_VERSION_2) {
    // Compute Length Code, write EM Header and NEXTINT
    const ACE_CDR::ULong lc = (size == 1 ? 0 : size == 2 ? 1 : size == 4 ? 2 : size == 8 ? 3 : 4);
    const ACE_CDR::ULong emheader =
      (lc << 28) | id | (must_understand ? xcdr2_emheader_must_understand : 0);
    if (!(*this << emheader)) {
      return false;
    }
    if (lc == 4) {
      return *this << ACE_CDR::ULong(size);
    }
  }
  return true;
}

} // namespace DCPS
} // namespace OpenDDS

OPENDDS_END_VERSIONED_NAMESPACE_DECL
