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

#pragma once

#include "MatroskaFile.h"
#include "MatroskaSplitterSettingsWnd.h"
#include "../BaseSplitter/BaseSplitter.h"
#include "../BaseSplitter/TrackInfoImpl.h"
#include <basestruct.h>
#include <IMediaSideData.h>
#include <ITrackInfo.h>
#include "filters/filters/FilterInterfacesImpl.h"

#define MatroskaSplitterName L"MPC Matroska Splitter"
#define MatroskaSourceName   L"MPC Matroska Source"

class CMatroskaSplitterOutputPin
	: public CBaseSplitterOutputPin
	, public CSubtitleStatus
{

public:
	CMatroskaSplitterOutputPin(std::vector<CMediaType>& mts, LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
	virtual ~CMatroskaSplitterOutputPin();

	[[nodiscard]] HRESULT DeliverNewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);
	HRESULT QueuePacket(std::unique_ptr<CPacket> p);
};

class __declspec(uuid("149D2E01-C32E-4939-80F6-C07B81015A7A"))
	CMatroskaSplitterFilter
	: public CBaseSplitterFilter
	, public CTrackInfoImpl
	, public CExFilterInfoImpl
	, public IMatroskaSplitterFilter
	, public ISpecifyPropertyPages2
{
	class CMatroskaPacket : public CPacket
	{
	public:
		std::unique_ptr<MatroskaReader::BlockGroup> bg;
	};

	void SetupChapters(const LPCSTR lng, MatroskaReader::ChapterAtom* const parent, const int level = 0);
	void InstallFonts();
	void SendVorbisHeaderSample();

	std::unique_ptr<MatroskaReader::CMatroskaNode> m_pSegment;
	std::unique_ptr<MatroskaReader::CMatroskaNode> m_pCluster;
	std::unique_ptr<MatroskaReader::CMatroskaNode> m_pBlock;

	REFERENCE_TIME m_Cluster_seek_rt;
	UINT64 m_Cluster_seek_pos;
	BOOL m_bSupportSubtitlesCueDuration;
	std::vector<UINT64> m_subtitlesTrackNumbers;

	MediaSideDataHDR* m_MasterDataHDR;
	MediaSideDataHDRContentLightLevel* m_HDRContentLightLevel;
	ColorSpace* m_ColorSpace;

	int m_profile;
	int m_pix_fmt;
	int m_bits;
	int m_interlaced;
	int m_dtsonly{ 0 }; // 0 - no, 1 - yes

	bool m_bHasVideo{ false };
	std::vector<SyncPoint> m_sps;

	std::map<DWORD, REFERENCE_TIME> m_lastDuration;
	std::map<DWORD, std::deque<std::unique_ptr<CMatroskaPacket>>> m_packets;

	CCritSec m_csPackets;

	CCritSec m_csProps;
	bool m_bLoadEmbeddedFonts, m_bCalcDuration, m_bReindex;

	std::unique_ptr<MatroskaReader::CMatroskaFile> m_pFile;

	bool ReadFirtsBlock(std::vector<byte>& pData, MatroskaReader::TrackEntry* const pTE);
	[[nodiscard]] HRESULT CreateOutputs(IAsyncReader* const pAsyncReader);

	std::map<DWORD, MatroskaReader::TrackEntry*> m_pTrackEntryMap;
	std::vector<MatroskaReader::TrackEntry* > m_pOrderedTrackArray;
	[[nodiscard]] MatroskaReader::TrackEntry* GetTrackEntryAt(const UINT aTrackIdx) const;

	[[nodiscard]] bool DemuxInit();
	void DemuxSeek(const REFERENCE_TIME rt);
	[[nodiscard]] bool DemuxLoop();

	HRESULT DeliverMatroskaPacket(MatroskaReader::TrackEntry* const pTE, std::unique_ptr<CMatroskaPacket> p);
	HRESULT DeliverMatroskaPacket(std::unique_ptr<CMatroskaPacket> p, const REFERENCE_TIME rtBlockDuration = 0);

public:
	CMatroskaSplitterFilter(const LPUNKNOWN pUnk, HRESULT* const phr);
	virtual ~CMatroskaSplitterFilter();

	bool m_hasHdmvDvbSubPin;
	[[nodiscard]] bool IsHdmvDvbSubPinDrying() const;

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// CBaseFilter

	[[nodiscard]] STDMETHODIMP QueryFilterInfo(FILTER_INFO* const pInfo);

	// IKeyFrameInfo

	[[nodiscard]] STDMETHODIMP GetKeyFrameCount(UINT& nKFs);
	[[nodiscard]] STDMETHODIMP GetKeyFrames(const GUID* const pFormat, REFERENCE_TIME* const pKFs, UINT& nKFs);

	// ITrackInfo

	STDMETHODIMP_(UINT) GetTrackCount();
	STDMETHODIMP_(BOOL) GetTrackInfo(const UINT aTrackIdx, struct TrackElement* const pStructureToFill);
	STDMETHODIMP_(BOOL) GetTrackExtendedInfo(const UINT aTrackIdx, void* const pStructureToFill);
	STDMETHODIMP_(BSTR) GetTrackName(const UINT aTrackIdx);
	STDMETHODIMP_(BSTR) GetTrackCodecID(const UINT aTrackIdx);
	STDMETHODIMP_(BSTR) GetTrackCodecName(const UINT aTrackIdx);
	STDMETHODIMP_(BSTR) GetTrackCodecInfoURL(const UINT aTrackIdx);
	STDMETHODIMP_(BSTR) GetTrackCodecDownloadURL(const UINT aTrackIdx);

	// ISpecifyPropertyPages2

	[[nodiscard]] STDMETHODIMP GetPages(CAUUID* const pPages);
	[[nodiscard]] STDMETHODIMP CreatePage(const GUID& guid, IPropertyPage** const ppPage);

	// IMatroskaSplitterFilter

	[[nodiscard]] STDMETHODIMP Apply();
	[[nodiscard]] STDMETHODIMP SetLoadEmbeddedFonts(const BOOL nValue);
	STDMETHODIMP_(BOOL) GetLoadEmbeddedFonts();
	[[nodiscard]] STDMETHODIMP SetCalcDuration(const BOOL nValue);
	STDMETHODIMP_(BOOL) GetCalcDuration();
	[[nodiscard]] STDMETHODIMP SetReindex(const BOOL nValue);
	STDMETHODIMP_(BOOL) GetReindex();

	// IExFilterInfo
	[[nodiscard]] STDMETHODIMP GetPropertyInt(const LPCSTR field, int * const value)override;
	[[nodiscard]] STDMETHODIMP GetPropertyBin(const LPCSTR field, LPVOID * const value, unsigned * const size)override;
};

class __declspec(uuid("0A68C3B5-9164-4a54-AFAF-995B2FF0E0D4"))
	CMatroskaSourceFilter : public CMatroskaSplitterFilter
{
public:
	CMatroskaSourceFilter(const LPUNKNOWN pUnk, HRESULT* const phr);
};
