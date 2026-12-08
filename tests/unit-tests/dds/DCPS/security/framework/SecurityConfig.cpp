#include <dds/OpenDDSConfigWrapper.h>

#if OPENDDS_CONFIG_SECURITY

#if defined (ACE_AS_STATIC_LIBS)
#include <dds/DCPS/security/BuiltInPlugins.h>
#include <dds/DCPS/security/BuiltInPluginLoader.h>
#include <ace/Dynamic_Service.h>
#endif
#include "dds/DCPS/security/framework/SecurityConfig.h"
#include "dds/DCPS/security/framework/SecurityRegistry.h"
#include <dds/DCPS/security/BuiltInSecurityPluginInst.h>
#include "dds/DCPS/Service_Participant.h"

#include <gtestWrapper.h>

using namespace OpenDDS::DCPS;
using namespace OpenDDS::Security;
using namespace testing;

namespace {

class MockPlugin : public BuiltInSecurityPluginInst {
public:
  AccessControl_var create_access_control()
  {
    return DDS::Security::AccessControl::_nil();
  }
};

class dds_DCPS_security_framework_SecurityConfig : public Test
{
public:
  static void SetUpTestCase()
  {
#if defined(ACE_AS_STATIC_LIBS)
    BuiltInPluginLoader *loader =
    ACE_Dynamic_Service<BuiltInPluginLoader>::instance(ACE_TEXT("OpenDDS_Security"));
    ASSERT_TRUE(loader);
    ASSERT_EQ(0, loader->init(0, 0));
#endif
    const RcHandle<ConfigStoreImpl> store = TheServiceParticipant->config_store();
    store->add_section("SECURITY", "test_config_1");
    store->add_section("SECURITY", "test_config_2");
    store->add_section("SECURITY", "test_config_empty");
    store->set("SECURITY_TEST_CONFIG_1_PROP1", "prop1_value");
    store->set("SECURITY_TEST_CONFIG_1_PROP2", "prop2_value");
    store->set("SECURITY_TEST_CONFIG_1_AUTH_CONFIG", "BuiltIn");
    store->set("SECURITY_TEST_CONFIG_1_ACCESS_CTRL_CONFIG", "BuiltIn");
    store->set("SECURITY_TEST_CONFIG_1_CRYPTO_CONFIG", "BuiltIn");
    store->set("SECURITY_TEST_CONFIG_1_UTILITY_CONFIG", "BuiltIn");
    store->set("SECURITY_TEST_CONFIG_2_PROP1", "A");
    store->set("SECURITY_TEST_CONFIG_2_PROP2", "B");
    store->set("SECURITY_TEST_CONFIG_2_PROPX", "C");
    if (!TheSecurityRegistry->get_plugin_inst("SecurityConfigMock", false)) {
      TheSecurityRegistry->register_plugin("SecurityConfigMock", make_rch<MockPlugin>());
    }
    store->add_section("SECURITY", "test_config_mock");
    store->set("SECURITY_TEST_CONFIG_MOCK_AUTH_CONFIG", "SecurityConfigMock");
    store->set("SECURITY_TEST_CONFIG_MOCK_UTILITY_CONFIG", "SecurityConfigMock");
    store->add_section("SECURITY", "test_config_crypto");
    store->set("SECURITY_TEST_CONFIG_CRYPTO_CRYPTO_CONFIG", "SecurityConfigMock");
    store->add_section("SECURITY", "test_config_nil");
    store->set("SECURITY_TEST_CONFIG_NIL_ACCESS_CTRL_CONFIG", "SecurityConfigMock");
    ASSERT_EQ(0, TheSecurityRegistry->load_security_configuration());
  }

  static void TearDownTestCase()
  {
    const RcHandle<ConfigStoreImpl> store = TheServiceParticipant->config_store();
    store->unset_section("SECURITY_TEST_CONFIG_1");
    store->unset_section("SECURITY_TEST_CONFIG_2");
    store->unset_section("SECURITY_TEST_CONFIG_EMPTY");
    store->unset_section("SECURITY_TEST_CONFIG_MOCK");
    store->unset_section("SECURITY_TEST_CONFIG_CRYPTO");
    store->unset_section("SECURITY_TEST_CONFIG_NIL");
    store->unset_section("SECURITY_TEST_RELOAD");
    store->unset_section("SECURITY_TEST_RELOAD_OTHER");
    store->unset_section("SECURITY_TEST_RELOADED");
    store->unset_section("SECURITY_TEST_RELOAD_AUTH");
    EXPECT_EQ(0, TheSecurityRegistry->load_security_configuration());
  }
};

}

TEST_F(dds_DCPS_security_framework_SecurityConfig, UnknownSecurityConfig)
{
        // Ask it for a configuration that it does not have
        SecurityConfig_rch config = TheSecurityRegistry->create_config("TestConfig");
        EXPECT_TRUE(config.is_nil());
}

TEST_F(dds_DCPS_security_framework_SecurityConfig, TestConfig1)
{
        SecurityConfig_rch config = TheSecurityRegistry->create_config("test_config_1");
        ASSERT_FALSE(config.is_nil());

        // Interface check
        EXPECT_TRUE(config->get_access_control());
        EXPECT_TRUE(config->get_authentication());
        EXPECT_TRUE(config->get_crypto_key_exchange());
        EXPECT_TRUE(config->get_crypto_key_factory());
        EXPECT_TRUE(config->get_crypto_transform());
        EXPECT_TRUE(config->get_utility());

        //Check the properties
        DDS::Security::PropertyQosPolicy property_data;
        config->get_properties(property_data);
        EXPECT_EQ(0U, property_data.binary_value.length());
        ASSERT_EQ(2U, property_data.value.length());

        EXPECT_STREQ("PROP1", property_data.value[0].name);
        EXPECT_STREQ("prop1_value", property_data.value[0].value);
        EXPECT_STREQ("PROP2", property_data.value[1].name);
        EXPECT_STREQ("prop2_value", property_data.value[1].value);
}

TEST_F(dds_DCPS_security_framework_SecurityConfig, TestConfig2)
{
        SecurityConfig_rch config = TheSecurityRegistry->create_config("test_config_2");
        ASSERT_FALSE(config.is_nil());

        // Interface check
        EXPECT_TRUE(config->get_access_control());
        EXPECT_TRUE(config->get_authentication());
        EXPECT_TRUE(config->get_crypto_key_exchange());
        EXPECT_TRUE(config->get_crypto_key_factory());
        EXPECT_TRUE(config->get_crypto_transform());
        EXPECT_TRUE(config->get_utility());

        //Check the properties
        DDS::Security::PropertyQosPolicy property_data;
        config->get_properties(property_data);
        EXPECT_EQ(0U, property_data.binary_value.length());
        ASSERT_EQ(3U, property_data.value.length());

        EXPECT_STREQ("PROP1", property_data.value[0].name);
        EXPECT_STREQ("A", property_data.value[0].value);
        EXPECT_STREQ("PROP2", property_data.value[1].name);
        EXPECT_STREQ("B", property_data.value[1].value);
        EXPECT_STREQ("PROPX", property_data.value[2].name);
        EXPECT_STREQ("C", property_data.value[2].value);
}

TEST_F(dds_DCPS_security_framework_SecurityConfig, TestConfig_NoProperties)
{
        SecurityConfig_rch config = TheSecurityRegistry->create_config("test_config_empty");
        ASSERT_FALSE(config.is_nil());

        // Interface check
        EXPECT_TRUE(config->get_access_control());
        EXPECT_TRUE(config->get_authentication());
        EXPECT_TRUE(config->get_crypto_key_exchange());
        EXPECT_TRUE(config->get_crypto_key_factory());
        EXPECT_TRUE(config->get_crypto_transform());
        EXPECT_TRUE(config->get_utility());

        //Check the properties
        DDS::Security::PropertyQosPolicy property_data;
        config->get_properties(property_data);
        EXPECT_EQ(0U, property_data.binary_value.length());
        EXPECT_EQ(0U, property_data.value.length());
}

TEST_F(dds_DCPS_security_framework_SecurityConfig, SelectInterfaces)
{
  const SecurityPluginInst_rch mock = TheSecurityRegistry->get_plugin_inst("SecurityConfigMock", false);
  const SecurityPluginInst_rch builtin = TheSecurityRegistry->get_plugin_inst("BuiltIn");
  const SecurityConfig_rch config = TheSecurityRegistry->create_config("test_config_mock");
  ASSERT_TRUE(config && mock && builtin);
  EXPECT_EQ(mock->create_authentication().in(), config->get_authentication().in());
  EXPECT_EQ(mock->create_utility(), config->get_utility());
  EXPECT_EQ(builtin->create_access_control().in(), config->get_access_control().in());
  EXPECT_EQ(builtin->create_crypto_transform().in(), config->get_crypto_transform().in());

  const SecurityConfig_rch crypto = TheSecurityRegistry->create_config("test_config_crypto");
  ASSERT_TRUE(crypto);
  EXPECT_EQ(mock->create_crypto_key_exchange().in(), crypto->get_crypto_key_exchange().in());
  EXPECT_EQ(mock->create_crypto_key_factory().in(), crypto->get_crypto_key_factory().in());
  EXPECT_EQ(mock->create_crypto_transform().in(), crypto->get_crypto_transform().in());
  EXPECT_EQ(builtin->create_authentication().in(), crypto->get_authentication().in());
  EXPECT_EQ(builtin->create_utility(), crypto->get_utility());
}

TEST_F(dds_DCPS_security_framework_SecurityConfig, MissingSelectedInterface)
{
  EXPECT_FALSE(TheSecurityRegistry->create_config("test_config_nil"));
}

TEST_F(dds_DCPS_security_framework_SecurityConfig, ValidatePluginDeclarations)
{
  const struct {
    const char* name;
    const char* library;
    const char* loader;
  } cases[] = {
    {"TestPlugin", "", "Loader"},
    {"TestPlugin", "Library", ""},
    {"Test-Plugin", "Library", "Loader"},
    {"TestPlugin", "Bad Library", "Loader"},
    {"TestPlugin", "Library", "Bad-Loader"},
    {"BuiltIn", "Library", "Loader"}
  };
  const RcHandle<ConfigStoreImpl> store = TheServiceParticipant->config_store();
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
    SCOPED_TRACE(i);
    const String prefix = String("SECURITY_PLUGIN_") + cases[i].name;
    store->add_section("SECURITY_PLUGIN", cases[i].name);
    store->set(prefix + "_LIBRARY", cases[i].library);
    store->set(prefix + "_LOADER", cases[i].loader);
    EXPECT_EQ(-1, TheSecurityRegistry->load_security_configuration());
    store->unset_section(prefix);
  }
  EXPECT_EQ(0, TheSecurityRegistry->load_security_configuration());
}

TEST_F(dds_DCPS_security_framework_SecurityConfig, ReloadSections)
{
  const RcHandle<ConfigStoreImpl> store = TheServiceParticipant->config_store();
  store->add_section("SECURITY", "test_ephemeral");
  EXPECT_EQ(0, TheSecurityRegistry->load_security_configuration());
  EXPECT_EQ(0, TheSecurityRegistry->load_security_configuration());
  store->unset_section("SECURITY_TEST_EPHEMERAL");
  EXPECT_EQ(0, TheSecurityRegistry->load_security_configuration());
  EXPECT_FALSE(TheSecurityRegistry->create_config("test_ephemeral"));
}

TEST_F(dds_DCPS_security_framework_SecurityConfig, PluginSectionsAreNotProperties)
{
  const RcHandle<ConfigStoreImpl> store = TheServiceParticipant->config_store();
  store->add_section("SECURITY", "plugin");
  store->add_section("SECURITY_PLUGIN", "test_plugin");
  store->set("SECURITY_PLUGIN_TEST_PLUGIN_LIBRARY", "Lib");
  store->set("SECURITY_PLUGIN_TEST_PLUGIN_LOADER", "Loader");
  ASSERT_EQ(0, TheSecurityRegistry->load_security_configuration());
  const SecurityConfig_rch config = TheSecurityRegistry->create_config("plugin");
  store->unset_section("SECURITY_PLUGIN_TEST_PLUGIN");
  // unset_section("SECURITY_PLUGIN") would remove every [security_plugin] section
  store->unset("SECURITY_PLUGIN");
  ASSERT_EQ(0, TheSecurityRegistry->load_security_configuration());
  ASSERT_TRUE(config);
  DDS::PropertyQosPolicy properties;
  config->get_properties(properties);
  EXPECT_EQ(0u, properties.value.length());
}

TEST_F(dds_DCPS_security_framework_SecurityConfig, ReloadCreatedConfig)
{
  const RcHandle<ConfigStoreImpl> store = TheServiceParticipant->config_store();
  const SecurityPluginInst_rch mock = TheSecurityRegistry->get_plugin_inst("SecurityConfigMock", false);
  const SecurityPluginInst_rch builtin = TheSecurityRegistry->get_plugin_inst("BuiltIn");
  ASSERT_TRUE(mock && builtin);
  store->add_section("SECURITY", "test_reload");
  store->set("SECURITY_TEST_RELOAD_AUTH_CONFIG", "SecurityConfigMock");
  ASSERT_EQ(0, TheSecurityRegistry->load_security_configuration());
  const SecurityConfig_rch first = TheSecurityRegistry->create_config("test_reload");
  ASSERT_TRUE(first);
  EXPECT_EQ(mock->create_authentication().in(), first->get_authentication().in());

  // An unchanged section keeps its config, even with sections whose names extend its name
  store->add_section("SECURITY", "test_reloadOther");
  store->set("SECURITY_TEST_RELOAD_OTHER_AUTH_CONFIG", "BuiltIn");
  store->add_section("SECURITY", "test_reloaded");
  store->set("SECURITY_TEST_RELOADED_AUTH_CONFIG", "BuiltIn");
  store->add_section("SECURITY", "test_reloadAuth");
  ASSERT_EQ(0, TheSecurityRegistry->load_security_configuration());
  EXPECT_EQ(first.in(), TheSecurityRegistry->create_config("test_reload").in());

  // A changed section gets a new config
  store->set("SECURITY_TEST_RELOAD_AUTH_CONFIG", "BuiltIn");
  ASSERT_EQ(0, TheSecurityRegistry->load_security_configuration());
  const SecurityConfig_rch second = TheSecurityRegistry->create_config("test_reload");
  ASSERT_TRUE(second);
  EXPECT_NE(first.in(), second.in());
  EXPECT_EQ(builtin->create_authentication().in(), second->get_authentication().in());
  DDS::PropertyQosPolicy properties;
  second->get_properties(properties);
  EXPECT_EQ(0u, properties.value.length());
  store->unset_section("SECURITY_TEST_RELOAD_OTHER");
  store->unset_section("SECURITY_TEST_RELOADED");
  store->unset_section("SECURITY_TEST_RELOAD_AUTH");

  // A removed section has no config
  store->unset_section("SECURITY_TEST_RELOAD");
  ASSERT_EQ(0, TheSecurityRegistry->load_security_configuration());
  EXPECT_FALSE(TheSecurityRegistry->create_config("test_reload"));
}

#endif
