eval '(exit $?0)' && eval 'exec perl -S $0 ${1+"$@"}'
     & eval 'exec perl -S $0 $argv:q'
     if 0;

use strict;
use warnings;

use lib "$ENV{ACE_ROOT}/bin";
use lib "$ENV{DDS_ROOT}/bin";
use PerlDDS::Run_Test;

my $test = new PerlDDS::TestFramework();
$test->{add_transport_config} = 0;

my $duration = 20;
my $threads = 4;
$test->flag('duration', \$duration);
$test->flag('threads', \$threads);

$test->process('spdpstress', 'spdpstress', "-duration $duration -threads $threads");
$test->start_process('spdpstress');

exit $test->finish($duration + 120);
