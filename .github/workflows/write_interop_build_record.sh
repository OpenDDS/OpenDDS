#!/usr/bin/env bash
# Write the build record that omg-dds/dds-rtps and omg-dds/dds-xtypes ask for
# with each executable upload (section 3 of their RELEASE_PROCESS.md).
#
# Usage: write_interop_build_record.sh REPO CMAKE_DIR EXECUTABLE OUTPUT [CMAKE_ARG...]
#   REPO        Name of the interop repo, checked out in a directory of the same name
#   CMAKE_DIR   Directory of the OpenDDS CMake project, relative to REPO
#   EXECUTABLE  Path of the built executable
#   OUTPUT      Path of the record to write
#   CMAKE_ARG   Extra arguments the workflow passed to the cmake configure command
#
# Uses CONFIGURE_OPTIONS, OPENDDS_TARGETS, APT_PACKAGES, ACE_COMMIT, and
# COMPILER_VERSION from the workflow, and the GITHUB_* variables from GitHub Actions.

set -euo pipefail

repo="$1"
cmake_dir="$2"
executable="$3"
output="$4"
shift 4
cmake_args="${*:+ $*}"

repo_commit="$(git -C "$repo" rev-parse HEAD)"
repo_branch="$(git -C "$repo" rev-parse --abbrev-ref HEAD)"
mpc_commit="$(git -C OpenDDS/ACE_TAO/ACE/MPC rev-parse HEAD)"
opendds_version="$(sed -n 's/^#define OPENDDS_VERSION "\(.*\)"/\1/p' OpenDDS/dds/Version.h)"
sha256="$(sha256sum "$executable" | cut -d ' ' -f 1)"
# GITHUB_WORKFLOW_REF is OWNER/REPO/PATH@REF
workflow_path="${GITHUB_WORKFLOW_REF%@*}"
workflow_url="${GITHUB_SERVER_URL}/${GITHUB_REPOSITORY}/blob/${GITHUB_SHA}/${workflow_path#*/*/}"
run_url="${GITHUB_SERVER_URL}/${GITHUB_REPOSITORY}/actions/runs/${GITHUB_RUN_ID}"

{
  echo "### \`$(basename "$executable")\`"
  echo
  echo "- Date: $(date -u +%d-%m-%Y)"
  echo "- Build branch: \`${repo_branch}\`"
  echo "- Build commit: \`${repo_commit}\`"
  echo "- Executable SHA-256 (not the ZIP): \`${sha256}\`"
  echo "- Build files: [Building configuration (Makefile, CMake, etc...) at the recorded commit](https://github.com/omg-dds/${repo}/tree/${repo_commit}/${cmake_dir})"
  echo
  echo "Build commands and options:"
  echo '```sh'
  echo "# OpenDDS ${opendds_version} (${GITHUB_REF_NAME}, ${GITHUB_SHA}), built by ${run_url}"
  echo "# using ${workflow_url}"
  echo "# ACE/TAO: DOCGroup/ACE_TAO ${ACE_COMMIT} checked out in OpenDDS/ACE_TAO"
  echo "# MPC: DOCGroup/MPC ${mpc_commit} checked out in OpenDDS/ACE_TAO/ACE/MPC"
  echo "# Compiler: ${COMPILER_VERSION}"
  if [ -n "${APT_PACKAGES:-}" ]; then
    echo "# Packages: ${APT_PACKAGES}"
  fi
  echo "cd OpenDDS"
  echo "./configure ${CONFIGURE_OPTIONS}"
  echo "make -j4 ${OPENDDS_TARGETS}"
  echo ". ./setenv.sh"
  echo "cd ../${repo}/${cmake_dir}"
  echo "cmake -S . -B build${cmake_args}"
  echo "cmake --build build -- -j4"
  echo '```'
} > "$output"

cat "$output"
