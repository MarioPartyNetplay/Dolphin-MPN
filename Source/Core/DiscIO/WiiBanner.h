// Copyright 2017 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <string>
#include <vector>

#include "Common/CommonTypes.h"
#include "DiscIO/Volume.h"

namespace DiscIO
{
class WiiBanner
{
public:
  static constexpr u32 BANNER_WIDTH = 192;
  static constexpr u32 BANNER_HEIGHT = 64;

  explicit WiiBanner(u64 title_id);
  WiiBanner(const Volume& volume, Partition partition);

  bool IsValid() const { return m_valid; }
  std::string GetPath() const { return m_path; }
  std::string GetName() const { return m_name; }
  std::vector<u32> GetBanner(u32* width, u32* height) const;

private:
  void LoadFromTitle(u64 title_id);
  void LoadOpeningBnr(std::vector<u8> data, std::string path);
  bool LoadSaveBanner(const std::string& path);

  bool m_valid = false;
  std::string m_path;
  std::string m_name;
  u32 m_width = 0;
  u32 m_height = 0;
  std::vector<u32> m_banner;
};

}  // namespace DiscIO
