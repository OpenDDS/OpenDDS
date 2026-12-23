eval '(exit $?0)' && eval 'exec perl -S $0 ${1+"$@"}'
     & eval 'exec perl -S $0 $argv:q'
     if 0;

use strict;
use warnings;

use lib "$ENV{DDS_ROOT}/bin";
use lib "$ENV{ACE_ROOT}/bin";
use PerlDDS::Run_Test;

my $test = new PerlDDS::TestFramework();
$test->{add_transport_config} = 0;
$test->process('shmem_late_link', 'shmem_late_link', '-DCPSConfigFile config.ini');
$test->start_process('shmem_late_link');
exit $test->finish(60);
