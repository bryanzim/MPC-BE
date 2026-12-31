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

#include "stdafx.h"
#include <cstring>
#include <cstdint>
#include <cstddef>

#include <moreuuids.h>
#include "DSUtil/std_helper.h"
#include "Version.h"
#include "BaseSplitter.h"

//
// CBaseSplitterFilter
//

CBaseSplitterFilter::CBaseSplitterFilter(const LPCWSTR pName, const LPUNKNOWN pUnk, HRESULT* const phr, const CLSID& clsid)
	: CBaseFilter{pName, pUnk, this, clsid}
{
	if (phr) {
		*phr = S_OK;
	}

	m_pInput.reset(DNew CBaseSplitterInputPin(L"CBaseSplitterInputPin", this, this, phr));
}

CBaseSplitterFilter::~CBaseSplitterFilter()
{
	CAutoLock cAutoLock(this);

	CAMThread::CallWorker(CMD_EXIT);
	CAMThread::Close();
}

[[nodiscard]] bool CBaseSplitterFilter::IsSomePinDrying() const {
	for (const auto pPin: m_pActivePins) {
		if ((!pPin->IsDiscontinuous()) && (pPin->QueueCount() == 0)) {
			return true;
		}
	}

	return false;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	CheckPointer(ppv, E_POINTER);

	*ppv = nullptr;

	if (m_pInput && (riid == __uuidof(IFileSourceFilter))) {
		return E_NOINTERFACE;
	}

	return
		QI(IFileSourceFilter)
		QI(IMediaSeeking)
		QI(IAMOpenProgress)
		QI2(IAMMediaContent)
		QI2(IAMExtendedSeeking)
		QI(IKeyFrameInfo)
		QI(IBufferInfo)
		QI(IExFilterConfig)
		QI(IPropertyBag)
		QI(IPropertyBag2)
		QI(IDSMPropertyBag)
		QI(IDSMResourceBag)
		QI(IDSMChapterBag)
		__super::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] CBaseSplitterOutputPin* CBaseSplitterFilter::GetOutputPin(const DWORD TrackNum) {
	CAutoLock cAutoLock(&m_csPinMap);

	const auto it{ m_pPinMap.find(TrackNum) };
	if (it != m_pPinMap.end()) {
		return (*it).second;
	}

	return nullptr;
}

[[nodiscard]] DWORD CBaseSplitterFilter::GetOutputTrackNum(CBaseSplitterOutputPin* const pPin) {
	CAutoLock cAutoLock(&m_csPinMap);

	for (const auto& [TrackNum, pPinTmp] : m_pPinMap) {
		if (pPinTmp == pPin) {
			return TrackNum;
		}
	}

	return static_cast<DWORD>(-1);
}

HRESULT CBaseSplitterFilter::RenameOutputPin(const DWORD TrackNumSrc, const DWORD TrackNumDst, const std::vector<CMediaType> mts, const BOOL bNeedReconnect /*= FALSE*/)
{
	CAutoLock cAutoLock(&m_csPinMap);

	const auto it{ m_pPinMap.find(TrackNumSrc) };
	if (it != m_pPinMap.end()) {
		CBaseSplitterOutputPin* const pPin{ (*it).second };
		AM_MEDIA_TYPE* pmt{ nullptr };
		HRESULT hr{ static_cast<HRESULT>(S_OK) };
		std::vector<CMediaType> mediaTypes{ mts };

		if (CComQIPtr<IPin> pPinTo{ pPin->GetConnected() }) {
			for (std::size_t i{ 0U }; i < mediaTypes.size(); ++i) {
				if (S_OK == pPinTo->QueryAccept(&mediaTypes[i])) {
					pmt = &mediaTypes[i];
					break;
				}
			}

			if (!pmt) {
				pmt = &mediaTypes[0];
			}

			if (bNeedReconnect) {
				hr = ReconnectPin(pPinTo, pmt);
			}
		}

		m_pPinMap.erase(it);
		m_pPinMap[TrackNumDst] = pPin;

		if (pmt) {
			CAutoLock cAutoLock(&m_csmtnew);
			m_mtnew[TrackNumDst] = *pmt;
		}

		return hr;
	}

	return E_FAIL;
}

HRESULT CBaseSplitterFilter::AddOutputPin(const DWORD TrackNum, std::unique_ptr<CBaseSplitterOutputPin>& pPin)
{
	CAutoLock cAutoLock(&m_csPinMap);

	if (!pPin) {
		return E_INVALIDARG;
	}
	m_pPinMap[TrackNum] = pPin.get();
	m_pOutputs.emplace_back(std::move(pPin));
	return S_OK;
}

[[nodiscard]] HRESULT CBaseSplitterFilter::DeleteOutputs() {
	m_rtDuration = 0;

	m_pRetiredOutputs.clear();

	CAutoLock cAutoLockF(this);
	if (m_State != State_Stopped) {
		return VFW_E_NOT_STOPPED;
	}

	while (m_pOutputs.size()) {
		std::unique_ptr<CBaseSplitterOutputPin> pPin{ std::move(m_pOutputs.front()) };
		m_pOutputs.pop_front();

		if (IPin* pPinTo{ pPin->GetConnected() }) {
			pPinTo->Disconnect();
		}
		pPin->Disconnect();
		// we can't just let it be deleted now, something might have AddRefed on it (graphedit...)
		m_pRetiredOutputs.emplace_back(std::move(pPin));
	}

	CAutoLock cAutoLockPM(&m_csPinMap);
	m_pPinMap.clear();

	CAutoLock cAutoLockMT(&m_csmtnew);
	m_mtnew.clear();

	DelAllProperties();
	ResRemoveAll();
	ChapRemoveAll();

	m_fontinst.UninstallFonts();

	m_pSyncReader.Release();

	return S_OK;
}

void CBaseSplitterFilter::DeliverBeginFlush() {
	m_fFlushing = true;
	for (auto& pPin : m_pOutputs) {
		pPin->DeliverBeginFlush();
	}
}

void CBaseSplitterFilter::DeliverEndFlush() {
	for (auto& pPin : m_pOutputs) {
		pPin->DeliverEndFlush();
	}
	m_fFlushing = false;
	m_eEndFlush.Set();
}

[[nodiscard]] DWORD CBaseSplitterFilter::ThreadProc() {
	if (m_pSyncReader) {
		m_pSyncReader->SetBreakEvent(GetRequestHandle());
	}

	if (!DemuxInit()) {
		for (;;) {
			const DWORD cmd{ static_cast<DWORD>(GetRequest()) };
			if (cmd == CMD_EXIT) {
				CAMThread::m_hThread = nullptr;
			}
			Reply(S_OK);
			if (cmd == CMD_EXIT) {
				return 0;
			}
		}
	}

	m_eEndFlush.Set();
	m_fFlushing = false;

	for (DWORD cmd{ static_cast<DWORD>(-1) }; ; cmd = GetRequest()) {
		if (cmd == CMD_EXIT) {
			m_hThread = nullptr;
			Reply(S_OK);
			return 0;
		}

		::SetThreadPriority(m_hThread, m_priority);

		m_rtStart = m_rtNewStart;
		m_rtStop = m_rtNewStop;

		DemuxSeek(m_rtStart);

		if (cmd != static_cast<DWORD>(-1)) {
			Reply(S_OK);
		}

		m_eEndFlush.Wait();

		m_pActivePins.clear();

		for(auto& pPin : m_pOutputs) {
			if (m_fFlushing) {
				break;
			}
			if ((pPin->IsConnected()) && (pPin->IsActive())) {
				m_pActivePins.push_back(pPin.get());
				pPin->DeliverNewSegment(m_rtStart, m_rtStop, m_dRate);
			}
		}

		m_rtOffset = INVALID_TIME;

		do {
			m_bDiscontinuitySent.clear();
		} while (!DemuxLoop());

		for (const auto pPin : m_pActivePins) {
			if (CheckRequest(&cmd)) {
				break;
			}
			pPin->QueueEndOfStream();
		}
	}

	ASSERT(0); // we should only exit via CMD_EXIT

	m_hThread = nullptr;
	return 0;
}

HRESULT CBaseSplitterFilter::DeliverPacket(std::unique_ptr<CPacket> p)
{
	HRESULT hr{ static_cast<HRESULT>(S_FALSE) };

	CBaseSplitterOutputPin* const pPin{ GetOutputPin(p->TrackNumber) };
	if (!pPin || (!pPin->IsConnected()) || !Contains(m_pActivePins, pPin)) {
		return S_FALSE;
	}

	if (p->rtStart != INVALID_TIME) {
		m_rtCurrent = p->rtStart;

		p->rtStart -= m_rtStart;
		p->rtStop -= m_rtStart;

		ASSERT(p->rtStart <= p->rtStop);
	}

	{
		CAutoLock cAutoLock(&m_csmtnew);

		const auto it{ m_mtnew.find(p->TrackNumber) };
		if (it != m_mtnew.end()) {
			p->pmt = CreateMediaType(&(*it).second);
			m_mtnew.erase(it);
		}
	}

	if (!Contains(m_bDiscontinuitySent, p->TrackNumber)) {
		p->bDiscontinuity = TRUE;
	}

	const DWORD TrackNumber{ static_cast<DWORD>(p->TrackNumber) };
	const BOOL bDiscontinuity{ static_cast<BOOL>(p->bDiscontinuity) };

#if defined(DEBUG_OR_LOG) && 0
	DLog(L"[%u]: d%d s%d p%d, b=%Iu, [%20I64d - %20I64d]",
		  p->TrackNumber,
		  p->bDiscontinuity, p->bSyncPoint, (p->rtStart != INVALID_TIME) && (p->rtStart < 0),
		  p->GetCount(), p->rtStart, p->rtStop);
#endif

	hr = pPin->QueuePacket(std::move(p));

	if (S_OK != hr) {
		const auto it{ std::find(m_pActivePins.begin(), m_pActivePins.end(), pPin) };
		if (it != m_pActivePins.end()) {
			m_pActivePins.erase(it);
		}

		if (m_pActivePins.size()) { // only die when all pins are down
			hr = S_OK;
		}

		return hr;
	}

	if (bDiscontinuity) {
		m_bDiscontinuitySent.push_back(TrackNumber);
	}

	return hr;
}

[[nodiscard]] HRESULT CBaseSplitterFilter::BreakConnect(const PIN_DIRECTION dir, CBasePin* const pPin){
	CheckPointer(pPin, E_POINTER);

	if (dir == PINDIR_INPUT) {
		DeleteOutputs();
	} else if (dir == PINDIR_OUTPUT) {
	} else {
		return E_UNEXPECTED;
	}

	return S_OK;
}

[[nodiscard]] HRESULT CBaseSplitterFilter::CompleteConnect(const PIN_DIRECTION dir, CBasePin* const pPin){
	CheckPointer(pPin, E_POINTER);

	if (dir == PINDIR_INPUT) {
		CBaseSplitterInputPin* const pIn{ static_cast<CBaseSplitterInputPin*>(pPin) };

		HRESULT hr;

		CComPtr<IAsyncReader> pAsyncReader;
		if ((FAILED(hr = pIn->GetAsyncReader(&pAsyncReader)))
				|| FAILED(hr = DeleteOutputs())
				|| FAILED(hr = CreateOutputs(pAsyncReader))) {
			return hr;
		}

		SortOutputPin();
		ChapSort();

		m_pSyncReader = pAsyncReader;
	} else if (dir == PINDIR_OUTPUT) {
		m_pRetiredOutputs.clear();
	} else {
		return E_UNEXPECTED;
	}

	return S_OK;
}

[[nodiscard]] int CBaseSplitterFilter::GetPinCount() {
	return (m_pInput ? 1 : 0) + static_cast<int>(m_pOutputs.size());
}

[[nodiscard]] CBasePin* CBaseSplitterFilter::GetPin(const int n) {
	CAutoLock cAutoLock(this);

	if ((n >= 0) && (n < static_cast<int>(m_pOutputs.size()))) {
		auto it{ m_pOutputs.begin() };
		std::advance(it, n);

		return (*it).get();
	}

	if ((n == static_cast<int>(m_pOutputs.size())) && m_pInput) {
		return m_pInput.get();
	}

	return nullptr;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::Stop() {
	CAutoLock cAutoLock(this);

	DeliverBeginFlush();
	CallWorker(CMD_EXIT);
	DeliverEndFlush();

	HRESULT hr;
	if (FAILED(hr = __super::Stop())) {
		return hr;
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::Pause() {
	CAutoLock cAutoLock(this);

	const FILTER_STATE fs{ m_State };

	HRESULT hr;
	if (FAILED(hr = __super::Pause())) {
		return hr;
	}

	if (fs == State_Stopped) {
		Create();
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::Run(const REFERENCE_TIME tStart) {
	CAutoLock cAutoLock(this);

	HRESULT hr;
	if (FAILED(hr = __super::Run(tStart))) {
		return hr;
	}

	return S_OK;
}

// IFileSourceFilter

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::Load(const LPCOLESTR pszFileName, [[maybe_unused]] const AM_MEDIA_TYPE* const pmt) {
	CheckPointer(pszFileName, E_POINTER);

	m_fn = pszFileName;
	HRESULT hr{ static_cast<HRESULT>(E_FAIL) };
	CComPtr<IAsyncReader> pAsyncReader;

	if (BuildPlaylist(pszFileName, m_Items)) {
		pAsyncReader = reinterpret_cast<IAsyncReader*>(const_cast<void*>(static_cast<const void*>(DNew CAsyncFileReader(m_Items, hr))));
	} else {
		pAsyncReader = reinterpret_cast<IAsyncReader*>(const_cast<void*>(static_cast<const void*>(DNew CAsyncFileReader(pszFileName, hr, m_nFlag & SOURCE_SUPPORT_URL))));
	}

	if (FAILED(hr)
			|| FAILED(hr = DeleteOutputs())
			|| FAILED(hr = CreateOutputs(pAsyncReader))) {
		m_fn.Empty();
		return hr;
	}

	SortOutputPin();

	CHdmvClipInfo::CPlaylistChapter Chapters;
	if (BuildChapters(pszFileName, m_Items, Chapters)) {
		int i{ 1 };
		for (const auto& chap : Chapters) {
			CString str;
			if (chap.m_nMarkType == CHdmvClipInfo::EntryMark) {
				if (!chap.m_strTitle.IsEmpty()) {
					str = chap.m_strTitle;
				} else {
					str.Format(L"Chapter %d", i);
				}
				ChapAppend(chap.m_rtTimestamp, str);
				++i;
			}
		}
	}

	ChapSort();

	m_pSyncReader = pAsyncReader;

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::GetCurFile(LPOLESTR* const ppszFileName, [[maybe_unused]] AM_MEDIA_TYPE* const pmt){
	CheckPointer(ppszFileName, E_POINTER);

	const std::size_t nCount{ static_cast<std::size_t>(m_fn.GetLength() + 1) };
	*ppszFileName = reinterpret_cast<LPOLESTR>(const_cast<void*>(static_cast<const void*>(::CoTaskMemAlloc(nCount * sizeof(WCHAR)))));
	CheckPointer(*ppszFileName, E_OUTOFMEMORY);

	::wcscpy_s(*ppszFileName, nCount, m_fn);
	return S_OK;
}

[[nodiscard]] LPCWSTR CBaseSplitterFilter::GetPartFilename(IAsyncReader* const pAsyncReader) const {
	const CComQIPtr<IFileHandle> pFH{ pAsyncReader };
	return pFH && pFH->IsValidFileName() ? pFH->GetFileName() : m_fn.GetString();
}

// IMediaSeeking

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::GetCapabilities(DWORD* const pCapabilities) {
	return pCapabilities ? *pCapabilities =
			   AM_SEEKING_CanGetStopPos|
			   AM_SEEKING_CanGetDuration|
			   AM_SEEKING_CanSeekAbsolute|
			   AM_SEEKING_CanSeekForwards|
			   AM_SEEKING_CanSeekBackwards, S_OK : E_POINTER;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::CheckCapabilities(DWORD* const pCapabilities){
	CheckPointer(pCapabilities, E_POINTER);
	if (*pCapabilities == 0) {
		return S_OK;
	}
	DWORD caps;
	GetCapabilities(&caps);
	if ((caps&*pCapabilities) == 0) {
		return E_FAIL;
	}
	if (caps == *pCapabilities) {
		return S_OK;
	}
	return S_FALSE;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::IsFormatSupported(const GUID* const pFormat) {
	return !pFormat ? E_POINTER : *pFormat == TIME_FORMAT_MEDIA_TIME ? S_OK : S_FALSE;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::QueryPreferredFormat(GUID* const pFormat){
	return GetTimeFormat(pFormat);
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::GetTimeFormat(GUID* const pFormat) {
	return pFormat ? *pFormat = TIME_FORMAT_MEDIA_TIME, S_OK : E_POINTER;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::IsUsingTimeFormat(const GUID* const pFormat){
	return IsFormatSupported(pFormat);
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::SetTimeFormat(const GUID* const pFormat){
	return S_OK == IsFormatSupported(pFormat) ? S_OK : E_INVALIDARG;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::GetDuration(LONGLONG* const pDuration){
	CheckPointer(pDuration, E_POINTER);

	if (m_rtDuration <= 0) {
		return E_FAIL;
	}

	*pDuration = m_rtDuration;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::GetStopPosition(LONGLONG* const pStop){
	return GetDuration(pStop);
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::GetCurrentPosition([[maybe_unused]] LONGLONG* const pCurrent) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::ConvertTimeFormat([[maybe_unused]] LONGLONG* const pTarget, [[maybe_unused]] const GUID* const pTargetFormat, [[maybe_unused]] const LONGLONG Source, [[maybe_unused]] const GUID* const pSourceFormat) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::SetPositions(LONGLONG* const pCurrent, const DWORD dwCurrentFlags, LONGLONG* const pStop, const DWORD dwStopFlags){
	return SetPositionsInternal(this, pCurrent, dwCurrentFlags, pStop, dwStopFlags);
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::GetPositions(LONGLONG* const pCurrent, LONGLONG* const pStop){
	if (pCurrent) {
		*pCurrent = m_rtCurrent;
	}
	if (pStop) {
		*pStop = m_rtStop;
	}
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::GetAvailable(LONGLONG* const pEarliest, LONGLONG* const pLatest){
	if (pEarliest) {
		*pEarliest = 0;
	}
	return GetDuration(pLatest);
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::SetRate(const double dRate) {
	return dRate > 0 ? m_dRate = dRate, S_OK : E_INVALIDARG;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::GetRate(double* const pdRate) {
	return pdRate ? *pdRate = m_dRate, S_OK : E_POINTER;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::GetPreroll(LONGLONG* const pllPreroll) {
	return pllPreroll ? *pllPreroll = 0, S_OK : E_POINTER;
}

[[nodiscard]] HRESULT CBaseSplitterFilter::SetPositionsInternal(void* const id, LONGLONG* const pCurrent, const DWORD dwCurrentFlags, LONGLONG* const pStop, const DWORD dwStopFlags){
	CAutoLock cAutoLock(this);

	if ((!pCurrent && !pStop)
			|| (((dwCurrentFlags&AM_SEEKING_PositioningBitsMask) == AM_SEEKING_NoPositioning)
			&& ((dwStopFlags&AM_SEEKING_PositioningBitsMask) == AM_SEEKING_NoPositioning))) {
		return S_OK;
	}

	REFERENCE_TIME
	rtCurrent = m_rtCurrent,
	rtStop = m_rtStop;

	if (pCurrent)
		{ switch (dwCurrentFlags&AM_SEEKING_PositioningBitsMask) {
			case AM_SEEKING_NoPositioning:
				break;
			case AM_SEEKING_AbsolutePositioning:
				rtCurrent = *pCurrent;
				break;
			case AM_SEEKING_RelativePositioning:
			case AM_SEEKING_IncrementalPositioning:
				rtCurrent = rtCurrent + *pCurrent;
				break;
		} }

	if (pStop)
		{ switch (dwStopFlags&AM_SEEKING_PositioningBitsMask) {
			case AM_SEEKING_NoPositioning:
				break;
			case AM_SEEKING_AbsolutePositioning:
				rtStop = *pStop;
				break;
			case AM_SEEKING_RelativePositioning:
				rtStop += *pStop;
				break;
			case AM_SEEKING_IncrementalPositioning:
				rtStop = rtCurrent + *pStop;
				break;
		} }

	if ((m_rtCurrent == rtCurrent) && (m_rtStop == rtStop)) {
		return S_OK;
	}

	if ((m_rtLastStart == rtCurrent) && (m_rtLastStop == rtStop) && !Contains(m_LastSeekers, id)) {
		m_LastSeekers.push_back(id);
		return S_OK;
	}

	m_rtLastStart = rtCurrent;
	m_rtLastStop = rtStop;
	m_LastSeekers.clear();
	m_LastSeekers.push_back(id);

	DLog(L"CBaseSplitterFilter() : Seek Started %I64d", rtCurrent);

	m_rtNewStart = m_rtCurrent = rtCurrent;
	m_rtNewStop = rtStop;

	if (ThreadExists()) {
		DeliverBeginFlush();
		CallWorker(CMD_SEEK);
		DeliverEndFlush();
	}

	DLog(L"CBaseSplitterFilter() : Seek Ended");

	return S_OK;
}

// IAMOpenProgress

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::QueryProgress(LONGLONG* const pllTotal, LONGLONG* const pllCurrent){
	CheckPointer(pllTotal, E_POINTER);
	CheckPointer(pllCurrent, E_POINTER);

	*pllTotal = 100;
	*pllCurrent = m_nOpenProgress;

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::AbortOperation() {
	m_fAbort = true;
	return S_OK;
}

// IAMMediaContent

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::get_AuthorName(BSTR* const pbstrAuthorName){
	return GetProperty(L"AUTH", pbstrAuthorName);
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::get_Title(BSTR* const pbstrTitle){
	return GetProperty(L"TITL", pbstrTitle);
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::get_Rating(BSTR* const pbstrRating){
	return GetProperty(L"RTNG", pbstrRating);
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::get_Description(BSTR* const pbstrDescription){
	return GetProperty(L"DESC", pbstrDescription);
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::get_Copyright(BSTR* const pbstrCopyright){
	return GetProperty(L"CPYR", pbstrCopyright);
}

// IAMExtendedSeeking

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::get_ExSeekCapabilities(long* const pExCapabilities){
	CheckPointer(pExCapabilities, E_POINTER);
	*pExCapabilities = AM_EXSEEK_CANSEEK;
	if (ChapGetCount()) {
		*pExCapabilities |= AM_EXSEEK_MARKERSEEK;
	}
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::get_MarkerCount(long* const pMarkerCount){
	CheckPointer(pMarkerCount, E_POINTER);
	*pMarkerCount = static_cast<long>(ChapGetCount());
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::get_CurrentMarker(long* const pCurrentMarker){
	CheckPointer(pCurrentMarker, E_POINTER);
	REFERENCE_TIME rt{ m_rtCurrent };
	const long i{ static_cast<long>(ChapLookup(&rt)) };
	if (i < 0) {
		return E_FAIL;
	}
	*pCurrentMarker = i+1;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::GetMarkerTime(const long MarkerNum, double* const pMarkerTime){
	CheckPointer(pMarkerTime, E_POINTER);
	REFERENCE_TIME rt;
	if (FAILED(ChapGet(static_cast<int>(MarkerNum)-1, &rt))) {
		return E_FAIL;
	}
	*pMarkerTime = static_cast<double>(rt) / 10000000;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::GetMarkerName(const long MarkerNum, BSTR* const pbstrMarkerName){
	return ChapGet(static_cast<int>(MarkerNum)-1, nullptr, pbstrMarkerName);
}

// IKeyFrameInfo

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::GetKeyFrameCount([[maybe_unused]] UINT& nKFs) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::GetKeyFrames([[maybe_unused]] const GUID* const pFormat, [[maybe_unused]] REFERENCE_TIME* const pKFs, [[maybe_unused]] UINT& nKFs) {
	return E_NOTIMPL;
}

// IBufferInfo

STDMETHODIMP_(int) CBaseSplitterFilter::GetCount()
{
	CAutoLock cAutoLock(m_pLock);

	return static_cast<int>(m_pOutputs.size());
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::GetStatus(const int i, int& samples, int& size) {
	CAutoLock cAutoLock(m_pLock);

	if ((i >= 0) && (i < static_cast<int>(m_pOutputs.size()))) {
		auto it{ m_pOutputs.begin() };
		std::advance(it, i);

		auto& pPin{ *it };
		samples = pPin->QueueCount();
		size = pPin->QueueSize();
		return pPin->IsConnected() ? S_OK : S_FALSE;
	}

	return E_INVALIDARG;
}

STDMETHODIMP_(DWORD) CBaseSplitterFilter::GetPriority()
{
	return m_priority;
}

// CExFilterConfig

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::Flt_GetInt(const LPCSTR field, int * const value){
	CheckPointer(value, E_POINTER);

	if (std::strcmp(field, "queueDuration") == 0) {
		*value = m_iQueueDuration;
		return S_OK;
	}

	//if (strcmp(field, "networkTimeout") == 0) {
	//	*value = m_iNetworkTimeout;
	//	return S_OK;
	//}

	return E_INVALIDARG;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::Flt_GetInt64(const LPCSTR field, __int64 * const value){
	CheckPointer(value, E_POINTER);

	if (!std::strcmp(field, "version")) {
		*value  = (static_cast<std::uint64_t>(MPC_VERSION_MAJOR) << 48)
			| (static_cast<std::uint64_t>(MPC_VERSION_MINOR) << 32)
			| (static_cast<std::uint64_t>(MPC_VERSION_PATCH) << 16)
			| (static_cast<std::uint64_t>(MPC_VERSION_REV));
		return S_OK;
	}

	return E_INVALIDARG;
}

[[nodiscard]] STDMETHODIMP CBaseSplitterFilter::Flt_SetInt(const LPCSTR field, const int value) {
	if (std::strcmp(field, "queueDuration") == 0) {
		if ((value < QUEUE_DURATION_MIN) || (value > QUEUE_DURATION_MAX)) {
			return E_INVALIDARG;
		}
		m_iQueueDuration = value;
		return S_OK;
	}

	//if (strcmp(field, "networkTimeout") == 0) {
	//	if (value < NETWORK_TIMEOUT_MIN || value > NETWORK_TIMEOUT_MAX) {
	//		return E_INVALIDARG;
	//	}
	//	m_iNetworkTimeout = value;
	//	return S_OK;
	//}

	return E_INVALIDARG;
}

void CBaseSplitterFilter::SortOutputPin() {
	// Sorting output pin - video at the beginning of the list.

	std::list<std::unique_ptr<CBaseSplitterOutputPin>> pVideoOutputs;
	std::list<std::unique_ptr<CBaseSplitterOutputPin>> pOtherOutputs;

	for (auto& pPin : m_pOutputs) {
		CMediaType mt;
		if (SUCCEEDED(pPin->GetMediaType(0, &mt))) {
			if (mt.majortype == MEDIATYPE_Video) {
				pVideoOutputs.emplace_back(std::move(pPin));
			} else {
				pOtherOutputs.emplace_back(std::move(pPin));
			}
		}
	}
	m_pOutputs.clear();

	for (auto& pPin : pVideoOutputs) {
		m_pOutputs.emplace_back(std::move(pPin));
	}

	for (auto& pPin : pOtherOutputs) {
		m_pOutputs.emplace_back(std::move(pPin));
	}
}
