/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2024 see Authors.txt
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

#include <qnetwork.h>
#include <IKeyFrameInfo.h>
#include <IBufferInfo.h>
#include <IBitRateInfo.h>
#include "filters/filters/FilterInterfacesImpl.h"
#include "BaseSplitterFileEx.h"
#include "BaseSplitterInputPin.h"
#include "BaseSplitterOutputPin.h"
#include "AsyncReader.h"
#include "DSUtil/DSMPropertyBag.h"
#include "DSUtil/FontInstaller.h"
#include "DSUtil/MediaDescription.h"

#define PACKET_PTS_DISCONTINUITY 0x0001

#define SOURCE_SUPPORT_URL       0x0002

class CBaseSplitterFilter
	: public CBaseFilter
	, public CCritSec
	, public IDSMPropertyBagImpl
	, public IDSMResourceBagImpl
	, public IDSMChapterBagImpl
	, protected CAMThread
	, public IFileSourceFilter
	, public IMediaSeeking
	, public IAMOpenProgress
	, public IAMMediaContent
	, public IAMExtendedSeeking
	, public IKeyFrameInfo
	, public IBufferInfo
	, public CExFilterConfigImpl
{
	CCritSec m_csPinMap;
	std::map<DWORD, CBaseSplitterOutputPin*> m_pPinMap;

	CCritSec m_csmtnew;
	std::map<DWORD, CMediaType> m_mtnew;

	std::list<std::unique_ptr<CBaseSplitterOutputPin>> m_pRetiredOutputs;

protected:
	CHdmvClipInfo::CPlaylist m_Items;
	CStringW m_fn;

	std::unique_ptr<CBaseSplitterInputPin> m_pInput;
	std::list<std::unique_ptr<CBaseSplitterOutputPin>> m_pOutputs;

	[[nodiscard]] CBaseSplitterOutputPin* GetOutputPin(const DWORD TrackNum);
	[[nodiscard]] DWORD GetOutputTrackNum(CBaseSplitterOutputPin* const pPin);
	HRESULT AddOutputPin(const DWORD TrackNum, std::unique_ptr<CBaseSplitterOutputPin>& pPin);
	HRESULT RenameOutputPin(const DWORD TrackNumSrc, const DWORD TrackNumDst, const std::vector<CMediaType> mts, const BOOL bNeedReconnect = FALSE);
	[[nodiscard]] virtual HRESULT DeleteOutputs();
	virtual HRESULT CreateOutputs(IAsyncReader* const pAsyncReader) PURE; // override this ...
	[[nodiscard]] virtual LPCWSTR GetPartFilename(IAsyncReader* const pAsyncReader) const;

	LONGLONG m_nOpenProgress{ 100 };
	bool m_fAbort{ false };

	REFERENCE_TIME m_rtDuration{ 0 }; // derived filter should set this at the end of CreateOutputs
	REFERENCE_TIME m_rtStart{ 0 };
	REFERENCE_TIME m_rtStop{ 0 };
	REFERENCE_TIME m_rtCurrent{ 0 };
	REFERENCE_TIME m_rtNewStart{ 0 };
	REFERENCE_TIME m_rtNewStop{ 0 };
	double m_dRate{ 1.0 };

	std::list<DWORD> m_bDiscontinuitySent;
	std::list<CBaseSplitterOutputPin*> m_pActivePins;

	CAMEvent m_eEndFlush;
	bool m_fFlushing{ false };

	void DeliverBeginFlush();
	void DeliverEndFlush();
	HRESULT DeliverPacket(std::unique_ptr<CPacket> p);

	int m_priority{ static_cast<int>(THREAD_PRIORITY_NORMAL) };

	CFontInstaller m_fontinst;

	DWORD m_nFlag{ 0U };

	int m_iQueueDuration{ static_cast<int>(QUEUE_DURATION_DEF) }; //  100..15000 ms
	//int m_iNetworkTimeout = NETWORK_TIMEOUT_DEF; // 2000..20000 ms

	REFERENCE_TIME m_rtOffset{ INVALID_TIME };

protected:
	enum {CMD_EXIT, CMD_SEEK};
	[[nodiscard]] DWORD ThreadProc();

	// ... and also override all these too
	virtual bool DemuxInit() PURE;
	virtual void DemuxSeek(const REFERENCE_TIME rt) PURE;
	virtual bool DemuxLoop() PURE;
	[[nodiscard]] virtual bool BuildPlaylist([[maybe_unused]] const LPCWSTR pszFileName, [[maybe_unused]] CHdmvClipInfo::CPlaylist& Items, [[maybe_unused]] const BOOL bReadMVCExtension = TRUE) { return false; };
	[[nodiscard]] virtual bool BuildChapters([[maybe_unused]] const LPCWSTR pszFileName, [[maybe_unused]] CHdmvClipInfo::CPlaylist& PlaylistItems, [[maybe_unused]] CHdmvClipInfo::CPlaylistChapter& Items) { return false; };

public:
	CBaseSplitterFilter(const LPCWSTR pName, const LPUNKNOWN pUnk, HRESULT* const phr, const CLSID& clsid);
	virtual ~CBaseSplitterFilter();

	[[nodiscard]] bool IsSomePinDrying() const;

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] HRESULT BreakConnect(const PIN_DIRECTION dir, CBasePin* const pPin);
	[[nodiscard]] HRESULT CompleteConnect(const PIN_DIRECTION dir, CBasePin* const pPin);

	[[nodiscard]] int GetPinCount();
	[[nodiscard]] CBasePin* GetPin(const int n);

	[[nodiscard]] STDMETHODIMP Stop();
	[[nodiscard]] STDMETHODIMP Pause();
	[[nodiscard]] STDMETHODIMP Run(const REFERENCE_TIME tStart);

	// IFileSourceFilter

	[[nodiscard]] STDMETHODIMP Load(const LPCOLESTR pszFileName, const AM_MEDIA_TYPE* const pmt);
	[[nodiscard]] STDMETHODIMP GetCurFile(LPOLESTR* const ppszFileName, AM_MEDIA_TYPE* const pmt);

	// IMediaSeeking

	[[nodiscard]] STDMETHODIMP GetCapabilities(DWORD* const pCapabilities);
	[[nodiscard]] STDMETHODIMP CheckCapabilities(DWORD* const pCapabilities);
	[[nodiscard]] STDMETHODIMP IsFormatSupported(const GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP QueryPreferredFormat(GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP GetTimeFormat(GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP IsUsingTimeFormat(const GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP SetTimeFormat(const GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP GetDuration(LONGLONG* const pDuration);
	[[nodiscard]] STDMETHODIMP GetStopPosition(LONGLONG* const pStop);
	[[nodiscard]] STDMETHODIMP GetCurrentPosition(LONGLONG* const pCurrent);
	[[nodiscard]] STDMETHODIMP ConvertTimeFormat(LONGLONG* const pTarget, const GUID* const pTargetFormat, const LONGLONG Source, const GUID* const pSourceFormat);
	[[nodiscard]] STDMETHODIMP SetPositions(LONGLONG* const pCurrent, const DWORD dwCurrentFlags, LONGLONG* const pStop, const DWORD dwStopFlags);
	[[nodiscard]] STDMETHODIMP GetPositions(LONGLONG* const pCurrent, LONGLONG* const pStop);
	[[nodiscard]] STDMETHODIMP GetAvailable(LONGLONG* const pEarliest, LONGLONG* const pLatest);
	[[nodiscard]] STDMETHODIMP SetRate(const double dRate);
	[[nodiscard]] STDMETHODIMP GetRate(double* const pdRate);
	[[nodiscard]] STDMETHODIMP GetPreroll(LONGLONG* const pllPreroll);

protected:
	friend class CBaseSplitterOutputPin;
	[[nodiscard]] virtual HRESULT SetPositionsInternal(void* const id, LONGLONG* const pCurrent, const DWORD dwCurrentFlags, LONGLONG* const pStop, const DWORD dwStopFlags);

private:
	REFERENCE_TIME m_rtLastStart{ INVALID_TIME };
	REFERENCE_TIME m_rtLastStop{ INVALID_TIME };
	std::list<void*> m_LastSeekers;

public:
	// IAMOpenProgress

	[[nodiscard]] STDMETHODIMP QueryProgress(LONGLONG* const pllTotal, LONGLONG* const pllCurrent);
	[[nodiscard]] STDMETHODIMP AbortOperation();

	// IDispatch

	[[nodiscard]] STDMETHODIMP GetTypeInfoCount([[maybe_unused]] UINT* const pctinfo) {return E_NOTIMPL;}
	[[nodiscard]] STDMETHODIMP GetTypeInfo([[maybe_unused]] const UINT itinfo, [[maybe_unused]] const LCID lcid, [[maybe_unused]] ITypeInfo** const pptinfo) {return E_NOTIMPL;}
	[[nodiscard]] STDMETHODIMP GetIDsOfNames([[maybe_unused]] REFIID riid, [[maybe_unused]] OLECHAR** const rgszNames, [[maybe_unused]] const UINT cNames, [[maybe_unused]] const LCID lcid, [[maybe_unused]] DISPID* const rgdispid) {return E_NOTIMPL;}
	[[nodiscard]] STDMETHODIMP Invoke([[maybe_unused]] const DISPID dispidMember, [[maybe_unused]] REFIID riid, [[maybe_unused]] const LCID lcid, [[maybe_unused]] const WORD wFlags, [[maybe_unused]] DISPPARAMS* const pdispparams, [[maybe_unused]] VARIANT* const pvarResult, [[maybe_unused]] EXCEPINFO* const pexcepinfo, [[maybe_unused]] UINT* const puArgErr) {return E_NOTIMPL;}

	// IAMMediaContent

	[[nodiscard]] STDMETHODIMP get_AuthorName(BSTR* const pbstrAuthorName);
	[[nodiscard]] STDMETHODIMP get_Title(BSTR* const pbstrTitle);
	[[nodiscard]] STDMETHODIMP get_Rating(BSTR* const pbstrRating);
	[[nodiscard]] STDMETHODIMP get_Description(BSTR* const pbstrDescription);
	[[nodiscard]] STDMETHODIMP get_Copyright(BSTR* const pbstrCopyright);
	[[nodiscard]] STDMETHODIMP get_BaseURL([[maybe_unused]] BSTR* const pbstrBaseURL) {return E_NOTIMPL;}
	[[nodiscard]] STDMETHODIMP get_LogoURL([[maybe_unused]] BSTR* const pbstrLogoURL) {return E_NOTIMPL;}
	[[nodiscard]] STDMETHODIMP get_LogoIconURL([[maybe_unused]] BSTR* const pbstrLogoURL) {return E_NOTIMPL;}
	[[nodiscard]] STDMETHODIMP get_WatermarkURL([[maybe_unused]] BSTR* const pbstrWatermarkURL) {return E_NOTIMPL;}
	[[nodiscard]] STDMETHODIMP get_MoreInfoURL([[maybe_unused]] BSTR* const pbstrMoreInfoURL) {return E_NOTIMPL;}
	[[nodiscard]] STDMETHODIMP get_MoreInfoBannerImage([[maybe_unused]] BSTR* const pbstrMoreInfoBannerImage) {return E_NOTIMPL;}
	[[nodiscard]] STDMETHODIMP get_MoreInfoBannerURL([[maybe_unused]] BSTR* const pbstrMoreInfoBannerURL) {return E_NOTIMPL;}
	[[nodiscard]] STDMETHODIMP get_MoreInfoText([[maybe_unused]] BSTR* const pbstrMoreInfoText) {return E_NOTIMPL;}

	// IAMExtendedSeeking

	[[nodiscard]] STDMETHODIMP get_ExSeekCapabilities(long* const pExCapabilities);
	[[nodiscard]] STDMETHODIMP get_MarkerCount(long* const pMarkerCount);
	[[nodiscard]] STDMETHODIMP get_CurrentMarker(long* const pCurrentMarker);
	[[nodiscard]] STDMETHODIMP GetMarkerTime(const long MarkerNum, double* const pMarkerTime);
	[[nodiscard]] STDMETHODIMP GetMarkerName(const long MarkerNum, BSTR* const pbstrMarkerName);
	[[nodiscard]] STDMETHODIMP put_PlaybackSpeed([[maybe_unused]] const double Speed) {return E_NOTIMPL;}
	[[nodiscard]] STDMETHODIMP get_PlaybackSpeed([[maybe_unused]] double* const pSpeed) {return E_NOTIMPL;}

	// IKeyFrameInfo

	STDMETHODIMP_(HRESULT) GetKeyFrameCount(UINT& nKFs);
	STDMETHODIMP_(HRESULT) GetKeyFrames(const GUID* const pFormat, REFERENCE_TIME* const pKFs, UINT& nKFs);

	// IBufferInfo

	STDMETHODIMP_(int) GetCount();
	[[nodiscard]] STDMETHODIMP GetStatus(const int i, int& samples, int& size);
	STDMETHODIMP_(DWORD) GetPriority();

	// IExFilterConfig

	[[nodiscard]] STDMETHODIMP Flt_GetInt(const LPCSTR field, int* const value)override;
	[[nodiscard]] STDMETHODIMP Flt_GetInt64(const LPCSTR field, __int64 * const value)override;
	[[nodiscard]] STDMETHODIMP Flt_SetInt(const LPCSTR field, const int value)override;

public:
	CComQIPtr<ISyncReader> m_pSyncReader;

	[[nodiscard]] constexpr DWORD GetFlag() const noexcept { return m_nFlag; }

protected:
	void SortOutputPin();
};
