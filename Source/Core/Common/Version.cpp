// Copyright 2008 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Common/Version.h"

#include <string>

#include "Common/scmrev.h"

namespace Common
{
#define EMULATOR_NAME "Dolphin"

#ifdef _DEBUG
#define BUILD_TYPE_STR "Debug "
#elif defined DEBUGFAST
#define BUILD_TYPE_STR "DebugFast "
#else
#define BUILD_TYPE_STR ""
#endif

const std::string& GetEmulatorName()
{
  static const std::string emulator_name = EMULATOR_NAME;
  return emulator_name;
}

const std::string& GetScmRevGitStr()
{
  static const std::string scm_rev_git_str = SCM_REV_STR;
  return scm_rev_git_str;
}

const std::string& GetScmDescStr()
{
  static const std::string scm_desc_str = SCM_DESC_STR;
  return scm_desc_str;

}
const std::string& GetScmRevStr()
{
  static const std::string scm_rev_str = std::string("Dolphin MPN (") + SCM_DESC_STR + ")";
  return scm_rev_str;
}

const std::string& GetScmBranchStr()
{
  static const std::string scm_branch_str = SCM_BRANCH_STR;
  return scm_branch_str;
}

const std::string& GetUserAgentStr()
{
  static const std::string user_agent_str = EMULATOR_NAME "/" SCM_DESC_STR;
  return user_agent_str;
}

const std::string& GetScmDistributorStr()
{
  static const std::string scm_distributor_str = SCM_DISTRIBUTOR_STR;
  return scm_distributor_str;
}

const std::string& GetScmUpdateTrackStr()
{
  static const std::string scm_update_track_str = SCM_UPDATE_TRACK_STR;
  return scm_update_track_str;
}

const std::string& GetNetplayDolphinVer()
{
#if defined(_WIN32)
  static constexpr char platform[] = "Windows";
#elif defined(__APPLE__)
  static constexpr char platform[] = "macOS";
#elif defined(ANDROID)
  static constexpr char platform[] = "Android";
#elif defined(__linux__)
  static constexpr char platform[] = "Linux";
#else
  static constexpr char platform[] = "Unknown";
#endif
  static const std::string netplay_dolphin_ver =
      std::string("MPN (") + SCM_DESC_STR + ") - " + platform;
  return netplay_dolphin_ver;
}

int GetScmCommitsAheadMaster()
{
  // Note this macro can be empty if the master branch does not exist.
  return SCM_COMMITS_AHEAD_MASTER + 0;
}

}  // namespace Common
