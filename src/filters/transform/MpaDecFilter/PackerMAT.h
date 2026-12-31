/*
 *  Copyright (C) 2024 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <cstdint>


#include <functional>
#include <stdint.h>
#include <vector>

enum class Type
{
  PADDING,
  DATA,
};

class CPackerMAT
{
public:
  using Callback_t = std::function<void(std::uint8_t*)>;

  explicit CPackerMAT();
  ~CPackerMAT() = default;

  void SetCallback(Callback_t&& callback);

  void PackTrueHD(const std::uint8_t* const data, const int size, const bool syncFrame);

  void Clear();

private:
  struct MATState
  {
    bool init; // differentiates the first header

    // audio_sampling_frequency:
    //  0 -> 48 kHz
    //  1 -> 96 kHz
    //  2 -> 192 kHz
    //  8 -> 44.1 kHz
    //  9 -> 88.2 kHz
    // 10 -> 176.4 kHz
    int ratebits;

    // input timing of previous audio unit used to calculate padding bytes
    std::uint16_t prevFrametime;
    bool prevFrametimeValid;

    std::uint32_t matFramesize; // size in bytes of current MAT frame
    std::uint32_t prevMatFramesize; // size in bytes of previous MAT frame

    std::uint32_t padding; // padding bytes pending to write
  };

  void WriteHeader();
  void WritePadding();
  void AppendData(const std::uint8_t* const data, const int size, const Type type);
  [[nodiscard]] constexpr std::uint32_t GetCount() const noexcept { return m_bufferCount; }
  [[nodiscard]] int FillDataBuffer(const std::uint8_t* const data, const int size, const Type type);
  void FlushPacket();

  MATState m_state{};

  std::uint32_t m_bufferCount{0U};
  std::vector<std::uint8_t> m_buffer;

  Callback_t m_callback;
};
