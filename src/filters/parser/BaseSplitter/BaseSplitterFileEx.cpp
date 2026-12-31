/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2026 see Authors.txt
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

#include "stdafx.h"
#include <array>

#include <cstring>
#include <cstdint>
#include <cstddef>

#include "BaseSplitterFileEx.h"
#include <wmcodecdsp.h>
#include <moreuuids.h>
#include "DSUtil/AudioParser.h"
#include "DSUtil/GolombBuffer.h"
#include "DSUtil/MP4AudioDecoderConfig.h"
#include <basestruct.h>

//
// CBaseSplitterFileEx
//

CBaseSplitterFileEx::CBaseSplitterFileEx(IAsyncReader* const pReader, HRESULT& hr, const int fmode)
	: CBaseSplitterFile{pReader, hr, fmode}
{
}

[[nodiscard]] bool CBaseSplitterFileEx::NextMpegStartCode(BYTE& code, const __int64 len) {
	__int64 remaining{ len };
	BitByteAlign();
	DWORD dw{ static_cast<DWORD>(DWORD_MAX) };
	do {
		if ((remaining-- == 0) || !GetRemaining()) {
			return false;
		}
		dw = (dw << 8) | static_cast<BYTE>(BitRead(8));
	} while ((dw & 0xffffff00) != 0x00000100);
	code = static_cast<BYTE>((dw & 0xff));
	return true;
}

bool CBaseSplitterFileEx::Read(seqhdr& h, const int len, CMediaType* const pmt, const bool find_sync)
{
	std::vector<BYTE> pData;
	pData.resize(len);
	if (S_OK != ByteRead(pData.data(), len)) {
		return false;
	}

	return Read(h, pData, pmt, find_sync);
}

#define MARKERGB if (gb.BitRead(1) != 1) {DEBUG_ASSERT(0);/* return false;*/}
bool CBaseSplitterFileEx::Read(seqhdr& h, std::vector<BYTE>& buf, CMediaType* const pmt, const bool find_sync)
{
	BYTE id{ 0U };

	CGolombBuffer gb(buf.data(), buf.size());
	while (!gb.IsEOF() && (id != 0xb3)) {
		if (!gb.NextMpegStartCode(id)) {
			return false;
		}

		if (!find_sync) {
			break;
		}
	}

	if (id != 0xb3) {
		return false;
	}

	__int64 shpos{ static_cast<__int64>(gb.GetPos() - 4) };

	h.hdr.width = static_cast<WORD>(gb.BitRead(12));
	h.hdr.height = static_cast<WORD>(gb.BitRead(12));
	h.hdr.ar = gb.BitRead(4);
	static std::array<int, 16U> ifps{0, 1126125, 1125000, 1080000, 900900, 900000, 540000, 450450, 450000, 0, 0, 0, 0, 0, 0, 0};
	h.hdr.ifps = ifps[gb.BitRead(4)];
	h.hdr.bitrate = static_cast<DWORD>(gb.BitRead(18));
	MARKERGB;
	h.hdr.vbv = static_cast<DWORD>(gb.BitRead(10));
	h.hdr.constrained = gb.BitRead(1);

	h.hdr.fiqm = gb.BitRead(1);
	if (h.hdr.fiqm)
		{ for (unsigned i{ 0U }; i < 64U; ++i) {
			h.hdr.iqm[i] = static_cast<BYTE>(gb.BitRead(8));
		} }

	h.hdr.fniqm = gb.BitRead(1);
	if (h.hdr.fniqm)
		{ for (unsigned i{ 0U }; i < 64U; ++i) {
			h.hdr.niqm[i] = static_cast<BYTE>(gb.BitRead(8));
		} }

	const __int64 shlen{ static_cast<__int64>(gb.GetPos() - shpos) };

	static const std::array<float, 16U> ar{
		1.0000f, 1.0000f, 0.6735f, 0.7031f, 0.7615f, 0.8055f, 0.8437f, 0.8935f,
		0.9157f, 0.9815f, 1.0255f, 1.0695f, 1.0950f, 1.1575f, 1.2015f, 1.0000f
	};

	h.hdr.arx = static_cast<int>((static_cast<float>(h.hdr.width) / ar[h.hdr.ar] + 0.5));
	h.hdr.ary = h.hdr.height;

	mpeg_t type{ mpeg1 };

	__int64 shextpos{ 0 }, shextlen{ 0 };

	if (gb.NextMpegStartCode(id) && (id == 0xb5)) { // sequence header ext
		shextpos = gb.GetPos() - 4;

		h.hdr.startcodeid = gb.BitRead(4);
		if (h.hdr.startcodeid != 0x01) {
			return false;
		}
		h.hdr.profile_levelescape = gb.BitRead(1); // reserved, should be 0
		h.hdr.profile = gb.BitRead(3);
		h.hdr.level = gb.BitRead(4);
		h.hdr.progressive = gb.BitRead(1);
		h.hdr.chroma = gb.BitRead(2);
		h.hdr.width |= (gb.BitRead(2) << 12);
		h.hdr.height |= (gb.BitRead(2) << 12);
		h.hdr.bitrate |= (gb.BitRead(12) << 18);
		MARKERGB;
		h.hdr.vbv |= (gb.BitRead(8) << 10);
		h.hdr.lowdelay = gb.BitRead(1);
		h.hdr.ifps = static_cast<DWORD>((h.hdr.ifps * (gb.BitRead(2) + 1) / (gb.BitRead(5) + 1)));

		shextlen = gb.GetPos() - shextpos;

		struct ar_t {
			DWORD x, y;
		};

		std::array<ar_t, 5U> ar{{{h.hdr.width, h.hdr.height}, {4, 3}, {16, 9}, {221, 100}, {h.hdr.width, h.hdr.height}}};
		const int i{ static_cast<int>(std::clamp(static_cast<int>(h.hdr.ar), 1, 5) - 1) };
		h.hdr.arx = ar[i].x;
		h.hdr.ary = ar[i].y;

		type = mpeg2;

		BYTE found{ 0U };
		while (!gb.IsEOF()) {
			if (gb.NextMpegStartCode(id)) {
				if (id != 0xb5) {
					continue;
				}

				if (gb.RemainingSize() >= 5) {
					const BYTE startcodeid{ static_cast<BYTE>(gb.BitRead(4)) };
					if (startcodeid == 0x02) {
						[[maybe_unused]] const BYTE video_format{ static_cast<BYTE>(gb.BitRead(3)) };
						const BYTE color_description{ static_cast<BYTE>(gb.BitRead(1)) };
						if (color_description) {
							[[maybe_unused]] const BYTE color_primaries{ static_cast<BYTE>(gb.BitRead(8)) };
							[[maybe_unused]] const BYTE color_trc{ static_cast<BYTE>(gb.BitRead(8)) };
							[[maybe_unused]] const BYTE colorspace{ static_cast<BYTE>(gb.BitRead(8)) };
						}

						const WORD panscan_width{ static_cast<WORD>(gb.BitRead(14)) };
						MARKERGB;
						const WORD panscan_height{ static_cast<WORD>(gb.BitRead(14)) };

						if (panscan_width && panscan_height) {
							CSize aspect{h.hdr.width  * panscan_height, h.hdr.height * panscan_width};
							ReduceDim(aspect);

							h.hdr.arx *= aspect.cx;
							h.hdr.ary *= aspect.cy;
						}

						++found;
					} else if (startcodeid == 0x08) {
						gb.BitRead(16);
						gb.BitRead(2);
						h.hdr.picture_structure = gb.BitRead(2);
						h.hdr.top_field_first = gb.BitRead(1);

						++found;
					}
				}

				if (found == 2) {
					break;
				}
			}
		}
	}

	h.hdr.ifps = 10 * h.hdr.ifps / 27;
	h.hdr.bitrate = h.hdr.bitrate == (1 << 30) - 1 ? 0 : h.hdr.bitrate * 400;

	CSize aspect{h.hdr.arx, h.hdr.ary};
	ReduceDim(aspect);
	h.hdr.arx = aspect.cx;
	h.hdr.ary = aspect.cy;

	if (pmt) {
		pmt->majortype = MEDIATYPE_Video;

		if (type == mpeg1) {
			pmt->subtype						= MEDIASUBTYPE_MPEG1Payload;
			pmt->formattype						= FORMAT_MPEGVideo;
			const int len{ static_cast<int>(FIELD_OFFSET(MPEG1VIDEOINFO, bSequenceHeader) + static_cast<int>(shlen + shextlen)) };
			MPEG1VIDEOINFO* vi{ reinterpret_cast<MPEG1VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(DNew BYTE[len]))) };
			std::memset(vi, 0, len);
			vi->hdr.dwBitRate					= h.hdr.bitrate;
			vi->hdr.AvgTimePerFrame				= h.hdr.ifps;
			vi->hdr.bmiHeader.biSize			= sizeof(vi->hdr.bmiHeader);
			vi->hdr.bmiHeader.biWidth			= h.hdr.width;
			vi->hdr.bmiHeader.biHeight			= h.hdr.height;
			vi->hdr.bmiHeader.biPlanes			= 1;
			vi->hdr.bmiHeader.biBitCount		= 12;
			vi->hdr.bmiHeader.biSizeImage		= DIBSIZE(vi->hdr.bmiHeader);
			vi->hdr.bmiHeader.biXPelsPerMeter	= h.hdr.width * h.hdr.ary;
			vi->hdr.bmiHeader.biYPelsPerMeter	= h.hdr.height * h.hdr.arx;
			vi->cbSequenceHeader				= static_cast<DWORD>(shlen + shextlen);
			gb.Reset();
			gb.SkipBytes(shextpos);
			gb.ReadBuffer(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&vi->bSequenceHeader[0]))), shlen);
			if (shextpos && shextlen) {
				gb.Reset();
				gb.SkipBytes(shextpos);
			}
			gb.ReadBuffer(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&vi->bSequenceHeader[0]))) + shlen, shextlen);
			pmt->SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(vi))), len);
			pmt->SetTemporalCompression(TRUE);
			pmt->SetVariableSize();

			delete [] vi;
		} else {
			pmt->subtype					= MEDIASUBTYPE_MPEG2_VIDEO;
			pmt->formattype					= FORMAT_MPEG2_VIDEO;
			const int len{ static_cast<int>(FIELD_OFFSET(MPEG2VIDEOINFO, dwSequenceHeader) + static_cast<int>(shlen + shextlen)) };
			MPEG2VIDEOINFO* vi{ reinterpret_cast<MPEG2VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(DNew BYTE[len]))) };
			std::memset(vi, 0, len);
			vi->hdr.dwBitRate				= h.hdr.bitrate;
			vi->hdr.AvgTimePerFrame			= h.hdr.ifps;
			vi->hdr.dwPictAspectRatioX		= h.hdr.arx;
			vi->hdr.dwPictAspectRatioY		= h.hdr.ary;
			if ((h.hdr.picture_structure == 1) || (h.hdr.picture_structure == 2)) {
				vi->hdr.dwInterlaceFlags = AMINTERLACE_IsInterlaced | AMINTERLACE_1FieldPerSample;
			}
			vi->hdr.bmiHeader.biSize		= sizeof(vi->hdr.bmiHeader);
			vi->hdr.bmiHeader.biWidth		= h.hdr.width;
			vi->hdr.bmiHeader.biHeight		= h.hdr.height;
			vi->hdr.bmiHeader.biPlanes		= 1;
			vi->hdr.bmiHeader.biBitCount	= 12;
			vi->hdr.bmiHeader.biSizeImage	= DIBSIZE(vi->hdr.bmiHeader);
			vi->dwProfile					= h.hdr.profile;
			vi->dwLevel						= h.hdr.level;
			vi->cbSequenceHeader			= static_cast<DWORD>(shlen + shextlen);
			gb.Reset();
			gb.SkipBytes(shpos);
			gb.ReadBuffer(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&vi->dwSequenceHeader[0]))), shlen);
			if (shextpos && shextlen) {
				gb.Reset();
				gb.SkipBytes(shextpos);
			}
			gb.ReadBuffer(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&vi->dwSequenceHeader[0]))) + shlen, shextlen);
			pmt->SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(vi))), len);
			pmt->SetTemporalCompression(TRUE);
			pmt->SetVariableSize();

			delete [] vi;
		}
	}

	return true;
}

#define AGAIN_OR_EXIT				\
	if (find_sync) {				\
		Seek(pos + 1); continue;	\
	} else {						\
		return false;				\
	}								\

bool CBaseSplitterFileEx::Read(mpahdr& h, const int len, CMediaType* const pmt/* = nullptr*/, const bool fAllowV25/* = false*/, const bool find_sync/* = false*/)
{
	int remaining{ len };
	std::memset(&h, 0, sizeof(h));

	const int syncbits{ static_cast<int>(fAllowV25 ? 11 : 12) };
	int bitrate{ 0 };

	for (;;) {
		if (!find_sync && (BitRead(syncbits, true) != (1 << syncbits) - 1)) {
			return false;
		}

		for (; (remaining >= 4) && (BitRead(syncbits, true) != (1 << syncbits) - 1); --remaining) {
			BitRead(8);
		}

		if (remaining < 4) {
			return false;
		}

		const __int64 pos{ static_cast<__int64>(GetPos()) };

		h.sync = BitRead(11);
		h.version = BitRead(2);
		h.layer = BitRead(2);
		h.crc = BitRead(1);
		h.bitrate = BitRead(4);
		h.freq = BitRead(2);
		h.padding = BitRead(1);
		h.privatebit = BitRead(1);
		h.channels = BitRead(2);
		h.modeext = BitRead(2);
		h.copyright = BitRead(1);
		h.original = BitRead(1);
		h.emphasis = BitRead(2);

		if ((h.version == 1) || (h.layer == 0) || (h.freq == 3) || (h.bitrate == 15) || (h.emphasis == 2)) {
			AGAIN_OR_EXIT
		}

		static std::array<std::array<int, 5U>, 16U> brtbl{{
			{  0,   0,   0,   0,   0},
			{ 32,  32,  32,  32,   8},
			{ 64,  48,  40,  48,  16},
			{ 96,  56,  48,  56,  24},
			{128,  64,  56,  64,  32},
			{160,  80,  64,  80,  40},
			{192,  96,  80,  96,  48},
			{224, 112,  96, 112,  56},
			{256, 128, 112, 128,  64},
			{288, 160, 128, 144,  80},
			{320, 192, 160, 160,  96},
			{352, 224, 192, 176, 112},
			{384, 256, 224, 192, 128},
			{416, 320, 256, 224, 144},
			{448, 384, 320, 256, 160},
			{  0,   0,   0,   0,   0},
		}};

		static std::array<std::array<int, 4U>, 2U> brtblcol{{
			{0, 3, 4, 4},
			{0, 0, 1, 2}
		}};
		h.layer = 4 - h.layer;
		bitrate = 1000 * brtbl[h.bitrate][brtblcol[h.version & 1][h.layer]];
		if (bitrate == 0) {
			AGAIN_OR_EXIT
		}

		break;
	}

	static std::array<std::array<int, 4U>, 3U> freq{{
		{11025, 0, 22050, 44100},
		{12000, 0, 24000, 48000},
		{ 8000, 0, 16000, 32000}
	}};

	const bool l3ext{ static_cast<bool>((h.layer == 3) && !(h.version&1)) };

	h.Samplerate = freq[h.freq][h.version];
	h.FrameSize = h.layer == 1
				  ? (12 * bitrate / h.Samplerate + h.padding) * 4
				  : (l3ext ? 72 : 144) * bitrate / h.Samplerate + h.padding;
	h.FrameSamples = h.layer == 1 ? 384 : l3ext ? 576 : 1152;
	h.rtDuration = 10000000i64 * h.FrameSamples / h.Samplerate;

	if (pmt) {
		const std::size_t size { h.layer == 3
			? sizeof(WAVEFORMATEX/*MPEGLAYER3WAVEFORMAT*/) // no need to overcomplicate this...
			: sizeof(MPEG1WAVEFORMAT)};
		WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(DNew BYTE[size]))) };
		std::memset(wfe, 0, size);
		wfe->cbSize = static_cast<WORD>(size - sizeof(WAVEFORMATEX));

		if (h.layer == 3) {
			wfe->wFormatTag = WAVE_FORMAT_MPEGLAYER3;

			/*		MPEGLAYER3WAVEFORMAT* f = (MPEGLAYER3WAVEFORMAT*)wfe;
					f->wfx.wFormatTag = WAVE_FORMAT_MPEGLAYER3;
					f->wID = MPEGLAYER3_ID_UNKNOWN;
					f->fdwFlags = h.padding ? MPEGLAYER3_FLAG_PADDING_ON : MPEGLAYER3_FLAG_PADDING_OFF; // _OFF or _ISO ?
					*/
		} else {
			MPEG1WAVEFORMAT* const f{ reinterpret_cast<MPEG1WAVEFORMAT*>(const_cast<void*>(static_cast<const void*>(wfe))) };
			f->wfx.wFormatTag = WAVE_FORMAT_MPEG;
			f->fwHeadMode = 1 << h.channels;
			f->fwHeadModeExt = 1 << h.modeext;
			f->wHeadEmphasis = h.emphasis + 1;
			if (h.privatebit) {
				f->fwHeadFlags |= ACM_MPEG_PRIVATEBIT;
			}
			if (h.copyright) {
				f->fwHeadFlags |= ACM_MPEG_COPYRIGHT;
			}
			if (h.original) {
				f->fwHeadFlags |= ACM_MPEG_ORIGINALHOME;
			}
			if (h.crc == 0) {
				f->fwHeadFlags |= ACM_MPEG_PROTECTIONBIT;
			}
			if (h.version == 3) {
				f->fwHeadFlags |= ACM_MPEG_ID_MPEG1;
			}
			f->fwHeadLayer = 1 << (h.layer - 1);
			f->dwHeadBitrate = bitrate;
		}

		wfe->nChannels			= h.channels == 3 ? 1 : 2;
		wfe->nSamplesPerSec		= h.Samplerate;
		wfe->nBlockAlign		= h.FrameSize;
		wfe->nAvgBytesPerSec	= bitrate / 8;

		pmt->majortype			= MEDIATYPE_Audio;
		pmt->subtype			= FOURCCMap(wfe->wFormatTag);
		pmt->formattype			= FORMAT_WaveFormatEx;
		pmt->SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(wfe))), sizeof(WAVEFORMATEX) + wfe->cbSize);

		delete [] wfe;
	}

	return true;
}

[[nodiscard]] bool CBaseSplitterFileEx::Read(latm_aachdr& h, const int len, CMediaType* const pmt){
	int remaining{ len };
	std::memset(&h, 0, sizeof(h));

	for (; (remaining >= 7) && (BitRead(11, true) != AAC_LATM_SYNCWORD); --remaining) {
		BitRead(8);
	}

	if (remaining < 7) {
		return false;
	}

	const auto pos{ GetPos() };
	std::vector<BYTE> buf(std::min(remaining, 32));
	ByteRead(buf.data(), buf.size());
	Seek(pos);

	std::vector<BYTE> extra;
	audioframe_t audioframe{};
	const auto frameSize{ ParseAACLatmHeader(buf.data(), buf.size(), &audioframe, pmt ? &extra : nullptr) };
	if (!frameSize) {
		return false;
	}

	h.channels = audioframe.channels;
	h.samplerate = audioframe.samplerate;
	h.FrameSize = frameSize;

	h.FrameSamples = 1024; // ok?
	h.rtDuration = 10000000i64 * h.FrameSamples / h.samplerate;

	if (pmt) {
		WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(DNew BYTE[sizeof(WAVEFORMATEX) + extra.size()]))) };
		std::memset(wfe, 0, sizeof(WAVEFORMATEX));
		wfe->wFormatTag      = WAVE_FORMAT_LATM_AAC;
		wfe->nChannels       = h.channels;
		wfe->nSamplesPerSec  = h.samplerate;
		wfe->nBlockAlign     = 1;
		wfe->nAvgBytesPerSec = 0;
		wfe->cbSize          = static_cast<WORD>(extra.size());
		if (extra.size()) {
			std::memcpy(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((wfe + 1)))), extra.data(), extra.size());
		}

		pmt->majortype       = MEDIATYPE_Audio;
		pmt->subtype         = MEDIASUBTYPE_LATM_AAC;
		pmt->formattype      = FORMAT_WaveFormatEx;
		pmt->SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(wfe))), sizeof(WAVEFORMATEX) + wfe->cbSize);

		delete [] wfe;
	}

	return true;
}

bool CBaseSplitterFileEx::Read(aachdr& h, const int len, CMediaType* const pmt, const bool find_sync)
{
	int remaining{ len };
	for (;;) {
		std::memset(&h, 0, sizeof(h));

		if (!find_sync && (BitRead(12, true) != 0xfff)) {
			return false;
		}

		for (; (remaining >= 7) && (BitRead(12, true) != 0xfff); --remaining) {
			BitRead(8);
		}

		if (remaining < 7) {
			return false;
		}

		const __int64 pos{ static_cast<__int64>(GetPos()) };

		h.sync = BitRead(12);
		h.version = BitRead(1);
		h.layer = BitRead(2);
		h.fcrc = BitRead(1);
		h.profile = BitRead(2) + 1;
		h.freq = BitRead(4);
		h.privatebit = BitRead(1);
		h.channel_index = BitRead(3);
		h.original = BitRead(1);
		h.home = BitRead(1);

		h.copyright_id_bit = BitRead(1);
		h.copyright_id_start = BitRead(1);
		h.aac_frame_length = BitRead(13);
		h.adts_buffer_fullness = BitRead(11);
		h.no_raw_data_blocks_in_frame = BitRead(2);

		if (h.fcrc == 0) {
			h.crc = static_cast<WORD>(BitRead(16));
		}

		h.adts_header_size = (h.fcrc == 0 ? 9 : 7);

		static const std::array<BYTE, 8U> channels{ 0, 1, 2, 3, 4, 5, 6, 8 };
		h.channels = channels[h.channel_index];

		if (pmt && (h.channel_index == 0) && (h.profile == 2) && !h.no_raw_data_blocks_in_frame && (remaining > h.adts_header_size)) { // AAC LC only
			const __int64 adts_header_end{ static_cast<__int64>(GetPos()) };
			const BYTE element_type{ static_cast<BYTE>(BitRead(3)) };
			if (element_type == 0x05) { // program config element
				Seek(adts_header_end);

				const int size{ static_cast<int>(remaining - (h.fcrc == 0 ? 9 : 7)) };
				BYTE* const buf{ DNew BYTE[size] };
				ByteRead(buf, size);
				CGolombBuffer gb(buf, size);
				gb.BitRead(3); // element_type

				CMP4AudioDecoderConfig MP4AudioDecoderConfig;
				if (MP4AudioDecoderConfig.ParseProgramConfigElement(gb)) {
					h.channels = MP4AudioDecoderConfig.m_ChannelCount;
				}

				delete [] buf;
			}

			Seek(adts_header_end);
		}

		if ((h.layer != 0) || (h.freq > 12) || (h.aac_frame_length <= h.adts_header_size)) {
			AGAIN_OR_EXIT
		}

		break;
	}

	static const std::array<int, 13U> freq{ 96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350 };
	h.Samplerate = freq[h.freq];
	h.FrameSize = h.aac_frame_length - h.adts_header_size;
	h.FrameSamples = 1024; // ok?
	h.rtDuration = 10000000i64 * h.FrameSamples / h.Samplerate;

	if (pmt) {
		WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(DNew BYTE[sizeof(WAVEFORMATEX) + (h.channel_index ? 5 : 0)]))) };
		std::memset(wfe, 0, sizeof(WAVEFORMATEX) + (h.channel_index ? 5 : 0));
		wfe->wFormatTag      = WAVE_FORMAT_RAW_AAC1;
		wfe->nChannels       = h.channels ? h.channels : 2;
		wfe->nSamplesPerSec  = h.Samplerate;
		wfe->nBlockAlign     = h.aac_frame_length;
		wfe->nAvgBytesPerSec = h.aac_frame_length * h.Samplerate / h.FrameSamples;
		wfe->cbSize          = h.channel_index ? MakeAACInitData(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((wfe + 1)))), h.profile, wfe->nSamplesPerSec, h.channel_index) : 0;

		pmt->majortype       = MEDIATYPE_Audio;
		pmt->subtype         = MEDIASUBTYPE_RAW_AAC1;
		pmt->formattype      = FORMAT_WaveFormatEx;
		pmt->SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(wfe))), sizeof(WAVEFORMATEX) + wfe->cbSize);

		delete [] wfe;
	}

	return true;
}

bool CBaseSplitterFileEx::Read(ac3hdr& h, const int len, CMediaType* const pmt, const bool find_sync, const bool AC3CoreOnly)
{
	int remaining{ len };
	std::memset(&h, 0, sizeof(h));

	// Parse TrueHD and MLP header
	if (!AC3CoreOnly) {
		if (remaining < 22) {
			return false;
		}

		std::array<BYTE, 22U> buf{};
		ByteRead(buf.data(), (sizeof(buf[0]) * buf.size()));

		audioframe_t aframe;
		const auto fsize{ ParseMLPHeader(buf.data(), &aframe) };
		if (fsize) {
			if (pmt) {
				const int bitrate{ static_cast<int>((fsize * 8i64 * aframe.samplerate / aframe.samples)) }; // inaccurate, because fsize is not constant

				pmt->majortype       = MEDIATYPE_Audio;
				pmt->subtype         = aframe.param2 ? MEDIASUBTYPE_DOLBY_TRUEHD : MEDIASUBTYPE_MLP;
				pmt->formattype      = FORMAT_WaveFormatEx;

				WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(pmt->AllocFormatBuffer(sizeof(WAVEFORMATEX) + aframe.param3)))) };
				std::memset(wfe, 0, sizeof(WAVEFORMATEX));
				wfe->wFormatTag      = WAVE_FORMAT_UNKNOWN;
				wfe->nChannels       = aframe.channels;
				wfe->nSamplesPerSec  = aframe.samplerate;
				wfe->nAvgBytesPerSec = (bitrate + 4) / 8;
				wfe->nBlockAlign     = fsize < WORD_MAX ? fsize : WORD_MAX;
				wfe->wBitsPerSample  = aframe.param1;
				wfe->cbSize          = aframe.param3;

				if (aframe.param3) {
					(reinterpret_cast<BYTE*>(wfe + 1))[0] = static_cast<BYTE>(aframe.param3);
				}

				pmt->SetSampleSize(0);
			}

			return true;
		}

		return false;
	}

	static const std::array<int, 4U> freq{48000, 44100, 32000, 0};
	bool e_ac3{ false };

	if (find_sync) {
		for (; (remaining >= 7) && (BitRead(16, true) != 0x0b77); --remaining) {
			BitRead(8);
		}
	}

	if (remaining < 7) {
		return false;
	}

	h.sync = static_cast<WORD>(BitRead(16));
	if (h.sync != 0x0B77) {
		return false;
	}

	_int64 pos{ GetPos() };
	h.crc1 = static_cast<WORD>(BitRead(16));
	h.fscod = BitRead(2);
	h.frmsizecod = BitRead(6);
	h.bsid = BitRead(5);
	if (h.bsid > 16) {
		return false;
	}
	if (h.bsid <= 10) {
		/* Normal AC-3 */
		if (h.fscod == 3) {
			return false;
		}
		if (h.frmsizecod > 37) {
			return false;
		}
		h.bsmod = BitRead(3);
		h.acmod = BitRead(3);
		if (h.acmod == 2) {
			h.dsurmod = BitRead(2);
		}
		if ((h.acmod & 1) && (h.acmod != 1)) {
			h.cmixlev = BitRead(2);
		}
		if (h.acmod & 4) {
			h.surmixlev = BitRead(2);
		}
		h.lfeon = BitRead(1);
		h.sr_shift = std::max(h.bsid, 8ui8) - 8;
	} else {
		/* Enhanced AC-3 */
		e_ac3 = true;
		Seek(pos);

		h.num_blocks = 6;

		h.frame_type = static_cast<BYTE>(BitRead(2));
		h.substreamid = static_cast<BYTE>(BitRead(3));
		/*
		if (h.frame_type || h.substreamid) {
			return false;
		}
		*/
		h.frame_size = (static_cast<WORD>(BitRead(11)) + 1) << 1;
		if (h.frame_size < 7) {
			return false;
		}
		h.sr_code = static_cast<BYTE>(BitRead(2));
		if (h.sr_code == 3) {
			const BYTE sr_code2{ static_cast<BYTE>(BitRead(2)) };
			if (sr_code2 == 3) {
				return false;
			}
			h.sample_rate = freq[sr_code2] / 2;
			h.sr_shift = 1;
		} else {
			static const std::array<int, 4U> eac3_blocks{1, 2, 3, 6};
			h.num_blocks = eac3_blocks[BitRead(2)];
			h.sample_rate = freq[h.sr_code];
			h.sr_shift = 0;
		}
		h.acmod = BitRead(3);
		h.lfeon = BitRead(1);

		if (!h.substreamid && (h.frame_type != EAC3_FRAME_TYPE_RESERVED)) {
			std::vector<BYTE> buffer(remaining - 5);
			ByteRead(buffer.data(), static_cast<__int64>(buffer.size()));
			bool atmos_flag{};
			ParseEAC3HeaderForAtmosDetect(buffer.data(), static_cast<int>(buffer.size()),
										  h.frame_type, h.sr_code, h.num_blocks, h.acmod, h.lfeon,
										  atmos_flag);
			if (atmos_flag) {
				h.atmos_flag = 1;
			}
		}
	}

	if (pmt) {
		const std::size_t size{ static_cast<std::size_t>(sizeof(WAVEFORMATEX) + h.atmos_flag) };
		const std::unique_ptr<BYTE[]> fmtbuf{ std::make_unique<BYTE[]>(size) };
		WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(fmtbuf.get()))) };
		std::memset(wfe, 0, size);
		wfe->wFormatTag = WAVE_FORMAT_DOLBY_AC3;

		static const std::array<int, 8U> channels{ 2, 1, 2, 3, 3, 4, 4, 5 };
		wfe->nChannels = channels[h.acmod] + h.lfeon;

		if (e_ac3) {
			wfe->nSamplesPerSec = h.sample_rate;
			wfe->nAvgBytesPerSec = h.frame_size * h.sample_rate / (h.sr_code == 3 ? 1536 : h.num_blocks * 256);
		} else {
			wfe->nSamplesPerSec = freq[h.fscod] >> h.sr_shift;
			static const std::array<int, 24U> rate{ 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384, 448, 512, 576, 640, 768, 896, 1024, 1152, 1280 };
			wfe->nAvgBytesPerSec = ((rate[h.frmsizecod >> 1] * 1000) >> h.sr_shift) / 8;
		}

		wfe->nBlockAlign = static_cast<WORD>((1536 * wfe->nAvgBytesPerSec / wfe->nSamplesPerSec));

		if (h.atmos_flag) {
			wfe->cbSize = 1;
			(reinterpret_cast<BYTE*>(wfe + 1))[0] = 1;
		}

		pmt->majortype = MEDIATYPE_Audio;
		if (e_ac3) {
			pmt->subtype = MEDIASUBTYPE_DOLBY_DDPLUS;
		} else {
			pmt->subtype = MEDIASUBTYPE_DOLBY_AC3;
		}
		pmt->formattype = FORMAT_WaveFormatEx;
		pmt->SetFormat(reinterpret_cast<BYTE*>(wfe), size);
	}

	return true;
}

bool CBaseSplitterFileEx::Read(ac4hdr& h, const int len, CMediaType* const pmt, const bool find_sync)
{
	int remaining{ len };
	h = std::remove_reference_t<decltype(h)>{};

	if (find_sync) {
		std::uint16_t sync{ static_cast<std::uint16_t>(BitRead(16, true)) };
		for (; (remaining >= 7) && (sync != AC4_SYNC_WORD) && (sync != AC4_SYNC_WORD_CRC); --remaining) {
			BitRead(8);
			sync = BitRead(16, true);
		}
	}

	if (remaining < 8) {
		return false;
	}

	h.sync = BitRead(16, true);
	if (!((h.sync == AC4_SYNC_WORD) || (h.sync == AC4_SYNC_WORD_CRC))) {
		return false;
	}

	const auto pos{ GetPos() };

	remaining = std::min(128, remaining);
	const auto buffer{ std::make_unique<std::uint8_t[]>(remaining) };
	if (FAILED(ByteRead(buffer.get(), remaining))) {
		return false;
	}

	Seek(pos);

	audioframe_t frame;
	if (!ParseAC4Header(buffer.get(), remaining, &frame)) {
		return false;
	}

	h.channels = frame.channels;
	h.samplerate = frame.samplerate;
	h.objectCoding = !!frame.param1;

	h.FrameSize = frame.size;
	h.FrameSamples = frame.samples;
	h.rtDuration = 10000000i64 * h.FrameSamples / h.samplerate;

	if (pmt) {
		WAVEFORMATEX wfe{};
		wfe.wFormatTag = WAVE_FORMAT_UNKNOWN;
		wfe.nChannels = h.channels;
		wfe.nSamplesPerSec = h.samplerate;
		wfe.nBlockAlign = 1;

		pmt->majortype = MEDIATYPE_Audio;
		pmt->subtype = MEDIASUBTYPE_DOLBY_AC4;
		pmt->formattype = FORMAT_WaveFormatEx;
		pmt->SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&wfe))), sizeof(wfe));
	}

	return true;
}

bool CBaseSplitterFileEx::Read(dtshdr& h, const int len, CMediaType* const pmt, const bool find_sync)
{
	int remaining{ len };
	std::memset(&h, 0, sizeof(h));

	if (find_sync) {
		for (; (remaining >= 10) && (BitRead(32, true) != 0x7ffe8001); --remaining) {
			BitRead(8);
		}
	}

	if (remaining < 10) {
		return false;
	}

	h.sync = static_cast<DWORD>(BitRead(32));
	if (h.sync != 0x7ffe8001) {
		return false;
	}

	h.frametype = BitRead(1);
	h.deficitsamplecount = BitRead(5);
	h.fcrc = BitRead(1);
	h.nblocks = BitRead(7)+1;
	h.framebytes = static_cast<WORD>(BitRead(14))+1;
	h.amode = BitRead(6);
	h.sfreq = BitRead(4);
	h.rate = BitRead(5);

	h.downmix = BitRead(1);
	h.dynrange = BitRead(1);
	h.timestamp = BitRead(1);
	h.aux_data = BitRead(1);
	h.hdcd = BitRead(1);
	h.ext_descr = BitRead(3);
	h.ext_coding = BitRead(1);
	h.aspf = BitRead(1);
	h.lfe = BitRead(2);
	h.predictor_history = BitRead(1);

	if (h.fcrc) {
		BitRead(16);
	}
	BitRead(1); // Multirate Interpolator
	BitRead(4); // Encoder Software Revision
	BitRead(2); // Copy History
	h.bits_per_sample = BitRead(2); // Source PCM Resolution

	if (pmt) {
		WAVEFORMATEX wfe;
		std::memset(&wfe, 0, sizeof(wfe));
		wfe.wFormatTag = WAVE_FORMAT_DTS2;

		static std::array<WORD, 16U> channels{ 1, 2, 2, 2, 2, 3, 3, 4, 4, 5, 6, 6, 6, 7, 8, 8 };
		if (h.amode < std::size(channels)) {
			wfe.nChannels = channels[h.amode];
			if (h.lfe > 0) {
				++wfe.nChannels;
			}
		}

		static std::array<DWORD, 16U> freq{ 0, 8000, 16000, 32000, 0, 0, 11025, 22050, 44100, 0, 0, 12000, 24000, 48000, 0, 0 };
		if (h.sfreq < std::size(freq)) {
			wfe.nSamplesPerSec = freq[h.sfreq];
		}

		const BOOL x96k{ static_cast<BOOL>(((h.ext_descr == 2) && (h.ext_coding == 1))) };
		if (x96k) {
			// x96k extension present
			wfe.nSamplesPerSec <<= 1;
		}

		/*static int rate[] = {
			  32000,   56000,   64000,   96000,
			  112000,  128000,  192000,  224000,
			  256000,  320000,  384000,  448000,
			  512000,  576000,  640000,  768000,
			  960000, 1024000, 1152000, 1280000,
			  1344000, 1408000, 1411200, 1472000,
			  1536000, 1920000, 2048000, 3072000,
			  3840000, 0, 0, 0 //open, variable, lossless
		};
		int nom_bitrate = rate[h.rate];*/

		const unsigned int bitrate{ static_cast<unsigned int>(static_cast<unsigned int>((8ui64 * h.framebytes * wfe.nSamplesPerSec / (h.nblocks * 32)))>> x96k) };

		wfe.nAvgBytesPerSec	= (bitrate + 4) / 8;
		wfe.nBlockAlign		= h.framebytes;

		static const std::array<WORD, 4U> bits_per_sample{ 16, 20, 24, 24 };
		if (h.bits_per_sample < std::size(bits_per_sample)) {
			wfe.wBitsPerSample	= bits_per_sample[h.bits_per_sample];
		}

		if (!wfe.nChannels || !wfe.nSamplesPerSec) {
			return false;
		}

		pmt->majortype		= MEDIATYPE_Audio;
		pmt->subtype		= MEDIASUBTYPE_DTS2;
		pmt->formattype		= FORMAT_WaveFormatEx;
		pmt->SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&wfe))), sizeof(wfe));
	}

	return true;
}

[[nodiscard]] bool CBaseSplitterFileEx::Read([[maybe_unused]] dtslbr_hdr& h, const int len, CMediaType* const pmt){
	if (BitRead(32, true) == FCC(DTS_SYNCWORD_SUBSTREAM)) {
		BYTE* const buf{ DNew BYTE[len] };
		audioframe_t aframe;
		if ((ByteRead(buf, len) == S_OK) && ParseDTSHDHeader(buf, len, &aframe) && (aframe.param2 == DCA_PROFILE_EXPRESS)) {
			delete [] buf;

			if (pmt) {
				WAVEFORMATEX wfe;
				std::memset(&wfe, 0, sizeof(wfe));
				wfe.wFormatTag = WAVE_FORMAT_DTS2;
				wfe.nSamplesPerSec = aframe.samplerate;
				wfe.nChannels = aframe.channels;
				wfe.wBitsPerSample = aframe.param1;
				wfe.nBlockAlign = wfe.nChannels * wfe.wBitsPerSample >> 3;
				wfe.nAvgBytesPerSec = CalcBitrate(aframe) >> 3;

				pmt->majortype = MEDIATYPE_Audio;
				pmt->subtype = MEDIASUBTYPE_DTS2;
				pmt->formattype = FORMAT_WaveFormatEx;
				pmt->SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&wfe))), sizeof(wfe));
			}

			return true;
		}

		delete [] buf;
	}

	return false;
}

bool CBaseSplitterFileEx::Read(mlphdr& h, const int len, CMediaType* const pmt, const bool find_sync)
{
	std::memset(&h, 0, sizeof(h));
	if (len < 22) { return false; }

	const __int64 startpos{ static_cast<__int64>(GetPos()) };

	audioframe_t aframe;
	int fsize{ 0 };

	std::array<BYTE, 22U> buf{};
	const int k{ static_cast<int>(find_sync ? len - 22 : 1) };
	int i{ 0 };
	while (i < k) {
		Seek(startpos+i);
		ByteRead(buf.data(), (sizeof(buf[0]) * buf.size()));
		fsize = ParseMLPHeader(buf.data(), &aframe);
		if (fsize) {
			break;
		}
		++i;
	}

	if (fsize && (aframe.param2 == 0)) {
		h.size = fsize;

		if (pmt) {
			const int bitrate{ static_cast<int>((fsize * 8i64 * aframe.samplerate / aframe.samples)) }; // inaccurate, because fsize is not constant
			pmt->majortype			= MEDIATYPE_Audio;
			pmt->subtype			= MEDIASUBTYPE_MLP;
			pmt->formattype			= FORMAT_WaveFormatEx;

			WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(pmt->AllocFormatBuffer(sizeof(WAVEFORMATEX))))) };
			std::memset(wfe, 0, sizeof(WAVEFORMATEX));
			wfe->wFormatTag			= WAVE_FORMAT_UNKNOWN;
			wfe->nChannels			= aframe.channels;
			wfe->nSamplesPerSec		= aframe.samplerate;
			wfe->nAvgBytesPerSec	= (bitrate + 4) / 8;
			wfe->nBlockAlign		= fsize < WORD_MAX ? fsize : WORD_MAX;
			wfe->wBitsPerSample		= aframe.param1;

			pmt->SetSampleSize(0);

			Seek(startpos + i);
		}
		return true;
	}

	return false;
}

bool CBaseSplitterFileEx::Read([[maybe_unused]] dvdspuhdr& h, CMediaType* const pmt)
{
	if (pmt) {
		pmt->majortype	= MEDIATYPE_Video;
		pmt->subtype	= MEDIASUBTYPE_DVD_SUBPICTURE;
		pmt->formattype	= FORMAT_None;
	}

	return true;
}


bool CBaseSplitterFileEx::Read([[maybe_unused]] svcdspuhdr& h, CMediaType* const pmt)
{
	if (pmt) {
		pmt->majortype	= MEDIATYPE_Video;
		pmt->subtype	= MEDIASUBTYPE_SVCD_SUBPICTURE;
		pmt->formattype	= FORMAT_None;
	}

	return true;
}

bool CBaseSplitterFileEx::Read([[maybe_unused]] cvdspuhdr& h, CMediaType* const pmt)
{
	if (pmt) {
		pmt->majortype	= MEDIATYPE_Video;
		pmt->subtype	= MEDIASUBTYPE_CVD_SUBPICTURE;
		pmt->formattype	= FORMAT_None;
	}

	return true;
}

bool CBaseSplitterFileEx::Read(ps2audhdr& h, CMediaType* const pmt)
{
	std::memset(&h, 0, sizeof(h));

	if (BitRead(16, true) != 'SS') {
		return false;
	}

	const __int64 pos{ static_cast<__int64>(GetPos()) };

	while (BitRead(16, true) == 'SS') {
		const DWORD tag{ static_cast<DWORD>(BitRead(32, true)) };
		DWORD size{ 0U };

		if (tag == 'SShd') {
			BitRead(32);
			ByteRead(&size, sizeof(size));
			ASSERT(size == 0x18);
			Seek(GetPos());
			ByteRead(&h, sizeof(h));
		} else if (tag == 'SSbd') {
			BitRead(32);
			ByteRead(&size, sizeof(size));
			break;
		}
	}

	Seek(pos);

	if (pmt) {
		WAVEFORMATEXPS2 wfe;
		wfe.wFormatTag =
			h.unk1 == 0x01 ? WAVE_FORMAT_PS2_PCM :
			h.unk1 == 0x10 ? WAVE_FORMAT_PS2_ADPCM :
			WAVE_FORMAT_UNKNOWN;
		wfe.nChannels		= static_cast<WORD>(h.channels);
		wfe.nSamplesPerSec	= h.freq;
		wfe.wBitsPerSample	= 16; // always?
		wfe.nBlockAlign		= wfe.nChannels*wfe.wBitsPerSample >> 3;
		wfe.nAvgBytesPerSec	= wfe.nBlockAlign*wfe.nSamplesPerSec;
		wfe.dwInterleave	= h.interleave;

		pmt->majortype		= MEDIATYPE_Audio;
		pmt->subtype		= FOURCCMap(wfe.wFormatTag);
		pmt->formattype		= FORMAT_WaveFormatEx;
		pmt->SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&wfe))), sizeof(wfe));
	}

	return true;
}

bool CBaseSplitterFileEx::Read([[maybe_unused]] ps2subhdr& h, CMediaType* const pmt)
{
	if (pmt) {
		pmt->majortype	= MEDIATYPE_Subtitle;
		pmt->subtype	= MEDIASUBTYPE_PS2_SUB;
		pmt->formattype	= FORMAT_None;
	}

	return true;
}

bool CBaseSplitterFileEx::Read(vc1hdr& h, const int len, CMediaType* const pmt)
{
	std::memset(&h, 0, sizeof(h));

	const __int64 endpos{ static_cast<__int64>(GetPos() + len) }; // - sequence header length
	__int64 extrapos{ 0 }, extralen{ 0 };
	int		nFrameRateNum{ 0 }, nFrameRateDen{ 1 };

	if ((GetPos() < endpos + 4) && (BitRead(32, true) == 0x0000010F)) {
		extrapos = GetPos();

		BitRead(32);

		h.profile			= static_cast<BYTE>(BitRead(2));

		// Check if advanced profile
		if (h.profile != 3) {
			return false;
		}

		h.level				= static_cast<BYTE>(BitRead(3));
		h.chromaformat		= static_cast<BYTE>(BitRead(2));

		// (fps-2)/4 (->30)
		h.frmrtq_postproc	= static_cast<BYTE>(BitRead(3)); //common
		// (bitrate-32kbps)/64kbps
		h.bitrtq_postproc	= static_cast<BYTE>(BitRead(5)); //common
		h.postprocflag		= static_cast<BYTE>(BitRead(1)); //common

		h.width				= (static_cast<unsigned int>(BitRead(12)) + 1) << 1;
		h.height			= (static_cast<unsigned int>(BitRead(12)) + 1) << 1;

		h.broadcast			= static_cast<BYTE>(BitRead(1));
		h.interlace			= static_cast<BYTE>(BitRead(1));
		h.tfcntrflag		= static_cast<BYTE>(BitRead(1));
		h.finterpflag		= static_cast<BYTE>(BitRead(1));
		BitRead(1); // reserved
		h.psf				= static_cast<BYTE>(BitRead(1));
		if (BitRead(1)) {
			int ar{ 0 };
			BitRead(14);
			BitRead(14);
			if (BitRead(1)) {
				ar = static_cast<int>(BitRead(4));
			}
			if (ar && (ar < 14)) {
				h.sar.num = pixel_aspect[ar][0];
				h.sar.den = pixel_aspect[ar][1];
			} else if (ar == 15) {
				h.sar.num = static_cast<BYTE>(BitRead(8));
				h.sar.den = static_cast<BYTE>(BitRead(8));
			}

			// Read framerate
			const std::array<int, 5U> ff_vc1_fps_nr{ 24, 25, 30, 50, 60 };
			const std::array<int, 2U> ff_vc1_fps_dr{ 1000, 1001 };

			if (BitRead(1)) {
				if (BitRead(1)) {
					nFrameRateNum = 32;
					nFrameRateDen = static_cast<int>(BitRead(16)) + 1;
				} else {
					int nr, dr;
					nr = static_cast<int>(BitRead(8));
					dr = static_cast<int>(BitRead(4));
					if (nr && (nr < 8) && dr && (dr < 3)) {
						nFrameRateNum = ff_vc1_fps_dr[dr - 1];
						nFrameRateDen = ff_vc1_fps_nr[nr - 1] * 1000;
					}
				}
			}

		}

		Seek(extrapos + 4);
		extralen	= 0;
		int parse{ 0 }; // really need a signed type? may be unsigned will be better

		while ((GetPos() < endpos + 4) && ((parse == 0x0000010E) || ((parse & 0xFFFFFF00) != 0x00000100))) {
			parse = (parse <<8 ) | static_cast<int>(BitRead(8));
			++extralen;
		}
	}

	if (!extralen) {
		return false;
	}

	if (pmt) {
		if (!h.sar.num) {
			h.sar.num = 1;
		}
		if (!h.sar.den) {
			h.sar.den = 1;
		}
		CSize aspect{ CSize(h.width * h.sar.num, h.height * h.sar.den) };
		if ((h.width == h.sar.num) && (h.height == h.sar.den)) {
			aspect = CSize{static_cast<int>(h.width), static_cast<int>(h.height)};
		}
		ReduceDim(aspect);

		pmt->majortype				= MEDIATYPE_Video;
		pmt->subtype				= FOURCCMap(FCC('WVC1'));
		pmt->formattype				= FORMAT_VIDEOINFO2;

		const int vi_len{ static_cast<int>(sizeof(VIDEOINFOHEADER2) + static_cast<int>(extralen) + 1) };
		VIDEOINFOHEADER2* const vi{ reinterpret_cast<VIDEOINFOHEADER2*>(const_cast<void*>(static_cast<const void*>(DNew BYTE[vi_len]))) };
		std::memset(vi, 0, vi_len);

		vi->AvgTimePerFrame			= 10000000I64 * nFrameRateNum / nFrameRateDen;
		vi->dwPictAspectRatioX		= aspect.cx;
		vi->dwPictAspectRatioY		= aspect.cy;
		vi->bmiHeader.biSize		= sizeof(vi->bmiHeader);
		vi->bmiHeader.biWidth		= h.width;
		vi->bmiHeader.biHeight		= h.height;
		vi->bmiHeader.biCompression	= pmt->subtype.Data1;
		vi->bmiHeader.biPlanes		= 1;
		vi->bmiHeader.biBitCount	= 24;
		vi->bmiHeader.biSizeImage	= DIBSIZE(vi->bmiHeader);


		BYTE* p{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(vi))) + sizeof(VIDEOINFOHEADER2) };
		*p++ = 0;
		Seek(extrapos);
		ByteRead(p, extralen);
		pmt->SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(vi))), vi_len);
		pmt->SetTemporalCompression(TRUE);
		pmt->SetVariableSize();

		delete [] vi;
	}

	return true;
}

#define pc_seq_header 0x00
bool CBaseSplitterFileEx::Read([[maybe_unused]] dirachdr& h, const int len, CMediaType* const pmt)
{
	int remaining{ len };
	if (remaining <= 13) {
		return false;
	}

	if ((BitRead(32) == 'BBCD') && (BitRead(8) == pc_seq_header)) {
		remaining -= 5;
		DWORD unit_size{ static_cast<DWORD>(static_cast<DWORD>(BitRead(32, true)) - 5) };
		if (static_cast<int>(unit_size) <= remaining) {
			Skip(8);
			unit_size -= 8;
			std::vector<BYTE> pData;
			pData.resize(unit_size);
			if (S_OK == ByteRead(pData.data(), unit_size)) {
				vc_params_t params;
				if (!ParseDiracHeader(pData.data(), unit_size, params)) {
					return false;
				}

				if (pmt) {
					pmt->majortype					= MEDIATYPE_Video;
					pmt->formattype					= FORMAT_VideoInfo;
					pmt->subtype					= FOURCCMap(FCC('drac'));

					VIDEOINFOHEADER* const pvih{ reinterpret_cast<VIDEOINFOHEADER*>(const_cast<void*>(static_cast<const void*>(pmt->AllocFormatBuffer(sizeof(VIDEOINFOHEADER))))) };
					std::memset(pmt->Format(), 0, pmt->FormatLength());

					pvih->AvgTimePerFrame			= params.AvgTimePerFrame;
					pvih->bmiHeader.biSize			= sizeof(pvih->bmiHeader);
					pvih->bmiHeader.biWidth			= params.width;
					pvih->bmiHeader.biHeight		= params.height;
					pvih->bmiHeader.biPlanes		= 1;
					pvih->bmiHeader.biBitCount		= 12;
					pvih->bmiHeader.biCompression	= pmt->subtype.Data1;
					pvih->bmiHeader.biSizeImage		= DIBSIZE(pvih->bmiHeader);

					pmt->SetTemporalCompression(TRUE);
					pmt->SetVariableSize();
				}

				return true;
			}
		}
	}

	return false;
}

bool CBaseSplitterFileEx::Read([[maybe_unused]] hdmvsubhdr& h, CMediaType* const pmt, const LPCSTR ISO_639_codes)
{
	if (pmt) {
		pmt->majortype	= MEDIATYPE_Subtitle;
		pmt->subtype	= MEDIASUBTYPE_HDMVSUB;
		pmt->formattype	= FORMAT_None;

		SUBTITLEINFO* const psi{ reinterpret_cast<SUBTITLEINFO*>(const_cast<void*>(static_cast<const void*>(pmt->AllocFormatBuffer(sizeof(SUBTITLEINFO))))) };
		if (psi) {
			std::memset(psi, 0, pmt->FormatLength());
			if (ISO_639_codes[0]) {
				::strncpy_s(psi->IsoLang, ISO_639_codes, 3);
			}
		}
	}

	return true;
}

bool CBaseSplitterFileEx::Read([[maybe_unused]] dvbsubhdr& h, const int len, CMediaType* const pmt, const LPCSTR ISO_639_codes, const bool bCheckFormat)
{
	if (!bCheckFormat || ((len > 4) && ((BitRead(32, true) & 0xFFFFFF00) == 0x20000f00))) {
		if (pmt) {
			pmt->majortype	= MEDIATYPE_Subtitle;
			pmt->subtype	= MEDIASUBTYPE_DVB_SUBTITLES;
			pmt->formattype	= FORMAT_None;

			SUBTITLEINFO* const psi{ reinterpret_cast<SUBTITLEINFO*>(const_cast<void*>(static_cast<const void*>(pmt->AllocFormatBuffer(sizeof(SUBTITLEINFO))))) };
			if (psi) {
				std::memset(psi, 0, pmt->FormatLength());
				if (ISO_639_codes[0]) {
					::strncpy_s(psi->IsoLang, ISO_639_codes, 3);
				}
			}
		}

		return true;
	}

	return false;
}

bool CBaseSplitterFileEx::Read([[maybe_unused]] teletextsubhdr& h, const int len, CMediaType* const pmt, const LPCSTR ISO_639_codes, const bool bCheckFormat)
{
	DWORD sync{ 0U };
	if (bCheckFormat && (len > 4)) {
		sync = BitRead(32, true) & 0xFFFFFF00;
	}
	if (!bCheckFormat
			|| (sync == 0x10022C00) || (sync == 0x10032C00)) {
		if (pmt) {
			pmt->majortype	= MEDIATYPE_Subtitle;
			pmt->subtype	= MEDIASUBTYPE_UTF8;
			pmt->formattype	= FORMAT_None;

			SUBTITLEINFO* const psi{ reinterpret_cast<SUBTITLEINFO*>(const_cast<void*>(static_cast<const void*>(pmt->AllocFormatBuffer(sizeof(SUBTITLEINFO))))) };
			if (psi) {
				std::memset(psi, 0, pmt->FormatLength());
				if (ISO_639_codes[0]) {
					::strncpy_s(psi->IsoLang, ISO_639_codes, 3);
				}
			}
		}

		return true;
	}

	return false;
}

#define IS_SPS(nalu) (nalu == NALU_TYPE_SPS || nalu == NALU_TYPE_SUBSET_SPS)
bool CBaseSplitterFileEx::Read(avchdr& h, std::vector<BYTE>& pData, CMediaType* const pmt/* = nullptr*/)
{
	NALU_TYPE nalu_type{ NALU_TYPE_UNKNOWN };
	CH264Nalu Nalu;

	{
		int sps_present{ 0 };
		int pps_present{ 0 };

		bool sps{ false };
		bool subset_sps{ false };

		Nalu.SetBuffer(pData.data(), pData.size());
		Nalu.ReadNext();
		while (!(sps_present && pps_present)) {
			NALU_TYPE nalu_type{ Nalu.GetType() };
			if (!Nalu.ReadNext()) {
				break;
			}
			switch (nalu_type) {
				case NALU_TYPE_SUBSET_SPS:
					subset_sps = true;
					++sps_present;
					break;
				case NALU_TYPE_SPS:
					sps = true;
					++sps_present;
					break;
				case NALU_TYPE_PPS:
					++pps_present;
					break;
			}
		}

		if (!(sps_present && pps_present)) {
			return false;
		}

		h.bMixedMVC = sps && subset_sps;
	}

	Nalu.SetBuffer(pData.data(), pData.size());
	nalu_type = NALU_TYPE_UNKNOWN;
	while (!IS_SPS(nalu_type)
			&& Nalu.ReadNext()) {
		nalu_type = Nalu.GetType();
	}

	vc_params_t params { 0 };
	if (AVCParser::ParseSequenceParameterSet(Nalu.GetDataBuffer() + 1, Nalu.GetDataLength() - 1, params)) {
		if (pmt) {
			BITMAPINFOHEADER bmi { 0 };
			bmi.biSize           = sizeof(bmi);
			bmi.biWidth          = params.width;
			bmi.biHeight         = params.height;
			bmi.biCompression    = ((nalu_type == NALU_TYPE_SUBSET_SPS) || h.bMixedMVC) ? FCC('AMVC') : FCC('H264');
			bmi.biPlanes         = 1;
			bmi.biBitCount       = 24;
			bmi.biSizeImage      = DIBSIZE(bmi);

			CSize aspect{params.width * params.sar.num, params.height * params.sar.den};
			ReduceDim(aspect);


			std::array<std::vector<BYTE>, 3U> nalu_data;
			Nalu.SetBuffer(pData.data(), pData.size());

			if (h.bMixedMVC) {
				int sps_present{ 0 };
				int pps_present{ 0 };
				int subset_sps_present{ 0 };

				while ((!(sps_present && pps_present && subset_sps_present))
						&& Nalu.ReadNext()) {
					nalu_type = Nalu.GetType();
					switch (nalu_type) {
						case NALU_TYPE_SPS:
						case NALU_TYPE_SUBSET_SPS:
						case NALU_TYPE_PPS:
							std::size_t idx{ 0U };
							if (nalu_type == NALU_TYPE_SPS) {
								if (sps_present) { continue; }
								++sps_present;
							} else if (nalu_type == NALU_TYPE_SUBSET_SPS) {
								if (subset_sps_present) { continue; }
								++subset_sps_present;
								idx = 1;
							} else {
								if (pps_present) { continue; }
								++pps_present;
								idx = 2;
							}

							auto& data{ nalu_data[idx] };
							data.assign(Nalu.GetNALBuffer(), Nalu.GetNALBuffer() + Nalu.GetLength());
					}
				}
			} else {
				int sps_present{ 0 };
				int pps_present{ 0 };

				while ((!(sps_present && pps_present))
						&& Nalu.ReadNext()) {
					nalu_type = Nalu.GetType();
					switch (nalu_type) {
						case NALU_TYPE_SPS:
						case NALU_TYPE_SUBSET_SPS:
						case NALU_TYPE_PPS:
							if (IS_SPS(nalu_type)) {
								if (sps_present) { continue; }
								++sps_present;
							} else {
								if (pps_present) { continue; }
								++pps_present;
							}

							auto& data{ nalu_data[IS_SPS(nalu_type) ? 0 : 1] };
							data.assign(Nalu.GetNALBuffer(), Nalu.GetNALBuffer() + Nalu.GetLength());
					}
				}
			}

			std::vector<BYTE> extradata;
			for (const auto& data : nalu_data) {
				if (data.empty()) {
					continue;
				}

				extradata.insert(extradata.end(), data.begin(), data.end());
			}

			CreateMPEG2VISimple(pmt, &bmi, params.AvgTimePerFrame, aspect, extradata.data(), extradata.size(), params.profile, params.level);
			pmt->SetTemporalCompression(TRUE);
			pmt->SetVariableSize();
		}

		return true;
	}

	pData.clear();
	return false;
}

bool CBaseSplitterFileEx::Read(avchdr& h, const int len, CMediaType* const pmt/* = nullptr*/)
{
	std::vector<BYTE> pData;
	pData.resize(len);
	if (S_OK != ByteRead(pData.data(), len)) {
		return false;
	}

	return Read(h, pData, pmt);
}

bool CBaseSplitterFileEx::Read(avchdr& h, const int len, std::vector<BYTE>& pData, CMediaType* const pmt/* = nullptr*/)
{
	if (pData.empty()) {
		m_tmpBuffer.ExtendSize(len);
		ByteRead(m_tmpBuffer.Data(), len);

		NALU_TYPE nalu_type{ NALU_TYPE_UNKNOWN };
		CH264Nalu Nalu;
		Nalu.SetBuffer(m_tmpBuffer.Data(), len);
		while (!IS_SPS(nalu_type)
				&& Nalu.ReadNext()) {
			nalu_type = Nalu.GetType();
		}

		if (!IS_SPS(nalu_type)) {
			return false;
		}

		pData.assign(m_tmpBuffer.Data(), m_tmpBuffer.Data() + len);
	} else {
		const std::size_t dataLen{ static_cast<std::size_t>(pData.size()) };
		pData.resize(dataLen + len);
		ByteRead(pData.data() + dataLen, len);
	}

	return Read(h, pData, pmt);
}

bool CBaseSplitterFileEx::Read([[maybe_unused]] hevchdr& h, std::vector<BYTE>& pData, CMediaType* const pmt/* = nullptr*/)
{
	NALU_TYPE nalu_type{ NALU_TYPE_UNKNOWN };
	CH265Nalu Nalu;

	{
		int vps_present{ 0 };
		int sps_present{ 0 };

		Nalu.SetBuffer(pData.data(), pData.size());
		Nalu.ReadNext();
		while (!(vps_present && sps_present)) {
			NALU_TYPE nalu_type{ Nalu.GetType() };
			if (!Nalu.ReadNext()) {
				break;
			}
			switch (nalu_type) {
				case NALU_TYPE_HEVC_VPS:
					++vps_present;
					break;
				case NALU_TYPE_HEVC_SPS:
					++sps_present;
					break;
			}
		}

		if (!(vps_present && sps_present)) {
			return false;
		}
	}

	Nalu.SetBuffer(pData.data(), pData.size());
	nalu_type = NALU_TYPE_UNKNOWN;
	while ((nalu_type != NALU_TYPE_HEVC_SPS) && Nalu.ReadNext()) {
		nalu_type = Nalu.GetType();
	}

	vc_params_t params { 0 };
	if (HEVCParser::ParseSequenceParameterSet(Nalu.GetDataBuffer() + 2, Nalu.GetDataLength() - 2, params)) {
		if (pmt) {
			BITMAPINFOHEADER bmi { 0 };
			bmi.biSize           = sizeof(bmi);
			bmi.biWidth          = params.width;
			bmi.biHeight         = params.height;
			bmi.biCompression    = FCC('HEVC');
			bmi.biPlanes         = 1;
			bmi.biBitCount       = 24;
			bmi.biSizeImage      = DIBSIZE(bmi);

			CSize aspect{params.width * params.sar.num, params.height * params.sar.den};
			ReduceDim(aspect);

			std::array<std::vector<BYTE>, 3U> nalu_data;

			{
				int vps_present{ 0 };
				int sps_present{ 0 };
				int pps_present{ 0 };

				Nalu.SetBuffer(pData.data(), pData.size());
				while ((!(vps_present && sps_present && pps_present))
						&& Nalu.ReadNext()) {
					nalu_type = Nalu.GetType();
					switch (nalu_type) {
						case NALU_TYPE_HEVC_VPS:
						case NALU_TYPE_HEVC_SPS:
						case NALU_TYPE_HEVC_PPS:
							if (nalu_type == NALU_TYPE_HEVC_VPS) {
								if (vps_present) { continue; }
								++vps_present;
								if (!HEVCParser::ParseVideoParameterSet(Nalu.GetDataBuffer() + 2, Nalu.GetDataLength() - 2, params)) {
									return false;
								}
							} else if (nalu_type == NALU_TYPE_HEVC_SPS) {
								if (sps_present) { continue; }
								++sps_present;
							} else {
								if (pps_present) { continue; }
								++pps_present;
							}

							auto& data{ nalu_data[nalu_type - NALU_TYPE_HEVC_VPS] };
							data.assign(Nalu.GetNALBuffer(), Nalu.GetNALBuffer() + Nalu.GetLength());
					}
				}
			}

			REFERENCE_TIME AvgTimePerFrame{ 0 };
			if (params.vps_timing.num_units_in_tick && params.vps_timing.time_scale) {
				AvgTimePerFrame = static_cast<REFERENCE_TIME>((10000000.0 * params.vps_timing.num_units_in_tick / params.vps_timing.time_scale));
			} else if (params.vui_timing.num_units_in_tick && params.vui_timing.time_scale) {
				AvgTimePerFrame = static_cast<REFERENCE_TIME>((10000000.0 * params.vui_timing.num_units_in_tick / params.vui_timing.time_scale));
			}

			std::vector<BYTE> extradata;
			for (const auto& data : nalu_data) {
				if (data.empty()) {
					continue;
				}

				extradata.insert(extradata.end(), data.begin(), data.end());
			}

			CreateMPEG2VISimple(pmt, &bmi, AvgTimePerFrame, aspect, extradata.data(), extradata.size(), params.profile, params.level, params.nal_length_size);
			pmt->SetTemporalCompression(TRUE);
			pmt->SetVariableSize();
		}

		return true;
	}

	pData.clear();
	return false;
}

bool CBaseSplitterFileEx::Read(hevchdr& h, const int len, CMediaType* const pmt/* = nullptr*/)
{
	std::vector<BYTE> pData;
	pData.resize(len);
	if (S_OK != ByteRead(pData.data(), len)) {
		return false;
	}

	return Read(h, pData, pmt);
}

bool CBaseSplitterFileEx::Read(hevchdr& h, const int len, std::vector<BYTE>& pData, CMediaType* const pmt/* = nullptr*/)
{
	if (pData.empty()) {
		m_tmpBuffer.ExtendSize(len);
		ByteRead(m_tmpBuffer.Data(), len);

		NALU_TYPE nalu_type{ NALU_TYPE_UNKNOWN };
		CH265Nalu Nalu;
		Nalu.SetBuffer(m_tmpBuffer.Data(), len);
		while ((nalu_type != NALU_TYPE_HEVC_VPS) && Nalu.ReadNext()) {
			nalu_type = Nalu.GetType();
		}

		if (nalu_type != NALU_TYPE_HEVC_VPS) {
			return false;
		}

		pData.assign(m_tmpBuffer.Data(), m_tmpBuffer.Data() + len);
	} else {
		const std::size_t dataLen{ static_cast<std::size_t>(pData.size()) };
		pData.resize(dataLen + len);
		ByteRead(pData.data() + dataLen, len);
	}

	return Read(h, pData, pmt);
}

bool CBaseSplitterFileEx::Read([[maybe_unused]] vvchdr& h, std::vector<BYTE>& pData, CMediaType* const pmt/* = nullptr*/)
{
	NALU_TYPE nalu_type{ NALU_TYPE_UNKNOWN };
	CH266Nalu Nalu;

	{
		int pps_present{ 0 };
		int sps_present{ 0 };

		Nalu.SetBuffer(pData.data(), pData.size());
		Nalu.ReadNext();
		while (!(pps_present && sps_present)) {
			NALU_TYPE nalu_type{ Nalu.GetType() };
			if (!Nalu.ReadNext()) {
				break;
			}
			switch (nalu_type) {
				case NALU_TYPE_VVC_PPS:
					++pps_present;
					break;
				case NALU_TYPE_VVC_SPS:
					++sps_present;
					break;
			}
		}

		if (!(pps_present && sps_present)) {
			return false;
		}
	}

	std::array<std::vector<BYTE>, 2U> nalu_data;
	int sps_present{ 0 };
	int pps_present{ 0 };
	vc_params_vvc_t params{};

	Nalu.SetBuffer(pData.data(), pData.size());
	while ((!(sps_present && pps_present))
		   && Nalu.ReadNext()) {
		nalu_type = Nalu.GetType();
		switch (nalu_type) {
			case NALU_TYPE_VVC_SPS:
			case NALU_TYPE_VVC_PPS:
				if (nalu_type == NALU_TYPE_VVC_SPS) {
					if (sps_present) { continue; }

					if (!VVCParser::ParseSequenceParameterSet(Nalu.GetDataBuffer() + 2, Nalu.GetDataLength() - 2, params)) {
						pData.clear();
						return false;
					}
					++sps_present;
				} else if (nalu_type == NALU_TYPE_VVC_PPS) {
					if (pps_present) { continue; }

					if (!VVCParser::ParsePictureParameterSet(Nalu.GetDataBuffer() + 2, Nalu.GetDataLength() - 2, params)) {
						pData.clear();
						return false;
					}
					++pps_present;
				}

				if (pmt) {
					auto& data{ nalu_data[nalu_type - NALU_TYPE_VVC_SPS] };
					data.assign(Nalu.GetNALBuffer(), Nalu.GetNALBuffer() + Nalu.GetLength());
				}
		}
	}

	if (pmt) {
		BITMAPINFOHEADER bmi{};
		bmi.biSize        = sizeof(bmi);
		bmi.biWidth       = params.width;
		bmi.biHeight      = params.height;
		bmi.biCompression = FCC('VVC1');
		bmi.biPlanes      = 1;
		bmi.biBitCount    = 24;
		bmi.biSizeImage   = DIBSIZE(bmi);

		CSize aspect{params.width * params.sar.num, params.height * params.sar.den};
		ReduceDim(aspect);

		REFERENCE_TIME AvgTimePerFrame{ 0 };
		if (params.sps_timing.num_units_in_tick && params.sps_timing.time_scale) {
			AvgTimePerFrame = static_cast<REFERENCE_TIME>((10000000.0 * params.sps_timing.num_units_in_tick / params.sps_timing.time_scale));
		}

		std::vector<BYTE> extradata;
		for (const auto& data : nalu_data) {
			if (data.empty()) {
				continue;
			}

			extradata.insert(extradata.end(), data.begin(), data.end());
		}

		CreateMPEG2VISimple(pmt, &bmi, AvgTimePerFrame, aspect, extradata.data(), extradata.size(), params.profile, params.level);
		pmt->SetTemporalCompression(TRUE);
		pmt->SetVariableSize();
	}

	pData.clear();
	return true;
}

bool CBaseSplitterFileEx::Read(vvchdr& h, const int len, CMediaType* const pmt/* = nullptr*/)
{
	std::vector<BYTE> pData;
	pData.resize(len);
	if (S_OK != ByteRead(pData.data(), len)) {
		return false;
	}

	return Read(h, pData, pmt);
}

bool CBaseSplitterFileEx::Read(vvchdr& h, const int len, std::vector<BYTE>& pData, CMediaType* const pmt/* = nullptr*/)
{
	if (pData.empty()) {
		m_tmpBuffer.ExtendSize(len);
		ByteRead(m_tmpBuffer.Data(), len);

		NALU_TYPE nalu_type{ NALU_TYPE_UNKNOWN };
		CH266Nalu Nalu;
		Nalu.SetBuffer(m_tmpBuffer.Data(), len);
		while ((nalu_type != NALU_TYPE_VVC_SPS) && Nalu.ReadNext()) {
			nalu_type = Nalu.GetType();
		}

		if (nalu_type != NALU_TYPE_VVC_SPS) {
			return false;
		}

		pData.assign(m_tmpBuffer.Data(), m_tmpBuffer.Data() + len);
	} else {
		const std::size_t dataLen{ static_cast<std::size_t>(pData.size()) };
		pData.resize(dataLen + len);
		ByteRead(pData.data() + dataLen, len);
	}

	return Read(h, pData, pmt);
}

bool CBaseSplitterFileEx::Read(mpeg4videohdr& h, const int len, CMediaType* const pmt/* = nullptr*/)
{
	std::memset(&h, 0, sizeof(h));

	const __int64 endpos{ static_cast<__int64>(GetPos() + len) };
	__int64 extrapos{ 0 }, extralen{ len };

	__int64 limit{ static_cast<__int64>(len) };

	DWORD width{ 0U };
	DWORD height{ 0U };
	fraction_t sar{1, 1};
	REFERENCE_TIME AvgTimePerFrame{ 0 };

	BYTE id;
	while (NextMpegStartCode(id, limit)) {
		if (extrapos == 0) {
			extrapos = GetPos();
		}

		if ((id >= 0x20) && (id <= 0x2F)) { // vol header
			[[maybe_unused]] const BYTE random_accessible_vol{ static_cast<BYTE>(BitRead(1)) };
			const BYTE video_object_type_indication{ static_cast<BYTE>(BitRead(8)) };

			if (video_object_type_indication == 0x12) { // Fine Granularity Scalable
				break;
			}

			const BYTE is_object_layer_identifier{ static_cast<BYTE>(BitRead(1)) };
			BYTE video_object_layer_verid{ 0U };
			if (is_object_layer_identifier) {
				video_object_layer_verid = static_cast<BYTE>(BitRead(4));
				[[maybe_unused]] const BYTE video_object_layer_priority{ static_cast<BYTE>(BitRead(3)) };
			}

			const BYTE aspect_ratio_info{ static_cast<BYTE>(BitRead(4)) };
			switch (aspect_ratio_info) {
				default:
					ASSERT(0);
					break;
				case 1:
					sar.num = 1;
					sar.den = 1;
					break;
				case 2:
					sar.num = 12;
					sar.den = 11;
					break;
				case 3:
					sar.num = 10;
					sar.den = 11;
					break;
				case 4:
					sar.num = 16;
					sar.den = 11;
					break;
				case 5:
					sar.num = 40;
					sar.den = 33;
					break;
				case 15:
					sar.num = static_cast<BYTE>(BitRead(8));
					sar.den = static_cast<BYTE>(BitRead(8));
					break;
			}

			const BYTE vol_control_parameters{ static_cast<BYTE>(BitRead(1)) };

			if (vol_control_parameters) {
				[[maybe_unused]] const BYTE chroma_format{ static_cast<BYTE>(BitRead(2)) };
				[[maybe_unused]] const BYTE low_delay{ static_cast<BYTE>(BitRead(1)) };
				const BYTE vbv_parameters{ static_cast<BYTE>(BitRead(1)) };

				if (vbv_parameters) {
					[[maybe_unused]] const WORD first_half_bit_rate{ static_cast<WORD>(BitRead(15)) };
					if (!BitRead(1)) {
						break;
					}
					[[maybe_unused]] const WORD latter_half_bit_rate{ static_cast<WORD>(BitRead(15)) };
					if (!BitRead(1)) {
						break;
					}
					[[maybe_unused]] const WORD first_half_vbv_buffer_size{ static_cast<WORD>(BitRead(15)) };
					if (!BitRead(1)) {
						break;
					}

					[[maybe_unused]] const BYTE latter_half_vbv_buffer_size{ static_cast<BYTE>(BitRead(3)) };
					[[maybe_unused]] const WORD first_half_vbv_occupancy{ static_cast<WORD>(BitRead(11)) };
					if (!BitRead(1)) {
						break;
					}
					[[maybe_unused]] const WORD latter_half_vbv_occupancy{ static_cast<WORD>(BitRead(15)) };
					if (!BitRead(1)) {
						break;
					}
				}
			}

			const BYTE video_object_layer_shape{ static_cast<BYTE>(BitRead(2)) };

			if ((video_object_layer_shape == 3) && (video_object_layer_verid != 1)) {
				[[maybe_unused]] const BYTE video_object_layer_shape_extension{ static_cast<BYTE>(BitRead(4)) };
			}

			if (!BitRead(1)) {
				break;
			}

			const WORD vop_time_increment_resolution{ static_cast<WORD>(BitRead(16)) };
			if (!BitRead(1)) {
				break;
			}

			const BYTE fixed_vop_rate{ static_cast<BYTE>(BitRead(1)) };
			if (fixed_vop_rate) {
				int bits{ 0 };
				for (WORD i{ static_cast<WORD>(vop_time_increment_resolution) }; i; i /= 2) {
					++bits;
				}

				const WORD fixed_vop_time_increment{ static_cast<WORD>(BitRead(bits)) };
				if (fixed_vop_time_increment) {
					AvgTimePerFrame = UNITS * fixed_vop_time_increment / vop_time_increment_resolution;
				}
			}

			if (video_object_layer_shape != 2) {
				if (video_object_layer_shape == 0) {
					if (!BitRead(1)) {
						break;
					}
					width = static_cast<WORD>(BitRead(13));
					if (!BitRead(1)) {
						break;
					}
					height = static_cast<WORD>(BitRead(13));
					if (!BitRead(1)) {
						break;
					}
				}
			}

			BitByteAlign();
		} else if (id == 0xb6) { // vop
			extralen = GetPos() - 4 - extrapos;
			break;
		}

		limit = endpos - GetPos();
	}

	if (!width || !height) {
		return false;
	}

	if (pmt) {
		CSize aspect(width * sar.num, height * sar.den);
		ReduceDim(aspect);

		pmt->majortype = MEDIATYPE_Video;
		pmt->subtype = FOURCCMap('V4PM');
		pmt->formattype = FORMAT_MPEG2Video;

		MPEG2VIDEOINFO* const mvih{ reinterpret_cast<MPEG2VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(pmt->AllocFormatBuffer(FIELD_OFFSET(MPEG2VIDEOINFO, dwSequenceHeader) + extralen)))) };
		std::memset(mvih, 0, pmt->FormatLength());
		mvih->hdr.bmiHeader.biSize = sizeof(mvih->hdr.bmiHeader);
		mvih->hdr.bmiHeader.biWidth = width;
		mvih->hdr.bmiHeader.biHeight = height;
		mvih->hdr.bmiHeader.biCompression = 'V4PM';
		mvih->hdr.bmiHeader.biPlanes = 1;
		mvih->hdr.bmiHeader.biBitCount = 24;
		mvih->hdr.bmiHeader.biSizeImage = DIBSIZE(mvih->hdr.bmiHeader);
		mvih->hdr.AvgTimePerFrame = AvgTimePerFrame;
		mvih->hdr.dwPictAspectRatioX = aspect.cx;
		mvih->hdr.dwPictAspectRatioY = aspect.cy;

		mvih->cbSequenceHeader = extralen;
		Seek(extrapos);
		ByteRead(mvih->dwSequenceHeader, extralen);
	}

	return true;
}

[[nodiscard]] bool CBaseSplitterFileEx::Read(adx_adpcm_hdr& h, const int len, CMediaType* const pmt){
	std::memset(&h, 0, sizeof(h));
	const __int64 start{ static_cast<__int64>(GetPos()) };

	if (BitRead(16) != 0x8000) {
		return false;
	}
	const SHORT offset{ static_cast<SHORT>(BitRead(16)) };
	if (offset < 6) {
		return false;
	}

	if (len > offset) {
		std::array<BYTE, 6U> copyright_string{};
		Seek(start + offset - 6 + 4);
		ByteRead(copyright_string.data(), 6);
		if (std::memcmp(copyright_string.data(), "(c)CRI", 6)) {
			return false;
		}
		Seek(start + 2 + 2);
	}

	const BYTE encoding{ static_cast<BYTE>(BitRead(8)) };
	const BYTE block_size{ static_cast<BYTE>(BitRead(8)) };
	const BYTE sample_size{ static_cast<BYTE>(BitRead(8)) };
	h.channels			= BitRead(8);
	h.samplerate		= BitRead(32);
	if ((encoding != 3) || (block_size != 18) || (sample_size != 4)) {
		return false;
	}
	if ((h.channels <= 0) || (h.channels > 2)) {
		return false;
	}
	if ((h.samplerate < 1) || (h.samplerate > INT_MAX / (h.channels * 18 * 8))) {
		return false;
	}

	if (pmt) {
		pmt->majortype			= MEDIATYPE_Audio;
		pmt->subtype			= MEDIASUBTYPE_ADX_ADPCM;
		pmt->formattype			= FORMAT_WaveFormatEx;

		WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(pmt->AllocFormatBuffer(sizeof(WAVEFORMATEX))))) };
		std::memset(wfe, 0, sizeof(WAVEFORMATEX));
		wfe->wFormatTag			= WAVE_FORMAT_ADX_ADPCM;
		wfe->nChannels			= h.channels;
		wfe->nSamplesPerSec		= h.samplerate;
		wfe->wBitsPerSample		= 16;
		wfe->nBlockAlign		= wfe->nChannels * wfe->wBitsPerSample >> 3;
		wfe->nAvgBytesPerSec	= wfe->nBlockAlign * wfe->nSamplesPerSec;
	}

	return true;
}

[[nodiscard]] bool CBaseSplitterFileEx::Read([[maybe_unused]] pcm_law_hdr& h, const bool bAlaw, CMediaType* const pmt){
	if (pmt) {
		pmt->majortype			= MEDIATYPE_Audio;
		pmt->subtype			= bAlaw ? MEDIASUBTYPE_ALAW : MEDIASUBTYPE_MULAW;
		pmt->formattype			= FORMAT_WaveFormatEx;

		WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(pmt->AllocFormatBuffer(sizeof(WAVEFORMATEX))))) };
		std::memset(wfe, 0, sizeof(WAVEFORMATEX));
		wfe->wFormatTag			= bAlaw ? WAVE_FORMAT_ALAW : WAVE_FORMAT_MULAW;
		wfe->nChannels			= 1;
		wfe->nSamplesPerSec		= 8000;
		wfe->wBitsPerSample		= 8;
		wfe->nBlockAlign		= wfe->nChannels * wfe->wBitsPerSample >> 3;
		wfe->nAvgBytesPerSec	= wfe->nBlockAlign * wfe->nSamplesPerSec;
	}

	return true;
}

bool CBaseSplitterFileEx::Read([[maybe_unused]] opus_ts_hdr& h, const int len, const std::vector<BYTE>& extradata, CMediaType* const pmt/* = nullptr*/)
{
	if ((len < 2) || (extradata.size() != 30U)) {
		return false;
	}

	if ((BitRead(16) & 0xFFE0) != 0x7FE0) {
		return false;
	}

	if (pmt) {
		const BYTE* const buf{ extradata.data() };
		const std::size_t nCount{ static_cast<std::size_t>(extradata.size()) };
		CGolombBuffer Buffer(buf + 8, nCount - 8); // skip "OpusHead"

		Buffer.ReadByte();
		const BYTE channels{ static_cast<BYTE>(Buffer.ReadByte()) };
		Buffer.SkipBytes(2);
		Buffer.SkipBytes(4);
		Buffer.SkipBytes(2);

		pmt->majortype       = MEDIATYPE_Audio;
		pmt->subtype         = MEDIASUBTYPE_OPUS;
		pmt->formattype      = FORMAT_WaveFormatEx;

		WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(pmt->AllocFormatBuffer(sizeof(WAVEFORMATEX) + nCount)))) };
		std::memset(wfe, 0, sizeof(WAVEFORMATEX));
		wfe->wFormatTag      = WAVE_FORMAT_OPUS;
		wfe->nChannels       = channels;
		wfe->nSamplesPerSec  = 48000;
		wfe->wBitsPerSample  = 16;
		wfe->nBlockAlign     = 1;
		wfe->nAvgBytesPerSec = 0;
		wfe->cbSize          = static_cast<WORD>(nCount);
		std::memcpy(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((wfe + 1)))), buf, nCount);
	}

	return true;
}

bool CBaseSplitterFileEx::Read([[maybe_unused]] aes3_ts_hdr& h, const int len, CMediaType* const pmt/* = nullptr*/)
{
	if (len < 4) {
		return false;
	}

	Skip(2); // audio packet size
	const WORD nChannels{ static_cast<WORD>((1 + BitRead(2)) * 2) };
	BitRead(8); // channel identification
	const WORD wBitsPerSample{ static_cast<WORD>((4 + BitRead(2)) * 4) };

	if ((nChannels > 8) || (wBitsPerSample > 24)) {
		return false;
	}

	if (pmt) {
		pmt->majortype = MEDIATYPE_Audio;
		pmt->subtype = MEDIASUBTYPE_AES3;
		pmt->formattype = FORMAT_WaveFormatEx;

		WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(pmt->AllocFormatBuffer(sizeof(WAVEFORMATEX))))) };
		std::memset(wfe, 0, sizeof(WAVEFORMATEX));
		wfe->nChannels = nChannels;
		wfe->nSamplesPerSec = 48000;
		wfe->wBitsPerSample = wBitsPerSample;
		wfe->nBlockAlign = wfe->nChannels * wfe->wBitsPerSample >> 3;
		wfe->nAvgBytesPerSec = wfe->nBlockAlign * wfe->nSamplesPerSec;
	}

	return true;
}

bool CBaseSplitterFileEx::Read(avs3_ts_hdr& h, const int len, CMediaType* const pmt/* = nullptr*/)
{
	std::vector<BYTE> pData;
	pData.resize(len);
	if (S_OK != ByteRead(pData.data(), len)) {
		return false;
	}

	AVS3Parser::AVS3SequenceHeader seq_header;
	if (!AVS3Parser::ParseSequenceHeader(pData.data(), len, seq_header)) {
		return false;
	}

	h.bitdepth = seq_header.bitdepth;

	if (pmt) {
		CSize aspect{ CSize{static_cast<int>(seq_header.width), static_cast<int>(seq_header.height)} };
		ReduceDim(aspect);

		pmt->majortype = MEDIATYPE_Video;
		pmt->subtype = MEDIASUBTYPE_AVS3;
		pmt->formattype = FORMAT_VIDEOINFO2;

		VIDEOINFOHEADER2* const vih2{ reinterpret_cast<VIDEOINFOHEADER2*>(const_cast<void*>(static_cast<const void*>(pmt->AllocFormatBuffer(sizeof(VIDEOINFOHEADER2))))) };
		std::memset(vih2, 0, pmt->FormatLength());

		vih2->AvgTimePerFrame = seq_header.AvgTimePerFrame;
		vih2->dwPictAspectRatioX = aspect.cx;
		vih2->dwPictAspectRatioY = aspect.cy;
		vih2->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		vih2->bmiHeader.biWidth = seq_header.width;
		vih2->bmiHeader.biHeight = seq_header.height;
		vih2->bmiHeader.biCompression = pmt->subtype.Data1;
		vih2->bmiHeader.biPlanes = 1;
		vih2->bmiHeader.biBitCount = 24;
		vih2->bmiHeader.biCompression = FCC('AVS3');
		vih2->bmiHeader.biSizeImage = DIBSIZE(vih2->bmiHeader);
		vih2->rcSource = vih2->rcTarget = { 0, 0, vih2->bmiHeader.biWidth, vih2->bmiHeader.biHeight };
	}

	return true;
}

// LPCM

[[nodiscard]] bool CBaseSplitterFileEx::ReadDVDLPCMHdr(CMediaType* const pmt){
	struct {
		// http://dvd.sourceforge.net/dvdinfo/lpcm.html
		// http://stnsoft.com/DVD/ass-hdr.html
		UINT8 framenum:5;     // Frame number within Group of Audio frames
		UINT8 reserved1:1;
		UINT8 mute:1;
		UINT8 emphasis:1;

		UINT8 channels:3;     // +1
		UINT8 reserved2:1;
		UINT8 freq:2;         // Sampling frequency. 48, 96, 44.1, 32
		UINT8 quantwordlen:2; // Bits per sample

		UINT8 drc;            // 0x80: off
	} h;

	if (S_OK != ByteRead(&h, sizeof(h))) {
		std::memset(&h, 0, sizeof(h));
		return false;
	}

	if ((h.quantwordlen == 3) || h.reserved1 || h.reserved2) {
		return false;
	}

	if (pmt) {
		static const std::array<DWORD, 4U> samplerate{ 48000, 96000, 44100, 32000 };
		static const std::array<WORD, 3U> bitdepth{16, 20, 24};

		WAVEFORMATEX wfe;
		wfe.wFormatTag      = WAVE_FORMAT_UNKNOWN;
		wfe.nChannels       = h.channels + 1;
		wfe.nSamplesPerSec  = samplerate[h.freq];
		wfe.wBitsPerSample  = bitdepth[h.quantwordlen];
		wfe.nBlockAlign     = (wfe.nChannels * 2 * wfe.wBitsPerSample) / 8;
		wfe.nAvgBytesPerSec = (wfe.nBlockAlign * wfe.nSamplesPerSec) / 2;
		wfe.cbSize          = 0;

		pmt->majortype  = MEDIATYPE_Audio;
		pmt->subtype    = MEDIASUBTYPE_DVD_LPCM_AUDIO;
		pmt->formattype = FORMAT_WaveFormatEx;
		pmt->SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&wfe))), sizeof(wfe));
	}

	return true;
}

[[nodiscard]] bool CBaseSplitterFileEx::ReadDVDALPCMHdr(CMediaType* const pmt){
	struct {
		// http://dvd-audio.sourceforge.net/spec/aob.shtml
		UINT16 firstaudioframe; // big endian
		UINT8  unknown1;        // Unknown - e.g. 0x10 for stereo, 0x00 for surround

		UINT8  bitpersample2:4;
		UINT8  bitpersample1:4;

		UINT8  samplerate2:4;
		UINT8  samplerate1:4;

		UINT8  unknown2;        // Unknown - e.g. 0x00
		UINT8  groupassignment; // Channel Group Assignment
		UINT8  unknown3;        // Unknown - e.g. 0x80
	} h;

	if (S_OK != ByteRead(&h, sizeof(h))) {
		std::memset(&h, 0, sizeof(h));
		return false;
	}

	if (((h.unknown1 != 0x10) && (h.unknown1 != 0x00))
			|| (h.bitpersample1 > 2)
			|| ((h.samplerate1 & 7) > 2)
			|| (h.unknown2 != 0x00)
			|| (h.groupassignment > 20)
			|| (h.unknown3 != 0x80)) {
		return false; // poor parameters or this is a vob
	}

	const bool group2{ static_cast<bool>(h.groupassignment >= 2) };
	if (group2 && ((h.bitpersample2 > 2) || ((h.samplerate2 & 7) > 2))) {
		return false; // poor parameters for group 2
	}

	if (pmt) {
		                               // 0  1  2  3  4  5  6  7  8  9 10 11 12 13 14 15 16 17 18 19 20
		static const std::array<WORD, 21U> channels1{ 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 4 };
		static const std::array<WORD, 21U> channels2{ 0, 0, 1, 2, 1, 2, 3, 1, 2, 3, 2, 3, 4, 1, 2, 1, 2, 3, 1, 1, 2 };
		static const std::array<DWORD, 11U> samplerate{ 48000, 96000, 192000, 0, 0, 0, 0, 0, 44100, 88200, 1764000 };
		static const std::array<WORD, 3U> bitdepth{ 16, 20, 24 };

		DVDALPCMFORMAT fmt{};
		fmt.wfe.wFormatTag     = WAVE_FORMAT_UNKNOWN;
		fmt.wfe.nChannels      = channels1[h.groupassignment] + channels2[h.groupassignment];
		fmt.wfe.nSamplesPerSec = samplerate[h.samplerate1];
		fmt.wfe.wBitsPerSample = bitdepth[h.bitpersample1];
		fmt.GroupAssignment    = h.groupassignment;
		if (group2) {
			fmt.nSamplesPerSec2 = samplerate[h.samplerate2];
			fmt.wBitsPerSample2 = bitdepth[h.bitpersample2];
		} else {
			fmt.nSamplesPerSec2 = 0;
			fmt.wBitsPerSample2 = 0;
		}

		fmt.wfe.nAvgBytesPerSec = (
			channels1[h.groupassignment] * fmt.wfe.nSamplesPerSec * fmt.wfe.wBitsPerSample +
			channels2[h.groupassignment] * fmt.nSamplesPerSec2 * fmt.wBitsPerSample2) / 8;

		if (fmt.wfe.nSamplesPerSec) {
			fmt.wfe.nBlockAlign = 2 * fmt.wfe.nAvgBytesPerSec / fmt.wfe.nSamplesPerSec;
		}

		pmt->majortype  = MEDIATYPE_Audio;
		pmt->subtype    = MEDIASUBTYPE_DVD_LPCM_AUDIO;
		pmt->formattype = FORMAT_WaveFormatEx;

		if (group2) {
			fmt.wfe.cbSize = sizeof(DVDALPCMFORMAT) - sizeof(WAVEFORMATEX);
			pmt->SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&fmt))), sizeof(DVDALPCMFORMAT));
		} else {
			fmt.wfe.cbSize = 0;
			pmt->SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&fmt))), sizeof(WAVEFORMATEX));
		}
	}

	return true;
}

[[nodiscard]] bool CBaseSplitterFileEx::ReadHDMVLPCMHdr(CMediaType* const pmt){
	struct {
		UINT16 size; // big endian

		UINT8  samplerate:4;
		UINT8  channels:4;

		UINT8  reserved:5;
		UINT8  startflag:1;
		UINT8  bitpersample:2;
	} h;

	if (S_OK != ByteRead(&h, sizeof(h))) {
		std::memset(&h, 0, sizeof(h));
		return false;
	}

	if ((h.channels > 11)
		|| (h.samplerate > 5)
		|| (h.bitpersample > 3)) {
		return false;
	}

	if (pmt) {
		static const std::array<WORD, 12U> channels{ 0, 1, 0, 2, 3, 3, 4, 4, 5, 6, 7, 8 };
		static const std::array<DWORD, 6U> samplerate{ 0, 48000, 0, 0, 96000, 192000 };
		static const std::array<WORD, 4U> bitspersample{ 0, 16, 20, 24 };

		WAVEFORMATEX_HDMV_LPCM wfe;
		wfe.wFormatTag     = WAVE_FORMAT_PCM;
		wfe.nChannels      = channels[h.channels];
		wfe.nSamplesPerSec = samplerate[h.samplerate];
		wfe.wBitsPerSample = bitspersample[h.bitpersample];
		wfe.channel_conf   = h.channels;

		if ((wfe.nChannels == 0) || (wfe.nSamplesPerSec == 0) || (wfe.wBitsPerSample == 0)) {
			return false;
		}

		wfe.nBlockAlign     = wfe.nChannels * wfe.wBitsPerSample / 8;
		wfe.nAvgBytesPerSec = wfe.nBlockAlign * wfe.nSamplesPerSec;

		pmt->majortype  = MEDIATYPE_Audio;
		pmt->subtype    = MEDIASUBTYPE_HDMV_LPCM_AUDIO;
		pmt->formattype = FORMAT_WaveFormatEx;
		pmt->SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&wfe))), sizeof(wfe));
	}

	return true;
}
