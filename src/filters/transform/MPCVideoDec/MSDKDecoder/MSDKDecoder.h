/*
*      Copyright (C) 2010-2019 Hendrik Leppkes
*      http://www.1f0.de
*
*  This program is free software; you can redistribute it and/or modify
*  it under the terms of the GNU General Public License as published by
*  the Free Software Foundation; either version 2 of the License, or
*  (at your option) any later version.
*
*  This program is distributed in the hope that it will be useful,
*  but WITHOUT ANY WARRANTY; without even the implied warranty of
*  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*  GNU General Public License for more details.
*
*  You should have received a copy of the GNU General Public License along
*  with this program; if not, write to the Free Software Foundation, Inc.,
*  51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*
*  Adaptation for MPC-BE (C) 2016-2021 Alexandr Vodiannikov aka "Aleksoid1978" (Aleksoid1978@mail.ru)
*/

#pragma once

#include <cstddef>


#include <MediaOffset3D.h>

#include <mfxvideo.h>
#include <mfxmvc.h>
#include "growarray.h"

#define ASYNC_DEPTH 8
#define ASYNC_QUEUE_SIZE (ASYNC_DEPTH + 2)

// 2s timestamp offset to avoid negative timestamps
#define TIMESTAMP_OFFSET 20000000i64

struct _MVCBuffer  {
  mfxFrameSurface1 surface { 0 };
  bool queued{ false };
  mfxSyncPoint sync{ nullptr };
};
using MVCBuffer = _MVCBuffer;

struct _MVCGOP  {
  std::deque<mfxU64> timestamps;
  std::deque<MediaSideData3DOffset> offsets;
};
using MVCGOP = _MVCGOP;

enum {
  MVC_OUTPUT_Auto = 0,
  MVC_OUTPUT_Mono,          // force mono frame (left)
  MVC_OUTPUT_HalfTopBottom, // convert to stereoscopic half height anamorphic video
  MVC_OUTPUT_TopBottom      // convert to two images packed vertically
};

class CMPCVideoDecFilter;
struct AVFrame;

class CMSDKDecoder
{
public:
  explicit CMSDKDecoder(CMPCVideoDecFilter* const pFilter);
  virtual ~CMSDKDecoder();

  [[nodiscard]] HRESULT Init();

  [[nodiscard]] HRESULT InitDecoder(const CMediaType * const pmt);
  [[nodiscard]] HRESULT Decode(const BYTE * const buffer, const int buflen, const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop);

  void Flush();
  [[nodiscard]] HRESULT EndOfStream();

  void SetOutputMode(const int mode, const bool swaplr);
  [[nodiscard]] constexpr bool GetHwAcceleration() const noexcept { return m_bHwAcceleration; }

private:
  void DestroyDecoder(const bool bFull);
  [[nodiscard]] HRESULT AllocateMVCExtBuffers();

  [[nodiscard]] MVCBuffer * GetBuffer();
  [[nodiscard]] MVCBuffer * FindBuffer(mfxFrameSurface1 * const pSurface);
  void ReleaseBuffer(mfxFrameSurface1 * const pSurface);

  [[nodiscard]] HRESULT HandleOutput(MVCBuffer * const pOutputBuffer);
  [[nodiscard]] HRESULT DeliverOutput(MVCBuffer* const pBaseView, MVCBuffer* const pExtraView);

  [[nodiscard]] HRESULT ParseSEI(const BYTE * const buffer, const std::size_t size, const mfxU64 timestamp);
  [[nodiscard]] HRESULT ParseMVCNestedSEI(const BYTE * const buffer, const std::size_t size, const mfxU64 timestamp);
  [[nodiscard]] HRESULT ParseUnregUserDataSEI(const BYTE * const buffer, const std::size_t size, const mfxU64 timestamp);
  [[nodiscard]] HRESULT ParseOffsetMetadata(const BYTE * const buffer, const std::size_t size, const mfxU64 timestamp);

  void AddFrameToGOP(const mfxU64 timestamp);
  [[nodiscard]] BOOL RemoveFrameFromGOP(MVCGOP * const pGOP, const mfxU64 timestamp);
  void GetOffsetSideData(IMediaSample* const pSample, const mfxU64 timestamp, const REFERENCE_TIME sampletimestamp);

  void SetTypeSpecificFlags(IMediaSample* const pSample);

private:
  mfxSession m_mfxSession{ nullptr };

  BOOL                 m_bDecodeReady{ static_cast<BOOL>(FALSE) };
  mfxVideoParam        m_mfxVideoParams { 0 };

  mfxExtBuffer        *m_mfxExtParam[1] = { 0 };
  mfxExtMVCSeqDesc     m_mfxExtMVCSeq   { 0 };

  CCritSec m_BufferCritSec;
  std::vector<MVCBuffer *> m_BufferQueue;

  GrowableArray<BYTE>  m_buff;
  int                  m_nMP4NALUSize{ 0 };

  MVCBuffer           *m_pOutputQueue[ASYNC_QUEUE_SIZE] = { 0 };
  int                  m_nOutputQueuePosition{ 0 };

  std::deque<MVCGOP>    m_GOPs;
  MediaSideData3DOffset m_PrevOffset{};

  CMPCVideoDecFilter   *m_pFilter;

  AVFrame              *m_pFrame = nullptr;

  int m_iOutputMode{ static_cast<int>(MVC_OUTPUT_Auto) };
  int m_iNewOutputMode{ static_cast<int>(MVC_OUTPUT_Auto) };
  bool                  m_bSwapLR{ false };

  bool                  m_bHwAcceleration{ false };

  CComQIPtr<IMediaSideData> m_pMediaSideData;
};
