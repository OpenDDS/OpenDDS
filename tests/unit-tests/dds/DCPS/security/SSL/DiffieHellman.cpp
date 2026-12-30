/*
 * Distributed under the OpenDDS License.
 * See: http://www.OpenDDS.org/license.html
 */

#include <dds/OpenDDSConfigWrapper.h>

#if OPENDDS_CONFIG_SECURITY

#include "gtest/gtest.h"
#include "dds/DCPS/security/OpenSSL_init.h"
#include "dds/DCPS/security/SSL/DiffieHellman.h"
#include <cstring>
#include <iostream>

using namespace OpenDDS::Security::SSL;
using OpenDDS::DCPS::move;

namespace {

class dds_DCPS_security_SSL_DiffieHellman : public ::testing::Test
{
public:
  dds_DCPS_security_SSL_DiffieHellman() :
    dh1(new DH_2048_MODP_256_PRIME),
    dh2(new DH_2048_MODP_256_PRIME),
    dh3(new ECDH_PRIME_256_V1_CEUM),
    dh4(new ECDH_PRIME_256_V1_CEUM)
  {

  }

  ~dds_DCPS_security_SSL_DiffieHellman()
  {

  }

  DiffieHellman dh1;
  DiffieHellman dh2;
  DiffieHellman dh3;
  DiffieHellman dh4;
};

}

TEST_F(dds_DCPS_security_SSL_DiffieHellman, DH_SharedSecret_GenerationAndComparison)
{
  DDS::OctetSeq dh1_pubkey;
  dh1.pub_key(dh1_pubkey);

  DDS::OctetSeq dh2_pubkey;
  dh2.pub_key(dh2_pubkey);

  ASSERT_EQ(0, dh1.gen_shared_secret(dh2_pubkey));
  ASSERT_EQ(0, dh2.gen_shared_secret(dh1_pubkey));

  bool was_successful = dh1.cmp_shared_secret(dh2);
  ASSERT_TRUE(was_successful);
}

TEST_F(dds_DCPS_security_SSL_DiffieHellman, EC_SharedSecret_GenerationAndComparison)
{
  DDS::OctetSeq dh3_pubkey;
  dh3.pub_key(dh3_pubkey);

  DDS::OctetSeq dh4_pubkey;
  dh4.pub_key(dh4_pubkey);

  ASSERT_EQ(0, dh3.gen_shared_secret(dh4_pubkey));
  ASSERT_EQ(0, dh4.gen_shared_secret(dh3_pubkey));

  bool was_successful = dh3.cmp_shared_secret(dh4);
  ASSERT_TRUE(was_successful);
}

namespace {
  DiffieHellman* factory(const char* bytes, CORBA::ULong len)
  {
    DDS::OctetSeq algo;
    algo.length(len);
    std::memcpy(algo.get_buffer(), bytes, len);
    return DiffieHellman::factory(algo);
  }
}

TEST(dds_DCPS_security_SSL_DiffieHellmanFactory, AcceptsNameWithOrWithoutNull)
{
  const char name[] = "ECDH+prime256v1-CEUM";
  const CORBA::ULong len = static_cast<CORBA::ULong>(sizeof name);

  DiffieHellman::unique_ptr with_null(factory(name, len));
  ASSERT_TRUE(with_null.get());
  EXPECT_STREQ(name, with_null->kagree_algo());

  DiffieHellman::unique_ptr without_null(factory(name, len - 1));
  ASSERT_TRUE(without_null.get());
  EXPECT_STREQ(name, without_null->kagree_algo());

  DiffieHellman::unique_ptr truncated(factory(name, len - 2));
  EXPECT_FALSE(truncated.get());

  const char extra_char[] = "ECDH+prime256v1-CEUMX";
  DiffieHellman::unique_ptr with_extra_char(factory(extra_char, len));
  EXPECT_FALSE(with_extra_char.get());

  const char extra_null[] = "ECDH+prime256v1-CEUM\0";
  DiffieHellman::unique_ptr with_extra_null(factory(extra_null, len + 1));
  EXPECT_FALSE(with_extra_null.get());
}

#endif
