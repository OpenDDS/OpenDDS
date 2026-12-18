##############
GitHub Actions
##############

********
Overview
********

GitHub Actions is the continuous integration solution currently being used to evaluate the readiness of pull requests.
It builds OpenDDS and runs the test suite across a wide variety of operation systems and build configurations.

*************************************
Legend for GitHub Actions Build Names
*************************************

Operating System
================

* u22/u24 - Ubuntu 22.04/24.04
* w22/w25 - Windows Server 2022/Windows Server 2025
* m15 - macOS 15

.. seealso::

  `GitHub Runner Images <https://github.com/actions/runner-images>`__

Build Configuration
===================

* x86 - Windows 32 bit. If not specified, x64 is implied.
* re - Release build.  If not specified, Debug is implied.
* clangX/gccY - compiler used to build OpenDDS.
  If not specified, the default system compiler is used.
  Windows Server 2022 and 2025 use Visual Studio 2022

Build Type
==========

* stat - Static build
* bsafe/esafe - Base Safety/Extended Safety build
* sec - Security build
* asan/tsan - Address/Thread Sanitizer build

Build Options
=============

* o1 - enables ``--optimize``
* d0 - enables ``--no-debug``
* i0 - enables ``--no-inline``
* p1 - enables ``--ipv6``
* w1 - enables wide characters
* v1 - enables versioned namespace
* cpp03 - ``--std=c++03``
* j/j<N> - Java version default/N
* acem - uses ACE_TAO's master branch instead of ace6tao2
* xer0 - disables xerces
* qt - enables ``--qt``
* ws - enables ``--wireshark``
* js0 - enables ``--no-rapidjson``
* a1 - enables TAO's Anys using ``--features=dds_suppress_anys=0``

Feature Mask
============

This is a mask in an attempt to keep names shorter.

* FM-08

  * ``--no-built-in-topics``
  * ``--no-content-subscription``
  * ``--no-ownership-profile``
  * ``--no-object-model-profile``
  * ``--no-persistence-profile``

* FM-1f

  * ``--no-built-in-topics``

* FM-2c

  * ``--no-content-subscription``
  * ``--no-object-model-profile``
  * ``--no-persistence-profile``

* FM-2f

  * ``--no-content-subscription``

* FM-37

  * ``--no-content-filtered-topics``

***************************
build_and_test.yml Workflow
***************************

Our main `workflow <https://docs.github.com/en/actions/reference/workflow-syntax-for-github-actions>`_ which dictates our GitHub Actions run is :ghfile:`.github/workflows/build_and_test.yml`.
It defines jobs, which are the tasks that are run by the CI.

Triggering the Build And Test Workflow
======================================

There are a couple ways in which a run of build and test workflow can be `started <https://docs.github.com/en/actions/reference/events-that-trigger-workflows>`_.

Any pull request targeting master will automatically run the OpenDDS workflows.
This form of workflow run will simulate a merge between the branch and master.

Push events on branches prefixed ``gh_wf_`` will trigger workflow runs on the fork in which the branch resides.
These fork runs of GitHub Actions can be viewed in the "Actions" tab.
Runs of the workflow on forks will not simulate a merge between the branch and master.

Job Types
=========

There are a number of job types that are contained in the file build_and_test.yml.
Where possible, a configuration will contain 3 jobs.
The first job that is run is *ACE_TAO_*.
This will create an artifact which is used later by the OpenDDS build.
The second job is *build_*, which uses the previous *ACE_TAO_* job to configure and build OpenDDS.
This job will then export an artifact to be used in the third step.
The third step is the *test_* job, which runs the appropriate tests for the associated OpenDDS configuration.

Certain builds do not follow this 3 step model.
Static and Release builds have a large footprint and therefore cannot fit the entire test suite onto a GitHub Actions runner.
As a result, they only build and run a subset of the tests in their final jobs, but then have multiple final jobs to increase test coverage.
These jobs are prefixed by:

- *compiler_* (and for some build configurations, *compiler2_*) which runs the :ghfile:`tests/DCPS/Compiler` tests.
- *unit_* which runs the unit tests located in :ghfile:`tests/unit-tests`.
- *messenger_* which runs the tests in :ghfile:`tests/DCPS/Messenger` and :ghfile:`tests/DCPS/C++11/Messenger`.

To shorten the runtime of the continuous integration, some other builds will not run the test suite.

All builds with safety profile disabled and ownership profile enabled, will run the :ghfile:`tests/cmake` tests.
Test runs which only contain CMake tests are prefixed by ``cmake_``.

Local Composite Actions
=======================

The workflow uses local composite actions in :ghfile:`.github/actions` to share steps across jobs.
Because the workflow checks out the repository into ``OpenDDS``, it calls them with
``uses: ./OpenDDS/.github/actions/<action-name>`` after the ``checkout OpenDDS`` step.
Keep the action definitions available at that path until post-job cleanup finishes.
The Windows x86 jobs that move the checkout to ``C:\OpenDDS`` copy ``.github`` back to the original workspace path for this reason.

* ``checkout-deps`` checks out ACE_TAO when ``ace-tao-path`` is set, and checks out MPC unless ``mpc`` is ``false``.
* ``ace-tao-cache`` restores an ACE_TAO archive and exposes a ``cache-hit`` output so callers can skip building and packing on a cache hit.
* ``pack-artifact`` archives build outputs and uploads them. With ``skip-pack`` set, it uploads the archive already restored from cache.
* ``extract-artifact`` downloads and extracts an archive from an earlier job and can remove the archive after extraction.
* ``run-autobuild`` and ``run-autobuild-windows`` check out autobuild, run the requested tests, and upload the logs. The former is used on Linux and macOS, and the latter loads ``setenv.cmd`` on Windows.
* ``scoreboard-upload`` checks the autobuild results and uploads logs to the scoreboard only on the configured branch of the upstream repository.
* ``setup-vcpkg`` creates a manifest at the workspace root and installs the requested Windows dependencies from that manifest.

Job-specific configure and build steps stay in the workflow, as do the problem matcher registrations checked by the workflow linter.
Some jobs also keep custom packaging or test steps inline.

.. _github-actions-art:

.lst Files
==========

.lst files contain a list of tests with configuration options that will turn tests on or off.
The *test_* jobs pass in :ghfile:`tests/dcps_tests.lst`.
MacOS, Windows 22, Static, and Release builds instead use :ghfile:`tests/core_ci_tests.lst`.
The Thread Sanatizer build uses :ghfile:`tests/tsan_tests.lst`.
This separation of .lst files is due to how excluding all but a few tests in the ``dcps_tests.lst`` would require adding a new config option to every test we didn't want to run.
There is a separate security test list, :ghfile:`tests/security/security_tests.lst`, which governs the security tests which are run when ``--security`` is passed to ``auto_run_tests.pl``.
The last list file used by ``build_and_test.yml`` is :ghfile:`tools/modeling/tests/modeling_tests.lst`, which is included by passing ``--modeling`` to ``auto_run_tests.pl``.

To disable a test in GitHub Actions, ``!GH_ACTIONS`` must be added next to the test in the .lst file.
There are similar test blockers which only block for specific GitHub Actions configurations from running marked tests:

* ``!GH_ACTIONS_ASAN`` blocks the Address Sanitizer builds

These blocks are necessary because certain tests cannot properly run on GitHub Actions due to how the runners are configured.
``-Config GH_ACTIONS`` is assumed by ``auto_run_tests.pl`` when running on GitHub Actions, but the other test configurations must be passed using ``-Config``.

.. seealso::

  :doc:`running_tests`
    For how ``auto_run_tests.pl`` and the lst files work in general.

Workflow Checks
===============

The :ghfile:`.github/workflows/lint.yml` workflow runs :ghfile:`.github/workflows/lint_build_and_test.pl`, which checks that the :ghfile:`.github/workflows/build_and_test.yml` workflow has `gcc-problem-matcher <https://github.com/ammaraskar/gcc-problem-matcher>`_ and `msvc-problem-matcher <https://github.com/ammaraskar/msvc-problem-matcher>`_ in the correct places.

Running this script requires the YAML CPAN module.
As a safety measure, it has some picky rules about how steps are named and ordered.
In simplified terms, these rules include:

* If used, the problem matcher must be appropriate for the platform the job is running on.
* The problem matcher must not be declared before steps that are named "setup gtest" or named like "build ACE/TAO".
  This should reduce any warnings from Google Test or ACE/TAO.
* A problem matcher should be declared before steps that start with "build" or contain "make".
  These steps should also contain ``cmake --build``, ``make``, or ``msbuild`` in their ``run`` string.

Test Results
============

The tests are run using `autobuild <https://github.com/DOCGroup/autobuild>`_ which creates a number of output files that are turned into a GitHub artifact.
The ``scoreboard-upload`` action, or an inline ``check results`` step in some jobs, uses :ghfile:`tools/scripts/autobuild_brief_html_to_text.pl` to summarize the local logs and fails the job if the summary does not report zero failures.
The uploaded artifact is available for further debugging.

Artifacts
=========

Artifacts from the continuous integration run can be downloaded by clicking details on one of the Build & Test runs.
Once all jobs are completed, a dropdown will appear on the bar next to "Re-run jobs", called "Artifacts" which lists each artifact that can be downloaded.

Alternatively, clicking the "Summary" button at the top of the list of jobs will list all the available artifacts at the bottom of the page.

Using Artifacts to Replicate Builds
-----------------------------------

You can download the ``ACE_TAO_`` and ``build_`` artifacts then use them for a local build, so long as your operating system is the same as the one on the runner.

1. ``git clone`` the ACE_TAO branch which is targeted by the build.
   This is usually going to be ``ace6tao2``.
2. ``git clone --recursive`` the OpenDDS branch on which the CI was run.
3. Merge OpenDDS master into your cloned branch.
4. run ``tar xvfJ`` from inside the cloned ACE_TAO, targeting the ``ACE_TAO_*.tar.xz`` file.
5. run ``tar xvfJ`` from inside the cloned OpenDDS, targeting the ``build_*.tar.xz`` file.
6. Adjust the setenv.sh located inside OpenDDS to match the new locations for your ACE_TAO, and OpenDDS.
   The word "runner" should not appear within the setenv.sh once you are finished.

You should now have a working duplicate of the build that was run on GitHub Actions.
This can be used for debugging as a way to quickly set up a problematic build.

Using Artifacts to View More Test Information
---------------------------------------------

Tests failures which are recorded on GitHub only contain a brief capture of output surrounding a failure.
This is useful for some tests, but it can often be helpful to view more of a test run.
This can be done by downloading the artifact for a test step you are viewing.
This test step artifact contains a number of files including ``output.log_Full.html``.
This is the full log of all output from all test runs done for the corresponding job.
It should be opened in either a text editor or Firefox, as Chrome will have issues due to the length of the file.

Caching
========

The workflow uses the GitHub Actions cache to reuse build archives across runs, and uploads them as artifacts to share with downstream jobs.
For jobs using ``ace-tao-cache``, the key includes ``key-version``, the job ID, the ACE_TAO ref and commit SHA, the compiler version, and optionally the JDK version.
On a cache miss the job builds and packs a new archive, which the cache action saves after a successful job.
On a cache hit the job skips those steps and uploads the restored archive.
Bump ``key-version`` for a job to force a rebuild when a change to its build or packaging steps is not reflected in the other parts of the key.
