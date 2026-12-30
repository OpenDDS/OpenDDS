eval '(exit $?0)' && eval 'exec perl -S $0 ${1+"$@"}'
    & eval 'exec perl -S $0 $argv:q'
    if 0;

use lib "$ENV{ACE_ROOT}/bin";
use lib "$ENV{DDS_ROOT}/bin";
use PerlDDS::Run_Test;
use strict;

my $test = new PerlDDS::TestFramework();
$test->{dcps_security_debug} = 'auth_debug,auth_warn';

$test->process('PendingCryptoTokens', 'PendingCryptoTokens', '');
$test->start_process('PendingCryptoTokens');
exit $test->finish(30);
