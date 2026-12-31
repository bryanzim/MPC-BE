/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2023 see Authors.txt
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

#include "../BaseSplitter/BaseSplitter.h"
#include "../BaseSplitter/BaseSplitterParserOutputPin.h"
#include "MpegSplitterFile.h"
#include "MpegSplitterSettingsWnd.h"
#include "DSUtil/AudioParser.h"
#include <ITrackInfo.h>
#include <deque>

#define MpegSplitterName L"MPC MPEG Splitter"
#define MpegSourceName   L"MPC MPEG Source"

class __declspec(uuid("DC257063-045F-4BE2-BD5B-E12279C464F0"))
	CMpegSplitterFilter
	: public CBaseSplitterFilter
	, public IAMStreamSelect
	, public ISpecifyPropertyPages2
	, public IMpegSplitterFilter
	, public CExFilterInfoImpl
{
	REFERENCE_TIME	m_rtStartOffset;
	REFERENCE_TIME	m_rtSeekOffset;
	bool			m_pPipoBimbo;
	CHdmvClipInfo	m_ClipInfo;

	std::unique_ptr<CMpegSplitterFile> m_pFile;
	CComQIPtr<ITrackInfo> m_pTI;

	REFERENCE_TIME m_rtPlaylistDuration;
	REFERENCE_TIME m_rtMin, m_rtMax;

	REFERENCE_TIME m_rtGlobalPCRTimeStamp;

	__int64 m_length;

	BYTE m_MVC_Base_View_R_flag{ 0U };

	std::map<DWORD, std::unique_ptr<CPacket>> pPackets;

	bool m_bIsBD;
	WORD m_tlxCurrentPage{ 0U };

#ifdef REGISTER_FILTER
	CString m_AudioLanguageOrder, m_SubtitlesLanguageOrder;
#endif
	bool m_ForcedSub, m_SubEmptyPin, m_bSupportMVCExtension;
	int m_AC3CoreOnly;
	CCritSec m_csProps;

	std::deque<std::unique_ptr<CPacket>> m_MVCExtensionQueue;
	std::deque<std::unique_ptr<CPacket>> m_MVCBaseQueue;
	BOOL  m_bUseMVCExtension{ static_cast<BOOL>(FALSE) };
	DWORD m_dwMasterH264TrackNumber{ static_cast<DWORD>(DWORD_MAX) };
	DWORD m_dwMVCExtensionTrackNumber{ static_cast<DWORD>(DWORD_MAX) };

	BOOL  m_bHandleDVStream{ static_cast<BOOL>(FALSE) };
	DWORD m_dwMasterDVTrackNumber{ static_cast<DWORD>(DWORD_MAX) };
	DWORD m_dwSecondaryDVTrackNumber{ static_cast<DWORD>(DWORD_MAX) };
	std::unique_ptr<CPacket> m_MasterDVStreamPacket;

	std::vector<SyncPoint> m_sps;

	[[nodiscard]] HRESULT CreateOutputs(IAsyncReader* const pAsyncReader);
	void ReadClipInfo(const LPCOLESTR pszFileName);

	[[nodiscard]] STDMETHODIMP GetDuration(LONGLONG* const pDuration);

	[[nodiscard]] bool DemuxInit();
	void DemuxSeek(const REFERENCE_TIME rt);
	[[nodiscard]] bool DemuxLoop();
	[[nodiscard]] bool BuildPlaylist(const LPCWSTR pszFileName, CHdmvClipInfo::CPlaylist& files, const BOOL bReadMVCExtension = TRUE);
	[[nodiscard]] bool BuildChapters(const LPCWSTR pszFileName, CHdmvClipInfo::CPlaylist& PlaylistItems, CHdmvClipInfo::CPlaylistChapter& Items);

	HRESULT DeliverPacket(std::unique_ptr<CPacket> p);

	template<typename T>
	[[nodiscard]] HRESULT HandleMPEGPacket(const DWORD TrackNumber, const __int64 nBytes, const T& h, const REFERENCE_TIME rtStartOffset, const BOOL bStreamUsePTS, const UINT32 Flag = 0U);
	[[nodiscard]] HRESULT DemuxNextPacket(const REFERENCE_TIME rtStartOffset);

	void HandleStream(CMpegSplitterFile::stream& s, const CString fName, const DWORD dwPictAspectRatioX, const DWORD dwPictAspectRatioY, CStringA& palette);

	[[nodiscard]] CString FormatStreamName(const CMpegSplitterFile::stream& s, const CMpegSplitterFile::stream_type type);

	[[nodiscard]] __int64 SeekBD(const REFERENCE_TIME rt);

public:
	CMpegSplitterFilter(const LPUNKNOWN pUnk, HRESULT* const phr, const CLSID& clsid = __uuidof(CMpegSplitterFilter));
	void SetPipo(const bool bPipo) {
		m_pPipoBimbo = bPipo;
	};

	void GetMediaTypes(const CMpegSplitterFile::stream_type sType, std::vector<CMediaType>& mts) const;

	bool m_hasHdmvDvbSubPin;
	[[nodiscard]] bool IsHdmvDvbSubPinDrying() const;

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);
	[[nodiscard]] STDMETHODIMP GetClassID(CLSID* const pClsID);
	[[nodiscard]] STDMETHODIMP Load(const LPCOLESTR pszFileName, const AM_MEDIA_TYPE* const pmt);

	// CBaseFilter

	[[nodiscard]] STDMETHODIMP QueryFilterInfo(FILTER_INFO* const pInfo);

	// IAMStreamSelect

	[[nodiscard]] STDMETHODIMP Count(DWORD* const pcStreams);
	[[nodiscard]] STDMETHODIMP Enable(long lIndex, const DWORD dwFlags);
	[[nodiscard]] STDMETHODIMP Info(long lIndex, AM_MEDIA_TYPE** const ppmt, DWORD* const pdwFlags, LCID* const plcid, DWORD* const pdwGroup, WCHAR** const ppszName, IUnknown** const ppObject, IUnknown** const ppUnk);

	// ISpecifyPropertyPages2

	[[nodiscard]] STDMETHODIMP GetPages(CAUUID* const pPages);
	[[nodiscard]] STDMETHODIMP CreatePage(const GUID& guid, IPropertyPage** const ppPage);

	// IMpegSplitterFilter
	[[nodiscard]] STDMETHODIMP Apply();

#ifdef REGISTER_FILTER
	[[nodiscard]] STDMETHODIMP SetAudioLanguageOrder(WCHAR * const nValue);
	STDMETHODIMP_(WCHAR *) GetAudioLanguageOrder();

	[[nodiscard]] STDMETHODIMP SetSubtitlesLanguageOrder(WCHAR * const nValue);
	STDMETHODIMP_(WCHAR *) GetSubtitlesLanguageOrder();
#endif

	[[nodiscard]] STDMETHODIMP SetForcedSub(const BOOL nValue);
	STDMETHODIMP_(BOOL) GetForcedSub();

	[[nodiscard]] STDMETHODIMP SetTrueHD(const int nValue);
	STDMETHODIMP_(int) GetTrueHD();

	[[nodiscard]] STDMETHODIMP SetSubEmptyPin(const BOOL nValue);
	STDMETHODIMP_(BOOL) GetSubEmptyPin();

	[[nodiscard]] STDMETHODIMP SetSupportMVCExtension(const BOOL nValue);
	STDMETHODIMP_(BOOL) GetSupportMVCExtension();

	// IKeyFrameInfo
	STDMETHODIMP_(HRESULT) GetKeyFrameCount(UINT& nKFs);
	STDMETHODIMP_(HRESULT) GetKeyFrames(const GUID* const pFormat, REFERENCE_TIME* const pKFs, UINT& nKFs);

	// IExFilterInfo
	[[nodiscard]] STDMETHODIMP GetPropertyInt(const LPCSTR field, int * const value)override;
};

class __declspec(uuid("1365BE7A-C86A-473C-9A41-C0A6E82C9FA3"))
	CMpegSourceFilter : public CMpegSplitterFilter
{
public:
	CMpegSourceFilter(const LPUNKNOWN pUnk, HRESULT* const phr, const CLSID& clsid = __uuidof(CMpegSourceFilter));
};

class CMpegSplitterOutputPin
	: public CBaseSplitterParserOutputPin
	, public CSubtitleStatus
{
	CMpegSplitterFile::stream_type m_type;
public:
	CMpegSplitterOutputPin(std::vector<CMediaType>& mts, const CMpegSplitterFile::stream_type type, const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);

	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);
	[[nodiscard]] HRESULT DeliverNewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);
	HRESULT QueuePacket(std::unique_ptr<CPacket> p);

	[[nodiscard]] STDMETHODIMP Connect(IPin* const pReceivePin, const AM_MEDIA_TYPE* const pmt);
};
