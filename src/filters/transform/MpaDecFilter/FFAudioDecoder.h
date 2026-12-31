/*
 * (C) 2014-2026 see Authors.txt
 *
 * This file is part of MPC-BE.
 *
 * MPC-BE is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * MPC-BE is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#pragma once

#include <cstdint>
#include <cstddef>


#include "PaddedBuffer.h"
#include "AudioTools/SampleFormat.h"
#include "AudioTools/Mixer.h"

struct AVCodec;
struct AVCodecContext;
struct AVCodecParserContext;
struct AVFrame;
struct AVPacket;

enum AVCodecID FindCodec(const GUID subtype);
[[nodiscard]] const char* GetCodecDescriptorName(const enum AVCodecID codec_id);

class CMpaDecFilter;

// CFFAudioDecoder

class CFFAudioDecoder
{
private:
	const AVCodec* m_pAVCodec{ nullptr };
	AVCodecContext* m_pAVCtx{ nullptr };
	AVCodecParserContext* m_pParser{ nullptr };
	AVFrame* m_pFrame{ nullptr };
	AVPacket* m_pPacket{ nullptr };

	struct {
		int flavor;
		int coded_frame_size;
		int audio_framesize;
		int sub_packet_h;
		int sub_packet_size;
		unsigned int deint_id;
	} m_raData{};

	[[nodiscard]] HRESULT ParseRealAudioHeader(const BYTE* const extra, const int extralen);

	bool m_bNeedSyncpoint{ false };
	bool m_bStereoDownmix{ false };
	bool m_bNeedReinit{ false };

	bool m_bNeedMix{ false };
	int m_MixerSamplerate{ 0 };
	int m_MixerChannels{ 0 };
	std::uint64_t m_MixerChannelLayout{ 0U };
	CMixer m_Mixer;

	CMpaDecFilter* m_pFilter;

public:
	explicit CFFAudioDecoder(CMpaDecFilter* const pFilter);

	[[nodiscard]] bool Init(const enum AVCodecID codecID, CMediaType* const mediaType);
	void SetDRC(const bool bDRC);
	void SetStereoDownmix(const bool bStereoDownmix);

	[[nodiscard]] HRESULT RealPrepare(BYTE* const p, const int buffsize, CPaddedBuffer& BuffOut);
	[[nodiscard]] HRESULT SendData(BYTE* const p, const int size, int* const out_size = nullptr);
	HRESULT ReceiveData(std::vector<BYTE>& BuffOut, std::size_t& outputSize, SampleFormat& samplefmt, REFERENCE_TIME& rtStart);
	void FlushBuffers();
	void StreamFinish();

	// info
	enum AVCodecID GetCodecId() const; // safe
	[[nodiscard]] const char* GetCodecName() const;  // unsafe
	[[nodiscard]] SampleFormat GetSampleFmt() const; // unsafe
	[[nodiscard]] DWORD GetSampleRate() const;       // unsafe
	[[nodiscard]] WORD GetChannels() const;         // unsafe
	[[nodiscard]] DWORD GetChannelMask() const;      // unsafe
	[[nodiscard]] WORD GetCoddedBitdepth() const;   // unsafe

	[[nodiscard]] constexpr bool NeedReinit() const noexcept { return m_bNeedReinit; }
	[[nodiscard]] constexpr bool NeedSyncPoint() const noexcept { return m_bNeedSyncpoint; }
};
