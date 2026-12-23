// Copyright 2009 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include "DiscIO/WiiBanner.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Common/Align.h"
#include "Common/ColorUtil.h"
#include "Common/CommonTypes.h"
#include "Common/FileUtil.h"
#include "Common/IOFile.h"
#include "Common/NandPaths.h"
#include "Common/StringUtil.h"
#include "Common/Swap.h"

#include "DiscIO/DiscExtractor.h"
#include "DiscIO/Filesystem.h"
#include "DiscIO/Volume.h"

namespace DiscIO
{
namespace
{
constexpr u32 BANNER_SIZE = WiiBanner::BANNER_WIDTH * WiiBanner::BANNER_HEIGHT * 2;
constexpr u32 ICON_WIDTH = 48;
constexpr u32 ICON_HEIGHT = 48;
constexpr u32 ICON_SIZE = ICON_WIDTH * ICON_HEIGHT * 2;
constexpr u32 SAVE_BANNER_HEADER_SIZE = 0xA0;
constexpr u32 SAVE_BANNER_MIN_SIZE = SAVE_BANNER_HEADER_SIZE + BANNER_SIZE + ICON_SIZE;
constexpr u32 IMET_HEADER_SIZE = 0x5C0;
constexpr u32 IMET_NAMES_OFFSET = 0x1C;
constexpr u32 NAME_CHARS_LENGTH = 42;
constexpr u32 NUMBER_OF_LANGUAGES = 10;
constexpr u32 MAX_OPENING_BNR_SIZE = 16 * 1024 * 1024;
constexpr u32 MAX_LZ77_OUTPUT_SIZE = 8 * 1024 * 1024;
constexpr u32 MAX_U8_NODES = 4096;
constexpr u32 TPL_MAGIC = 0x0020AF30;
constexpr u32 TPL_FORMAT_RGB5A3 = 5;

bool HasMagic(std::span<const u8> data, size_t offset, std::string_view magic)
{
  return data.size() >= offset + magic.size() &&
         std::memcmp(data.data() + offset, magic.data(), magic.size()) == 0;
}

std::optional<u16> ReadBE16(std::span<const u8> data, size_t offset)
{
  if (data.size() < offset + sizeof(u16))
    return std::nullopt;
  return Common::swap16(data.data() + offset);
}

std::optional<u32> ReadBE32(std::span<const u8> data, size_t offset)
{
  if (data.size() < offset + sizeof(u32))
    return std::nullopt;
  return Common::swap32(data.data() + offset);
}

std::optional<std::vector<u8>> ReadWholeFile(const std::string& path, u32 max_size)
{
  if (!File::IsFile(path))
    return std::nullopt;

  File::IOFile file(path, "rb");
  if (!file)
    return std::nullopt;

  const u64 size = file.GetSize();
  if (size == 0 || size > max_size)
    return std::nullopt;

  std::vector<u8> data(static_cast<size_t>(size));
  if (!file.ReadBytes(data.data(), data.size()))
    return std::nullopt;

  return data;
}

std::vector<u8> ReadVolumeFile(const Volume& volume, const Partition& partition,
                               std::string_view path)
{
  const FileSystem* file_system = volume.GetFileSystem(partition);
  if (!file_system)
    return {};

  const std::unique_ptr<FileInfo> file_info = file_system->FindFileInfo(path);
  if (!file_info || file_info->IsDirectory())
    return {};

  const u32 size = file_info->GetSize();
  if (size == 0 || size > MAX_OPENING_BNR_SIZE)
    return {};

  std::vector<u8> data(size);
  if (ReadFile(volume, partition, file_info.get(), data.data(), data.size()) != data.size())
    return {};

  return data;
}

std::optional<std::string> ReadNullTerminatedName(std::span<const u8> data, size_t offset)
{
  if (offset >= data.size())
    return std::nullopt;

  size_t end = offset;
  while (end < data.size() && data[end] != 0)
    ++end;

  if (end >= data.size())
    return std::nullopt;

  return std::string(reinterpret_cast<const char*>(data.data() + offset), end - offset);
}

std::string ReadIMETName(std::span<const u8> data, size_t imet_offset)
{
  const size_t names_offset = imet_offset + IMET_NAMES_OFFSET;
  const size_t names_size = NAME_CHARS_LENGTH * NUMBER_OF_LANGUAGES * sizeof(char16_t);
  if (data.size() < names_offset + names_size)
    return {};

  std::string first_name;
  for (u32 i = 0; i < NUMBER_OF_LANGUAGES; ++i)
  {
    const size_t language_offset = names_offset + i * NAME_CHARS_LENGTH * sizeof(char16_t);
    std::vector<char16_t> chars(NAME_CHARS_LENGTH);
    std::memcpy(chars.data(), data.data() + language_offset, chars.size() * sizeof(char16_t));
    const std::string name = UTF16BEToUTF8(chars.data(), chars.size());
    if (name.empty())
      continue;
    if (i == static_cast<u32>(Language::English))
      return name;
    if (first_name.empty())
      first_name = name;
  }
  return first_name;
}

std::optional<std::vector<u8>> DecompressLZ77(std::span<const u8> data)
{
  if (data.size() < 8 || !HasMagic(data, 0, "LZ77"))
    return std::nullopt;

  const u8 type = data[4];
  const u32 output_size = data[5] | (u32{data[6]} << 8) | (u32{data[7]} << 16);
  if (output_size == 0 || output_size > MAX_LZ77_OUTPUT_SIZE)
    return std::nullopt;

  std::vector<u8> output;
  output.reserve(output_size);
  size_t src = 8;

  const auto read_byte = [&]() -> std::optional<u8> {
    if (src >= data.size())
      return std::nullopt;
    return data[src++];
  };

  while (output.size() < output_size)
  {
    const std::optional<u8> flags = read_byte();
    if (!flags)
      return std::nullopt;

    for (int bit = 0; bit < 8 && output.size() < output_size; ++bit)
    {
      if ((*flags & (0x80 >> bit)) == 0)
      {
        const std::optional<u8> value = read_byte();
        if (!value)
          return std::nullopt;
        output.push_back(*value);
        continue;
      }

      const std::optional<u8> b1 = read_byte();
      if (!b1)
        return std::nullopt;

      u32 length = 0;
      u32 disp = 0;
      if (type == 0x10)
      {
        const std::optional<u8> b2 = read_byte();
        if (!b2)
          return std::nullopt;
        length = (*b1 >> 4) + 3;
        disp = (((*b1 & 0x0F) << 8) | *b2) + 1;
      }
      else if (type == 0x11)
      {
        const u8 indicator = *b1 >> 4;
        if (indicator == 0)
        {
          const std::optional<u8> b2 = read_byte();
          const std::optional<u8> b3 = read_byte();
          if (!b2 || !b3)
            return std::nullopt;
          length = (((*b1 & 0x0F) << 4) | (*b2 >> 4)) + 0x11;
          disp = (((*b2 & 0x0F) << 8) | *b3) + 1;
        }
        else if (indicator == 1)
        {
          const std::optional<u8> b2 = read_byte();
          const std::optional<u8> b3 = read_byte();
          const std::optional<u8> b4 = read_byte();
          if (!b2 || !b3 || !b4)
            return std::nullopt;
          length = (((*b1 & 0x0F) << 12) | (*b2 << 4) | (*b3 >> 4)) + 0x111;
          disp = (((*b3 & 0x0F) << 8) | *b4) + 1;
        }
        else
        {
          const std::optional<u8> b2 = read_byte();
          if (!b2)
            return std::nullopt;
          length = indicator + 1;
          disp = (((*b1 & 0x0F) << 8) | *b2) + 1;
        }
      }
      else
      {
        return std::nullopt;
      }

      if (disp == 0 || disp > output.size())
        return std::nullopt;

      for (u32 i = 0; i < length && output.size() < output_size; ++i)
        output.push_back(output[output.size() - disp]);
    }
  }

  return output;
}

std::optional<std::span<const u8>> SkipIMD5(std::span<const u8> data)
{
  if (!HasMagic(data, 0, "IMD5"))
    return data;
  if (data.size() < 0x20)
    return std::nullopt;
  return data.subspan(0x20);
}

std::optional<std::vector<u8>> UnwrapArchive(std::span<const u8> data)
{
  const std::optional<std::span<const u8>> payload = SkipIMD5(data);
  if (!payload)
    return std::nullopt;

  if (HasMagic(*payload, 0, "LZ77"))
    return DecompressLZ77(*payload);

  return std::vector<u8>(payload->begin(), payload->end());
}

struct U8File
{
  std::string name;
  std::span<const u8> data;
};

bool ParseU8(std::span<const u8> archive, std::vector<U8File>* files)
{
  if (!HasMagic(archive, 0, "U.8-"))
    return false;

  const std::optional<u32> rootnode_offset = ReadBE32(archive, 0x04);
  if (!rootnode_offset || *rootnode_offset > archive.size() ||
      archive.size() - *rootnode_offset < 12)
  {
    return false;
  }

  const std::optional<u32> nodes_count = ReadBE32(archive, *rootnode_offset + 8);
  if (!nodes_count || *nodes_count == 0 || *nodes_count > MAX_U8_NODES)
    return false;

  const u64 nodes_bytes = u64{*nodes_count} * 12;
  if (u64{*rootnode_offset} + nodes_bytes > archive.size())
    return false;

  const size_t string_table_offset = *rootnode_offset + static_cast<size_t>(nodes_bytes);
  std::vector<std::pair<u32, std::string>> directory_stack;
  directory_stack.emplace_back(*nodes_count, "");

  for (u32 i = 1; i < *nodes_count; ++i)
  {
    while (!directory_stack.empty() && i >= directory_stack.back().first)
      directory_stack.pop_back();
    if (directory_stack.empty())
      return false;

    const size_t node_offset = *rootnode_offset + static_cast<size_t>(i) * 12;
    const u8 flags = archive[node_offset];
    const u32 name_offset = (u32{archive[node_offset + 1]} << 16) |
                            (u32{archive[node_offset + 2]} << 8) | archive[node_offset + 3];
    const std::optional<u32> data_offset = ReadBE32(archive, node_offset + 4);
    const std::optional<u32> size = ReadBE32(archive, node_offset + 8);
    if (!data_offset || !size)
      return false;

    const std::optional<std::string> basename =
        ReadNullTerminatedName(archive, string_table_offset + name_offset);
    if (!basename)
      return false;

    const std::string fullname = directory_stack.back().second.empty() ?
                                     *basename :
                                     directory_stack.back().second + "/" + *basename;

    if (flags == 1)
    {
      directory_stack.emplace_back(*size, fullname);
      continue;
    }

    if (u64{*data_offset} + *size > archive.size())
      return false;

    files->push_back(U8File{fullname, archive.subspan(*data_offset, *size)});
  }

  return true;
}

const U8File* FindU8File(const std::vector<U8File>& files, std::string_view suffix)
{
  for (const U8File& file : files)
  {
    if (file.name.size() >= suffix.size() &&
        std::equal(suffix.rbegin(), suffix.rend(), file.name.rbegin(),
                   [](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) ==
                                               std::tolower(static_cast<unsigned char>(b)); }))
    {
      return &file;
    }
  }
  return nullptr;
}

bool DecodeRGB5A3TPL(std::span<const u8> tpl, u32* width, u32* height, std::vector<u32>* image)
{
  const std::optional<u32> magic = ReadBE32(tpl, 0);
  const std::optional<u32> texture_count = ReadBE32(tpl, 4);
  if (!magic || *magic != TPL_MAGIC || !texture_count || *texture_count == 0)
    return false;

  const std::optional<u32> texture_header_offset = ReadBE32(tpl, 0x0C);
  if (!texture_header_offset)
    return false;

  const std::optional<u16> texture_height = ReadBE16(tpl, *texture_header_offset);
  const std::optional<u16> texture_width = ReadBE16(tpl, *texture_header_offset + 2);
  const std::optional<u32> format = ReadBE32(tpl, *texture_header_offset + 4);
  const std::optional<u32> data_offset = ReadBE32(tpl, *texture_header_offset + 8);
  if (!texture_height || !texture_width || !format || !data_offset)
    return false;
  if (*texture_width == 0 || *texture_height == 0 || *format != TPL_FORMAT_RGB5A3)
    return false;

  const u32 padded_width = Common::AlignUp(u32{*texture_width}, 4);
  const u32 padded_height = Common::AlignUp(u32{*texture_height}, 4);
  const u64 pixel_count = u64{padded_width} * padded_height;
  if (*data_offset > tpl.size() || pixel_count > (tpl.size() - *data_offset) / 2)
    return false;

  std::vector<u16> packed(static_cast<size_t>(pixel_count));
  std::memcpy(packed.data(), tpl.data() + *data_offset, packed.size() * sizeof(u16));

  std::vector<u32> padded_image(static_cast<size_t>(pixel_count));
  Common::Decode5A3Image(padded_image.data(), packed.data(), static_cast<int>(padded_width),
                         static_cast<int>(padded_height));

  image->resize(static_cast<size_t>(*texture_width) * *texture_height);
  for (u32 y = 0; y < *texture_height; ++y)
  {
    std::copy_n(padded_image.data() + y * padded_width, *texture_width,
                image->data() + y * *texture_width);
  }

  *width = *texture_width;
  *height = *texture_height;
  return true;
}

bool LoadPreviewFromArchive(std::span<const u8> archive, u32* width, u32* height,
                            std::vector<u32>* image)
{
  std::vector<U8File> files;
  if (!ParseU8(archive, &files))
    return false;

  const U8File* packed = FindU8File(files, "icon.bin");
  if (!packed)
    packed = FindU8File(files, "banner.bin");
  if (!packed)
    return false;

  const std::optional<std::vector<u8>> unpacked = UnwrapArchive(packed->data);
  if (!unpacked)
    return false;

  std::vector<U8File> inner_files;
  if (!ParseU8(*unpacked, &inner_files))
    return false;

  u32 best_area = 0;
  for (const U8File& file : inner_files)
  {
    if (file.name.size() < 4)
      continue;
    const std::string_view extension(file.name.data() + file.name.size() - 4, 4);
    if (extension != ".tpl" && extension != ".TPL")
      continue;

    u32 candidate_width = 0;
    u32 candidate_height = 0;
    std::vector<u32> candidate;
    if (!DecodeRGB5A3TPL(file.data, &candidate_width, &candidate_height, &candidate))
      continue;

    const u32 area = candidate_width * candidate_height;
    if (area > best_area)
    {
      best_area = area;
      *width = candidate_width;
      *height = candidate_height;
      *image = std::move(candidate);
    }
  }

  return best_area != 0;
}
}  // namespace

WiiBanner::WiiBanner(u64 title_id)
{
  LoadFromTitle(title_id);
}

WiiBanner::WiiBanner(const Volume& volume, Partition partition)
{
  std::vector<u8> opening_bnr = ReadVolumeFile(volume, partition, "opening.bnr");
  if (!opening_bnr.empty())
    LoadOpeningBnr(std::move(opening_bnr), "opening.bnr");

  const std::optional<u64> title_id = volume.GetTitleID(partition);
  if (title_id)
  {
    // Prefer the 192x64 save banner when this title is installed.
    LoadSaveBanner(Common::GetTitleDataPath(*title_id, Common::FromWhichRoot::Configured) +
                   "/banner.bin");
  }
}

void WiiBanner::LoadFromTitle(u64 title_id)
{
  const std::string save_banner_path =
      Common::GetTitleDataPath(title_id, Common::FromWhichRoot::Configured) + "/banner.bin";
  LoadSaveBanner(save_banner_path);
}

void WiiBanner::LoadOpeningBnr(std::vector<u8> data, std::string path)
{
  size_t imet_offset = 0;
  if (HasMagic(data, 0x40, "IMET"))
    imet_offset = 0x40;
  else if (HasMagic(data, 0x80, "IMET"))
    imet_offset = 0x80;
  else
    return;

  m_path = std::move(path);
  m_name = ReadIMETName(data, imet_offset);
  m_valid = true;

  const size_t u8_offset = imet_offset + IMET_HEADER_SIZE;
  if (data.size() <= u8_offset)
    return;

  LoadPreviewFromArchive(std::span<const u8>(data).subspan(u8_offset), &m_width, &m_height,
                         &m_banner);
}

bool WiiBanner::LoadSaveBanner(const std::string& path)
{
  const std::optional<std::vector<u8>> data = ReadWholeFile(path, MAX_OPENING_BNR_SIZE);
  if (!data || data->size() < SAVE_BANNER_MIN_SIZE || !HasMagic(*data, 0, "WIBN"))
    return false;

  std::vector<char16_t> name_chars(32);
  std::memcpy(name_chars.data(), data->data() + 0x20, name_chars.size() * sizeof(char16_t));

  std::vector<u16> banner_data(WiiBanner::BANNER_WIDTH * WiiBanner::BANNER_HEIGHT);
  std::memcpy(banner_data.data(), data->data() + SAVE_BANNER_HEADER_SIZE,
              banner_data.size() * sizeof(u16));

  std::vector<u32> image(WiiBanner::BANNER_WIDTH * WiiBanner::BANNER_HEIGHT);
  Common::Decode5A3Image(image.data(), banner_data.data(), WiiBanner::BANNER_WIDTH,
                         WiiBanner::BANNER_HEIGHT);

  m_path = path;
  if (m_name.empty())
    m_name = UTF16BEToUTF8(name_chars.data(), name_chars.size());
  m_width = WiiBanner::BANNER_WIDTH;
  m_height = WiiBanner::BANNER_HEIGHT;
  m_banner = std::move(image);
  m_valid = true;
  return true;
}

std::vector<u32> WiiBanner::GetBanner(u32* width, u32* height) const
{
  if (width)
    *width = m_banner.empty() ? 0 : m_width;
  if (height)
    *height = m_banner.empty() ? 0 : m_height;
  return m_banner;
}

}  // namespace DiscIO
