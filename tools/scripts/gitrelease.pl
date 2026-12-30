#!/usr/bin/env perl

use strict;
use warnings;

use POSIX;
use Cwd;
use File::Basename;
use File::stat;
use File::Temp qw/tempdir/;
use File::Path qw/make_path remove_tree/;
use File::Copy qw/copy/;
use File::Find qw/find/;
use File::Spec;
use Getopt::Long;
use JSON::PP;
use Storable qw/dclone/;

use LWP::UserAgent;
use Time::Piece;
use Pithub;

use FindBin;
use lib "$FindBin::RealBin/modules";
use version_utils;
use command_utils;
use ChangeDir;
use misc_utils qw/trace/;
use ini qw/read_ini_file/;

my $zero_version = parse_version("0.0.0");

my $base_name_prefix = "OpenDDS-";
my $default_github_user = "OpenDDS";
my $default_remote = "origin";
my $default_branch = "master";
my $repo_name = "OpenDDS";
my $git_name_prefix = "v";
my $default_post_release_metadata = "dev";
my $workspace_info_filename = "info.json";
my $rtd_project_name = 'opendds';
my $rtd_project_url = "https://readthedocs.org/api/v3/projects/$rtd_project_name/";
my $rtd_url = "https://$rtd_project_name.readthedocs.io";
my $json_mime = 'application/json';

$ENV{TZ} = "UTC";
Time::Piece::_tzset;
my $timefmt = "%a %b %d %H:%M:%S %Z %Y";

my $release_timestamp_fmt = "%b %e %Y";

sub get_version_line {
  my $settings = shift();
  my $post_release = shift() // 0;
  my $line = "This is OpenDDS version ";
  if ($post_release) {
    $line .= "$settings->{next_version} (NOT A RELEASE)";
  }
  else {
    $line .= "$settings->{version}, released $settings->{timestamp}";
  }
  return $line;
}

sub git_tag {
  my $version = shift();

  return "${git_name_prefix}$version->{tag_string}";
}

sub get_rtd_link {
  my $settings = shift();
  my $post_release = shift() // 0;

  my $last_tag = 'latest-release';
  if ($settings->{micro}) {
    my $v = $settings->{parsed_version};
    my $last_micro = $v->{micro} - 1;
    $last_tag = lc(git_tag(parse_version("$v->{major}.$v->{minor}.$last_micro")));
  }

  return "$rtd_url/en/" . ($post_release ? $last_tag : lc($settings->{git_tag})) . "/";
}

sub usage {
  return
    "gitrelease.pl WORKSPACE VERSION [options]\n" .
    "gitrelease.pl WORKSPACE VERSION --upload-artifacts\n" .
    "gitrelease.pl --help | -h\n" .
    "gitrelease.pl --list-all\n" .
    "gitrelease.pl --update-authors\n" .
    "gitrelease.pl --update-ace-tao\n" .
    "gitrelease.pl --cherry-pick-prs PR...\n";
}

sub arg_error {
  print STDERR "ERROR: " . shift() . "\n" .
    "Usage:\n" .
    usage() .
    "See --help for more information\n";
  exit(1);
}

sub help {
  return usage() .
    "\n" .
    "Positional Arguments:\n" .
    "  WORKSPACE:             Path of intermediate files directory. If it doesn't\n" .
    "                         exist, it will be created. This should a new one for\n" .
    "                         each release.\n" .
    "  VERSION:               Release version in a.b or a.b.c notation\n" .
    "\n" .
    "Options:\n" .
    "  --help | -h            Print this message\n" .
    "  --list                 Just show step names that would run given the current\n" .
    "                         options. (default perform check)\n" .
    "  --list-all             Same as --list, but show every step regardless of other\n" .
    "                         options. This doesn't require the WORKSPACE or VERSION\n" .
    "                         arguments\n" .
    "  --steps STEPS          Optional, Steps to perform, default is all\n" .
    "                         See \"Step Expressions\" below for what it accepts.\n" .
    "  --remedy               Remediate problems where possible\n" .
    "  --force                Keep going if possible\n" .
    "  --remote=NAME          Valid git remote for OpenDDS (default: ${default_remote})\n" .
    "  --branch=NAME          Valid git branch for cloning (default: ${default_branch})\n" .
    "  --github-user=NAME     User or organization name for GitHub updates\n" .
    "                         (default: ${default_github_user})\n" .
    "  --mock                 Enable mock release-specific checks and don't require\n" .
    "                         new commits or news fragments\n" .
    "  --micro                Do a patch/micro level release. Requires --branch,\n" .
    "                         which should be vX.Y-dev. (default is no)\n" .
    "                         The difference from a regular release is that creating\n" .
    "                         vX.Y-dev and updating README.md after the release are\n" .
    "                         skipped.\n" .
    "                         Run gitrelease.pl --list --micro --branch vX.Y-dev\n" .
    "                         WORKSPACE X.Y.Z to see the exact steps.\n" .
    "  --next-version=VERSION What to set the version to after release. Must be the\n" .
    "                         same format as the VERSION positional argument.\n" .
    "                         (default is to increment the minor version field).\n" .
    "  --metadata=ID          What to append to the post-release version string like\n" .
    "                         X.Y.Z-ID (default: ${default_post_release_metadata})\n" .
    "  --skip-website         Skip updating the website\n" .
    "  --skip-github [1|0]    Skip anything having to do with GitHub\n" .
    "                         GitHub is used to determine if the release is the\n" .
    "                         highest version and if --skip-github 1 is passed it will\n" .
    "                         be assumed it's always the highest version. Passing 0\n" .
    "                         forces it to consider this to be a update to an earlier\n" .
    "                         micro series, so latest-release and vX aren't moved.\n" .
    "  --upload-artifacts     Check GitHub for finished workflows started during the\n" .
    "                         release. If any workflows are finished, download,\n" .
    "                         repackage, and upload the results to GitHub. This\n" .
    "                         doesn't run any steps, but still requires the WORKSPACE\n" .
    "                         and VERSION arguments and accepts and uses other\n" .
    "                         relevant options.\n" .
    "  --update-authors       Just update the AUTHORS file like in a release.\n" .
    "                         This doesn't run any release steps and doesn't require\n" .
    "                         the WORKSPACE or VERSION arguments.\n" .
    "  --update-ace-tao       Update acetao.ini to the latest ACE/TAO releases.\n" .
    "                         This doesn't run any release steps or require the\n" .
    "                         WORKSPACE or VERSION arguments.\n" .
    "  --cherry-pick-prs PR.. git cherry-pick from the given GitHub PRs.\n" .
    "                         This doesn't run any release steps or require the\n" .
    "                         WORKSPACE or VERSION arguments.\n" .
    "\n" .
    "Environment Variables:\n" .
    "  GITHUB_TOKEN           GitHub token with repo access to publish release on\n" .
    "                         GitHub.\n" .
    "  READ_THE_DOCS_TOKEN    Access token for Read the Docs Admin\n" .
    "\n" .
    "Step Expressions\n" .
    "  The STEPS argument accepts a specific notation for what steps to run. They\n" .
    "  work like a bitmap, with subexpressions enabling or disabling steps. Later\n" .
    "  subexpressions can overrule earlier ones. The initial list of steps are all\n" .
    "  disabled at the beginning unless the first subexpression is negative (starts\n" .
    "  with ^), then it starts with all steps enabled.\n" .
    "\n" .
    "  If that doesn't make sense, here are some examples:\n" .
    "    5\n" .
    "      Just do step 5\n" .
    "    3-7\n" .
    "      Do steps 3, 4, 5, 6, and 7\n" .
    "    -8\n" .
    "      Do steps up to and including step 8 and stop\n" .
    "    8-\n" .
    "      Do step 8 and all the steps after that\n" .
    "    ^5\n" .
    "      Do all steps except 5\n" .
    "    ^5-7\n" .
    "      Do all steps except 5, 6, and 7\n" .
    "\n" .
    "  Finally you can combine subexpressions by delimiting them with commas:\n" .
    "    1,2,3\n" .
    "      Do steps 1, 2, and 3\n" .
    "    ^5-,10\n" .
    "      Don't do step 5 or any step after that, except for 10\n" .
    "    3-20,^5-7,^14\n" .
    "      Do steps 3 through 20, except for steps 5, 6, 7, and 14\n";
}

sub remove_end_slash {
  my $val = shift;
  if ($val =~ /^(.*)\/$/) {
    $val = $1
  }
  return $val;
}

sub normalizePath {
  my $val = shift;
  if ($val =~ /../) {
    $val = Cwd::abs_path($val);
  }
  return remove_end_slash($val);
}

sub run_command {
  return !command_utils::run_command(@_,
    script_name => 'gitrelease.pl',
    verbose => 1,
  );
}

sub git {
  my $args = shift();
  my $exit_statuses = shift() // [0];
  return command_utils::run_command(['git', @{$args}], @_,
    script_name => 'gitrelease.pl',
    verbose => 1,
    autodie => 1,
    ignore => $exit_statuses,
  );
}

sub yes_no {
  my $message = shift;
  print("$message [y/n] ");
  while (<STDIN>) {
    chomp;
    if ($_ eq "n") {
      return 0;
    }
    elsif ($_ eq "y") {
      return 1;
    }
    else {
      print "Please answer y or n. ";
    }
  }
}

sub read_file {
  my $path = shift();

  open(my $fh, '<', $path) or trace("Couldn't open file $path: $!");
  my $text = do { local $/; <$fh> };
  close($fh);

  return $text;
}

sub write_file {
  my $path = shift();

  open(my $fh, '>', $path) or trace("Couldn't open file $path: $!");
  print $fh (@_);
  close($fh);
}

my %dummy_release_files = ();

sub create_dummy_release_file {
  my $path = shift();

  my $filename = basename($path);
  print "Creating dummy $filename because of mock release\n";
  $dummy_release_files{$filename} = 1;
  open(my $fh, '>', $path) or trace("Couldn't open file $path: $!");
  print $fh "This is a dummy file because the release was mocked\n";
  close($fh);
}

sub new_pithub {
  my $settings = shift();
  my %args = @_;
  my $needs_token = $args{needs_token} // 0;
  my $user = $args{user};
  my $repo = $args{repo};

  if (defined($user) || defined($repo)) {
    # We need to create another Pithub object, make a copy of settings for this.
    $settings = {%{$settings}};
    $settings->{github_user} = $user if (defined($user));
    $settings->{github_repo} = $repo if (defined($repo));
  }

  return $settings if ($settings->{skip_github});

  if ($needs_token) {
    if (!defined($settings->{github_token})) {
      trace("GITHUB_TOKEN must be defined");
    }

    $settings->{pithub} = Pithub->new(
      user => $settings->{github_user},
      repo => $settings->{github_repo},
      token => $settings->{github_token},
    );
  }
  else {
    $settings->{pithub} = Pithub->new(
      user => $settings->{github_user},
      repo => $settings->{github_repo},
    );
  }

  return $settings;
}

sub check_pithub_response {
  my $response = shift();
  my $extra_msg = shift();
  my $url = shift() // 'no url';

  unless ($response->is_success) {
    trace("HTTP issue while using PitHub (", $url, "): \"",
      $response->status_line(), "\"$extra_msg\n");
  }
}

sub check_pithub_result {
  my $result = shift();
  my $extra_msg = shift() // '';

  if ($result->isa('Pithub::Result')) {
    check_pithub_response($result->response, $extra_msg, $result->request->uri());
  }
  elsif ($result->isa('Pithub::Response')) {
    check_pithub_response($result, $extra_msg);
  }
  else {
    trace('Argument is not a Pithub::Result or Pithub::Response');
  }
}

sub read_json_file {
  my $path = shift();

  return decode_json(read_file($path));
}

sub write_json_file {
  my $path = shift();
  my $what = shift();

  # Writes indented, space-separated JSON in a reproducible order
  write_file($path, JSON::PP->new->pretty->canonical->encode($what));
}

sub expand_releases {
  my $releases = shift();
  for my $release (@{$releases}) {
    $release->{version} = parse_version($release->{version});
  }
  return $releases;
}

sub compress_releases {
  my $releases = shift();

  # Make a copy and replace the parsed version hashes with the version strings
  my @copy = @{dclone($releases)};
  for my $release (@copy) {
    $release->{version} = $release->{version}->{string};
  }
  return \@copy;
}

sub write_releases {
  my $path = shift();
  my $releases_ref = shift();

  write_json_file($path, compress_releases($releases_ref));
}

sub write_workspace_info {
  my $settings = shift();

  write_json_file($settings->{workspace_info_file_path}, {
    mock => $settings->{mock},
    micro => $settings->{micro},
    version => $settings->{version},
    next_version => $settings->{next_version},
    is_highest_version => $settings->{is_highest_version},
    is_highest_in_major => $settings->{is_highest_in_major},
    force_not_highest_version => $settings->{force_not_highest_version},
    release_occurred => $settings->{release_occurred},
  });
}

sub compare_workspace_info {
  my $settings = shift();
  my $info = shift();
  my $key = shift();

  if ($settings->{$key} ne $info->{$key}) {
    print STDERR "Workspace has \"$info->{$key}\" for $key, but we expected \"$settings->{$key}\"\n";
    return 1;
  }
  return 0;
}

sub is_highest_in_major {
  my $settings = shift();
  my $previous_releases = shift();

  my @same_major = grep {
    $_->{version}->{major} == $settings->{parsed_version}->{major}
  } @{$previous_releases};
  return scalar(@same_major) == 0 ||
    version_greater_equal($settings->{parsed_version}, $same_major[0]->{version});
}

sub check_workspace {
  my $settings = shift();

  if (!-d $settings->{workspace}) {
    print("Creating workspace directory \"$settings->{workspace}\"\n");
    if (!make_path($settings->{workspace})) {
      trace("Failed to create workspace: \"$settings->{workspace}\"");
    }
  }

  if (-f $settings->{workspace_info_file_path}) {
    my $info = read_json_file($settings->{workspace_info_file_path});

    my $invalid = 0;
    $invalid |= compare_workspace_info($settings, $info, 'mock');
    $invalid |= compare_workspace_info($settings, $info, 'micro');
    $invalid |= compare_workspace_info($settings, $info, 'version');
    $invalid |= compare_workspace_info($settings, $info, 'next_version');
    $invalid |= compare_workspace_info($settings, $info, 'force_not_highest_version');
    if ($invalid) {
      trace("Inconsistent with existing workspace, see above for details");
    }

    $settings->{is_highest_version} = $info->{is_highest_version};
    $settings->{is_highest_in_major} = $info->{is_highest_in_major} //
      (!$info->{force_not_highest_version} &&
        is_highest_in_major($settings, get_releases($settings)));
    if ($info->{force_not_highest_version} && $info->{is_highest_version}) {
      trace("force_not_highest_version and is_highest_version can't both be true");
    }
    if ($info->{release_occurred}) {
      print("Release occurred flag set, assuming $info->{version} was released!\n");
    }
    $settings->{release_occurred} = $info->{release_occurred};
  }
  else {
    my $previous_releases = get_releases($settings);
    $settings->{is_highest_version} = scalar(@{$previous_releases}) == 0 ||
      version_greater_equal($settings->{parsed_version},
        $previous_releases->[0]->{version});
    $settings->{is_highest_in_major} = is_highest_in_major($settings, $previous_releases);
    if ($settings->{force_not_highest_version}) {
      $settings->{is_highest_version} = 0;
      $settings->{is_highest_in_major} = 0;
    }
    $settings->{release_occurred} = 0;
    write_workspace_info($settings);
  }
}

sub download {
  my $url = shift();
  my %args = @_;

  my $agent = LWP::UserAgent->new();
  if ($args{curl_user_agent}) {
    $agent->agent('curl/7.71.0');
  }

  my @header = ();
  my $req_content = undef;

  if (exists($args{token})) {
    push(@header, Authorization => "Token $args{token}");
  }

  if (exists($args{req_json_ref})) {
    $args{req_content_ref} = [$json_mime, JSON::PP::encode_json($args{req_json_ref})];
  }
  if (exists($args{req_content_ref})) {
    push(@header, 'Content-Type' => $args{req_content_ref}->[0]);
    $req_content = $args{req_content_ref}->[1];
  }

  my $method = $args{method} // 'GET';
  my $request = HTTP::Request->new($method, $url, \@header, $req_content);

  my $to = "";
  my $content_file = undef;
  if (exists($args{save_path})) {
    $content_file = $args{save_path};
    $to = " to \"$args{save_path}\"";
  }

  print("Downloading ($method) $url$to...\n");
  if ($args{debug}) {
    print($request->as_string());
  }
  my $response = $agent->request($request, $content_file);
  if ($args{debug}) {
    print($response->as_string());
  }

  my @redirects = $response->redirects();
  if ($response->code() == 403 && scalar(@redirects) && $args{redirect_retry_no_auth}) {
    # Workaround redirect to real artifact URL failing because of authorization:
    # https://github.com/orgs/community/discussions/88698
    $request->remove_header('Authorization');
    $request->uri($redirects[$#redirects]->header('Location'));
    if ($args{debug}) {
      print($request->as_string());
    }
    $response = $agent->request($request, $content_file);
    if ($args{debug}) {
      print($response->as_string());
    }
  }

  if (exists($args{response_ref})) {
    ${$args{response_ref}} = $response;
  }
  if (!$response->is_success()) {
    print STDERR "ERROR: ", $response->status_line(), "\n";
    print STDERR "CONTENT TYPE: ", $response->content_type(), "\n";
    print STDERR "CONTENT ", "=" x 72, "\n", $response->content(),
      "\nEND CONTENT ", "=" x 68, "\n";

    return 0;
  }

  if (exists($args{content_ref})) {
    ${$args{content_ref}} = $response->decoded_content();
  }

  if (exists($args{res_json_ref})) {
    if ($response->content_type() ne $json_mime) {
      print STDERR "ERROR: Expected $json_mime response, not ", $response->content_type(), "\n";
      print STDERR "CONTENT ", "=" x 72, "\n", $response->content(),
        "\nEND CONTENT ", "=" x 68, "\n";
      return 0;
    }
    ${$args{res_json_ref}} = JSON::PP::decode_json($response->content());
  }

  return 1;
}

sub get_current_branch {
  my %args = @_;
  my $opts = '';
  if (!$args{get_hash}) {
    $opts .= ' --abbrev-ref ';
  }
  open(my $fh, "git rev-parse${opts} HEAD|") or trace("git: $!");
  my $branch_name;
  for my $line (<$fh>) {
    chomp($line);
    if ($line =~ /^\S+$/) {
      $branch_name = $line;
    }
  }
  close($fh);
  trace("Couldn't get branch name") if (!$branch_name);
  return $branch_name;
}

sub create_archive {
  my $src_dir = shift();
  my $arc = shift();
  my %args = @_;
  my $exclude = $args{exclude};
  my $no_dir = $args{no_dir} // 0;

  my $arc_name = basename($arc);
  my $src_dir_parent = dirname($src_dir);
  my $src_dir_name = $no_dir ? '.' : basename($src_dir);

  print("  Creating archive $arc_name from $src_dir...\n");

  my $chdir = ChangeDir->new($no_dir ? $src_dir : $src_dir_parent);

  my $cmd;
  if ($arc_name =~ /\.tar\.gz$/) {
    $cmd = ['tar', '--create', '--use-compress-program', 'gzip -9'];
    if (defined($exclude)) {
      for my $e (@{$exclude}) {
        my $copy = "$src_dir_name/$e";
        push(@{$cmd}, '--exclude', $copy);
      }
    }
    push(@{$cmd}, '--file', $arc, $src_dir_name);
  }
  elsif ($arc_name =~ /\.zip$/) {
    $cmd = ['zip', '--quiet', '-9', '--recurse-paths', $arc, $src_dir_name];
    if (defined($exclude)) {
      push(@{$cmd}, '--exclude');
      for my $e (@{$exclude}) {
        my $copy = "./$src_dir_name/$e";
        if (-e $copy && -d $copy) {
          $copy .= '/';
        }
        push(@{$cmd}, $copy);
      }
    }
  }
  else {
    trace("Can't guess archive type from name: $arc_name");
  }

  return run_command($cmd);
}

sub verify_archive {
  my $src_dir = shift();
  my $arc = shift();
  my %args = @_;
  my $exclude = $args{exclude};
  my $remedy_verify = $args{remedy_verify};
  my $zip_file_contents = $args{zip_file_contents};
  my $files_differ_ref = $args{files_differ};

  my $arc_name = basename($arc);
  print("  Verifying that archive $arc_name matches $src_dir...\n");

  my $missing_src_dir = !-d $src_dir;
  print STDERR ("ERROR: verify_archive: $src_dir for $arc doesn't exist\n")
    if ($missing_src_dir && $remedy_verify);
  my $missing_arc = !-f $arc;
  print STDERR ("ERROR: verify_archive: $arc doesn't exist\n")
    if ($missing_arc && $remedy_verify);
  # Rest of the function should probably not use remedy_verify to better inform
  # the user why an archive is being recreated.
  return 0 if ($missing_src_dir || $missing_arc);

  my $src_dir_parent = dirname($src_dir);
  my $src_dir_name = basename($src_dir);
  my $chdir = ChangeDir->new($src_dir_parent);

  my $same_existing_files = 1;
  my @archive_array;

  if ($arc_name =~ /\.tar\.gz$/) {
    # This compares the files in the archive to the source directory
    $same_existing_files = 0
      if (!run_command(['tar', '--compare', '--file', $arc, $src_dir_name]));

    my $listing;
    run_command(['tar', '--list', '--file', $arc, $src_dir_name],
      capture => {stdout => \$listing}, autodie => 1);
    @archive_array = split("\n", $listing);
  }
  elsif ($arc_name =~ /\.zip$/) {
    # This is just a simple integrity check
    run_command(['unzip', '-t', "$arc"], capture => {stdout => undef}) or return 0;

    # This compares the files in the archive to the source directory
    my $listing;
    run_command(['zipinfo', '-1', $arc], capture => {stdout => \$listing}, autodie => 1);
    @archive_array = split("\n", $listing);
    for my $path (@archive_array) {
      if ($path =~ /\/$/) {
        if (!-d $path) {
          print STDERR ("verify_archive: $arc has deleted dir $path\n");
          $same_existing_files = 0;
        }
      }
      elsif (-f $path) {
        if ($zip_file_contents && !run_command("unzip -p $arc $path | diff --brief $path -")) {
          $same_existing_files = 0
        }
      }
      else {
        print STDERR ("verify_archive: $arc has deleted file $path\n");
        $same_existing_files = 0;
      }
    }
  }
  else {
    trace("Can't guess archive type from name: $arc_name");
  }

  my %excluded;
  if (defined($exclude)) {
    for my $e (@{$exclude}) {
      $excluded{"$src_dir_name/$e"} = undef;
    }
  }

  # The previous checks checked that the existing files from the archive
  # matched, this checks for files that should or shouldn't be in the archive.
  my $missing_success = 1;
  my %archive_hash;
  for my $path (@archive_array) {
    $path =~ s/\/$//;
    $archive_hash{$path} = undef;
  }
  find(sub {
    my $path = $File::Find::name;
    my $is_excluded = exists($excluded{$path});
    if (exists($archive_hash{$path})) {
      if ($is_excluded) {
        print STDERR ("$path should've been excluded from $arc_name\n");
        $missing_success = 0;
      }
    }
    elsif (!$is_excluded) {
      print STDERR ("$path could not be found in $arc_name\n");
      $missing_success = 0;
    }
  }, $src_dir_name);

  my $files_same = $same_existing_files && $missing_success;
  if ($files_differ_ref) {
    ${$files_differ_ref} = !$files_same;
  }
  return $files_same;
}

sub extract_archive {
  my $arc = shift();
  my $dst_dir = shift();

  my $arc_name = basename($arc);
  my $chdir = ChangeDir->new($dst_dir);

  my $cmd;
  if ($arc_name =~ /\.zip$/) {
    $cmd = ['unzip', $arc];
  }
  else {
    trace("Can't guess archive type from name: $arc_name");
  }

  return run_command($cmd);
}

sub get_actions_url {
  my $settings = shift();

  my $ph = $settings->{pithub};
  return "/repos/$ph->{user}/$ph->{repo}/actions";
}

sub get_run_url {
  my $settings = shift();
  my $name = shift();

  return get_actions_url($settings) . "/workflows/$name.yml";
}

sub trigger_workflow_run {
  my $settings = shift();
  my $name = shift();

  # https://docs.github.com/en/rest/actions/workflows#create-a-workflow-dispatch-event
  my $response = $settings->{pithub}->request(
    method => 'POST',
    path => get_run_url($settings, $name) . '/dispatches',
    data => {
      ref => $settings->{git_tag},
    },
  );
  check_pithub_result($response);

  # This isn't mandated anywhere, it's just a precaution.
  print("Giving GitHub time to process...\n");
  sleep(5);
}

sub get_last_workflow_run {
  my $settings = shift();
  my $name = shift();

  # https://docs.github.com/en/rest/actions/workflow-runs?apiVersion=2022-11-28#list-workflow-runs-for-a-workflow
  my $response = $settings->{pithub}->request(
    method => 'GET',
    path => get_run_url($settings, $name) . '/runs',
    params => {
      branch => $settings->{git_tag},
    },
  );
  check_pithub_result($response);

  my $run = $response->content->{workflow_runs}->[0];
  if ($run) {
    print("Last workflow run for $name on $settings->{git_tag} was $run->{html_url}\n");
  }
  else {
    print("No workflow run found for $name on $settings->{git_tag}!\n");
  }
  return $run;
}

sub get_upload_release {
  my $settings = shift();
  my $workflow = shift();

  # The interop repos take uploads in the release marked as Latest, which is
  # the one open for the current test cycle. Our own artifacts go in the
  # release for this version.
  my $ph = $settings->{pithub};
  my $which = $workflow->{upload_to_latest} ? 'latest' : "tags/$settings->{git_tag}";
  my $response = $ph->request(
    method => 'GET',
    path => "/repos/$ph->{user}/$ph->{repo}/releases/$which",
  );
  if (!$response->success) {
    print("Couldn't get the $which release of $ph->{user}/$ph->{repo}: ",
      $response->response->status_line, "\n");
    return undef;
  }
  return $response->content;
}

sub replace_opendds_build_records {
  my $body = shift();
  my $records = shift();

  # Drop earlier OpenDDS build records. A record goes from its "### `opendds"
  # heading to the next heading outside of a code block.
  my $new = join("\n\n", map { my $r = $_; $r =~ s/^\s+|\s+$//g; $r } @{$records});
  my @kept;
  my $in_record = 0;
  my $fence;
  my $inserted = 0;
  for my $line (split(/\r?\n/, $body // '', -1)) {
    if (!defined($fence) && $line =~ /^#{1,3} /) {
      $in_record = $line =~ /^### `opendds/i;
      if ($in_record && !$inserted) {
        # Put the new records where the first old one was
        push(@kept, $new, '');
        $inserted = 1;
      }
    }
    if ($line =~ /^\s*(`{3,}|~{3,})(.*)$/) {
      my ($marker, $rest) = ($1, $2);
      if (!defined($fence)) {
        $fence = $marker;
      }
      elsif (substr($marker, 0, 1) eq substr($fence, 0, 1) &&
          length($marker) >= length($fence) && $rest =~ /^\s*$/) {
        $fence = undef;
      }
    }
    push(@kept, $line) if (!$in_record);
  }
  my $result = join("\n", @kept);
  $result =~ s/\s+$//;
  if (!$inserted && length($new)) {
    $result = length($result) ? "$result\n\n$new" : $new;
  }
  $result =~ s/\n{3,}/\n\n/g;
  return "$result\n";
}

sub update_interop_release_notes {
  my $settings = shift();
  my $release = shift();
  my $record_paths = shift();

  my @records = map { read_file($_) } @{$record_paths};

  # Get the release notes again in case someone else changed them since the upload started
  my $latest = $settings->{pithub}->repos->releases->get(release_id => $release->{id});
  check_pithub_result($latest);
  $release = $latest->content;
  my $old = $release->{body} // '';
  my $new = replace_opendds_build_records($old, \@records);
  my $normalized_old = $old;
  $normalized_old =~ s/\r\n/\n/g;
  if ($new eq $normalized_old) {
    print("The release notes already have the OpenDDS build record\n");
    return;
  }

  print("Release notes for $release->{html_url} with the new OpenDDS build record:\n",
    "-" x 80, "\n$new", "-" x 80, "\n");
  if (!yes_no("Update the release notes?")) {
    print("Add the build record by hand from:\n", map({"  $_\n"} @{$record_paths}));
    return;
  }
  my $result = $settings->{pithub}->repos->releases->update(
    release_id => $release->{id},
    data => {body => $new},
  );
  check_pithub_result($result);
}

sub upload_artifacts_from_workflow {
  my $settings = shift();
  my $workflow = shift();

  print("\n$workflow->{name}:\n");
  my $ws_subdir = "$settings->{workspace}/$workflow->{name}";
  if (-d $ws_subdir) {
    remove_tree($ws_subdir);
  }
  mkdir($ws_subdir) or trace("mkdir $ws_subdir failed: $!");

  my $ph = $settings->{pithub};
  my $actions_url = get_actions_url($settings);

  # Get the last run, but only if it was successful
  my $run = get_last_workflow_run($settings, $workflow->{name});
  if (!defined($run)) {
    return 0;
  }
  if ($run->{status} ne 'completed') {
    print("Its status is $run->{status}, run this again when it finishes successfully.\n");
    return 0;
  }
  if ($run->{conclusion} ne 'success') {
    print("Its conclusion is $run->{conclusion}, try rerunning the specific job that failed?\n");
    return 0;
  }

  # Get the release of the repo to upload to
  my $upload_settings = $settings;
  if (defined($workflow->{pithub_override})) {
    my %override = %{$workflow->{pithub_override}};
    if ($settings->{mock}) {
      # Upload to the mock organization's fork instead of the real repo
      $override{user} = $settings->{github_user};
    }
    $upload_settings = new_pithub($settings, %override, needs_token => 1);
  }
  my $upload_release = get_upload_release($upload_settings, $workflow);
  return 0 if (!defined($upload_release));
  print("Uploading to $upload_release->{html_url}\n");
  if (defined($workflow->{confirm}) &&
      !$workflow->{confirm}($upload_settings, $workflow, $upload_release)) {
    print("Skipping $workflow->{name}\n");
    return 0;
  }

  # Get the artifacts from that run
  my $response = $ph->request(
    method => 'GET',
    path => "$actions_url/runs/$run->{id}/artifacts",
  );
  check_pithub_result($response);
  my @artifacts;
  for my $artifact (@{$response->content->{'artifacts'}}) {
    print("FOUND ID: $artifact->{id} NAME: $artifact->{name}\n");
    my $filename = "$artifact->{name}.zip";
    push(@artifacts, {
      id => $artifact->{id},
      name => $artifact->{name},
      filename => $filename,
      path => "$ws_subdir/$filename",
    });
  }
  for my $artifact (@artifacts) {
    print("Getting $artifact->{filename}...\n");
    download("$ph->{api_uri}$actions_url/artifacts/$artifact->{id}/zip",
      token => $ph->{token},
      save_path => $artifact->{path},
      redirect_retry_no_auth => 1,
    ) or trace("Could not download $artifact->{name}");
  }

  # Get existing aritfacts in the release
  my $assets_ph = $upload_settings->{pithub}->repos->releases->assets;
  my $assets_result = $assets_ph->list(release_id => $upload_release->{id});
  check_pithub_result($assets_result);
  my @existing_assets = ();
  while (my $existing_asset = $assets_result->next) {
    push(@existing_assets, $existing_asset->{name});
  }

  # Prepare and archive
  my @to_upload = ();
  my @records = ();
  for my $artifact (@artifacts) {
    my $os_name;
    if ($artifact->{name} =~ $workflow->{artifact_re}) {
      $os_name = $1;
    }
    else {
      trace("Unexpected artifact name: $artifact->{name}");
    }
    my $name = $workflow->{arc_name}($upload_settings, $workflow, $os_name);
    my $dir_path = "$ws_subdir/$name";
    if (!-d $dir_path) {
      mkdir($dir_path) or trace("mkdir $dir_path failed: $!");
    }

    print("Unzipping $artifact->{filename} to $name...\n");
    extract_archive($artifact->{path}, $dir_path) or
      trace("Extract artifact failed");

    $workflow->{prepare}($upload_settings, $workflow, $os_name, $dir_path, \@records);

    print("Archiving $name...\n");
    my $arc_ext;
    if ($os_name =~ /windows/i || $workflow->{always_zip}) {
      $arc_ext = '.zip';
    }
    elsif ($os_name =~ /linux/i) {
      $arc_ext = '.tar.gz';
    }
    else {
      trace("Can't derive archive type from artifact name: $os_name (new OS?)");
    }
    my $arc = $dir_path . $arc_ext;
    my $filename = "$name$arc_ext";
    my $filename_re = quotemeta($filename);
    if (grep(/^$filename_re$/, @existing_assets)) {
      print("Skipping $filename, it's already uploaded\n");
    }
    else {
      create_archive($dir_path, $arc, no_dir => $workflow->{no_dir}) or
        trace("Failed to create archive $arc");
      push(@to_upload, $arc);
    }
  }

  print("Upload to Github\n");
  my %asset_details;
  read_assets($upload_settings, \@to_upload, \%asset_details);
  if (defined($workflow->{before_upload})) {
    $workflow->{before_upload}($upload_settings, $workflow,
      \@to_upload, \%asset_details, $upload_release->{id});
  }
  github_upload_assets($upload_settings, \@to_upload, \%asset_details, $upload_release->{id},
    "\nGithub upload failed, try again");

  if (defined($workflow->{after_upload})) {
    $workflow->{after_upload}($upload_settings, $workflow, $upload_release, \@records);
  }

  return 1;
}

my $shapes_workflow = 'ishapes';
my $rtps_interop_test_workflow = 'dds-rtps';
my $xtypes_interop_test_workflow = 'dds-xtypes';

# The OMG interop repos (omg-dds/dds-rtps and omg-dds/dds-xtypes) have the same
# process for uploading executables. The workflows build one executable named
# like opendds-X.Y.Z_KIND_OS and a build record for the release notes.
sub interop_workflow {
  my $name = shift();
  my $kind = shift();

  return {
    name => $name,
    pithub_override => {user => 'omg-dds', repo => $name},
    upload_to_latest => 1,
    no_dir => 1,
    always_zip => 1,
    artifact_re => qr/_${kind}_(\w+)$/,
    arc_name => sub {
      my $settings = shift();
      my $workflow = shift();
      my $os_name = shift();

      return lc("${base_name_prefix}$settings->{version}_${kind}_${os_name}");
    },
    confirm => sub {
      my $settings = shift();
      my $workflow = shift();
      my $release = shift();

      my $repo_url = "https://github.com/$settings->{github_user}/$name";
      print(
        "$name only accepts new executables until the deadlines of the open test cycle.\n",
        "Check them in the release notes of $release->{html_url}\n",
        "and in the \"Release: ...\" announcement issue, and the rules in\n",
        "$repo_url/blob/master/RELEASE_PROCESS.md\n");
      return yes_no("Upload to \"$release->{name}\"?");
    },
    prepare => sub {
      my $settings = shift();
      my $workflow = shift();
      my $os_name = shift();
      my $dir_path = shift();
      my $records = shift();

      my $name = $workflow->{arc_name}($settings, $workflow, $os_name);
      my $exec = "$dir_path/$name";
      $exec .= '.exe' if ($os_name =~ /windows/i);
      trace("Expected $exec in the artifact") if (!-f $exec);
      if ($os_name =~ /linux/i) {
        chmod(0755, $exec) or trace("Failed to chmod $exec: $!");
      }

      # The build record goes in the release notes, not in the archive
      my $record = "$dir_path/${name}_build_record.md";
      if (-f $record) {
        my $moved = dirname($dir_path) . "/${name}_build_record.md";
        rename($record, $moved) or trace("Failed to move $record: $!");
        push(@{$records}, $moved);
      }
      else {
        print("WARNING: No build record in the artifact, add one to the release notes by hand\n");
      }
    },
    before_upload => sub {
      my $settings = shift();
      my $workflow = shift();
      my $to_upload = shift();
      my $asset_details = shift();
      my $release_id = shift();

      # Remove ONLY existing OpenDDS assets of other versions, since the test
      # workflow expects one executable per vendor.
      my $current = lc("${base_name_prefix}$settings->{version}_");
      my $assets_ph = $settings->{pithub}->repos->releases->assets;
      my $result = $assets_ph->list(release_id => $release_id);
      check_pithub_result($result);
      my @assets_to_remove = ();
      while (my $existing_asset = $result->next) {
        my $asset_name = $existing_asset->{name};
        if ($asset_name =~ /^opendds/i && index(lc($asset_name), $current) != 0) {
          push(@assets_to_remove, [$asset_name, $existing_asset->{id}]);
        }
      }
      foreach my $asset (@assets_to_remove) {
        print("Remove existing asset $asset->[0]\n");
        check_pithub_result($assets_ph->delete(asset_id => $asset->[1]));
      }
    },
    after_upload => sub {
      my $settings = shift();
      my $workflow = shift();
      my $release = shift();
      my $records = shift();

      update_interop_release_notes($settings, $release, $records) if (@{$records});
    },
  };
}

my @workflows = (
  {
    name => $shapes_workflow,
    artifact_re => qr/^(.*)_artifact$/,
    arc_name => sub {
      my $settings = shift();
      my $workflow = shift();
      my $os_name = shift();

      return "ShapesDemo-${base_name_prefix}$settings->{version}-$os_name";
    },
    prepare => sub {
      my $settings = shift();
      my $workflow = shift();
      my $os_name = shift();
      my $dir_path = shift();

      my $ishapes_src = 'examples/DCPS/ishapes';
      my @files = (
        "$ishapes_src/SHAPESDEMO_README",
      );
      for my $file (@files) {
        my $filename = basename($file);
        copy($file, "$dir_path/$filename") or trace("copy $filename failed: $!");
      }

      if ($os_name =~ /linux/i) {
        chmod(0755, "$dir_path/ishapes") or trace("Failed to chmod ishapes: $!");
      }
    }
  },
  interop_workflow($rtps_interop_test_workflow, 'shape_main'),
  interop_workflow($xtypes_interop_test_workflow, 'test_main'),
);

sub upload_artifacts {
  my $settings = shift();

  my @pending = ();
  foreach my $workflow (@workflows) {
    if (!upload_artifacts_from_workflow($settings, $workflow)) {
      push(@pending, $workflow->{name});
    }
  }
  if (@pending) {
    print("\nNot uploaded: ", join(', ', @pending), "\n");
  }
}

sub cherry_pick_prs {
  my $settings = shift();
  if (scalar(@_) == 0) {
    arg_error("Expecting PR arguments");
  }

  $settings = new_pithub($settings);

  foreach my $prnum (@_) {
    print("Cherry picking PR #$prnum\n");
    my $result = $settings->{pithub}->pull_requests->commits(pull_request_id => $prnum);
    check_pithub_result($result);
    my $first_commit = $result->content->[0]->{sha};
    my $last_commit = $result->content->[-1]->{sha};
    run_command(['git', 'cherry-pick', "$first_commit^..$last_commit"], autodie => 1)
  }
}

my $step_subexpr_re = qr/(\^?)(\d*)(-?)(\d*)/;
my $step_expr_re = qr/^${step_subexpr_re}(,${step_subexpr_re})*$/;

sub parse_step_expr {
  my ($no_steps, $expr) = @_;
  if (not ($expr =~ $step_expr_re)) {
    die "Invalid Steps: $expr, see --help for the notation";
  }

  my %tmp_steps = ();
  foreach my $i (1..$no_steps) {
    $tmp_steps{$i} = 0;
  }
  my $first = 1;

  foreach my $subexpr (split(/,/, $expr)) {
    if (not $subexpr) {
      die "Invalid Steps: $expr, see --help for the notation";
    }
    $subexpr =~ $step_subexpr_re;

    my $negative = $1;
    # If first element is negative, then the expression is negative overall,
    # start with all steps.
    # If not, then the expression is positive overall, start with nothing.
    if ($negative && $first) {
      foreach my $i (1..$no_steps) {
        $tmp_steps{$i} = 1;
      }
    }
    $first = 0;

    my $x;
    if ($2) {
      $x = int($2);
      if ($x > $no_steps) {
        die "$x is greater than the total number of steps, $no_steps";
      }
    }
    else {
      $x = 1;
    }

    my $range = $3;

    my $y;
    if ($4) {
      $y = int($4);
      if ($y > $no_steps) {
        die "$y is greater than the total number of steps, $no_steps";
      }
      if ($x > $y) {
        die "Invalid range in steps: $x-$y";
      }
    }
    elsif ($range) {
      $y = $no_steps;
    }
    else {
      $y = $x;
    }

    # Apply The Subexpression
    foreach my $i ($x..$y) {
      $tmp_steps{$i} = $negative ? 0 : 1;
    }
  }

  my @steps = ();
  foreach my $i (0..$no_steps) {
    push(@steps, $i) if ($tmp_steps{$i});
  }

  return @steps;
}

sub parse_release_tag {
  my $tag = shift();

  my $parsed;
  if ($tag =~ /^v(.*)$/) {
    $parsed = parse_version($1) if $1;
    $parsed->{tag_name} = $tag if $parsed;
  } elsif ($tag =~ /^DDS-(.*)$/) {
    $parsed = parse_version($1) if $1;
    $parsed->{tag_name} = $tag if $parsed;
  }
  if (!$parsed) {
    trace("Invalid release tag name: $tag");
  }
  return $parsed;
}

sub get_github_releases {
  my $settings = shift();

  my $release_list = $settings->{pithub}->repos->releases->list();
  check_pithub_result($release_list);

  return $release_list;
}

sub get_releases {
  my $settings = shift();

  if (!defined($settings->{pithub})) {
    return [{
      version => $zero_version,
      published_at => '2001-09-09T01:46:40',
      html_url => 'https://opendds.org',
      assets => [],
    }];
  }

  my $release_list = get_github_releases($settings);

  my @releases = ();
  while (my $release = $release_list->next) {
    next if $release->{prerelease};
    my $parsed = parse_release_tag($release->{tag_name});
    my @assets = ();
    for my $asset (@{$release->{assets}}) {
      if ($asset->{name} !~ /tar\.gz|zip$/) {
        next;
      }
      push(@assets, {
        name => $asset->{name},
        browser_download_url => $asset->{browser_download_url},
      });
    }
    # Sort by reverse name to put zip files first for the website
    @assets = sort { $b->{name} cmp $a->{name} } @assets;
    push(@releases, {
      version => $parsed,
      published_at => $release->{published_at},
      html_url => $release->{html_url},
      assets => \@assets,
    });
  }

  my @sorted = sort { version_cmp($b->{version}, $a->{version}) } @releases;
  return \@sorted;
}

sub update_ace_tao {
  my $settings = shift();
  $settings = new_pithub($settings, user => 'DOCGroup', repo => 'ACE_TAO');

  my $doc_repo = $settings->{pithub}->repos->get()->content->{clone_url};
  my @arc_exts = ('zip', 'tar.gz', 'tar.bz2');
  my $ini_path = 'acetao.ini';
  my $update_branch = "workflows/update-ace-tao";

  # Get the ACE/TAO repos/branches we're interested in
  my ($section_names, $sections) = read_ini_file($ini_path);
  my @ace_tao_versions;
  for my $name (@{$section_names}) {
    my $sec = $sections->{$name};
    my $ace_tao_version = {
      name => $name,
      current => $sec->{version},
      hold => 0,
      %{$sec}
    };
    if (!$sec->{hold}) {
      my $ver = parse_version($sec->{version});
      my $plus = $ver->{minor} + 1;
      $ace_tao_version->{next_minor} = parse_version("$ver->{major}.$plus.$ver->{micro}");
    }
    push(@ace_tao_versions, $ace_tao_version);
  }

  # Get all the ACE/TAO releases
  my $release_list = get_github_releases($settings);
  my @releases = ();
  while (my $release = $release_list->next) {
    next if ($release->{prerelease});
    next if ($release->{tag_name} !~ /^ACE\+TAO-(\d+_\d+_\d+)$/);
    my $ver = $1;
    $ver =~ s/_/./g;
    push(@releases, {
      version => parse_version($ver),
      release => $release,
    });
  }
  my @sorted = sort { version_cmp($b->{version}, $a->{version}) } @releases;

  my @updated;
  for my $ace_tao_version (@ace_tao_versions) {
    print("$ace_tao_version->{name} currently $ace_tao_version->{current}\n");
    if ($ace_tao_version->{hold}) {
      print("Hold there for now\n");
      next;
    }

    # Find versions that match ace_tao_versions. This is the first one that's
    # less than MAJOR.MINOR+1.MICRO.
    for my $r (@sorted) {
      if (version_lesser($r->{version}, $ace_tao_version->{next_minor})) {
        my $version = $r->{version}->{string};
        if ($ace_tao_version->{version} ne $version) {
          print("Will update to $version\n");
          push(@updated, $ace_tao_version);
        }
        else {
          print("$ace_tao_version->{version} is the newest\n");
        }
        $ace_tao_version->{version} = $version;
        $ace_tao_version->{url} = $r->{release}->{html_url};

        # Get the filenames, URLs, and checksums for each asset.
        my $prefix = quotemeta("ACE+TAO-src-$version.");
        for my $asset (@{$r->{release}->{assets}}) {
          next if ($asset->{name} !~ /^$prefix(.*)$/);
          my $ext = $1;
          my $ext_re = quotemeta($ext);
          if (grep(/^$ext_re$/, @arc_exts)) {
            $ace_tao_version->{"$ext-filename"} = $asset->{name};
            $ace_tao_version->{"$ext-url"} = $asset->{browser_download_url};
          }
          elsif ($ext =~ /^(.*)\.md5$/) {
            my $about_ext = $1;
            my $about_ext_re = quotemeta($about_ext);
            if (grep(/^$about_ext_re$/, @arc_exts)) {
              my $content;
              if (!download($asset->{browser_download_url}, content_ref => \$content)) {
                trace("Couldn't get file from $asset->{browser_download_url}");
              }
              $ace_tao_version->{"$about_ext-md5"} = substr($content, 0, 32);
            }
            else {
              print("Ignored $asset->{name}\n");
            }
          }
          else {
            print("Ignored $asset->{name}\n");
          }
        }

        last;
      }
    }
  }

  # Print the INI file
  open(my $ini_fh, '>', $ini_path) or trace("Could not open $ini_path: $!");
  print $ini_fh (
    "# This file contains the common info for ACE/TAO releases. Insead of editing\n",
    "# this directly, run:\n",
    "#   tools/scripts/gitrelease.pl --update-ace-tao\n");
  for my $ace_tao_version (@ace_tao_versions) {
    print $ini_fh ("\n[$ace_tao_version->{name}]\n");
    for my $key ('hold', 'desc', 'version', 'repo', 'branch', 'url') {
      print $ini_fh ("$key=$ace_tao_version->{$key}\n");
    }
    for my $ext (@arc_exts) {
      for my $suffix ('filename', 'url', 'md5') {
        my $key = "$ext-$suffix";
        print $ini_fh ("$key=$ace_tao_version->{$key}\n");
      }
    }
  }
  close($ini_fh);

  if (@updated) {
    my $long_desc = "Updated:\n";
    my @versions;

    for my $ace_tao_version (@updated) {
      # For Commit/PR Message
      push(@versions, $ace_tao_version->{version});
      $long_desc .= "- $ace_tao_version->{desc} from $ace_tao_version->{current} " .
          "to [$ace_tao_version->{version}]($ace_tao_version->{url}).\n";

      # Print news file
      write_file("docs/news.d/automated-update-$ace_tao_version->{name}.rst",
        "# This file was generated by tools/scripts/gitrelease.pl. It can be edited, but\n",
        "# if there is another release for $ace_tao_version->{name}, the automated PR\n",
        "# will overwrite this file.\n",
        ".. news-prs: none\n",
        ".. news-start-section: Platform Support and Dependencies\n",
        ".. news-start-section: ACE/TAO\n",
        "- Updated $ace_tao_version->{desc} from $ace_tao_version->{current} " .
          "to `$ace_tao_version->{version} <$ace_tao_version->{url}>`__.\n",
        ".. news-end-section\n",
        ".. news-end-section\n");
    }

    # Prepare Commit and PR Messages
    my $short_desc = 'Update ACE/TAO to ' . join(", ", @versions);
    my $full_desc = "$short_desc\n\n$long_desc";
    print("Markdown summary for commit and PR:\n$full_desc");
    if ($ENV{GITHUB_WORKSPACE}) {
      # Write the commit/PR message only if the update branch doesn't already
      # exist or the acetao.ini on the update branch is different. We're
      # assuming if it's different, then this one is correct and that one is
      # out of date. The branch will be forcefully rewritten.
      my $file = "file";
      git(['pull', $settings->{remote}]);
      git(['status']);
      my $create_pr = 0;
      if (git(['ls-remote', '--exit-code', '--heads',
          $settings->{remote}, $update_branch], [0, 2])) {
        print("$update_branch does not exist\n");
        $create_pr = 1;
      }
      else {
        print("$update_branch exists\n");
        if (git(['--no-pager', 'diff', '--exit-code',
            "$settings->{remote}/$update_branch", '--', $ini_path], [0, 1])) {
          print("$ini_path on $update_branch differs\n");
          $create_pr = 1;
        }
        else {
          print("$ini_path is the same on $update_branch\n");
        }
      }

      if ($create_pr) {
        print("PR needed\n");
        my $prefix = "$ENV{GITHUB_WORKSPACE}/update-ace-tao-";
        write_file("${prefix}commit.md", $full_desc);
        write_file("${prefix}pr-title.md", $short_desc);
        write_file("${prefix}pr-body.md", $long_desc);
      }
      else {
        print("PR NOT needed\n");
      }
    }
  }
}

############################################################################
# Start of Release Steps

sub verify_git_remote {
  my $result = 0;
  my $settings = shift();
  my $remote = $settings->{remote};
  my $url = "";
  open(GITREMOTE, "git remote show $remote|");
  while (<GITREMOTE>) {
    if ($_ =~ /Push *URL: *(.*)$/) {
      $url = $1;
      last;
    }
  }
  close(GITREMOTE);
  if ($url eq $settings->{git_url}) {
    $result = 1;
  }
  else {
    $settings->{alt_url} = $url;
  }
  return $result;
}

sub message_git_remote {
  my $settings = shift;
  return "Remote $settings->{remote} in git repo has url $settings->{alt_url}\n" .
    "  this is different from what the script is expecting: $settings->{git_url}\n" .
    "  This must be resolved by either making sure the local git repo has the\n" .
    "  correct remote, or by changing what the script is expecting by using the\n" .
    "  --remote and --github-user options.";
}

############################################################################

sub verify_git_status_clean {
  my $settings = shift();
  my $step_options = shift() // {};
  my $strict = $step_options->{strict} // 0;
  my $unclean_ref = $step_options->{unclean};
  my $clean = 1;
  my $status = open(GITSTATUS, 'git status -s|');
  my $modified = $settings->{modified};

  my $unclean = "";
  while (<GITSTATUS>) {
    if (/^...(.*)/) {
      # If this is not a known modified file, or if we are in strict mode
      if ($strict || !$modified->{$1}) {
        $unclean .= $_;
        $clean = 0;
      }
    }
  }
  close(GITSTATUS);

  if ($unclean_ref) {
    ${$unclean_ref} = $unclean;
  }
  else {
    $settings->{unclean} = $unclean;
  }
  return $clean;
}

sub remedy_git_status_clean {
  my $settings = shift();
  my $post_release = shift() // 0;
  my $changelog = shift() // 1;
  my $version = $settings->{version};

  if (!run_command("git --no-pager diff HEAD")) {
    return 0;
  }
  return 0 if (!yes_no("Would you like to add and commit these changes?"));
  if (!$post_release && $changelog) {
    run_command("git add $settings->{changelog} $settings->{news}", autodie => 1);
  }
  system("git add -u") == 0 or die "Could not execute: git add -u";
  my $message;
  if ($post_release) {
    $message = "OpenDDS Post Release $version";
  }
  else {
    $message = "OpenDDS Release $version";
  }
  system("git commit -m '" . $message . "'") == 0 or die "Could not execute: git commit -m";
  return 1;
}

############################################################################

sub verify_update_version_file {
  my $settings = shift();
  my $step_options = shift() // {};
  my $post_release = $step_options->{post_release} // 0;

  my $correct = 0;
  my $line = quotemeta(get_version_line($settings, $post_release));

  open(VERSION, 'VERSION.txt') or die "Opening: $!";
  while (<VERSION>) {
    if ($_ =~ /$line/) {
      $correct = 1;
      last;
    }
  }
  close(VERSION);

  return $correct;
}

sub message_update_version_file {
  return "VERSION.txt file needs updating with current version"
}

sub remedy_update_version_file {
  my $settings = shift();
  my $post_release = shift() // 0;

  print "  >> Updating VERSION.txt file\n";

  my $corrected = 0;
  my $line = get_version_line($settings, $post_release);

  open(VERSION, "+< VERSION.txt") or die "Opening: $!";
  my $out = "";
  while (<VERSION>) {
    if (!$corrected && s/^This is OpenDDS version .*$/$line/) {
      $corrected = 1;
    }
    $out .= $_;
  }

  seek(VERSION, 0, 0) or die "Seeking: $!";
  print VERSION $out or die "Printing: $!";
  truncate(VERSION, tell(VERSION)) or die "Truncating: $!";
  close(VERSION) or die "Closing: $!";

  return $corrected;
}

############################################################################

sub find_previous_tag {
  my $settings = shift();
  my $remote = $settings->{remote};
  my $release_version = $settings->{parsed_version};
  my $prev_version_tag = "";
  my $prev_version = $zero_version;

  open(GITTAG, "git tag --list |") or die "Opening $!";
  while (<GITTAG>) {
    chomp;
    next unless /^$git_name_prefix([\d\.]*)$/;
    my $version = $1;
    my $tag_version = parse_version($version);
    # If this is less than the release version, but the largest seen yet
    if (version_lesser($tag_version, $release_version) &&
        version_greater($tag_version, $prev_version)) {
      $prev_version_tag = $_;
      $prev_version = $tag_version;
    }
  }
  close(GITTAG);
  return $prev_version_tag;
}

sub verify_changelog {
  my $settings = shift();
  my $status = open(CHANGELOG, $settings->{changelog});
  if ($status) {
    close(CHANGELOG);
  }
  return $status;
}

sub message_changelog {
  my $settings = shift();
  return "File $settings->{changelog} missing";
}

sub format_comment_words {
  my $comment = shift;
  my $result = "";
  my @comment_words = split(/\s+/, $comment);
  # While there are words left to process...
  while (scalar(@comment_words) > 0) {
     # Start next line
     my $first_word = shift @comment_words;
     my $comment_line = "          $first_word";
     my $next = shift(@comment_words);
     while ($next &&
            (length($comment_line . " $next") <= 75)) {
       $comment_line .= " $next";
       $next = shift(@comment_words);
     }
     # Now next has been shifted, but doesn't fit on this line
     unshift(@comment_words, $next) if $next;
     $result .= "$comment_line\n";
  }
  return $result;
}

sub format_comment {
  my $comment = shift;
  my $result = "";
  my @comment_lines = split(/\n/, $comment);
  # While there are lines left to process...
  while (scalar(@comment_lines) > 0) {
    my $next_line = shift @comment_lines;
    if (!$next_line) {
      $result .= "\n";
    }
    elsif (length($next_line) < 65) {
      $result .= "          $next_line\n";
    }
    else {
      # Break next line into words
      my @comment_words = split(/\s+/, $next_line);
      while (scalar(@comment_words) > 0) {
        my $first_word = shift @comment_words;
        my $comment_line = "          $first_word";
        my $next = shift(@comment_words);
        # Fill up line
        while ($next &&
               (length($comment_line . " $next") <= 75)) {
          $comment_line .= " $next";
          $next = shift(@comment_words);
        }
        # Now next has been shifted, but doesn't fit on this line
        unshift(@comment_words, $next) if $next;
        $result .= "$comment_line\n";
      }
    }
  }
  return $result;
}

sub remedy_changelog {
  my $settings = shift();
  my $remote = $settings->{remote};
  my $branch = $settings->{branch};
  my $prev_tag = find_previous_tag($settings);
  # Update so git log is correct
  open(GITREMOTE, "git remote update $remote|");
  while (<GITREMOTE>) {
  }
  close(GITREMOTE);
  my $author = 0;
  my $date = "";
  my $comment = "";
  my $commit = "";
  my $file_mod_list = "";
  my $changed = 0;

  print "  >> Creating $settings->{changelog} from git history\n";

  open(CHANGELOG, ">$settings->{changelog}") or die "Opening $!";

  open(GITLOG, "git log $prev_tag..HEAD --name-status --date=raw |") or die "Opening $!";
  while (<GITLOG>) {
    chomp;
    s/\t/  /g;
    if (/^commit /) {
      # print out previous
      if ($author) {
        print CHANGELOG $date . "  " .  $author . "\n";
        print CHANGELOG "        $commit\n";
        if ($file_mod_list) {
          print CHANGELOG "\n" . $file_mod_list;
        }
        print CHANGELOG "\n" . format_comment($comment) . "\n";
        $comment = "";
        $file_mod_list = "";
        $changed = 1;
      }
      $commit = $_;
    }
    elsif (/^Merge: *(.*)/) {
      # Ignore
    }
    elsif (/^Author: *(.*)/) {
      $author = $1;
      $author =~ s/</ </;
    }
    elsif (/^Date: *([0-9]+)/) {
      $date = POSIX::strftime($timefmt, gmtime($1));
    }
    elsif (/^ +(.*) */) {
      $comment .= "$1\n";
    }
    elsif (/^[AMD]\s+(.*) *$/) {
      $file_mod_list .= "        * $1:\n";
    }
    elsif (/^[CR][0-9]*\s+(.*) *$/) {
      $file_mod_list .= "        * $1:\n";
    }
  }
  # print out final
  if ($author) {
    print CHANGELOG $date . "  " .  $author . "\n";
    if ($file_mod_list) {
      print CHANGELOG "\n" . $file_mod_list;
    }
    print CHANGELOG "\n" . format_comment($comment) . "\n";
    $comment = "";
    $file_mod_list = "";
    $changed = 1;
    print CHANGELOG << "EOF";
Local Variables:
mode: change-log
add-log-time-format: (lambda () (progn (setq tz (getenv "TZ")) (set-time-zone-rule "UTC") (setq time (format-time-string "%a %b %e %H:%M:%S %Z %Y" (current-time))) (set-time-zone-rule tz) time))
indent-tabs-mode: nil
End:
EOF
  }
  close(GITLOG);
  close(CHANGELOG);

  # If doing a mock release, it's okay for the changelog to be empty.
  return $settings->{mock} ? 1 : $changed;
}

############################################################################

# This section deals with the AUTHORS file
# See $DDS_ROOT/.mailmap file for how to add individual corrections

my $github_email_re = qr/^(?:\d+\+)?(.*)\@users.noreply.github.com$/;

my @global_authors = ();

sub search_authors {
  my @authors = @{shift()};
  my $email = shift() // 0;
  my $name = shift() // 0;

  foreach my $author (@authors) {
    if ($email) {
      if ($author->{email} =~ $email) {
        return $author;
      }
    }
    if ($name) {
      if ($author->{name} =~ $name) {
        return $author;
      }
    }
  }

  return undef;
}

sub name_key ($) {
  my @name = split(/\s+/, shift);
  return lc($name[-1]);
}

sub get_authors {
  return \@global_authors if (@global_authors) ;

  my @authors = ();

  open(CHANGELOG, "git shortlog -se HEAD |") or die "Opening $!";
  while (<CHANGELOG>) {
    if (/^\s*\d+\s+([^<>]+)<(.*)>/) {
      my $name = $1;
      my $email = $2;
      $name =~ s/^\s+|\s+$//g;
      $email =~ s/^\s+|\s+$//g;

      # Ignore the entry if it contains [bot]
      next if ($email =~ /\[bot\]/);

      # Ignore the entry if it definitely doesn't have a TLD
      next if (not $email =~ /@.*\..+/);

      # Prefer New OCI Domain to Old
      if ($email =~ /^(.*)\@objectcomputing.com$/) {
        my $ociusername = quotemeta($1);
        my $author = search_authors(\@authors, qr/^$ociusername\@ociweb.com$/);
        if (defined $author) {
          $author->{email} = $email;
          next;
        }
      }
      if ($email =~ /^(.*)\@ociweb.com$/) {
        my $ociusername = quotemeta($1);
        my $author = search_authors(\@authors, qr/^$ociusername\@objectcomputing.com$/);
        if (defined $author) {
          next;
        }
      }

      # Prefer Actual Emails to GitHub Accounts
      my $name_quote = quotemeta($name);
      my $author = search_authors(\@authors, 0, qr/${name_quote}/);
      if (defined $author) {
        my $this_is_gh = $email =~ /$github_email_re/;
        my $other_is_gh = $author->{email} =~ /$github_email_re/;
        if ((!$this_is_gh) && $other_is_gh) {
          $author->{email} = $email
        }
        next;
      }

      push (@authors, {email => $email, name => $name});
    }
  }
  close (CHANGELOG);

  # Replace GitHub Account emails with url to their profiles
  foreach my $author (@authors) {
    if ($author->{email} =~ /$github_email_re/) {
      $author->{email} = "https://github.com/$1";
    }
  }

  @global_authors = sort { name_key($a->{name}) cmp name_key($b->{name}) } @authors;
  return \@global_authors;
}

sub author_lines {
  my @lines;
  foreach my $author (@{get_authors()}) {
    push(@lines, "$author->{name} <$author->{email}>");
  }
  return \@lines;
}

sub verify_authors {
  my $settings = shift();

  my $tmp_authors_path = "$settings->{workspace}/temp_authors";
  open(my $file, '>', $tmp_authors_path) or die ("Could not open $tmp_authors_path: $!");
  foreach my $line (@{author_lines()}) {
    print $file "$line\n";
  }
  close($file);

  my $command = "git --no-pager diff --no-index AUTHORS $tmp_authors_path";
  my $diff = `$command`;
  if ($?) {
    print("$command\n");
    print "Authors needs ammending:\n$diff";
    return 0;
  }
  else {
    return 1;
  }
}

sub message_authors {
  my $settings = shift();
  return "AUTHORS file needs updating\n";
}

sub remedy_authors {
  open(my $authors, '>', "AUTHORS") or die "Opening $!";
  foreach my $line (@{author_lines()}) {
    print $authors "$line\n";
  }
  close $authors;
  return 1;
}

############################################################################

sub news_cmd {
  my $settings = shift();

  my @cmd = ('python3', 'docs/news.py', 'release');
  push(@cmd, '--mock') if ($settings->{mock});
  push(@cmd, @_);
  return run_command(\@cmd);
}

sub verify_news {
  my $settings = shift();
  return news_cmd($settings);
}

sub message_news {
  my $settings = shift();
  return "News needs to be processed";
}

sub remedy_news {
  my $settings = shift();
  return news_cmd($settings, '--remedy');
}

############################################################################

sub verify_update_version_h_file {
  my $settings = shift();
  my $step_options = shift() // 0;
  my $post_release = $step_options->{post_release} // 0;

  if (!$post_release && verify_update_version_h_file($settings, {post_release => 1})) {
    die "ERROR: Version.h already indicates that the post release was done!";
  }

  my $parsed_version = $post_release ?
    $settings->{parsed_next_version} : $settings->{parsed_version};
  my $metaversion = quotemeta($parsed_version->{string});
  my $release = $post_release ? "0" : "1";
  my $metadata = quotemeta($parsed_version->{metadata});

  my $matched_major = 0;
  my $matched_minor = 0;
  my $matched_micro = 0;
  my $matched_metadata = 0;
  my $matched_release = 0;
  my $matched_version = 0;

  my $status = open(VERSION_H, 'dds/Version.h') or trace("Opening: $!");
  while (<VERSION_H>) {
    if ($_ =~ /^#define OPENDDS_MAJOR_VERSION $parsed_version->{major}$/) {
      ++$matched_major;
    }
    elsif ($_ =~ /^#define OPENDDS_MINOR_VERSION $parsed_version->{minor}$/) {
      ++$matched_minor;
    }
    elsif ($_ =~ /^#define OPENDDS_MICRO_VERSION $parsed_version->{micro}$/) {
      ++$matched_micro;
    }
    elsif ($_ =~ /^#define OPENDDS_VERSION_METADATA "$metadata"$/) {
      ++$matched_metadata;
    }
    elsif ($_ =~ /^#define OPENDDS_IS_RELEASE $release$/) {
      ++$matched_release;
    }
    elsif ($_ =~ /^#define OPENDDS_VERSION "$metaversion"$/) {
      ++$matched_version;
    }
  }
  close(VERSION_H);

  return
    $matched_major == 1 &&
    $matched_minor == 1 &&
    $matched_micro == 1 &&
    $matched_metadata == 1 &&
    $matched_release == 1 &&
    $matched_version == 1;
}

sub message_update_version_h_file {
  return "dds/Version.h file needs updating with current version"
}

sub remedy_update_version_h_file {
  my $settings = shift();
  my $post_release = shift() // 0;

  my $parsed_version = $post_release ?
    $settings->{parsed_next_version} : $settings->{parsed_version};
  my $version = $parsed_version->{string};
  my $release = $post_release ? "0" : "1";

  print "  >> Updating dds/Version.h file for $version\n";

  my $corrected_major = 0;
  my $corrected_minor = 0;
  my $corrected_micro = 0;
  my $corrected_metadata = 0;
  my $corrected_release = 0;
  my $corrected_version = 0;

  my $major_line = "#define OPENDDS_MAJOR_VERSION $parsed_version->{major}";
  my $minor_line = "#define OPENDDS_MINOR_VERSION $parsed_version->{minor}";
  my $micro_line = "#define OPENDDS_MICRO_VERSION $parsed_version->{micro}";
  my $metadata_line = "#define OPENDDS_VERSION_METADATA \"$parsed_version->{metadata}\"";
  my $release_line = "#define OPENDDS_IS_RELEASE $release";
  my $version_line = "#define OPENDDS_VERSION \"$version\"";

  open(VERSION_H, "+< dds/Version.h") or die "Opening: $!";

  my $out = "";

  while (<VERSION_H>) {
    if (s/^#define OPENDDS_MAJOR_VERSION .*$/$major_line/) {
      ++$corrected_major;
    }
    elsif (s/^#define OPENDDS_MINOR_VERSION .*$/$minor_line/) {
      ++$corrected_minor;
    }
    elsif (s/^#define OPENDDS_MICRO_VERSION .*$/$micro_line/) {
      ++$corrected_micro;
    }
    elsif (s/^#define OPENDDS_VERSION_METADATA .*$/$metadata_line/) {
      ++$corrected_metadata;
    }
    elsif (s/^#define OPENDDS_IS_RELEASE .*$/$release_line/) {
      ++$corrected_release;
    }
    elsif (s/^#define OPENDDS_VERSION .*$/$version_line/) {
      ++$corrected_version;
    }
    $out .= $_;
  }

  seek(VERSION_H, 0, 0) or die "Seeking: $!";
  print VERSION_H $out or die "Printing: $!";
  truncate(VERSION_H, tell(VERSION_H)) or die "Truncating: $!";
  close(VERSION_H) or die "Closing: $!";

  return
    $corrected_major == 1 &&
    $corrected_minor == 1 &&
    $corrected_micro == 1 &&
    $corrected_metadata == 1 &&
    $corrected_release == 1 &&
    $corrected_version == 1;
}

############################################################################

sub verify_update_prf_file {
  my $settings = shift();
  my $step_options = shift() // {};
  my $post_release = $step_options->{post_release} // 0;

  my $line = quotemeta(get_version_line($settings, $post_release));
  my $metaversion = quotemeta($post_release ?
    $settings->{next_version} : $settings->{version});
  my $matched_header = 0;
  my $matched_version = 0;

  my $status = open(PRF, 'PROBLEM-REPORT-FORM') or trace("Opening: $!");
  while (<PRF>) {
    if ($_ =~ /^$line/) {
      ++$matched_header;
    }
    elsif ($_ =~ /OpenDDS VERSION: $metaversion$/) {
      ++$matched_version;
    }
  }
  close(PRF);

  return (($matched_header == 1) && ($matched_version == 1));
}

sub message_update_prf_file {
  return "PROBLEM-REPORT-FORM file needs updating with current version"
}

sub remedy_update_prf_file {
  my $settings = shift();
  my $post_release = shift() // 0;

  my $version = $post_release ?
    $settings->{next_version} : $settings->{version};
  print "  >> Updating PROBLEM-REPORT-FORM file for $version\n";

  my $corrected_header  = 0;
  my $corrected_version = 0;
  my $header_line = get_version_line($settings, $post_release);
  my $version_line = "OpenDDS VERSION: $version";

  my $out = "";
  open(PRF, '+< PROBLEM-REPORT-FORM') or trace("Opening $!");
  while (<PRF>) {
    if (s/^This is OpenDDS version .*$/$header_line/) {
      ++$corrected_header;
    }
    elsif (s/OpenDDS VERSION: .*$/$version_line/) {
      ++$corrected_version;
    }
    $out .= $_;
  }

  seek(PRF, 0, 0) or trace("Seeking: $!");
  print PRF $out or trace("Printing: $!");
  truncate(PRF, tell(PRF)) or trace("Truncating: $!");
  close(PRF) or trace("Closing: $!");

  return (($corrected_header == 1) && ($corrected_version == 1));
}

############################################################################

my $readme_file = 'README.md';

sub verify_update_readme_file {
  my $settings = shift();
  my $step_options = shift() // {};
  my $post_release = $step_options->{post_release} // 0;

  my $link = get_rtd_link($settings, !$post_release);
  my $link_re = quotemeta($link);
  my $found_link = 0;
  open(my $fh, $readme_file) or trace("Can't open \"$readme_file\": $!");
  while (<$fh>) {
    if ($_ =~ /$link_re/) {
      print STDERR ("Found $link on $readme_file:$.\n");
      $found_link = 1;
    }
  }
  close($fh);

  return !$found_link;
}

sub message_update_readme_file {
  return "$readme_file file needs updating with current version"
}

sub remedy_update_readme_file {
  my $settings = shift();
  my $post_release = shift() // 0;

  my $link_re = quotemeta(get_rtd_link($settings, !$post_release));
  my $replace_with = get_rtd_link($settings, $post_release);
  open(my $fh, "+< $readme_file") or trace("Can't open \"$readme_file\": $!");
  my $out = '';
  while (<$fh>) {
    $_ =~ s/$link_re/$replace_with/g;
    $out .= $_;
  }

  seek($fh, 0, 0) or trace("Seeking: $!");
  print $fh $out or trace("Printing: $!");
  truncate($fh, tell($fh)) or trace("Truncating: $!");
  close($fh) or trace("Closing: $!");

  return 1;
}

############################################################################

sub message_commit_git_changes {
  my $settings = shift();
  return "The working directory is not clean:\n" . $settings->{unclean} .
         "Changed files must be committed to git.";
}

sub verify_git_changes_pushed {
  my $settings = shift();
  my $found = 0;
  my $target = "refs/tags/$settings->{git_tag}\$";
  open(GIT, "git ls-remote --tags $settings->{remote} |") or die "Opening $!";
  while (<GIT>) {
    chomp;
    if (/$target/) {
      $found = 1;
    }
  }
  close GIT;

  my $unpused_commits = 0;
  open(GIT, "git log $settings->{remote}/$settings->{branch}..HEAD |") or die "Opening $!";
  while (<GIT>) {
    chomp;
    if (/^commit/) {
      $unpused_commits++;
    }
  }
  close GIT;

  return $found && !$unpused_commits;
}

sub message_git_changes_pushed {
  my $settings = shift();
  return "Changes and tags need to be pushed to $settings->{remote}\n";
}

sub remedy_git_changes_pushed {
  my $settings = shift();
  my $push_latest_release = shift() // $settings->{is_highest_version};
  my $remote = $settings->{remote};
  print "pushing code\n";
  my $result = system("git push $remote $settings->{branch}");
  print "pushing tag with git push $remote $settings->{git_tag}\n";
  $result = $result || system("git push $remote $settings->{git_tag}");
  if ($push_latest_release) {
    print "pushing latest-release branch\n";
    $result = $result || !run_command("git push --force $remote $settings->{branch}:latest-release");
  }
  return !$result;
}

############################################################################

sub verify_git_tag {
  my $settings = shift();
  my $found = 0;
  open(GITTAG, "git tag --list '$git_name_prefix*' |") or die "Opening $!";
  while (<GITTAG>) {
    chomp;
    if (/^$settings->{git_tag}$/) {
      $found = 1;
    }
  }
  close(GITTAG);
  return $found;
}

sub message_git_tag {
  my $settings = shift();
  return "Could not find a tag of $settings->{git_tag}.\n" .
         "Create annotated tag using\n" .
         "  >> git tag -a -m 'OpenDDS Release $settings->{version}'" .
         $settings->{git_tag};
}

sub remedy_git_tag {
  my $settings = shift();
  print "Creating tag $settings->{git_tag}\n";
  my $command = "git tag -a -m 'OpenDDS Release $settings->{version}' " .
                 $settings->{git_tag};
  my $result = system($command);
  return !$result;
}

############################################################################

# Branches the release creates or moves. vX.Y-dev is only created by a
# non-micro release. A micro release is made on vX.Y-dev.
sub release_branches {
  my $settings = shift();

  my @branches = ($settings->{series_branch});
  push(@branches, $settings->{dev_branch}) if (!$settings->{micro});
  push(@branches, $settings->{major_branch}) if ($settings->{is_highest_in_major});
  return @branches;
}

sub git_rev {
  my $rev = shift();

  open(my $fh, "git rev-parse --verify --quiet '$rev^{commit}' |") or trace("git rev-parse: $!");
  my $hash = <$fh>;
  close($fh);
  chomp($hash) if (defined($hash));
  return $hash;
}

sub remote_heads {
  my $settings = shift();

  my %heads;
  open(my $fh, "git ls-remote --heads $settings->{remote} |") or trace("git ls-remote: $!");
  while (<$fh>) {
    chomp;
    my ($hash, $ref) = split(/\t/);
    $ref =~ s|^refs/heads/||;
    $heads{$ref} = $hash;
  }
  close($fh) or trace("git ls-remote --heads $settings->{remote} failed");
  return \%heads;
}

sub release_branch_correct {
  my $settings = shift();
  my $branch = shift();

  my $hash = git_rev("refs/heads/$branch");
  return 0 if (!$hash);
  if ($branch eq $settings->{dev_branch}) {
    # Might already have the post-release commit
    return system("git merge-base --is-ancestor $settings->{git_tag} $branch") == 0;
  }
  return $hash eq git_rev($settings->{git_tag});
}

sub verify_create_release_branches {
  my $settings = shift();

  for my $branch (release_branches($settings)) {
    return 0 if (!release_branch_correct($settings, $branch));
  }
  return 1;
}

sub message_create_release_branches {
  my $settings = shift();
  return "Create or move these branches to $settings->{git_tag}: " .
    join(', ', release_branches($settings));
}

sub remedy_create_release_branches {
  my $settings = shift();

  my $dev = $settings->{dev_branch};
  for my $branch (release_branches($settings)) {
    next if (release_branch_correct($settings, $branch));
    my $start = $settings->{git_tag};
    # Resuming in another clone after vX.Y-dev was pushed: keep the pushed
    # post-release commit so the push stays a fast-forward.
    if ($branch eq $dev && !$settings->{skip_github} && remote_heads($settings)->{$dev} &&
        run_command("git fetch $settings->{remote} $dev") &&
        system("git merge-base --is-ancestor $settings->{git_tag} FETCH_HEAD") == 0) {
      $start = git_rev('FETCH_HEAD');
    }
    return 0 if (!run_command("git branch --force $branch $start"));
  }
  return 1;
}

############################################################################

sub dev_branch_settings {
  my $settings = shift();
  return {
    %{$settings},
    next_version => $settings->{dev_next_version},
    parsed_next_version => $settings->{parsed_dev_next_version},
  };
}

sub verify_dev_branch_post_release {
  my $settings = shift();

  my %expected = (
    'VERSION.txt' => get_version_line(dev_branch_settings($settings), 1),
    'dds/Version.h' => "#define OPENDDS_VERSION \"$settings->{dev_next_version}\"",
    'PROBLEM-REPORT-FORM' => "OpenDDS VERSION: $settings->{dev_next_version}",
  );
  for my $file (sort(keys(%expected))) {
    open(my $fh, "git show $settings->{dev_branch}:$file 2>/dev/null |") or trace("git show: $!");
    my $found = 0;
    while (<$fh>) {
      if (index($_, $expected{$file}) != -1) {
        $found = 1;
      }
    }
    close($fh);
    return 0 if (!$found);
  }
  return 1;
}

sub message_dev_branch_post_release {
  my $settings = shift();
  return "$settings->{dev_branch} needs a post-release commit for $settings->{dev_next_version}";
}

sub remedy_dev_branch_post_release {
  my $settings = shift();

  my $worktree = "$settings->{workspace}/dev";
  # In case the worktree directory was deleted without git knowing
  run_command("git worktree prune", autodie => 1);
  if (-d $worktree) {
    my $ours = 0;
    open(my $fh, "git worktree list --porcelain |") or trace("git worktree list: $!");
    while (<$fh>) {
      chomp;
      $ours = 1 if ($_ eq "worktree " . Cwd::realpath($worktree));
    }
    close($fh);
    if (!$ours) {
      print STDERR "ERROR: $worktree exists, but isn't a worktree of this repo. Remove it.\n";
      return 0;
    }
    run_command("git worktree remove --force $worktree", autodie => 1);
  }
  run_command("git worktree add $worktree $settings->{dev_branch}", autodie => 1);
  {
    my $chdir = ChangeDir->new($worktree);
    my $dev_settings = dev_branch_settings($settings);
    return 0 if (!remedy_update_version_file($dev_settings, 1) ||
      !remedy_update_version_h_file($dev_settings, 1) ||
      !remedy_update_prf_file($dev_settings, 1) ||
      !remedy_git_status_clean($dev_settings, 1));
  }
  run_command("git worktree remove $worktree", autodie => 1);
  return 1;
}

############################################################################

# Where the remote vX is relative to this release: "newer" (it's already at
# this release or a remote vX.*.* tag is a later release), "absent", "move"
# (it's at an earlier vX.*.* release), or "not_release". Returns the status and
# the remote vX hash.
sub major_branch_status {
  my $settings = shift();
  my $remote_heads = shift() // remote_heads($settings);

  my $pushed = $remote_heads->{$settings->{major_branch}};

  my $release_pat = quotemeta("$settings->{major_branch}.") . '\d+\.\d+';
  my %tag_commits;
  open(my $fh, "git ls-remote --tags $settings->{remote} |") or trace("git ls-remote: $!");
  while (<$fh>) {
    chomp;
    my ($hash, $ref) = split(/\t/);
    next unless ($ref =~ m|^refs/tags/($release_pat)(\^\{\})?$|);
    # Annotated tags are listed again with ^{} for the commit
    $tag_commits{$1} = $hash if ($2 || !exists($tag_commits{$1}));
  }
  close($fh) or trace("git ls-remote --tags $settings->{remote} failed");

  my $at_branch;
  my $newer = 0;
  for my $tag (keys(%tag_commits)) {
    my $version = parse_release_tag($tag);
    $newer ||= version_greater($version, $settings->{parsed_version});
    next if (!$pushed || $tag_commits{$tag} ne $pushed);
    $at_branch = $version if (!$at_branch || version_greater($version, $at_branch));
  }
  if (!$pushed) {
    return ($newer ? 'newer' : 'absent', undef);
  }
  # Already at this release, even if the tag wasn't pushed yet
  return ('newer', $pushed) if ($pushed eq (git_rev($settings->{git_tag}) // ''));
  return ('not_release', $pushed) if (!$at_branch);
  return ('newer', $pushed) if ($newer || version_greater_equal($at_branch, $settings->{parsed_version}));
  return ('move', $pushed);
}

sub verify_major_branch {
  my $settings = shift();
  my ($status) = major_branch_status($settings);
  return $status ne 'not_release';
}

sub message_major_branch {
  my $settings = shift();
  my ($status, $pushed) = major_branch_status($settings);
  return "$settings->{remote}/$settings->{major_branch} is $pushed, which isn't a " .
    "$settings->{major_branch}.*.* release, so the release can't move it.\n" .
    "  Rename or remove that branch, then run the release script again.";
}

sub release_branches_to_push {
  my $settings = shift();
  my $remote_heads = shift() // remote_heads($settings);

  my @branches;
  for my $branch (release_branches($settings)) {
    if ($branch eq $settings->{major_branch}) {
      my ($status) = major_branch_status($settings, $remote_heads);
      next if ($status eq 'newer');
    }
    my $local = git_rev("refs/heads/$branch");
    my $pushed = $remote_heads->{$branch};
    push(@branches, $branch) if (!$local || !$pushed || $local ne $pushed);
  }
  return @branches;
}

sub verify_push_release_branches {
  my $settings = shift();
  return scalar(release_branches_to_push($settings)) == 0;
}

sub message_push_release_branches {
  my $settings = shift();
  return "Push these branches to $settings->{remote}: " .
    join(', ', release_branches_to_push($settings));
}

sub remedy_push_release_branches {
  my $settings = shift();

  my $remote_heads = remote_heads($settings);
  for my $branch (release_branches_to_push($settings, $remote_heads)) {
    my $force = '';
    if ($branch eq $settings->{major_branch}) {
      my ($status, $pushed) = major_branch_status($settings, $remote_heads);
      if ($status eq 'not_release') {
        print STDERR "ERROR: " . message_major_branch($settings) . "\n";
        return 0;
      }
      # Moving vX from a micro release to the next minor release isn't a
      # fast-forward.
      $force = "--force-with-lease=refs/heads/$branch:$pushed " if ($status eq 'move');
    }
    return 0 if (!run_command("git push $force$settings->{remote} $branch"));
  }
  return 1;
}

############################################################################

sub release_archive_values {
  my $which = shift();
  my $settings = shift();

  my $worktree = $settings->{"${which}_worktree"};
  my $arc_name = $settings->{"${which}_src"};
  return (
    $worktree,
    $arc_name,
    "$settings->{workspace}/$arc_name",
    "$worktree/ChangeLog",
    (($which eq 'zip') ? 1 : 0),
  );
}

sub release_archive_worktree_verify {
  my $which = shift();
  my $settings = shift();

  my ($worktree, $arc_name, $arc_path, $cl, $crlf) = release_archive_values($which, $settings);

  my $correct = 0;
  if (-d $worktree) {
    my $chdir = ChangeDir->new($worktree);
    # Using git describe for compatibility with older versions of git
    open(GIT_DESCRIBE, "git describe --tags |") or die "git describe --tags $!";
    while (<GIT_DESCRIBE>) {
      if (/^$settings->{git_tag}/) {
        $correct = 1;
        next;
      }
    }
    close GIT_DESCRIBE;

    $correct = 0 if (!-f $cl);

    my $check_file = "$worktree/VERSION.txt";
    if (-f $check_file) {
      open(my $fd, $check_file) or trace("Couldn't open $check_file: $!");
      my $line = <$fd>;
      my $found_crlf = (($line =~ /\r\n/) ? 1 : 0);
      close($fd);
      if ($found_crlf != $crlf) {
        print STDERR ('ERROR: unexpected ', $found_crlf ? 'DOS' : 'UNIX',
          " line endings in $check_file\n");
        $correct = 0;
      }
    }
    else {
      $correct = 0;
    }

    my $unclean;
    if (!verify_git_status_clean($settings, {strict => 1, unclean => \$unclean})) {
      print STDERR ("ERROR: This release archive work tree $worktree is not clean:\n" .
        "${unclean}Undo these changes so the archives will match the tag as committed\n");
      trace("stopped so we don't regenerate the archive");
    }
  }
  return $correct;
}

sub release_archive_worktree_message {
  my $which = shift();
  my $settings = shift();

  my ($worktree, $arc_name, $arc_path, $cl, $crlf) = release_archive_values($which, $settings);

  my $message = "$worktree ";
  if (-d $worktree) {
    $message .= "is either invalid and needs to be recreated";
  }
  else {
    $message .= "needs to be created";
  }
  return $message;
}

sub release_archive_worktree_remedy {
  my $which = shift();
  my $settings = shift();

  my ($worktree, $arc_name, $arc_path, $cl, $crlf) = release_archive_values($which, $settings);

  if (-d $worktree) {
    run_command("git worktree remove --force $worktree", autodie => 1);
  }

  my $crlf_insert = '';
  if ($crlf) {
    $crlf_insert = "-c core.autocrlf=true ";
  }
  run_command("git ${crlf_insert}worktree add $worktree $settings->{git_tag}", autodie => 1);
  if ($crlf) {
    my $chdir = ChangeDir->new($worktree);
    run_command("git config --local extensions.worktreeConfig true", autodie => 1);
    run_command("git config --worktree core.autocrlf true", autodie => 1);
  }
  copy("$worktree/$settings->{changelog}", $cl) or trace("copy $cl failed: $!");

  return 1;
}

############################################################################

my $exclude_from_release_arc = [
  '.git',
];

sub release_archive_verify {
  my $which = shift();
  my $settings = shift();
  my $step_options = shift() // {};

  my ($worktree, $arc_name, $arc_path, $cl, $crlf) = release_archive_values($which, $settings);
  my $differ_key = "release_archive_files_differ_prompt_$which";

  my $files_differ = 0;
  my $result = verify_archive($worktree, $arc_path,
    exclude => $exclude_from_release_arc,
    remedy_verify => $step_options->{remedy_verify},
    files_differ => \$files_differ);
  if ($files_differ && !exists($settings->{$differ_key})) {
    $settings->{$differ_key} = 1;
  }
  return $result;
}

sub release_archive_message {
  my $which = shift();
  my $settings = shift();

  my ($worktree, $arc_name, $arc_path, $cl, $crlf) = release_archive_values($which, $settings);

  my $message = "$arc_name ";
  if (-f $arc_path) {
    $message .= "is either invalid or doesn't match $worktree and needs to be recreated";
  }
  else {
    $message .= "needs to be created";
  }
  return $message;
}

sub release_archive_remedy {
  my $which = shift();
  my $settings = shift();

  my ($worktree, $arc_name, $arc_path, $cl, $crlf) = release_archive_values($which, $settings);
  my $differ_key = "release_archive_files_differ_prompt_$which";

  if ($settings->{$differ_key}) {
    exit(0) if (!yes_no("$arc_name will be recreated becuase of source directory changes, Continue?"));
    $settings->{$differ_key} = 0;
  }
  return create_archive($worktree, $arc_path, exclude => $exclude_from_release_arc);
}

############################################################################

sub checksum_common {
  my $type = shift();
  my $verify = shift();
  my $settings = shift();
  my $step_options = shift() // {};

  my $chdir = ChangeDir->new($settings->{workspace});
  my $checksum_file = $settings->{"${type}_src"};

  my @cmd = ("${type}sum");
  my $capture = {};
  if ($verify) {
    return 0 unless (-f $checksum_file);
    push(@cmd, '--check', $step_options->{remedy_verify} ? '--quiet' : '--status', $checksum_file);
  }
  else {
    push(@cmd, get_source_release_files($settings));
    $capture->{stdout} = $checksum_file;
  }

  return run_command(\@cmd, capture => $capture);
}

sub verify_md5_checksum {
  return checksum_common('md5', 1, @_);
}

sub message_md5_checksum {
  return "Generate the MD5 checksum file";
}

sub remedy_md5_checksum {
  return checksum_common('md5', 0, @_);
}

############################################################################

sub verify_sha256_checksum {
  return checksum_common('sha256', 1, @_);
}

sub message_sha256_checksum {
  return "Generate the sha256 checksum file";
}

sub remedy_sha256_checksum {
  return checksum_common('sha256', 0, @_);
}

############################################################################

sub get_mime_type {
  my $filename = shift();

  # Official IANA list: https://www.iana.org/assignments/media-types/media-types.xhtml
  if ($filename =~ /\.gz$/) {
    return 'application/gzip';
  }
  elsif ($filename =~ /\.zip$/) {
    return 'application/zip';
  }
  elsif ($filename =~ /\.pdf$/) {
    return 'application/pdf';
  }
  elsif ($filename =~ /\.(txt|md5|sha256)$/) {
    return 'text/plain';
  }
  else {
    trace("ERROR: can't determine the MIME type of ${filename}");
  }
}

sub get_source_release_files {
  my $settings = shift();

  return (
    $settings->{tgz_src},
    $settings->{zip_src},
  );
}

sub get_github_release_files {
  my $settings = shift();

  my @files = get_source_release_files($settings);
  push(@files, $settings->{md5_src}, $settings->{sha256_src});

  return @files;
}

############################################################################

sub read_assets {
  my $settings = shift();
  my $assets = shift();
  my $asset_details = shift();

  for my $file (@{$assets}) {
    my $path = File::Spec->file_name_is_absolute($file) ? $file : "$settings->{workspace}/$file";
    open(my $fh, $path) or trace("Can't open \"$path\": $!");
    binmode($fh);
    my $size = stat($fh)->size;
    my $data;
    if ($size == 0 && !exists($dummy_release_files{$file})) {
      trace("$path is empty and is not supposed to be!");
    }
    else {
      read $fh, $data, $size or trace("Can't read \"$path\": $!");
    }
    close($fh);

    $asset_details->{$file} = {
      content_type => get_mime_type($file),
      data => $data,
    };
  }
}

sub github_upload_assets {
  my $settings = shift();
  my $assets = shift();
  my $asset_details = shift();
  my $release_id = shift();
  my $fail_msg = shift();

  my $releases = $settings->{pithub}->repos->releases;

  for my $filename (@{$assets}) {
    print("Upload $filename\n");
    my $asset;
    my $asset_detail = $asset_details->{$filename};
    eval {
      $asset = $releases->assets->create(
        release_id => $release_id,
        name => basename($filename),
        content_type => $asset_detail->{content_type},
        data => $asset_detail->{data}
      );
    };
    if ($@) {
      trace("Issue with \$releases->assets->create:", $@, $fail_msg);
    }
    check_pithub_result($asset, $fail_msg);
  }
}

sub verify_github_upload {
  my $settings = shift();
  my $verified = 0;

  my $release_list = $settings->{pithub}->repos->releases->list();
  check_pithub_result($release_list);
  while (my $row = $release_list->next) {
    if ($row->{tag_name} eq $settings->{git_tag}){
      #printf "%d\t[%s]\n",$row->{id},$row->{tag_name};
      $verified = 1;
      last;
    }
  }
  return $verified;
}

sub message_github_upload {
  return "Release needs to be uploaded to github site";
}

sub remedy_github_upload {
  my $settings = shift();

  # Try to do as much as possible before creating the release. If there's a
  # fatal issue while uploading the release assets, then the release has to be
  # manually deleted on GitHub before this step can be run again.
  my @assets = get_github_release_files($settings);
  my %asset_details;
  read_assets($settings, \@assets, \%asset_details);

  my $releases = $settings->{pithub}->repos->releases;
  my $release = $releases->create(
    data => {
      name => "OpenDDS $settings->{version}",
      tag_name => $settings->{git_tag},
      body =>
        "**Download $settings->{zip_src} (Windows) or $settings->{tgz_src} (Linux/macOS) " .
          "instead of \"Source code (zip)\" or \"Source code (tar.gz)\".**\n\n" .
        read_file('docs/gh-release-notes.md'),
    },
  );
  check_pithub_result($release);

  my $fail_msg = "\nThe release on GitHub has to be deleted manually before trying to verify\n" .
    "or remedy this step again";
  github_upload_assets($settings, \@assets, \%asset_details, $release->content->{id}, $fail_msg);

  return 1;
}

############################################################################

my $website_releases_json = '_data/releases.json';

sub verify_website_release {
  # verify there are no differences between website-next-release branch and gh-pages branch
  my $settings = shift();
  my $remote = $settings->{remote};
  my $status;

  if ($status && !run_command("git add $website_releases_json")) {
    print STDERR "Couldn't git add!\n";
    $status = 0;
  }
  if ($status && !remedy_git_status_clean($settings, 0, 0)) {
    print STDERR "Couldn't commit release list!\n";
    $status = 0;
  }

  # fetch remote branches so we have up to date versions
  run_command("git fetch $remote website-next-release") or
    trace("Couldn't fetch website-next-release!");
  run_command("git fetch $remote gh-pages") or
    trace("Couldn't fetch gh-pages!");

  open(GITDIFF, "git diff $remote/website-next-release $remote/gh-pages|") or
    trace("Couldn't run git diff");
  my $delta = "";
  while (<GITDIFF>) {
    if (/^...(.*)/) {
      $delta .= $_;
    }
  }
  close(GITDIFF);
  my $has_merged = length($delta) == 0;

  # See if the release we're doing is on the website
  open(my $git_show, "git show $remote/gh-pages:$website_releases_json|") or
    trace("Couldn't run git show $website_releases_json");
  my $has_release = 0;
  for my $r (@{decode_json(do { local $/; <$git_show> })}) {
    if ($r->{version} eq $settings->{version}) {
      $has_release = 1;
      last;
    }
  }
  close($git_show);

  return $has_merged && $has_release;
}

sub message_website_release {
  my $settings = shift();
  my $remote = $settings->{remote};
  return "$remote/website-next-release branch needs to merge into\n" .
    "  $remote/gh-pages branch or release list needs to be updated";
}

sub remedy_website_release {
  my $settings = shift();
  print "Releasing gh-pages website\n";
  my $worktree = "$settings->{workspace}/temp_website";
  my $remote = $settings->{remote};
  my $rm_worktree = 0;
  my $status = 1;

  if (!-d $worktree && !run_command("git worktree add $worktree gh-pages")) {
    print STDERR
      "Couldn't create temporary website worktree!\n";
    $status = 0;
  }
  $rm_worktree = 1;
  my $prev_dir = getcwd;
  chdir $worktree;

  # Merge releases with the same major and minor versions, keeping one with the
  # highest micro version.
  my $releases = get_releases($settings);
  my $latest_ver = $releases->[0]->{version};
  my $major = $latest_ver->{major} + 1;
  my $minor = $latest_ver->{minor};
  for my $release (@{$releases}) {
    my $v = $release->{version};
    $release->{latest_in_series} =
      ($v->{major} != $major || $v->{minor} != $minor) ? 1 : 0;
    if ($release->{latest_in_series}) {
      $major = $v->{major};
      $minor = $v->{minor};
    }
  }
  write_releases($website_releases_json, $releases);
  if ($status && !run_command("git add $website_releases_json")) {
    print STDERR "Couldn't git add!\n";
    $status = 0;
  }
  if ($status && !remedy_git_status_clean($settings, 0, 0)) {
    print STDERR "Couldn't commit release list!\n";
    $status = 0;
  }

  # Get the two branches merged with each other
  if ($status && !run_command("git pull")) {
    print STDERR "Couldn't pull gh-pages!\n";
    $status = 0;
  }
  if ($status && !run_command("git checkout website-next-release")) {
    print STDERR "Couldn't checkout website-next-release!\n";
    $status = 0;
  }
  if ($status && !run_command("git pull")) {
    print STDERR "Couldn't pull website-next-release!\n";
    $status = 0;
  }
  if ($status && !run_command("git merge gh-pages")) {
    print STDERR "Couldn't merge website-next-release into gh-pages\n";
    $status = 0;
  }
  if ($status && !run_command("git push")) {
    print STDERR "Couldn't push website-next-release!\n";
    $status = 0;
  }

  if ($status && !run_command("git checkout gh-pages")) {
    print STDERR "Couldn't checkout gh-pages!\n";
    $status = 0;
  }
  if ($status && !run_command("git merge website-next-release")) {
    print STDERR "Couldn't merge website-next-release into gh-pages\n";
    $status = 0;
  }
  if ($status && !run_command("git push")) {
    print STDERR "Couldn't push gh-pages!\n";
    $status = 0;
  }

  chdir $prev_dir;
  if ($rm_worktree && !run_command("git worktree remove $worktree")) {
    print STDERR "Couldn't remove temporary worktree for website merge!\n";
  }

  if (!$status) {
    print STDERR
      "You must merge website-next-release with gh-pages on your own before you " .
      "can continue\n";
  }

  return $status;
}

############################################################################

sub rtd_api {
  my $settings = shift();
  my $method = shift();
  my $suburl = shift();
  my %args = @_;

  if (!defined($settings->{read_the_docs_token})) {
    trace("READ_THE_DOCS_TOKEN must be defined");
  }

  my $response;
  return 0 unless(download(
    $rtd_project_url . $suburl,
    method => $method,
    curl_user_agent => 1, # Read the Docs gives back a weird error without this
    token => $settings->{read_the_docs_token},
    response_ref => \$response,
    @_,
  ));

  if (exists($args{expected_status}) && $response->code() != $args{expected_status}) {
    print STDERR "ERROR: Expected HTTP Status $args{expected_code}, got ", $response->code(), "\n";
    return 0;
  }

  return 1;
}

sub rtd_api_version {
  my $settings = shift();
  my $method = shift();

  my $name = lc($settings->{git_tag});
  return rtd_api($settings, $method, "versions/$name/", @_);
}

sub verify_rtd_activate {
  my $settings = shift();

  my $version_info;
  trace("Failed to get version info") unless(rtd_api_version(
    $settings, 'GET',
    res_json_ref => \$version_info,
  ));
  return $version_info->{active} && !$version_info->{hidden} &&
    $version_info->{privacy_level} eq 'public';
}

sub message_rtd_activate {
  my $settings = shift();
  return "Read the docs version for the new release has to be activated";
}

sub remedy_rtd_activate {
  my $settings = shift();

  trace("Failed to set read the docs version to active") unless(rtd_api_version(
    $settings, 'PATCH',
    req_json_ref => {
      active => $JSON::PP::true,
      hidden => $JSON::PP::false,
      privacy_level => 'public',
    },
    expect_status => 204,
  ));
  return 1;
}

############################################################################

sub verify_trigger_shapes_demo_build {
  my $settings = shift();

  my $run = get_last_workflow_run($settings, $shapes_workflow);
  if (!defined($run)) {
    return 0;
  }
  return 1;
}

sub message_trigger_shapes_demo_build {
  my $settings = shift();
  return "Shapes demo GitHub Actions workflow has to be triggered";
}

sub remedy_trigger_shapes_demo_build {
  my $settings = shift();

  trigger_workflow_run($settings, $shapes_workflow);

  return 1;
}

############################################################################

sub verify_trigger_rtps_interop_test_build {
  my $settings = shift();

  my $run = get_last_workflow_run($settings, $rtps_interop_test_workflow);
  if (!defined($run)) {
    return 0;
  }
  return 1;
}

sub message_trigger_rtps_interop_test_build {
  my $settings = shift();
  return "RTPS Interop Test GitHub Actions workflow has to be triggered";
}

sub remedy_trigger_rtps_interop_test_build {
  my $settings = shift();

  trigger_workflow_run($settings, $rtps_interop_test_workflow);

  return 1;
}

############################################################################

sub verify_trigger_xtypes_interop_test_build {
  my $settings = shift();

  my $run = get_last_workflow_run($settings, $xtypes_interop_test_workflow);
  if (!defined($run)) {
    return 0;
  }
  return 1;
}

sub message_trigger_xtypes_interop_test_build {
  my $settings = shift();
  return "XTypes Interop Test GitHub Actions workflow has to be triggered";
}

sub remedy_trigger_xtypes_interop_test_build {
  my $settings = shift();

  trigger_workflow_run($settings, $xtypes_interop_test_workflow);

  return 1;
}

############################################################################

sub verify_release_occurred_flag {
  my $settings = shift();

  return $settings->{release_occurred};
}

sub remedy_release_occurred_flag {
  my $settings = shift();

  $settings->{release_occurred} = 1;
  write_workspace_info($settings);

  return 1;
}

############################################################################

my $status = 0;

# Process Optional Arguments
my $print_help = 0;
my $print_list = 0;
my $print_list_all = 0;
my $step_expr = 0;
my $remedy = 0;
my $force = 0;
my $remote = $default_remote;
my $branch = $default_branch;
my $github_user = $default_github_user;
my $mock = 0;
my $micro = 0;
my $next_version = "";
my $metadata = $default_post_release_metadata;
my $skip_website = 0;
my $skip_github = undef;
my $force_not_highest_version = 0;
my $upload_artifacts = 0;
my $update_authors = 0;
my $update_ace_tao = 0;
my $cherry_pick_prs = 0;

GetOptions(
  'help' => \$print_help,
  'list' => \$print_list,
  'list-all' => \$print_list_all,
  'steps=s' => \$step_expr,
  'remedy' => \$remedy,
  'force' => \$force,
  'remote=s' => \$remote,
  'branch=s' => \$branch,
  'github-user=s' => \$github_user,
  'mock' => \$mock,
  'micro' => \$micro,
  'next-version=s' => \$next_version,
  'metadata=s' => \$metadata,
  'skip-website' => \$skip_website ,
  'skip-github=i' => \$skip_github,
  'upload-artifacts' => \$upload_artifacts,
  'update-authors' => \$update_authors,
  'update-ace-tao' => \$update_ace_tao,
  'cherry-pick-prs' => \$cherry_pick_prs,
) or arg_error("Invalid option");

if ($print_help) {
  print help();
  exit(0);
}

if ($print_list_all) {
  $print_list = 1;
}

if (defined($skip_github)) {
  $force_not_highest_version = $skip_github ? 0 : 1;
  $skip_github = 1;
}

my $workspace = "";
my $parsed_version;
my $parsed_next_version;
my $version = "";
my $base_name = "";
my $series_branch = "";
my $dev_branch = "";
my $major_branch = "";
my $dev_next_version = "";
my $parsed_dev_next_version;

my $ignore_args = $update_authors || $print_list_all || $update_ace_tao || $cherry_pick_prs;
if ($ignore_args) {
  $parsed_version = $zero_version;
  $parsed_next_version = $zero_version;
}
else {
  if (scalar(@ARGV) != 2) {
    arg_error("Expecting 2 positional arguments");
  }

  if ($micro) {
    if ($branch eq $default_branch) {
      arg_error("For micro releases, you must define the branch you want to use with --branch");
    }
  }

  # Process WORKSPACE Argument
  $workspace = $ARGV[0] || "";
  if ($workspace) {
    $workspace = normalizePath($workspace);
  }

  # Process VERSION Argument
  $parsed_version = parse_version($ARGV[1] || "");
  if ($parsed_version) {
    $version = $parsed_version->{string};
    print("Version to release is $version\n");
    $base_name = "${base_name_prefix}$parsed_version->{tag_string}";
    $series_branch = "${git_name_prefix}$parsed_version->{series_string}";
    $dev_branch = "${series_branch}-dev";
    $major_branch = "${git_name_prefix}$parsed_version->{major}";
    if (!$micro) {
      $dev_next_version = sprintf("%s.%d-%s", $parsed_version->{series_string},
        $parsed_version->{micro} + 1, $metadata);
      $parsed_dev_next_version = parse_version($dev_next_version);
      if ($parsed_version->{micro} != 0) {
        exit(0) if (!yes_no(
          "Version looks like a micro release, but --micro wasn't passed! Continue?"));
      }
    }
    else {
      if ($parsed_version->{micro} == 0) {
        exit(0) if (!yes_no(
          "Version looks like a major or minor release, but --micro was passed! Continue?"));
      }
      if ($branch ne $dev_branch) {
        exit(0) if (!yes_no(
          "Micro releases are normally made on $dev_branch, but --branch is $branch! Continue?"));
      }
    }
    if (!$next_version) {
      my $next_minor = int($parsed_version->{minor}) + ($micro ? 0 : 1);
      my $next_micro = $micro ? (int($parsed_version->{micro}) + 1) : 0;
      $next_version = sprintf("%s.%d.%d", $parsed_version->{major}, $next_minor, $next_micro);
    }
    $next_version .= "-${metadata}";
    $parsed_next_version = parse_version($next_version);
    if (!$parsed_next_version) {
      arg_error("Invalid next version: $next_version");
    }
    $next_version = $parsed_next_version->{string};
    print("Next after this version is going to be $next_version\n");
  }
  else {
    arg_error("Invalid version: $version");
  }
}

my $release_timestamp = POSIX::strftime($release_timestamp_fmt, gmtime);
$release_timestamp =~ s/  / /g; # Single digit days of the month result in an extra space

my $this_changelog = "docs/history/ChangeLog-$version";
my $this_news = "docs/news.d/_releases/v$version.rst";
my %global_settings = (
    list => $print_list,
    list_all => $print_list_all,
    remedy => $remedy,
    force => $force,
    micro => $micro,
    remote => $remote,
    branch => $branch,
    series_branch => $series_branch,
    dev_branch => $dev_branch,
    major_branch => $major_branch,
    dev_next_version => $dev_next_version,
    parsed_dev_next_version => $parsed_dev_next_version,
    github_user => $github_user,
    version => $version,
    parsed_version => $parsed_version,
    next_version => $next_version,
    parsed_next_version => $parsed_next_version,
    base_name => $base_name,
    git_tag => git_tag($parsed_version),
    tgz_worktree => "$workspace/tgz/${base_name}",
    zip_worktree => "$workspace/zip/${base_name}",
    tar_src => "${base_name}.tar",
    tgz_src => "${base_name}.tar.gz",
    zip_src => "${base_name}.zip",
    md5_src => "${base_name}.md5",
    sha256_src => "${base_name}.sha256",
    timestamp => $release_timestamp,
    git_url => "git\@github.com:${github_user}/${repo_name}.git",
    github_repo => $repo_name,
    github_token => $ENV{GITHUB_TOKEN},
    read_the_docs_token => $ENV{READ_THE_DOCS_TOKEN},
    changelog => $this_changelog,
    news => $this_news,
    modified => {
        $readme_file => 1,
        "NEWS.md" => 1,
        "PROBLEM-REPORT-FORM" => 1,
        "VERSION.txt" => 1,
        "dds/Version.h" => 1,
        $this_changelog => 1,
        $this_news => 1,
    },
    skip_website => $skip_website,
    workspace => $workspace,
    workspace_info_file_path => "$workspace/$workspace_info_filename",
    mock => $mock,
    skip_github => $skip_github,
    force_not_highest_version => $force_not_highest_version,
);

if (!$ignore_args) {
  new_pithub(\%global_settings, needs_token => 1);
  check_workspace(\%global_settings);

  if ($mock) {
    if (!$skip_github && $github_user eq $default_github_user) {
      trace("--github-user can't be left to default when using --mock!");
    }
  }

  my $current_branch = get_current_branch();
  if ($current_branch ne $branch){
    exit(0) if (!yes_no("git is on the $current_branch branch, but the script " .
      "is going to assume it's on the $branch branch, continue?"));
  }
}

my @release_steps = (
  {
    name => 'Update VERSION.txt File',
    verify => sub{verify_update_version_file(@_)},
    message => sub{message_update_version_file(@_)},
    remedy => sub{remedy_update_version_file(@_)},
    can_force => 1,
  },
  {
    name => 'Update Version.h File',
    verify => sub{verify_update_version_h_file(@_)},
    message => sub{message_update_version_h_file(@_)},
    remedy => sub{remedy_update_version_h_file(@_)},
    can_force => 1,
  },
  {
    name => 'Update PROBLEM-REPORT-FORM File',
    verify => sub{verify_update_prf_file(@_)},
    message => sub{message_update_prf_file(@_)},
    remedy => sub{remedy_update_prf_file(@_)},
    can_force => 1,
  },
  {
    name => 'Update README.md File',
    verify => sub{verify_update_readme_file(@_)},
    message => sub{message_update_readme_file(@_)},
    remedy => sub{remedy_update_readme_file(@_)},
    can_force => 1,
  },
  {
    name => 'Create ChangeLog File',
    verify => sub{verify_changelog(@_)},
    message => sub{message_changelog(@_)},
    remedy => sub{remedy_changelog(@_)},
    can_force => 1,
  },
  {
    name => 'Update AUTHORS File',
    verify => sub{verify_authors(@_)},
    message => sub{message_authors(@_)},
    remedy => sub{remedy_authors(@_)},
    can_force => 1,
  },
  {
    name => 'Process News',
    verify => sub{verify_news(@_)},
    message => sub{message_news(@_)},
    remedy => sub{remedy_news(@_)},
  },
  {
    name => 'Commit Release Changes',
    verify => sub{
      my $settings = shift();
      my $step_options = shift();
      return verify_git_status_clean($settings, {%{$step_options}, strict => 1});
    },
    message => sub{message_commit_git_changes(@_)},
    remedy => sub{remedy_git_status_clean(@_)},
  },
  {
    name => 'Create Tag',
    verify => sub{verify_git_tag(@_)},
    message => sub{message_git_tag(@_)},
    remedy => sub{remedy_git_tag(@_)},
  },
  {
    name => 'Verify Remote',
    verify => sub{verify_git_remote(@_)},
    message => sub{message_git_remote(@_)},
    skip => $global_settings{skip_github},
  },
  {
    name => 'Check Major Version Branch',
    prereqs => ['Verify Remote'],
    verify => sub{verify_major_branch(@_)},
    message => sub{message_major_branch(@_)},
    skip => $global_settings{skip_github} || !$global_settings{is_highest_in_major},
  },
  {
    name => 'Push Release Changes',
    prereqs => ['Verify Remote', 'Check Major Version Branch'],
    verify => sub{verify_git_changes_pushed(@_)},
    message => sub{message_git_changes_pushed(@_)},
    remedy => sub{remedy_git_changes_pushed(@_)},
    skip => $global_settings{skip_github},
  },
  {
    name => 'Create Release Branches',
    prereqs => ['Create Tag'],
    verify => sub{verify_create_release_branches(@_)},
    message => sub{message_create_release_branches(@_)},
    remedy => sub{remedy_create_release_branches(@_)},
  },
  {
    name => 'Update Development Branch for Post-Release',
    prereqs => ['Create Release Branches'],
    verify => sub{verify_dev_branch_post_release(@_)},
    message => sub{message_dev_branch_post_release(@_)},
    remedy => sub{remedy_dev_branch_post_release(@_)},
    skip => $global_settings{micro},
  },
  {
    name => 'Push Release Branches',
    prereqs => [
      'Create Release Branches',
      'Update Development Branch for Post-Release',
      'Verify Remote',
      'Push Release Changes',
    ],
    verify => sub{verify_push_release_branches(@_)},
    message => sub{message_push_release_branches(@_)},
    remedy => sub{remedy_push_release_branches(@_)},
    skip => $global_settings{skip_github},
  },
  {
    name => 'Create Unix Release Worktree',
    prereqs => ['Create Tag'],
    verify => sub{release_archive_worktree_verify('tgz', @_)},
    message => sub{release_archive_worktree_message('tgz', @_)},
    remedy => sub{release_archive_worktree_remedy('tgz', @_)},
  },
  {
    name => 'Create Unix Release Archive',
    prereqs => ['Create Unix Release Worktree'],
    verify => sub{release_archive_verify('tgz', @_)},
    message => sub{release_archive_message('tgz', @_)},
    remedy => sub{release_archive_remedy('tgz', @_)},
  },
  {
    name => 'Create Windows Release Worktree',
    prereqs => ['Create Tag'],
    verify => sub{release_archive_worktree_verify('zip', @_)},
    message => sub{release_archive_worktree_message('zip', @_)},
    remedy => sub{release_archive_worktree_remedy('zip', @_)},
  },
  {
    name => 'Create Windows Release Archive',
    prereqs => ['Create Windows Release Worktree'],
    verify => sub{release_archive_verify('zip', @_)},
    message => sub{release_archive_message('zip', @_)},
    remedy => sub{release_archive_remedy('zip', @_)},
  },
  {
    name => 'Create MD5 Checksum File',
    prereqs => [
      'Create Unix Release Archive',
      'Create Windows Release Archive',
    ],
    verify => sub{verify_md5_checksum(@_)},
    message => sub{message_md5_checksum(@_)},
    remedy => sub{remedy_md5_checksum(@_)},
  },
  {
    name => 'Create sha256 Checksum File',
    prereqs => [
      'Create Unix Release Archive',
      'Create Windows Release Archive',
    ],
    verify => sub{verify_sha256_checksum(@_)},
    message => sub{message_sha256_checksum(@_)},
    remedy => sub{remedy_sha256_checksum(@_)},
  },
  {
    name => 'Upload to GitHub',
    verify => sub{verify_github_upload(@_)},
    message => sub{message_github_upload(@_)},
    remedy => sub{remedy_github_upload(@_)},
    skip => $global_settings{skip_github},
  },
  {
    name => 'Release Website',
    verify => sub{verify_website_release(@_)},
    message => sub{message_website_release(@_)},
    remedy => sub{remedy_website_release(@_)},
    skip => $global_settings{skip_website} || $global_settings{skip_github},
  },
  {
    name => 'Record that the Release Occurred',
    verify => sub{verify_release_occurred_flag(@_)},
    message => sub{return "Release ouccured flag needs to be set"},
    remedy => sub{remedy_release_occurred_flag(@_)},
  },
  {
    name => 'Update VERSION.txt for Post-Release',
    verify => sub{
      my $settings = shift();
      my $step_options = shift();
      return verify_update_version_file($settings, {%{$step_options}, post_release => 1});
    },
    message => sub{message_update_version_file(@_)},
    remedy => sub{remedy_update_version_file(@_, 1)},
    can_force => 1,
    post_release => 1,
  },
  {
    name => 'Update Version.h for Post-Release',
    verify => sub{
      my $settings = shift();
      my $step_options = shift();
      return verify_update_version_h_file($settings, {%{$step_options}, post_release => 1});
    },
    message => sub{message_update_version_h_file(@_)},
    remedy => sub{remedy_update_version_h_file(@_, 1)},
    can_force => 1,
    post_release => 1,
  },
  {
    name => 'Update PROBLEM-REPORT-FORM for Post-Release',
    verify => sub{
      my $settings = shift();
      my $step_options = shift();
      return verify_update_prf_file($settings, {%{$step_options}, post_release => 1});
    },
    message => sub{message_update_prf_file(@_, 1)},
    remedy => sub{remedy_update_prf_file(@_, 1)},
    can_force => 1,
    post_release => 1,
  },
  {
    name => 'Update README.md File for Post-Release',
    verify => sub{
      my $settings = shift();
      my $step_options = shift();
      return verify_update_readme_file($settings, {%{$step_options}, post_release => 1});
    },
    message => sub{message_update_readme_file(@_, 1)},
    remedy => sub{remedy_update_readme_file(@_, 1)},
    # Otherwise this would revert the README to the last micro version and it
    # doesn't make sense for it to be latest-release, so just leave it.
    skip => $global_settings{micro},
    can_force => 1,
    post_release => 1,
  },
  {
    name => 'Commit Post-Release Changes',
    verify => sub{
      my $settings = shift();
      my $step_options = shift();
      verify_git_status_clean($settings, {%{$step_options}, strict => 1});
    },
    message => sub{message_commit_git_changes(@_)},
    remedy => sub{remedy_git_status_clean(@_, 1)},
    post_release => 1,
  },
  {
    name => 'Push Post-Release Changes',
    prereqs => ['Verify Remote'],
    verify => sub{verify_git_changes_pushed(@_)},
    message => sub{message_git_changes_pushed(@_)},
    remedy => sub{remedy_git_changes_pushed(@_, 0)},
    post_release => 1,
    skip => $global_settings{skip_github},
  },
  {
    name => 'Activate Version on Read the Docs',
    verify => sub{verify_rtd_activate(@_)},
    message => sub{message_rtd_activate(@_)},
    remedy => sub{remedy_rtd_activate(@_)},
    post_release => 1,
    can_force => 1,
  },
  {
    name => 'Trigger Shapes Demo Build',
    verify => sub{verify_trigger_shapes_demo_build(@_)},
    message => sub{message_trigger_shapes_demo_build(@_)},
    remedy => sub{remedy_trigger_shapes_demo_build(@_)},
    post_release => 1,
    skip => $global_settings{skip_github} || !$global_settings{is_highest_version},
  },
  {
    name => 'Trigger RTPS Interop Test Build',
    verify => sub{verify_trigger_rtps_interop_test_build(@_)},
    message => sub{message_trigger_rtps_interop_test_build(@_)},
    remedy => sub{remedy_trigger_rtps_interop_test_build(@_)},
    post_release => 1,
    skip => $global_settings{skip_github} || !$global_settings{is_highest_version},
  },
  {
    name => 'Trigger XTypes Interop Test Build',
    verify => sub{verify_trigger_xtypes_interop_test_build(@_)},
    message => sub{message_trigger_xtypes_interop_test_build(@_)},
    remedy => sub{remedy_trigger_xtypes_interop_test_build(@_)},
    post_release => 1,
    skip => $global_settings{skip_github} || !$global_settings{is_highest_version},
  },
);

# For all steps, check for missing required attributes, fill others
foreach my $step_index (1..scalar(@release_steps)) {
  my $step = $release_steps[$step_index - 1];
  my @required = (
    'name',
    'verify',
    'message',
  );
  foreach my $attr (@required) {
    if (not exists $step->{$attr}) {
      die "Step #${step_index} is missing required \"${attr}\" attribute!";
    }
  }
  if ($step->{prereqs}) {
    foreach my $prereq_name (@{$step->{prereqs}}) {
      get_step_by_name($prereq_name);
    }
  }
  $step->{verified} = 0;
  if (not exists $step->{can_force}) {
    $step->{can_force} = 0;
  }
  if (not exists $step->{post_release}) {
    $step->{post_release} = 0;
  }
}

sub get_step_by_name {
  my ($name) = @_;
  foreach my $i (1..scalar(@release_steps)) {
    my $step = $release_steps[$i-1];
    if ($name eq $step->{name}) {
      return $i;
    }
  }
  die "Could not find step named: $name";
}

my $half_divider = '-' x 40;
my $divider = $half_divider x 2;

sub run_step {
  my $settings = shift();
  my $release_steps = shift();
  my $step_number = shift();
  my %args = @_;
  my $run_count_ref = $args{counts}->{run};
  my $skip_count_ref = $args{counts}->{skip};
  my $fail_count_ref = $args{counts}->{fail};
  my $prereq_of = $args{prereq_of};

  my $step = $release_steps->[$step_number-1];
  my $title = $step->{name};

  if (!$settings->{list_all} && ($step->{skip} || $step->{verified} ||
      ($settings->{release_occurred} && !$step->{post_release}))) {
    ++${$skip_count_ref};
    return;
  }

  if ($prereq_of) {
    print(" A prereq. of \"$prereq_of\" is ");
  }
  print "$step_number: $title\n";
  return if $settings->{list};

  ++${$run_count_ref};

  # Check Prerequisite Steps
  if ($step->{prereqs}) {
    foreach my $prereq_name (@{$step->{prereqs}}) {
      run_step($settings, $release_steps, get_step_by_name($prereq_name), prereq_of => $title);
    }
  }

  # Run the verification
  if (!$step->{verify}($settings, {remedy_verify => 0})) {
    # Failed
    print "$divider\n";
    print "  " . $step->{message}($settings) . "\n";

    my $remedied = 0;
    my $forced = 0;
    # If a remedy is available and --remedy specified
    if ($step->{remedy} && $settings->{remedy}) {
      # Try remediation
      if (!$step->{remedy}($settings)) {
        print "  !!!! Remediation did not complete\n";
      # Reverify
      }
      elsif (!$step->{verify}($settings, {remedy_verify => 1})) {
        print "  !!!! Remediation did not pass verification\n";
      }
      else {
        print "  Done!\n";
        $remedied = 1;
      }
    }

    if (!$remedied) {
      ++${$fail_count_ref};

      # If not remedied, try forcing
      if ($step->{can_force} && $settings->{force}) {
        $forced = 1;
        print "Forcing Past This Step!\n";
      }
    }

    if (!($remedied || $forced)) {
      if ($step->{remedy}) {
        if (!$settings->{remedy}) {
          print "  Use --remedy to attempt a fix\n";
        }
      }
      else {
        print "  Step can NOT be automatically resolved using --remedy\n";
      }
      if ($step->{can_force}) {
        if (!$settings->{force}) {
          print "  Use --force to force past this step\n";
        }
      }
      else {
        print "  Step can NOT be forced using --force\n";
      }
    }

    die unless ($remedied || $forced);
    print "$divider\n";
  }

  my $prereq_insert = '';
  if ($prereq_of) {
    $prereq_insert = "Prereq. of \"$prereq_of\", ";
  }
  print " $prereq_insert Step $step_number \"$title\" is OK!\n";

  $step->{verified} = 1;
}

my $alt = $upload_artifacts || $update_authors || $cherry_pick_prs;
if ($upload_artifacts) {
  upload_artifacts(\%global_settings);
}
elsif ($update_authors) {
  remedy_authors(\%global_settings);
}
elsif ($update_ace_tao) {
  update_ace_tao(\%global_settings);
}
elsif ($cherry_pick_prs) {
  cherry_pick_prs(\%global_settings, map { int($_) } @ARGV);
}
elsif (!$alt && ($ignore_args || ($workspace && $parsed_version))) {
  my @steps_to_do;
  my $no_steps = scalar(@release_steps);
  if ($step_expr) {
    @steps_to_do = parse_step_expr($no_steps, $step_expr);
  }
  else {
    @steps_to_do = 1..$no_steps;
  }

  my $run_count = 0;
  my $skip_count = 0;
  my $fail_count = 0;
  foreach my $step_number (@steps_to_do) {
    run_step(\%global_settings, \@release_steps, $step_number,
      counts => {run => \$run_count, skip => \$skip_count, fail => \$fail_count});
  }

  print("Ran: $run_count\n") if ($run_count);
  print("Skipped: $skip_count\n") if ($skip_count);
  print("Failed: $fail_count\n") if ($fail_count);
}
else {
  $status = 1;
  print STDERR "ERROR: Invalid arguments, see --help for valid usage\n";
}

exit $status;
