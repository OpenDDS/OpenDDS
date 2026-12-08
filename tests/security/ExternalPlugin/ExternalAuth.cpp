#include <dds/DCPS/security/AuthenticationBuiltInImpl.h>
#include <dds/DCPS/security/framework/SecurityRegistry.h>

#include <ace/Service_Object.h>

using namespace OpenDDS::DCPS;
using namespace OpenDDS::Security;

namespace {

class ExternalAuthentication : public AuthenticationBuiltInImpl {
public:
  DDS::Security::ValidationResult_t validate_local_identity(
    DDS::Security::IdentityHandle& handle, GUID_t& adjusted_guid,
    DDS::Security::DomainId_t domain, const DDS::DomainParticipantQos& qos,
    const GUID_t& candidate_guid, DDS::Security::SecurityException& ex)
  {
    ACE_DEBUG((LM_INFO, "ExternalAuthentication::validate_local_identity\n"));
    return AuthenticationBuiltInImpl::validate_local_identity(
      handle, adjusted_guid, domain, qos, candidate_guid, ex);
  }
};

class ExternalPlugin : public SecurityPluginInst {
public:
  Authentication_var create_authentication()
  {
    return new ExternalAuthentication;
  }

  AccessControl_var create_access_control() { return DDS::Security::AccessControl::_nil(); }
  CryptoKeyExchange_var create_crypto_key_exchange() { return DDS::Security::CryptoKeyExchange::_nil(); }
  CryptoKeyFactory_var create_crypto_key_factory() { return DDS::Security::CryptoKeyFactory::_nil(); }
  CryptoTransform_var create_crypto_transform() { return DDS::Security::CryptoTransform::_nil(); }
  RcHandle<Utility> create_utility() { return RcHandle<Utility>(); }
  void shutdown() {}
};

class ExternalAuthLoader : public ACE_Service_Object {
public:
  int init(int, ACE_TCHAR*[])
  {
    TheSecurityRegistry->register_plugin("ExternalAuth", make_rch<ExternalPlugin>());
    return 0;
  }
};

}

#define ExternalAuth_Export ACE_Proper_Export_Flag
ACE_FACTORY_DEFINE(ExternalAuth, ExternalAuthLoader)
