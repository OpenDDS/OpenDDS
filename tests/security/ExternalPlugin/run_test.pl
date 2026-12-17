eval '(exit $?0)' && eval 'exec perl -S $0 ${1+"$@"}'
    & eval 'exec perl -S $0 $argv:q'
    if 0;

use strict;
use warnings;
use lib "$ENV{ACE_ROOT}/bin";
use lib "$ENV{DDS_ROOT}/bin";
use PerlDDS::Run_Test;

sub require_message {
  my ($file, $message) = @_;
  open my $log, '<', $file or die "open $file: $!";
  while (<$log>) {
    return if index($_, $message) >= 0;
  }
  die "Expected '$message' in $file\n";
}

my $factory = new PerlDDS::TestFramework();
$factory->{add_transport_config} = 0;
$factory->{dcps_log_level} = 'warning';
$factory->ignore_error(qr/Unable to create global security config: external/);
for my $enabled (0, 1) {
  my $name = "factory_$enabled";
  my $mode = $enabled ? 'retry' : 'disabled';
  $factory->process($name, 'ExternalPluginFactory',
    "$mode -DCPSSecurity $enabled -DCPSGlobalSecurityConfig external");
  $factory->start_process($name);
}
exit 1 if $factory->finish(30);
require_message('factory_0.log', 'ignoring DCPSGlobalSecurityConfig=external');
require_message('factory_1.log', 'no library directive for security plugin ExternalAuth');
require_message('factory_1.log', 'MissingExternalAuthLibrary:_make_ExternalAuthLoader()');
require_message('factory_1.log', 'ExternalAuth:_make_MissingLoader()');
require_message('factory_1.log', 'library loaded but did not register plugin OtherName');

my $messenger = '../../DCPS/Messenger';
PerlDDS::add_lib_path($messenger);
my $test = new PerlDDS::TestFramework();
$test->{add_transport_config} = 0;
$test->{dcps_log_level} = 'info';
my $ini = $ENV{OPENDDS_RTPS_DISCOVERY_MULTICAST_VIA_LOOPBACK} ?
  'rtps_disc_sec_loopback.ini' : 'rtps_disc_sec.ini';
my $transport = "-DCPSConfigFile $messenger/$ini";
$test->process('publisher', "$messenger/publisher", "-DCPSSingleConfigFile 0 -DCPSConfigFile external.ini $transport");
$test->process('subscriber', "$messenger/subscriber", $transport);
$test->start_process('subscriber');
$test->start_process('publisher');
exit 1 if $test->finish(120);

require_message('publisher.log', 'ExternalAuthentication::validate_local_identity');
