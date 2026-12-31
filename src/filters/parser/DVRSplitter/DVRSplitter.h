/*
 * (C) 2018-2021 see Authors.txt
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


#include "../BaseSplitter/BaseSplitter.h"

#define DVRSplitterName L"MPC DVR Splitter"
#define DVRSourceName   L"MPC DVR Source"

class __declspec(uuid("69D5E2F8-55D8-41B9-A95E-24A240F5F127"))
CDVRSplitterFilter : public CBaseSplitterFilter
{
	std::unique_ptr<CBaseSplitterFileEx> m_pFile;

	__int64 m_startpos{ 0 };
	__int64 m_endpos{ 0 };

	REFERENCE_TIME m_AvgTimePerFrame{ 0 };
	REFERENCE_TIME m_rtOffsetVideo{ INVALID_TIME };
	REFERENCE_TIME m_rtOffsetAudio{ INVALID_TIME };

	bool m_bHXVS{ false };
	bool m_bDHAV{ false };
	bool m_bCCTV{ false };

	struct HXVSHeader {
		DWORD sync, size, pts, dummy;

		REFERENCE_TIME rt{ 0 };
		bool key_frame{ false };
	};
	[[nodiscard]] bool HXVSSync();
	[[nodiscard]] bool HXVSReadHeader(HXVSHeader& hdr);

	struct DHAVHeader {
		DWORD sync;
		BYTE type, subtype, channel, frame_subnumber;
		DWORD frame_number, size, date;
		WORD pts;
		BYTE ext_size, checksum;

		bool key_frame{ false };

		struct {
			SHORT width{ 0 };
			SHORT height{ 0 };
			BYTE codec{ 0U };
			BYTE frame_rate{ 0U };
		} video;
		struct {
			BYTE channels{ 0U };
			BYTE codec{ 0U };
			UINT sample_rate{ 0U };
		} audio;
	};
	REFERENCE_TIME m_rt_Seek{ 0 };
	[[nodiscard]] bool DHAVSync(__int64& pos);
	[[nodiscard]] bool DHAVReadHeader(DHAVHeader& hdr, const bool bParseExt = false);

	std::vector<SyncPoint> m_sps;

#pragma pack(push, 1)
	struct CCTVHeader {
		std::uint32_t sync;
		std::uint32_t stream_id;
		std::uint32_t width;
		std::uint32_t height;
		std::uint32_t fps;
		std::uint8_t unknown1[16];
		std::uint32_t key;
		std::uint8_t unknown2[4 + 4 + 4];
		std::uint64_t frame_num;
		std::uint32_t size;
		std::uint8_t unknown3[60];
		std::uint32_t end_sync;
	};
#pragma pack(pop)

	[[nodiscard]] bool CCTVSync(__int64& pos);
	[[nodiscard]] bool CCTVReadHeader(CCTVHeader& hdr);

protected:
	[[nodiscard]] HRESULT CreateOutputs(IAsyncReader* const pAsyncReader);

	[[nodiscard]] bool DemuxInit();
	void DemuxSeek(const REFERENCE_TIME rt);
	[[nodiscard]] bool DemuxLoop();

public:
	CDVRSplitterFilter(const LPUNKNOWN pUnk, HRESULT* const phr);

	// CBaseFilter

	STDMETHODIMP_(HRESULT) QueryFilterInfo(FILTER_INFO* const pInfo);

	// IKeyFrameInfo

	[[nodiscard]] STDMETHODIMP GetKeyFrameCount(UINT& nKFs);
	[[nodiscard]] STDMETHODIMP GetKeyFrames(const GUID* const pFormat, REFERENCE_TIME* const pKFs, UINT& nKFs);
};

class __declspec(uuid("E85619F1-2A32-4CF2-84E0-2F888E458EE1"))
CDVRSourceFilter : public CDVRSplitterFilter
{
public:
	CDVRSourceFilter(const LPUNKNOWN pUnk, HRESULT* const phr);

	STDMETHODIMP_(HRESULT) QueryFilterInfo(FILTER_INFO* const pInfo);
};
