 /*
 *
 *
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#include "DCPS/DdsDcps_pch.h"

#include "SecurityRegistry.h"

#include "SecurityConfig.h"

#include <dds/DCPS/transport/framework/EntryExit.h>

#include <dds/DCPS/DomainParticipantImpl.h>
#include <dds/DCPS/EntityImpl.h>
#include <dds/DCPS/SafetyProfileStreams.h>
#include <dds/DCPS/Service_Participant.h>
#include <dds/DCPS/Util.h>

#include <dds/OpenDDSConfigWrapper.h>

#include <ace/OS_NS_ctype.h>
#include <ace/OS_NS_strings.h>
#include <ace/Service_Config.h>
#include <ace/Singleton.h>

OPENDDS_BEGIN_VERSIONED_NAMESPACE_DECL

namespace OpenDDS {
namespace Security {

namespace {

const char builtin_directive[] =
  "dynamic OpenDDS_Security Service_Object * "
  "OpenDDS_Security:_make_BuiltInPluginLoader()";

bool is_plugin_key(const DCPS::String& name)
{
  return name == "AUTH_CONFIG" || name == "ACCESS_CTRL_CONFIG" ||
    name == "CRYPTO_CONFIG" || name == "UTILITY_CONFIG";
}

bool is_identifier(const DCPS::String& value)
{
  const ACE_TString tvalue = ACE_TEXT_CHAR_TO_TCHAR(value.c_str());
  if (tvalue.empty() ||
      (!ACE_OS::ace_isalpha(tvalue[0]) && tvalue[0] != ACE_TEXT('_'))) {
    return false;
  }
  for (size_t i = 1; i != tvalue.length(); ++i) {
    if (!ACE_OS::ace_isalnum(tvalue[i]) && tvalue[i] != ACE_TEXT('_')) {
      return false;
    }
  }
  return true;
}

bool is_library_path(const DCPS::String& value)
{
  const ACE_TString tvalue = ACE_TEXT_CHAR_TO_TCHAR(value.c_str());
  if (tvalue.empty()) {
    return false;
  }
  for (size_t i = 0; i != tvalue.length(); ++i) {
    const ACE_TCHAR c = tvalue[i];
    const bool drive_separator = c == ACE_TEXT(':') && i == 1 &&
      ACE_OS::ace_isalpha(tvalue[0]);
    if (!ACE_OS::ace_isalnum(c) && c != ACE_TEXT('_') && c != ACE_TEXT('-') &&
        c != ACE_TEXT('.') && c != ACE_TEXT('+') && c != ACE_TEXT('/') &&
        c != ACE_TEXT('\\') && !drive_separator) {
      return false;
    }
  }
  return true;
}

}

const char* SecurityRegistry::DEFAULT_CONFIG_NAME = "_OPENDDS_DEFAULT_CONFIG";
const char* SecurityRegistry::BUILTIN_CONFIG_NAME = "_OPENDDS_BUILTIN_CONFIG";
const char* SecurityRegistry::DEFAULT_INST_PREFIX = "_OPENDDS_";
const char* SecurityRegistry::DEFAULT_PLUGIN_NAME = "BuiltIn";
const char* SecurityRegistry::ACCESS_CTRL_PLUGIN_NAME = "access_ctrl_plugin";
const char* SecurityRegistry::AUTHENTICATION_PLUGIN_NAME = "auth_plugin";
const char* SecurityRegistry::CRYPTO_PLUGIN_NAME = "crypto_plugin";


SecurityRegistry::SecurityConfigEntry::SecurityConfigEntry(const DCPS::String& name)
  : name_(name)
  , config_prefix_(DCPS::ConfigPair::canonicalize("SECURITY_" + name_))
{
}

SecurityRegistry::~SecurityRegistry()
{
  DBG_ENTRY_LVL("SecurityRegistry", "~SecurityRegistry", 6);
  release();
}

SecurityRegistry::SecurityConfigEntry::~SecurityConfigEntry()
{
}

DCPS::String
SecurityRegistry::SecurityConfigEntry::get_auth_name() const
{
  return TheServiceParticipant->config_store()->get(
    config_key("AUTH_CONFIG").c_str(), DEFAULT_PLUGIN_NAME);
}

DCPS::String
SecurityRegistry::SecurityConfigEntry::get_access_control_name() const
{
  return TheServiceParticipant->config_store()->get(
    config_key("ACCESS_CTRL_CONFIG").c_str(), DEFAULT_PLUGIN_NAME);
}

DCPS::String
SecurityRegistry::SecurityConfigEntry::get_crypto_name() const
{
  return TheServiceParticipant->config_store()->get(
    config_key("CRYPTO_CONFIG").c_str(), DEFAULT_PLUGIN_NAME);
}

DCPS::String
SecurityRegistry::SecurityConfigEntry::get_utility_name() const
{
  return TheServiceParticipant->config_store()->get(
    config_key("UTILITY_CONFIG").c_str(), DEFAULT_PLUGIN_NAME);
}

DCPS::ConfigStoreImpl::StringMap
SecurityRegistry::SecurityConfigEntry::section_values() const
{
  const DCPS::RcHandle<DCPS::ConfigStoreImpl> store = TheServiceParticipant->config_store();
  DCPS::ConfigStoreImpl::StringMap values = store->get_section_values(config_prefix_);
  // [security/a] and [security/aB] share the prefix SECURITY_A, so drop the values of aB.
  // [security/plugin] does the same with every [security_plugin] section.
  const DCPS::String own = config_prefix_ + "_";
  DCPS::ConfigStoreImpl::StringList others;
  const DCPS::ConfigStoreImpl::StringList sections = store->get_section_names("SECURITY");
  for (DCPS::ConfigStoreImpl::StringList::const_iterator pos = sections.begin(); pos != sections.end(); ++pos) {
    others.push_back("SECURITY_" + *pos);
  }
  const DCPS::ConfigStoreImpl::StringList plugins = store->get_section_names("SECURITY_PLUGIN");
  for (DCPS::ConfigStoreImpl::StringList::const_iterator pos = plugins.begin(); pos != plugins.end(); ++pos) {
    others.push_back("SECURITY_PLUGIN_" + *pos);
  }
  for (DCPS::ConfigStoreImpl::StringList::const_iterator pos = others.begin(); pos != others.end(); ++pos) {
    const DCPS::String other = DCPS::ConfigPair::canonicalize(*pos);
    if (other.size() <= own.size() || other.compare(0, own.size(), own) != 0) {
      continue;
    }
    const DCPS::String sub = other.substr(own.size());
    const DCPS::String sub_prefix = sub + "_";
    for (DCPS::ConfigStoreImpl::StringMap::iterator value = values.begin(); value != values.end();) {
      if (!is_plugin_key(value->first) &&
          (value->first == sub || value->first.compare(0, sub_prefix.size(), sub_prefix) == 0)) {
        values.erase(value++);
      } else {
        ++value;
      }
    }
  }
  return values;
}

ConfigPropertyList
SecurityRegistry::SecurityConfigEntry::get_properties() const
{
  const DCPS::ConfigStoreImpl::StringMap sm = section_values();
  ConfigPropertyList cpl;
  for (DCPS::ConfigStoreImpl::StringMap::const_iterator pos = sm.begin(), limit = sm.end();
       pos != limit; ++pos) {
    const DCPS::String& name = pos->first;
    // get_section_values() strips config_prefix_ and returns canonicalized
    // names relative to the section.
    if (!is_plugin_key(name)) {
      cpl.push_back(ConfigProperty(name, pos->second));
    }
  }
  return cpl;
}

SecurityRegistry*
SecurityRegistry::instance()
{
  return ACE_Unmanaged_Singleton<SecurityRegistry, ACE_Recursive_Thread_Mutex>::instance();
}

void
SecurityRegistry::close()
{
  ACE_Unmanaged_Singleton<SecurityRegistry, ACE_Recursive_Thread_Mutex>::close();
}

SecurityRegistry::SecurityRegistry()
{
  DBG_ENTRY_LVL("SecurityRegistry", "SecurityRegistry", 6);
  lib_directive_map_[DEFAULT_PLUGIN_NAME] = builtin_directive;
}

void
SecurityRegistry::release()
{
  DBG_ENTRY_LVL("SecurityRegistry", "release", 6);
  GuardType guard(lock_);

  for (InstMap::iterator iter = registered_plugins_.begin();
       iter != registered_plugins_.end(); ++iter) {
    iter->second->shutdown();
  }
  registered_plugins_.clear();
  config_map_.clear();
  section_config_values_.clear();
  config_entries_.clear();
}

void
SecurityRegistry::register_plugin(const OPENDDS_STRING& plugin_name,
                                  SecurityPluginInst_rch plugin)
{
  GuardType guard(lock_);

  if (registered_plugins_.find(plugin_name) != registered_plugins_.end()) {
    ACE_ERROR((LM_ERROR,
               ACE_TEXT("(%P|%t) SecurityRegistry::register_plugin: ")
               ACE_TEXT("plugin=%C already exists.\n"),
               plugin_name.c_str()));
  } else {
    registered_plugins_.insert(std::make_pair(plugin_name, plugin));
  }
}

SecurityConfig_rch
SecurityRegistry::create_config(const OPENDDS_STRING& config_name)
{
  // If the configuration instance already exists, then it can be reused.
  // Otherwise create a new one and save it for any later needs
  SecurityConfig_rch existing_config;
  if (find_config(config_name, existing_config)) {
    return existing_config;
  }

  SecurityConfigEntry_rch entry;
  {
    GuardType guard(lock_);
    if (find(config_entries_, config_name, entry) != 0) {
      ACE_ERROR((LM_ERROR,
                 ACE_TEXT("(%P|%t) SecurityRegistry::create_config: ")
                 ACE_TEXT("config=%C does not exist.\n"),
                 config_name.c_str()));
      return SecurityConfig_rch();
    }
  }

  const DCPS::ConfigStoreImpl::StringMap section_values = entry->section_values();

  SecurityPluginInst_rch auth_plugin_inst = get_plugin_inst(entry->get_auth_name());
  if (auth_plugin_inst.is_nil()) {
    ACE_ERROR((LM_ERROR,
               ACE_TEXT("(%P|%t) SecurityRegistry::create_config: ")
               ACE_TEXT("Failed to load authentication plugin %C\n"),
               entry->get_auth_name().c_str()));
    return SecurityConfig_rch();
  }

  SecurityPluginInst_rch ac_plugin_inst = get_plugin_inst(entry->get_access_control_name());
  if (ac_plugin_inst.is_nil()) {
    ACE_ERROR((LM_ERROR,
               ACE_TEXT("(%P|%t) SecurityRegistry::create_config: ")
               ACE_TEXT("Failed to load access control plugin %C\n"),
               entry->get_access_control_name().c_str()));
    return SecurityConfig_rch();
  }

  SecurityPluginInst_rch crypto_plugin_inst = get_plugin_inst(entry->get_crypto_name());
  if (crypto_plugin_inst.is_nil()) {
    ACE_ERROR((LM_ERROR,
               ACE_TEXT("(%P|%t) SecurityRegistry::create_config: ")
               ACE_TEXT("Failed to load crypto plugin %C\n"),
               entry->get_crypto_name().c_str()));
    return SecurityConfig_rch();
  }

  SecurityPluginInst_rch utility_plugin_inst = get_plugin_inst(entry->get_utility_name());
  if (utility_plugin_inst.is_nil()) {
    ACE_ERROR((LM_ERROR,
               ACE_TEXT("(%P|%t) SecurityRegistry::create_config: ")
               ACE_TEXT("Failed to load utility plugin %C\n"),
               entry->get_utility_name().c_str()));
    return SecurityConfig_rch();
  }

#if OPENDDS_CONFIG_SECURITY
  Authentication_var authentication = auth_plugin_inst->create_authentication();
  AccessControl_var access_control = ac_plugin_inst->create_access_control();
  CryptoKeyExchange_var key_exchange = crypto_plugin_inst->create_crypto_key_exchange();
  CryptoKeyFactory_var key_factory = crypto_plugin_inst->create_crypto_key_factory();
  CryptoTransform_var transform = crypto_plugin_inst->create_crypto_transform();
  DCPS::RcHandle<Utility> utility = utility_plugin_inst->create_utility();
  if (!authentication || !access_control || !key_exchange || !key_factory || !transform ||
      utility.is_nil()) {
    ACE_ERROR((LM_ERROR,
               ACE_TEXT("(%P|%t) SecurityRegistry::create_config: ")
               ACE_TEXT("config=%C selected a plugin that does not provide ")
               ACE_TEXT("its requested interface.\n"),
               config_name.c_str()));
    return SecurityConfig_rch();
  }
#endif

  // Create the new config and try to add it to the container
  // of existing configs.  If this fails for some reason, then
  // release the new config and fail
  SecurityConfig_rch new_config =
    DCPS::make_rch<SecurityConfig>(config_name,
#if OPENDDS_CONFIG_SECURITY
                                   authentication,
                                   access_control,
                                   key_exchange,
                                   key_factory,
                                   transform,
                                   utility,
#endif
                                   entry->get_properties());

  GuardType guard(lock_);
  const ConfigMap::const_iterator existing = config_map_.find(config_name);
  if (existing != config_map_.end()) {
    // Another thread created it first
    return existing->second;
  }
  config_map_[config_name] = new_config;
  section_config_values_[config_name] = section_values;
  return new_config;
}

SecurityConfig_rch
SecurityRegistry::create_config(const OPENDDS_STRING& config_name,
                                SecurityPluginInst_rch plugin)
{
#if !OPENDDS_CONFIG_SECURITY
  ACE_UNUSED_ARG(plugin);
#endif

  SecurityConfig_rch existing_config;
  if (find_config(config_name, existing_config)) {
    return existing_config;
  }

  SecurityConfig_rch new_config =
    DCPS::make_rch<SecurityConfig>(config_name,
#if OPENDDS_CONFIG_SECURITY
                                   plugin->create_authentication(),
                                   plugin->create_access_control(),
                                   plugin->create_crypto_key_exchange(),
                                   plugin->create_crypto_key_factory(),
                                   plugin->create_crypto_transform(),
                                   plugin->create_utility(),
#endif
                                   ConfigPropertyList());

  if (!add_config(config_name, new_config)) {
    ACE_ERROR((LM_ERROR,
               ACE_TEXT("(%P|%t) SecurityRegistry::create_config: ")
               ACE_TEXT("Error storing config instance %C\n"),
               config_name.c_str()));
    return SecurityConfig_rch();
  }

  return new_config;
}

SecurityConfig_rch
SecurityRegistry::get_config(const OPENDDS_STRING& config_name) const
{
  GuardType guard(lock_);
  ConfigMap::const_iterator found = config_map_.find(config_name);
  return found == config_map_.end() ? SecurityConfig_rch() : found->second;
}

SecurityConfig_rch
SecurityRegistry::default_config() const
{
#if OPENDDS_CONFIG_SECURITY
  GuardType guard(lock_);
  if (!default_config_ && !TheServiceParticipant->get_security()) {
    Authentication_var a;
    AccessControl_var b;
    CryptoKeyExchange_var c;
    CryptoKeyFactory_var d;
    CryptoTransform_var e;
    default_config_ = DCPS::make_rch<SecurityConfig>("NoPlugins", a, b, c, d, e,
                                                     DCPS::RcHandle<Utility>(),
                                                     ConfigPropertyList());
  }
#endif
  return default_config_;
}

void
SecurityRegistry::default_config(const SecurityConfig_rch& config)
{
  GuardType guard(lock_);
  default_config_ = config;
}

SecurityConfig_rch
SecurityRegistry::builtin_config() const
{
#if OPENDDS_CONFIG_SECURITY
  GuardType g1(default_load_lock_);
  GuardType guard(lock_);
  if (!builtin_config_) {
    LibDirectiveMap::const_iterator lib_iter = lib_directive_map_.find(DEFAULT_PLUGIN_NAME);
    OPENDDS_ASSERT(lib_iter != lib_directive_map_.end());
    ACE_TString directive = ACE_TEXT_CHAR_TO_TCHAR(lib_iter->second.c_str());
    guard.release();
    ACE_Service_Config::process_directive(directive.c_str());
    guard.acquire();
  }
#endif
  return builtin_config_;
}

void
SecurityRegistry::builtin_config(const SecurityConfig_rch& config)
{
  GuardType guard(lock_);
  builtin_config_ = config;
}

int
SecurityRegistry::load_security_configuration()
{
  LibDirectiveMap directives;
  directives[DEFAULT_PLUGIN_NAME] = builtin_directive;
  if (load_security_plugin_directives(directives) != 0) {
    return -1;
  }

  ConfigEntryMap entries;
  const DCPS::ConfigStoreImpl::StringList keys =
    TheServiceParticipant->config_store()->get_section_names("SECURITY");
  for (DCPS::ConfigStoreImpl::StringList::const_iterator pos = keys.begin(); pos != keys.end(); ++pos) {
    entries[*pos] = DCPS::make_rch<SecurityConfigEntry>(*pos);
  }

  // Configs created from a section that is now gone or different are created again on next use
  SectionValuesMap created;
  {
    GuardType guard(lock_);
    created = section_config_values_;
  }
  OPENDDS_VECTOR(OPENDDS_STRING) stale;
  for (SectionValuesMap::const_iterator pos = created.begin(); pos != created.end(); ++pos) {
    const ConfigEntryMap::const_iterator entry = entries.find(pos->first);
    if (entry == entries.end() ||
        entry->second->section_values() != pos->second) {
      stale.push_back(pos->first);
    }
  }

  GuardType guard(lock_);
  config_entries_.swap(entries);
  lib_directive_map_.swap(directives);
  for (OPENDDS_VECTOR(OPENDDS_STRING)::const_iterator pos = stale.begin(); pos != stale.end(); ++pos) {
    config_map_.erase(*pos);
    section_config_values_.erase(*pos);
  }
  return 0;
}

int
SecurityRegistry::load_security_plugin_directives(LibDirectiveMap& directives)
{
  const DCPS::ConfigStoreImpl::StringList keys =
    TheServiceParticipant->config_store()->get_section_names("SECURITY_PLUGIN");

  for (DCPS::ConfigStoreImpl::StringList::const_iterator pos = keys.begin(), limit = keys.end();
       pos != limit; ++pos) {
    if (*pos == DEFAULT_PLUGIN_NAME) {
      ACE_ERROR((LM_ERROR,
                 "(%P|%t) SecurityRegistry::load_security_plugin_directives: "
                 "the reserved plugin name %C cannot be redefined.\n",
                 DEFAULT_PLUGIN_NAME));
      return -1;
    }

    const DCPS::String prefix =
      DCPS::ConfigPair::canonicalize("SECURITY_PLUGIN_" + *pos);
    const DCPS::String library = TheServiceParticipant->config_store()->get(
      (prefix + "_LIBRARY").c_str(), "");
    const DCPS::String loader = TheServiceParticipant->config_store()->get(
      (prefix + "_LOADER").c_str(), "");
    if (library.empty() || loader.empty()) {
      ACE_ERROR((LM_ERROR,
                 "(%P|%t) SecurityRegistry::load_security_plugin_directives: "
                 "[security_plugin/%C] requires Library and Loader.\n",
                 pos->c_str()));
      return -1;
    }
    if (!is_identifier(*pos) || !is_identifier(loader) || !is_library_path(library)) {
      ACE_ERROR((LM_ERROR,
                 "(%P|%t) SecurityRegistry::load_security_plugin_directives: "
                 "[security_plugin/%C] contains an invalid plugin name, Library, or Loader.\n",
                 pos->c_str()));
      return -1;
    }

    DCPS::String directive = "dynamic " + *pos + " Service_Object * " +
      library + ":_make_" + loader + "()";
    directives[*pos] = directive;
  }
  return 0;
}

bool
SecurityRegistry::load_security_plugin_lib(const OPENDDS_STRING& security_plugin_type)
{
  GuardType guard(lock_);
  LibDirectiveMap::iterator lib_iter = lib_directive_map_.find(security_plugin_type);
  if (lib_iter == lib_directive_map_.end()) {
    ACE_ERROR((LM_ERROR,
               "(%P|%t) SecurityRegistry::load_security_plugin_lib: "
               "no library directive for security plugin %C.\n",
               security_plugin_type.c_str()));
    return false;
  }

  ACE_TString directive = ACE_TEXT_CHAR_TO_TCHAR(lib_iter->second.c_str());
  guard.release();
  if (ACE_Service_Config::process_directive(directive.c_str()) != 0) {
    ACE_ERROR((LM_ERROR,
               ACE_TEXT("(%P|%t) SecurityRegistry::load_security_plugin_lib: ")
               ACE_TEXT("could not load library or loader for directive '%s' ")
               ACE_TEXT("(set ACE_DEBUG=1 for details).\n"), directive.c_str()));
    return false;
  }
  return true;
}

bool
SecurityRegistry::find_config(const OPENDDS_STRING& name, SecurityConfig_rch& config)
{
  GuardType guard(lock_);

  bool found_config = false;
  ConfigMap::iterator iConfig = config_map_.find(name);
  if (iConfig != config_map_.end()) {
    config = iConfig->second;
    found_config = true;
  }

  return found_config;
}

bool
SecurityRegistry::add_config(const OPENDDS_STRING& name, SecurityConfig_rch& config)
{
  GuardType guard(lock_);

  bool added_config = false;
  ConfigMap::iterator iConfig = config_map_.find(name);
  if (iConfig == config_map_.end()) {
    config_map_[name] = config;
    added_config = true;
  } else {
    // Someone else added this already. Use it instead
    config = iConfig->second;
    added_config = true;
  }

  return added_config;
}

SecurityPluginInst_rch SecurityRegistry::get_plugin_inst(
  const OPENDDS_STRING& plugin_name, bool attempt_fix)
{
  GuardType guard(lock_);

  SecurityPluginInst_rch plugin_inst;

  if (find(registered_plugins_, plugin_name, plugin_inst) != 0 && attempt_fix) {
    guard.release();
    // Not present, try to load library
    if (!load_security_plugin_lib(plugin_name)) {
      return SecurityPluginInst_rch();
    }
    guard.acquire();

    // Try to find it again
    if (find(registered_plugins_, plugin_name, plugin_inst) != 0) {
      ACE_ERROR((LM_ERROR,
                 "(%P|%t) SecurityRegistry::get_plugin_inst: "
                 "library loaded but did not register plugin %C.\n", plugin_name.c_str()));
    }
  }

  return plugin_inst;
}

bool SecurityRegistry::has_no_configs() const
{
  GuardType guard(lock_);
  return config_map_.empty();
}

} // namespace OpenDDS
} // namespace Security

OPENDDS_END_VERSIONED_NAMESPACE_DECL
