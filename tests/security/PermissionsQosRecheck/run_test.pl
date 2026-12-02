eval '(exit $?0)' && eval 'exec perl -S $0 ${1+"$@"}'
    & eval 'exec perl -S $0 $argv:q'
    if 0;

use lib "$ENV{ACE_ROOT}/bin";
use lib "$ENV{DDS_ROOT}/bin";
use PerlDDS::Run_Test;
use strict;

PerlDDS::add_lib_path("$ENV{DDS_ROOT}/tests/DCPS/ConsolidatedMessengerIdl");

my $test = new PerlDDS::TestFramework();

$test->process('PermissionsQosRecheck', 'PermissionsQosRecheck', '');
$test->start_process('PermissionsQosRecheck');
exit $test->finish(30);
