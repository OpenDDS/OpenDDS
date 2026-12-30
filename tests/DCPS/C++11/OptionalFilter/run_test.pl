eval '(exit $?0)' && eval 'exec perl -S $0 ${1+"$@"}'
     & eval 'exec perl -S $0 $argv:q'
     if 0;

use lib "$ENV{ACE_ROOT}/bin";
use lib "$ENV{DDS_ROOT}/bin";
use PerlDDS::Run_Test;
use strict;

my $opts = '';
if (grep { $_ eq 'nopub' } @ARGV) {
  $opts .= ' -DCPSPublisherContentFilter 0';
}

my $test = new PerlDDS::TestFramework();
$test->process('OptionalFilter', 'OptionalFilter', "-DCPSConfigFile rtps.ini$opts");
$test->start_process('OptionalFilter');
exit $test->finish(120);
