#include <dds/DCPS/Service_Participant.h>
#include <dds/DCPS/security/framework/SecurityConfig.h>
#include <dds/DCPS/security/framework/SecurityRegistry.h>

#include <ace/OS_NS_string.h>

using namespace OpenDDS::DCPS;
using namespace OpenDDS::Security;

int ACE_TMAIN(int argc, ACE_TCHAR* argv[])
{
  const bool retry = argc > 1 && ACE_OS::strcmp(argv[1], ACE_TEXT("retry")) == 0;
  const RcHandle<ConfigStoreImpl> store = TheServiceParticipant->config_store();
  store->add_section("SECURITY", "external");
  store->set("SECURITY_EXTERNAL_AUTH_CONFIG", "ExternalAuth");
  store->add_section("SECURITY_PLUGIN", "ExternalAuth");
  store->set("SECURITY_PLUGIN_EXTERNAL_AUTH_LIBRARY", "ExternalAuth");
  store->set("SECURITY_PLUGIN_EXTERNAL_AUTH_LOADER", "ExternalAuthLoader");
  if (TheSecurityRegistry->load_security_configuration()) {
    return 1;
  }
  if (retry) {
    store->unset_section("SECURITY_PLUGIN_EXTERNAL_AUTH");
  } else {
    // With security disabled, factory initialization doesn't read plugin sections
    store->add_section("SECURITY_PLUGIN", "Malformed");
    store->set("SECURITY_PLUGIN_MALFORMED_LIBRARY", "Malformed");
  }

  // parse_args must discard the removed directive. With security disabled
  // it must also leave the application's default in place.
  const SecurityConfig_rch previous = TheSecurityRegistry->builtin_config();
  if (!previous) {
    ACE_ERROR_RETURN((LM_ERROR, "ERROR: could not create initial default config\n"), 1);
  }
  TheSecurityRegistry->default_config(previous);
  DDS::DomainParticipantFactory_var factory = TheParticipantFactoryWithArgs(argc, argv);
  if (!retry) {
    const bool ok = factory && !TheServiceParticipant->get_security() &&
      TheSecurityRegistry->default_config() == previous &&
      !TheSecurityRegistry->get_plugin_inst("ExternalAuth", false);
    TheServiceParticipant->shutdown();
    return ok ? 0 : 1;
  }
  if (factory) {
    ACE_ERROR_RETURN((LM_ERROR, "ERROR: factory used a removed plugin declaration\n"), 1);
  }

  store->add_section("SECURITY_PLUGIN", "ExternalAuth");
  store->set("SECURITY_PLUGIN_EXTERNAL_AUTH_LIBRARY", "MissingExternalAuthLibrary");
  store->set("SECURITY_PLUGIN_EXTERNAL_AUTH_LOADER", "ExternalAuthLoader");
  factory = TheParticipantFactory;
  if (factory) {
    ACE_ERROR_RETURN((LM_ERROR, "ERROR: factory accepted a missing library\n"), 1);
  }
  store->set("SECURITY_PLUGIN_EXTERNAL_AUTH_LIBRARY", "ExternalAuth");
  store->set("SECURITY_PLUGIN_EXTERNAL_AUTH_LOADER", "MissingLoader");
  factory = TheParticipantFactory;
  if (factory) {
    ACE_ERROR_RETURN((LM_ERROR, "ERROR: factory accepted a missing loader symbol\n"), 1);
  }

  // This ACE factory loads successfully, but registers "ExternalAuth".
  store->add_section("SECURITY_PLUGIN", "OtherName");
  store->set("SECURITY_PLUGIN_OTHER_NAME_LIBRARY", "ExternalAuth");
  store->set("SECURITY_PLUGIN_OTHER_NAME_LOADER", "ExternalAuthLoader");
  store->set("SECURITY_EXTERNAL_AUTH_CONFIG", "OtherName");
  factory = TheParticipantFactory;
  if (factory) {
    ACE_ERROR_RETURN((LM_ERROR, "ERROR: factory accepted the wrong registered name\n"), 1);
  }

  store->unset_section("SECURITY_PLUGIN_OTHER_NAME");
  store->set("SECURITY_PLUGIN_EXTERNAL_AUTH_LOADER", "ExternalAuthLoader");
  store->set("SECURITY_EXTERNAL_AUTH_CONFIG", "ExternalAuth");
  factory = TheParticipantFactory;
  const SecurityConfig_rch selected = TheSecurityRegistry->default_config();
  const bool ok = factory && selected && selected->name() == "external" &&
    TheSecurityRegistry->get_plugin_inst("ExternalAuth", false);
  TheServiceParticipant->shutdown();
  return ok ? 0 : 1;
}
