/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2025 see Authors.txt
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

#include <array>

#include "OggFile.h"
#include "../BaseSplitter/BaseSplitter.h"

#define OggSplitterName L"MPC Ogg Splitter"
#define OggSourceName   L"MPC Ogg Source"

class COggSplitterFilter;

class COggSplitterOutputPin : public CBaseSplitterOutputPin
{
protected:
	std::map<CStringW, CStringW> m_pComments;

	CPacketQueue m_packetQueue; // do not confuse with CBaseSplitterOutputPin::m_queue
	std::vector<BYTE> m_lastPacketData;
	DWORD m_lastseqnum;
	REFERENCE_TIME m_rtLast;
	bool m_bSetKeyFrame;

	void ResetState(const DWORD seqnum = DWORD_MAX);

	COggSplitterFilter* m_pFilter{ nullptr };

	bool m_bMetadataUpdate{ false };

public:
	COggSplitterOutputPin(const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);

	void AddComment(BYTE* const p, const int len, const bool bFromUnpackPacket);
	[[nodiscard]] CStringW GetComment(const CStringW key) const;

	void HandlePacket(const DWORD TrackNumber, BYTE* const pData, const int len);
	[[nodiscard]] HRESULT UnpackPage(OggPage& page);
	virtual HRESULT UnpackPacket(std::unique_ptr<CPacket>& p, BYTE* const pData, const int len) PURE;
	virtual REFERENCE_TIME GetRefTime(const __int64 granule_position) const PURE;
	[[nodiscard]] std::unique_ptr<CPacket> GetPacket();

	[[nodiscard]] HRESULT DeliverEndFlush();
	[[nodiscard]] HRESULT DeliverNewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);

	[[nodiscard]] bool IsMetadataUpdate();
};

class COggVorbisOutputPin : public COggSplitterOutputPin
{
	std::list<std::unique_ptr<CPacket>> m_initpackets;

	DWORD m_audio_sample_rate;
	std::array<DWORD, 2U> m_blocksize{};
	DWORD m_lastblocksize;
	std::vector<bool> m_blockflags;

	HRESULT UnpackPacket(std::unique_ptr<CPacket>& p, BYTE* const pData, const int len) override;
	[[nodiscard]] REFERENCE_TIME GetRefTime(const __int64 granule_position) const override;

	HRESULT DeliverPacket(std::unique_ptr<CPacket> p);
	[[nodiscard]] HRESULT DeliverNewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);

public:
	COggVorbisOutputPin(OggVorbisIdHeader* const h, const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);

	[[nodiscard]] HRESULT UnpackInitPage(OggPage& page);
	[[nodiscard]] bool IsInitialized() const {
		return m_initpackets.size() >= 3U;
	}
};

class COggFlacOutputPin : public COggSplitterOutputPin
{
	int  m_nSamplesPerSec;
	int  m_nChannels;
	WORD m_wBitsPerSample;
	int  m_nAvgBytesPerSec;

	HRESULT UnpackPacket(std::unique_ptr<CPacket>& p, BYTE* const pData, const int len) override;
	[[nodiscard]] REFERENCE_TIME GetRefTime(const __int64 granule_position) const override;

public:
	COggFlacOutputPin(BYTE* const h, const int nCount, const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
};

class COggDirectShowOutputPin : public COggSplitterOutputPin
{
	HRESULT UnpackPacket(std::unique_ptr<CPacket>& p, BYTE* const pData, const int len) override;
	[[nodiscard]] REFERENCE_TIME GetRefTime(const __int64 granule_position) const override;

public:
	COggDirectShowOutputPin(AM_MEDIA_TYPE* const pmt, const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
};

class COggStreamOutputPin : public COggSplitterOutputPin
{
	__int64 m_time_unit, m_samples_per_unit;
	DWORD m_default_len;

	HRESULT UnpackPacket(std::unique_ptr<CPacket>& p, BYTE* const pData, const int len) override;
	[[nodiscard]] REFERENCE_TIME GetRefTime(const __int64 granule_position) const override;

public:
	COggStreamOutputPin(OggStreamHeader* const h, const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
};

class COggVideoOutputPin : public COggStreamOutputPin
{
public:
	COggVideoOutputPin(OggStreamHeader* const h, const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
};

class COggAudioOutputPin : public COggStreamOutputPin
{
public:
	COggAudioOutputPin(OggStreamHeader* const h, const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
};

class COggTextOutputPin : public COggStreamOutputPin
{
public:
	COggTextOutputPin(OggStreamHeader* const h, const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
};

class COggKateOutputPin : public COggStreamOutputPin
{
public:
	COggKateOutputPin(OggStreamHeader* const h, const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
};

class COggTheoraOutputPin : public COggSplitterOutputPin
{
	std::list<std::unique_ptr<CPacket>> m_initpackets;
	LONG                         m_KfgShift;
	LONG                         m_KfgMask;
	UINT                         m_nVersion;
	REFERENCE_TIME               m_rtAvgTimePerFrame;

	HRESULT UnpackPacket(std::unique_ptr<CPacket>& p, BYTE* const pData, const int len) override;
	[[nodiscard]] REFERENCE_TIME GetRefTime(const __int64 granule_position) const override;

public:
	COggTheoraOutputPin(OggPage& page, const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);

	[[nodiscard]] HRESULT UnpackInitPage(OggPage& page);
	[[nodiscard]] bool IsInitialized() const {
		return m_initpackets.size() >= 3U;
	}
};

class COggDiracOutputPin : public COggSplitterOutputPin
{
	REFERENCE_TIME m_rtAvgTimePerFrame;
	bool           m_bOldDirac;
	bool           m_IsInitialized;

	HRESULT UnpackPacket(std::unique_ptr<CPacket>& p, BYTE* const pData, const int len) override;
	[[nodiscard]] REFERENCE_TIME GetRefTime(const __int64 granule_position) const override;

public:
	COggDiracOutputPin(BYTE* const p, const int nCount, const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);

	[[nodiscard]] HRESULT UnpackInitPage(OggPage& page);
	[[nodiscard]] constexpr bool IsInitialized() const noexcept {
		return m_IsInitialized;
	}
	[[nodiscard]] HRESULT InitDirac(BYTE* const p, const int nCount);
};

class COggOpusOutputPin : public COggSplitterOutputPin
{
	int  m_SampleRate;
	WORD m_Preskip;

	HRESULT UnpackPacket(std::unique_ptr<CPacket>& p, BYTE* const pData, const int len) override;
	[[nodiscard]] REFERENCE_TIME GetRefTime(const __int64 granule_position) const override;

public:
	COggOpusOutputPin(BYTE* const h, const int nCount, const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
};

class COggSpeexOutputPin : public COggSplitterOutputPin
{
	int m_SampleRate;

	HRESULT UnpackPacket(std::unique_ptr<CPacket>& p, BYTE* const pData, const int len) override;
	[[nodiscard]] REFERENCE_TIME GetRefTime(const __int64 granule_position) const override;

public:
	COggSpeexOutputPin(BYTE* const h, const int nCount, const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
};

class COggVP8OutputPin : public COggSplitterOutputPin
{
	REFERENCE_TIME m_rtAvgTimePerFrame;

	HRESULT UnpackPacket(std::unique_ptr<CPacket>& p, BYTE* const pData, const int len) override;
	[[nodiscard]] REFERENCE_TIME GetRefTime(const __int64 granule_position) const override;

public:
	COggVP8OutputPin(BYTE* const h, const int nCount, const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
};

class __declspec(uuid("9FF48807-E133-40AA-826F-9B2959E5232D"))
	COggSplitterFilter : public CBaseSplitterFilter
{
protected:
	std::unique_ptr<COggFile> m_pFile;
	[[nodiscard]] HRESULT CreateOutputs(IAsyncReader* const pAsyncReader);

	[[nodiscard]] bool DemuxInit();
	void DemuxSeek(const REFERENCE_TIME rt);
	[[nodiscard]] bool DemuxLoop();

	DWORD m_bitstream_serial_number_start{ 0U };
	DWORD m_bitstream_serial_number_Video{ static_cast<DWORD>(DWORD_MAX) };

public:
	REFERENCE_TIME m_rtOggOffset{ 0 };

	COggSplitterFilter(const LPUNKNOWN pUnk, HRESULT* const phr);
	virtual ~COggSplitterFilter();

	// CBaseFilter

	STDMETHODIMP_(HRESULT) QueryFilterInfo(FILTER_INFO* const pInfo);
};

class __declspec(uuid("6D3688CE-3E9D-42F4-92CA-8A11119D25CD"))
	COggSourceFilter : public COggSplitterFilter
{
public:
	COggSourceFilter(const LPUNKNOWN pUnk, HRESULT* const phr);
};
