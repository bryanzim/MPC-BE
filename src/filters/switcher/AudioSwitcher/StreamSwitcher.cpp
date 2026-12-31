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

#include "stdafx.h"
#include <cstring>
#include <cstddef>

#include "AudioTools/AudioHelper.h"
#include "DSUtil/DSUtil.h"
#include "StreamSwitcher.h"
#include <clsids.h>

#define BLOCKSTREAM

#define PauseGraph \
	CComQIPtr<IMediaControl> _pMC{m_pGraph}; \
	OAFilterState _fs { -1 }; \
	if (_pMC) { _pMC->GetState(1000, &_fs); } \
	if (_fs == State_Running) { \
		_pMC->Pause(); } \
 \
	HRESULT _hr { E_FAIL }; \
	CComQIPtr<IMediaSeeking> _pMS{reinterpret_cast<IUnknown*>(const_cast<void*>(static_cast<const void*>(reinterpret_cast<INonDelegatingUnknown*>(m_pGraph))))}; \
	LONGLONG _rtNow { 0 }; \
	if (_pMS) { _hr = _pMS->GetCurrentPosition(&_rtNow); } \

#define ResumeGraph \
	if ((SUCCEEDED(_hr)) && (_pMS) && (_fs != State_Stopped)) { \
		_hr = _pMS->SetPositions(&_rtNow, AM_SEEKING_AbsolutePositioning, nullptr, AM_SEEKING_NoPositioning); } \
 \
	if ((_fs == State_Running) && (_pMS)) { \
		_pMC->Run(); } \


//
// CStreamSwitcherPassThru
//

CStreamSwitcherPassThru::CStreamSwitcherPassThru(const LPUNKNOWN pUnk, [[maybe_unused]] HRESULT* const phr, CStreamSwitcherFilter* const pFilter)
	: CMediaPosition{L"CStreamSwitcherPassThru", pUnk}
	, m_pFilter{pFilter}
{
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	CheckPointer(ppv, E_POINTER);
	*ppv = nullptr;

	return
		QI(IMediaSeeking)
		CMediaPosition::NonDelegatingQueryInterface(riid, ppv);
}

template<class T>
[[nodiscard]] HRESULT GetPeer(CStreamSwitcherFilter* const pFilter, T** const ppT) {
	*ppT = nullptr;

	CBasePin* const pPin{ pFilter->GetInputPin() };
	if (!pPin) {
		return E_NOTIMPL;
	}

	CComPtr<IPin> pConnected;
	if (FAILED(pPin->ConnectedTo(&pConnected))) {
		return E_NOTIMPL;
	}

	if (CComQIPtr<T> pT{ pConnected.p }) {
		*ppT = pT.Detach();
		return S_OK;
	}

	return E_NOTIMPL;
}

#define CallPeerSeeking(call) \
	CComPtr<IMediaSeeking> pMS; \
	if (FAILED(GetPeer(m_pFilter, &pMS))) { return E_NOTIMPL; } \
	return pMS->call; \

#define CallPeer(call) \
	CComPtr<IMediaPosition> pMP; \
	if (FAILED(GetPeer(m_pFilter, &pMP))) { return E_NOTIMPL; } \
	return pMP->call; \

#define CallPeerSeekingAll(call) \
	HRESULT hr { E_NOTIMPL }; \
	for (const auto& pPin : m_pFilter->m_pInputs) \
	{ \
		CComPtr<IPin> pConnected; \
		if (FAILED(pPin->ConnectedTo(&pConnected))) { \
			continue; } \
		if (CComQIPtr<IMediaSeeking> pMS{ pConnected.p }) \
		{ \
			HRESULT hr2 { pMS->call }; \
			if (pPin == m_pFilter->GetInputPin()) { \
				hr = hr2; } \
		} \
	} \
	return hr; \

#define CallPeerAll(call) \
	HRESULT hr { E_NOTIMPL }; \
	for (const auto& pPin : m_pFilter->m_pInputs) \
	{ \
		CComPtr<IPin> pConnected; \
		if (FAILED(pPin->ConnectedTo(&pConnected))) { \
			continue; } \
		if (CComQIPtr<IMediaPosition> pMP{ pConnected.p }) \
		{ \
			HRESULT hr2 { pMP->call }; \
			if (pPin == m_pFilter->GetInputPin()) { \
				hr = hr2; } \
		} \
	} \
	return hr; \


// IMediaSeeking

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::GetCapabilities(DWORD* const pCaps){
	CallPeerSeeking(GetCapabilities(pCaps));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::CheckCapabilities(DWORD* const pCaps){
	CallPeerSeeking(CheckCapabilities(pCaps));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::IsFormatSupported(const GUID* const pFormat){
	CallPeerSeeking(IsFormatSupported(pFormat));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::QueryPreferredFormat(GUID* const pFormat){
	CallPeerSeeking(QueryPreferredFormat(pFormat));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::SetTimeFormat(const GUID* const pFormat){
	CallPeerSeeking(SetTimeFormat(pFormat));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::GetTimeFormat(GUID* const pFormat){
	CallPeerSeeking(GetTimeFormat(pFormat));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::IsUsingTimeFormat(const GUID* const pFormat){
	CallPeerSeeking(IsUsingTimeFormat(pFormat));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::ConvertTimeFormat(LONGLONG* const pTarget, const GUID* const pTargetFormat, const LONGLONG Source, const GUID* const pSourceFormat){
	CallPeerSeeking(ConvertTimeFormat(pTarget, pTargetFormat, Source, pSourceFormat));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::SetPositions(LONGLONG* const pCurrent, const DWORD CurrentFlags, LONGLONG* const pStop, const DWORD StopFlags){
	CallPeerSeekingAll(SetPositions(pCurrent, CurrentFlags, pStop, StopFlags));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::GetPositions(LONGLONG* const pCurrent, LONGLONG* const pStop){
	CallPeerSeeking(GetPositions(pCurrent, pStop));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::GetCurrentPosition(LONGLONG* const pCurrent){
	CallPeerSeeking(GetCurrentPosition(pCurrent));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::GetStopPosition(LONGLONG* const pStop){
	CallPeerSeeking(GetStopPosition(pStop));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::GetDuration(LONGLONG* const pDuration){
	CallPeerSeeking(GetDuration(pDuration));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::GetPreroll(LONGLONG* const pllPreroll){
	CallPeerSeeking(GetPreroll(pllPreroll));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::GetAvailable(LONGLONG* const pEarliest, LONGLONG* const pLatest){
	CallPeerSeeking(GetAvailable(pEarliest, pLatest));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::GetRate(double* const pdRate){
	CallPeerSeeking(GetRate(pdRate));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::SetRate(const double dRate) {
	if (0.0 == dRate) {
		return E_INVALIDARG;
	}
	CallPeerSeekingAll(SetRate(dRate));
}

// IMediaPosition

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::get_Duration(REFTIME* const plength){
	CallPeer(get_Duration(plength));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::get_CurrentPosition(REFTIME* const pllTime){
	CallPeer(get_CurrentPosition(pllTime));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::put_CurrentPosition(const REFTIME llTime) {
	CallPeerAll(put_CurrentPosition(llTime));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::get_StopTime(REFTIME* const pllTime){
	CallPeer(get_StopTime(pllTime));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::put_StopTime(const REFTIME llTime) {
	CallPeerAll(put_StopTime(llTime));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::get_PrerollTime(REFTIME * const pllTime){
	CallPeer(get_PrerollTime(pllTime));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::put_PrerollTime(const REFTIME llTime) {
	CallPeerAll(put_PrerollTime(llTime));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::get_Rate(double* const pdRate){
	CallPeer(get_Rate(pdRate));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::put_Rate(const double dRate) {
	if (0.0 == dRate) {
		return E_INVALIDARG;
	}
	CallPeerAll(put_Rate(dRate));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::CanSeekForward(LONG* const pCanSeekForward){
	CallPeer(CanSeekForward(pCanSeekForward));
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherPassThru::CanSeekBackward(LONG* const pCanSeekBackward){
	CallPeer(CanSeekBackward(pCanSeekBackward));
}

//
// CStreamSwitcherAllocator
//

CStreamSwitcherAllocator::CStreamSwitcherAllocator(CStreamSwitcherInputPin* const pPin, HRESULT* const phr)
	: CMemAllocator{L"CStreamSwitcherAllocator", nullptr, phr}
	, m_pPin{pPin}
	, m_fMediaTypeChanged{false}
{
	ASSERT(phr);
	ASSERT(pPin);
}

#ifdef _DEBUG
CStreamSwitcherAllocator::~CStreamSwitcherAllocator()
{
	ASSERT(m_bCommitted == FALSE);
}
#endif

STDMETHODIMP_(ULONG) CStreamSwitcherAllocator::NonDelegatingAddRef()
{
	return m_pPin->m_pFilter->AddRef();
}

STDMETHODIMP_(ULONG) CStreamSwitcherAllocator::NonDelegatingRelease()
{
	return m_pPin->m_pFilter->Release();
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherAllocator::GetBuffer(
	IMediaSample** const ppBuffer,
	REFERENCE_TIME* const pStartTime, REFERENCE_TIME* const pEndTime,
	const DWORD dwFlags){
	HRESULT hr{ static_cast<HRESULT>(VFW_E_NOT_COMMITTED) };

	if (!m_bCommitted) {
		return hr;
	}

	if (m_fMediaTypeChanged) {
		if (!m_pPin || (!m_pPin->m_pFilter)) {
			return hr;
		}

		CStreamSwitcherOutputPin* const pOut{ (static_cast<CStreamSwitcherFilter*>(m_pPin->m_pFilter))->GetOutputPin() };
		if (!pOut || (!pOut->CurrentAllocator())) {
			return hr;
		}

		ALLOCATOR_PROPERTIES Properties, Actual;
		if (FAILED(pOut->CurrentAllocator()->GetProperties(&Actual))) {
			return hr;
		}
		if (FAILED(GetProperties(&Properties))) {
			return hr;
		}

		if (!m_bCommitted || (Properties.cbBuffer < Actual.cbBuffer)) {
			Properties.cbBuffer = Actual.cbBuffer;
			if (FAILED(Decommit())) {
				return hr;
			}
			if (FAILED(SetProperties(&Properties, &Actual))) {
				return hr;
			}
			if (FAILED(Commit())) {
				return hr;
			}
			ASSERT(Actual.cbBuffer >= Properties.cbBuffer);
			if (Actual.cbBuffer < Properties.cbBuffer) {
				return hr;
			}
		}
	}

	hr = CMemAllocator::GetBuffer(ppBuffer, pStartTime, pEndTime, dwFlags);

	if (m_fMediaTypeChanged && SUCCEEDED(hr)) {
		(*ppBuffer)->SetMediaType(&m_mt);
		m_fMediaTypeChanged = false;
	}

	return hr;
}

void CStreamSwitcherAllocator::NotifyMediaType(const CMediaType& mt) {
	CopyMediaType(&m_mt, &mt);
	m_fMediaTypeChanged = true;
}

//
// CStreamSwitcherInputPin
//

CStreamSwitcherInputPin::CStreamSwitcherInputPin(CStreamSwitcherFilter* const pFilter, HRESULT* const phr, const LPCWSTR pName)
	: CBaseInputPin{L"CStreamSwitcherInputPin", pFilter, &pFilter->m_csState, phr, pName}
	, m_Allocator{this, phr}
	, m_bSampleSkipped{FALSE}
	, m_bQualityChanged{FALSE}
	, m_bUsingOwnAllocator{FALSE}
	, m_evBlock{TRUE}
	, m_bCanBlock{false}
	, m_hNotifyEvent{nullptr}
	, m_pSSF{static_cast<CStreamSwitcherFilter*>(m_pFilter)}
{
	m_bCanReconnectWhenActive = true;
}

class __declspec(uuid("138130AF-A79B-45D5-B4AA-87697457BA87"))
		NeroAudioDecoder {};

[[nodiscard]] STDMETHODIMP CStreamSwitcherInputPin::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	return
		QI(IStreamSwitcherInputPin)
		IsConnected() && (GetCLSID(GetFilterFromPin(GetConnected())) == __uuidof(NeroAudioDecoder)) && QI(IPinConnection)
		__super::NonDelegatingQueryInterface(riid, ppv);
}

// IPinConnection

[[nodiscard]] STDMETHODIMP CStreamSwitcherInputPin::DynamicQueryAccept(const AM_MEDIA_TYPE* const pmt){
	return QueryAccept(pmt);
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherInputPin::NotifyEndOfStream(const HANDLE hNotifyEvent) {
	if (m_hNotifyEvent) {
		::SetEvent(m_hNotifyEvent);
	}
	m_hNotifyEvent = hNotifyEvent;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherInputPin::IsEndPin() {
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherInputPin::DynamicDisconnect() {
	CAutoLock cAutoLock(&m_csReceive);
	Disconnect();
	return S_OK;
}

// IStreamSwitcherInputPin

STDMETHODIMP_(bool) CStreamSwitcherInputPin::IsActive()
{
	// TODO: lock onto something here
	return(this == m_pSSF->GetInputPin());
}

//

[[nodiscard]] HRESULT CStreamSwitcherInputPin::QueryAcceptDownstream(const AM_MEDIA_TYPE* const pmt) {
	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	CStreamSwitcherOutputPin* const pOut{ m_pSSF->GetOutputPin() };
	if (pOut && (pOut->IsConnected())) {
		CMediaType tmp(*pmt);
		(static_cast<CStreamSwitcherFilter*>(m_pFilter))->TransformMediaType(tmp);

		if (CComPtr<IPinConnection> pPC{ pOut->CurrentPinConnection() }) {
			hr = pPC->DynamicQueryAccept(&tmp);
			if (hr == S_OK) {
				return S_OK;
			}
		}

		hr = pOut->GetConnected()->QueryAccept(&tmp);
	}

	return hr;
}

void CStreamSwitcherInputPin::Block(const bool bBlock) {
	if (bBlock) {
		m_evBlock.Reset();
	}
	else {
		m_evBlock.Set();
	}
}

[[nodiscard]] HRESULT CStreamSwitcherInputPin::InitializeOutputSample(IMediaSample* const pInSample, IMediaSample** const ppOutSample){
	CheckPointer(ppOutSample, E_POINTER);

	CStreamSwitcherOutputPin* const pOut{ m_pSSF->GetOutputPin() };
	ASSERT(pOut->GetConnected());

	CComPtr<IMediaSample> pOutSample;

	DWORD dwFlags{ static_cast<DWORD>(m_bSampleSkipped ? AM_GBF_PREVFRAMESKIPPED : 0) };

	if (!(m_SampleProps.dwSampleFlags & AM_SAMPLE_SPLICEPOINT)) {
		dwFlags |= AM_GBF_NOTASYNCPOINT;
	}

	HRESULT hr { pOut->GetDeliveryBuffer(&pOutSample
										 , m_SampleProps.dwSampleFlags & AM_SAMPLE_TIMEVALID ? &m_SampleProps.tStart : nullptr
										 , m_SampleProps.dwSampleFlags & AM_SAMPLE_STOPVALID ? &m_SampleProps.tStop : nullptr
										 , dwFlags)};

	if (FAILED(hr)) {
		return hr;
	}

	if (!pOutSample) {
		return E_FAIL;
	}

	if (CComQIPtr<IMediaSample2> pOutSample2{ pOutSample.p }) {
		AM_SAMPLE2_PROPERTIES OutProps;
		EXECUTE_ASSERT(SUCCEEDED(pOutSample2->GetProperties(FIELD_OFFSET(AM_SAMPLE2_PROPERTIES, tStart), reinterpret_cast<PBYTE>(const_cast<void*>(static_cast<const void*>(&OutProps))))));
		OutProps.dwTypeSpecificFlags = m_SampleProps.dwTypeSpecificFlags;
		OutProps.dwSampleFlags =
			(OutProps.dwSampleFlags & AM_SAMPLE_TYPECHANGED) |
			(m_SampleProps.dwSampleFlags & ~AM_SAMPLE_TYPECHANGED);

		OutProps.tStart = m_SampleProps.tStart;
		OutProps.tStop  = m_SampleProps.tStop;
		OutProps.cbData = FIELD_OFFSET(AM_SAMPLE2_PROPERTIES, dwStreamId);

		hr = pOutSample2->SetProperties(FIELD_OFFSET(AM_SAMPLE2_PROPERTIES, dwStreamId), reinterpret_cast<PBYTE>(const_cast<void*>(static_cast<const void*>(&OutProps))));
		if (m_SampleProps.dwSampleFlags & AM_SAMPLE_DATADISCONTINUITY) {
			m_bSampleSkipped = FALSE;
		}
	} else {
		if (m_SampleProps.dwSampleFlags & AM_SAMPLE_TIMEVALID) {
			pOutSample->SetTime(&m_SampleProps.tStart, &m_SampleProps.tStop);
		}

		if (m_SampleProps.dwSampleFlags & AM_SAMPLE_SPLICEPOINT) {
			pOutSample->SetSyncPoint(TRUE);
		}

		if (m_SampleProps.dwSampleFlags & AM_SAMPLE_DATADISCONTINUITY) {
			pOutSample->SetDiscontinuity(TRUE);
			m_bSampleSkipped = FALSE;
		}

		if (pInSample) {
			LONGLONG MediaStart, MediaEnd;
			if (pInSample->GetMediaTime(&MediaStart, &MediaEnd) == NOERROR) {
				pOutSample->SetMediaTime(&MediaStart, &MediaEnd);
			}
		}
	}

	*ppOutSample = pOutSample.Detach();

	return S_OK;
}

// pure virtual

[[nodiscard]] HRESULT CStreamSwitcherInputPin::CheckMediaType(const CMediaType* const pmt){
	return m_pSSF->CheckMediaType(pmt);
}

// virtual

[[nodiscard]] HRESULT CStreamSwitcherInputPin::CheckConnect(IPin* const pPin){
	return reinterpret_cast<IPin*>(const_cast<void*>(static_cast<const void*>(m_pSSF->GetOutputPin()))) == pPin
		   ? E_FAIL
		   : __super::CheckConnect(pPin);
}

[[nodiscard]] HRESULT CStreamSwitcherInputPin::CompleteConnect(IPin* const pReceivePin){
	HRESULT hr{ static_cast<HRESULT>(__super::CompleteConnect(pReceivePin)) };
	if (FAILED(hr)) {
		return hr;
	}

	m_pSSF->CompleteConnect(PINDIR_INPUT, this, pReceivePin);

	m_bCanBlock = false;
	bool bForkedSomewhere{ false };

	CStringW fileName;
	CStringW pinName;
	CStringW trackName;

	IPin* pPin{ reinterpret_cast<IPin*>(const_cast<void*>(static_cast<const void*>(this))) };
	IBaseFilter* pBF{ reinterpret_cast<IBaseFilter*>(const_cast<void*>(static_cast<const void*>(m_pFilter))) };

	pPin = GetUpStreamPin(pBF, pPin);
	if (pPin) {
		pBF = GetFilterFromPin(pPin);
	}
	while (pPin && pBF) {
		if (IsSplitter(pBF)) {
			pinName = GetPinName(pPin);
		}

		DWORD cStreams{ 0U };
		if (CComQIPtr<IAMStreamSelect> pSSF{ pBF }) {
			hr = pSSF->Count(&cStreams);
			if (SUCCEEDED(hr)) {
				for (long i{ 0 }; i < static_cast<long>(cStreams); ++i) {
					WCHAR* pszName{ nullptr };
					AM_MEDIA_TYPE* pmt{ nullptr };
					hr = pSSF->Info(i, &pmt, nullptr, nullptr, nullptr, &pszName, nullptr, nullptr);
					if (SUCCEEDED(hr) && pmt && (pmt->majortype == MEDIATYPE_Audio)) {
						trackName = pszName;
						m_pISSF = pSSF;
						DeleteMediaType(pmt);
						if (pszName) {
							::CoTaskMemFree(pszName);
						}
						break;
					}
					DeleteMediaType(pmt);
					if (pszName) {
						::CoTaskMemFree(pszName);
					}
				}
			}
		}

		const CLSID clsid{ GetCLSID(pBF) };
		if (clsid == CLSID_AviSplitter) {
			m_bCanBlock = true;
		}

		int nIn, nOut, nInC, nOutC;
		CountPins(pBF, nIn, nOut, nInC, nOutC);
		bForkedSomewhere = bForkedSomewhere || (nIn > 1) || (nOut > 1);

		if (CComQIPtr<IFileSourceFilter> pFSF{ pBF }) {
			WCHAR* pszName{ nullptr };
			AM_MEDIA_TYPE mt;
			if ((SUCCEEDED(pFSF->GetCurFile(&pszName, &mt))) && pszName) {
				fileName = pszName;
				::CoTaskMemFree(pszName);

				if (::PathIsURLW(fileName)) {
					pinName = GetPinName(pPin);
					if (trackName.GetLength()) {
						fileName = trackName;
					} else if (pinName.GetLength()) {
						fileName = pinName;
					} else {
						fileName = L"Audio";
					}
				} else {
					if (!pinName.IsEmpty()) {
						fileName = pinName;
					/*
					} else {
						fileName.Replace('\\', '/');
						CStringW fn = fileName.Mid(fileName.ReverseFind('/') + 1);
						if (!fn.IsEmpty()) {
							fileName = fn;
						}
					*/
					}
				}

				if (m_pName) {
					delete[] m_pName;
				}
				const std::size_t len{ static_cast<std::size_t>(fileName.GetLength() + 1) };
				m_pName = DNew WCHAR[len];
				::wcscpy_s(m_pName, len, fileName);

				if (cStreams == 1) { // Simple external track, no need to use the info from IAMStreamSelect
					m_pISSF.Release();
				}
			}

			break;
		}

		pPin = GetFirstPin(pBF);

		pPin = GetUpStreamPin(pBF, pPin);
		if (pPin) {
			pBF = GetFilterFromPin(pPin);
		}
	}

	if (!bForkedSomewhere) {
		m_bCanBlock = true;
	}

	m_hNotifyEvent = nullptr;

	return S_OK;
}

[[nodiscard]] HRESULT CStreamSwitcherInputPin::Active() {
	Block(!IsActive());

	return __super::Active();
}

[[nodiscard]] HRESULT CStreamSwitcherInputPin::Inactive() {
	Block(false);

	return __super::Inactive();
}

// IPin

[[nodiscard]] STDMETHODIMP CStreamSwitcherInputPin::QueryAccept(const AM_MEDIA_TYPE* const pmt){
	const HRESULT hr{ static_cast<HRESULT>(__super::QueryAccept(pmt)) };
	if (S_OK != hr) {
		return hr;
	}

	return QueryAcceptDownstream(pmt);
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherInputPin::ReceiveConnection(IPin* const pConnector, const AM_MEDIA_TYPE* const pmt){
	// FIXME: this locked up once
	// CAutoLock cAutoLock(&((CStreamSwitcherFilter*)m_pFilter)->m_csReceive);

	HRESULT hr;
	if (S_OK != (hr = QueryAcceptDownstream(pmt))) {
		return VFW_E_TYPE_NOT_ACCEPTED;
	}

	if (m_Connected && (m_Connected != pConnector)) {
		return VFW_E_ALREADY_CONNECTED;
	}

	if (m_Connected) {
		m_Connected->Release(), m_Connected = nullptr;
	}

	return SUCCEEDED(__super::ReceiveConnection(pConnector, pmt)) ? S_OK : E_FAIL;
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherInputPin::GetAllocator(IMemAllocator** const ppAllocator){
	CheckPointer(ppAllocator, E_POINTER);

	if (m_pAllocator == nullptr) {
		(m_pAllocator = &m_Allocator)->AddRef();
	}

	(*ppAllocator = m_pAllocator)->AddRef();

	return NOERROR;
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherInputPin::NotifyAllocator(IMemAllocator* const pAllocator, const BOOL bReadOnly){
	const HRESULT hr{ static_cast<HRESULT>(__super::NotifyAllocator(pAllocator, bReadOnly)) };
	if (FAILED(hr)) {
		return hr;
	}

	m_bUsingOwnAllocator = (pAllocator == reinterpret_cast<IMemAllocator*>(const_cast<void*>(static_cast<const void*>(&m_Allocator))));

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherInputPin::BeginFlush() {
	CAutoLock cAutoLock(&m_pSSF->m_csState);

	CStreamSwitcherOutputPin* const pOut{ m_pSSF->GetOutputPin() };
	if (!IsConnected() || !pOut || (!pOut->IsConnected())) {
		return VFW_E_NOT_CONNECTED;
	}

	HRESULT hr;
	if (FAILED(hr = __super::BeginFlush())) {
		return hr;
	}

	if (IsActive()) {
		return m_pSSF->DeliverBeginFlush();
	} else {
		Block(false);
		return S_OK;
	}
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherInputPin::EndFlush() {
	CAutoLock cAutoLock(&m_pSSF->m_csState);

	CStreamSwitcherOutputPin* const pOut{ m_pSSF->GetOutputPin() };
	if (!IsConnected() || !pOut || (!pOut->IsConnected())) {
		return VFW_E_NOT_CONNECTED;
	}

	HRESULT hr;
	if (FAILED(hr = __super::EndFlush())) {
		return hr;
	}

	if (IsActive()) {
		return m_pSSF->DeliverEndFlush();
	} else {
		Block(true);
		return S_OK;
	}
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherInputPin::EndOfStream() {
	CAutoLock cAutoLock(&m_csReceive);

	CStreamSwitcherOutputPin* const pOut{ m_pSSF->GetOutputPin() };
	if (!IsConnected() || !pOut || (!pOut->IsConnected())) {
		return VFW_E_NOT_CONNECTED;
	}

	if (m_hNotifyEvent) {
		::SetEvent(m_hNotifyEvent), m_hNotifyEvent = nullptr;
		return S_OK;
	}

	return IsActive() ? m_pSSF->DeliverEndOfStream() : S_OK;
}

// IMemInputPin
[[nodiscard]] STDMETHODIMP CStreamSwitcherInputPin::Receive(IMediaSample* const pSample){
	bool bFormatChanged{ static_cast<bool>(m_pSSF->m_bInputPinChanged || m_pSSF->m_bOutputFormatChanged) };

	AM_MEDIA_TYPE* pmt{ nullptr };
	if ((SUCCEEDED(pSample->GetMediaType(&pmt))) && pmt) {
		const CMediaType mt(*pmt);
		DeleteMediaType(pmt), pmt = nullptr;
		bFormatChanged |= !!(mt != m_mt);
		SetMediaType(&mt);
	}

	// DAMN!!!!!! this doesn't work if the stream we are blocking
	// shares the same thread with another stream, mpeg splitters
	// are usually like that. Our nicely built up multithreaded
	// strategy is useless because of this, ARRRRRRGHHHHHH.

#ifdef BLOCKSTREAM
	if (m_bCanBlock) {
		m_evBlock.Wait();
	}
#endif

	if (!IsActive()) {
#ifdef BLOCKSTREAM
		if (m_bCanBlock) {
			return S_FALSE;
		}
#endif

		return E_FAIL; // a stupid fix for this stupid problem
	}

	CAutoLock cAutoLock(&m_csReceive);

	CStreamSwitcherOutputPin* pOut{ m_pSSF->GetOutputPin() };
	ASSERT(pOut->GetConnected());

	HRESULT hr{ static_cast<HRESULT>(__super::Receive(pSample)) };
	if (S_OK != hr) {
		return hr;
	}

	if (m_SampleProps.dwStreamId != AM_STREAM_MEDIA) {
		return pOut->Deliver(pSample);
	}

	ALLOCATOR_PROPERTIES props, actual;
	hr = m_pAllocator->GetProperties(&props);
	hr = pOut->CurrentAllocator()->GetProperties(&actual);

	long cbBuffer{ static_cast<long>(pSample->GetActualDataLength()) };

	if (bFormatChanged) {
		pOut->SetMediaType(&m_mt);

		CMediaType& out_mt{ pOut->CurrentMediaType() };
		if (*out_mt.FormatType() == FORMAT_WaveFormatEx) {
			WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(m_mt.Format()))) };
			WAVEFORMATEX* const out_wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(out_mt.Format()))) };

			cbBuffer *= out_wfe->nChannels * out_wfe->wBitsPerSample;
			cbBuffer /= wfe->nChannels * wfe->wBitsPerSample;
		}

		m_pSSF->m_bInputPinChanged = false;
		m_pSSF->m_bOutputFormatChanged = false;
	}

	if (bFormatChanged || (cbBuffer > actual.cbBuffer)) {
		DLog(L"CStreamSwitcherInputPin::Receive(): %s", bFormatChanged ? L"input or output media type changed" : L"cbBuffer > actual.cbBuffer");

		m_SampleProps.dwSampleFlags |= AM_SAMPLE_TYPECHANGED/* | AM_SAMPLE_DATADISCONTINUITY | AM_SAMPLE_TIMEDISCONTINUITY*/;

		/*
		if (CComQIPtr<IPinConnection> pPC = pOut->CurrentPinConnection()) {
			HANDLE hEOS = CreateEventW(nullptr, FALSE, FALSE, nullptr);
			hr = pPC->NotifyEndOfStream(hEOS);
			hr = pOut->DeliverEndOfStream();
			WaitForSingleObject(hEOS, 3000);
			CloseHandle(hEOS);
			hr = pOut->DeliverBeginFlush();
			hr = pOut->DeliverEndFlush();
		}
		*/

		if ((props.cBuffers < 8) && (m_mt.majortype == MEDIATYPE_Audio)) {
			props.cBuffers = 8;
		}

		//props.cbBuffer = cbBuffer * 3 / 2;
		props.cbBuffer = cbBuffer * 2;

		if ((actual.cbAlign != props.cbAlign)
				|| (actual.cbPrefix != props.cbPrefix)
				|| (actual.cBuffers < props.cBuffers)
				|| (actual.cbBuffer < props.cbBuffer)) {
			hr = pOut->DeliverBeginFlush();
			hr = pOut->DeliverEndFlush();
			hr = pOut->CurrentAllocator()->Decommit();
			hr = pOut->CurrentAllocator()->SetProperties(&props, &actual);
			hr = pOut->CurrentAllocator()->Commit();
		}
	}

	CComPtr<IMediaSample> pOutSample;
	if (FAILED(InitializeOutputSample(pSample, &pOutSample))) {
		return E_FAIL;
	}

	pmt = nullptr;
	if (bFormatChanged || (S_OK == pOutSample->GetMediaType(&pmt))) {
		pOutSample->SetMediaType(&pOut->CurrentMediaType());
		DLog(L"CStreamSwitcherInputPin::Receive(): output media type changed");
	}

	// Transform
	hr = m_pSSF->Transform(pSample, pOutSample);

	if (S_OK == hr) {
		if ((pSample->GetActualDataLength() > 0) && (pOutSample->GetActualDataLength() == 0)) {
			return S_OK;
		}

		hr = pOut->Deliver(pOutSample);
		m_bSampleSkipped = FALSE;
		//ASSERT(SUCCEEDED(hr));
	}
	else if (S_FALSE == hr) {
		hr = S_OK;
		pOutSample = nullptr;
		m_bSampleSkipped = TRUE;

		if (!m_bQualityChanged) {
			m_pFilter->NotifyEvent(EC_QUALITY_CHANGE, 0, 0);
			m_bQualityChanged = TRUE;
		}
	}

	return hr;
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherInputPin::NewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate) {
	if (!IsConnected()) {
		return S_OK;
	}

	CAutoLock cAutoLock(&m_csReceive);

	CStreamSwitcherOutputPin* const pOut{ m_pSSF->GetOutputPin() };
	if (!pOut || (!pOut->IsConnected())) {
		return VFW_E_NOT_CONNECTED;
	}

	const HRESULT hr{ static_cast<HRESULT>(m_pSSF->DeliverNewSegment(tStart, tStop, dRate)) };
	/*
	if (hr == S_OK) {
		const CLSID clsid = GetCLSID(pOut->GetConnected());
		if (clsid != CLSID_ReClock) {
			// hack - create and send an "empty" packet to make sure that the playback started is 100%
			const WAVEFORMATEX* out_wfe = (WAVEFORMATEX*)pOut->CurrentMediaType().pbFormat;
			const SampleFormat out_sampleformat = GetSampleFormat(out_wfe);
			if (out_sampleformat != SAMPLE_FMT_NONE) {
				CComPtr<IMediaSample> pOutSample;
				if (SUCCEEDED(InitializeOutputSample(nullptr, &pOutSample))
						&& SUCCEEDED(pOutSample->SetActualDataLength(0))) {
					REFERENCE_TIME rtStart{ 0 }, rtStop{ 0 };
					pOutSample->SetTime(&rtStart, &rtStop);

					pOut->Deliver(pOutSample);
				}
			}
		}
	}
	*/

	return hr;
}

//
// CStreamSwitcherOutputPin
//

CStreamSwitcherOutputPin::CStreamSwitcherOutputPin(CStreamSwitcherFilter* const pFilter, HRESULT* const phr)
	: CBaseOutputPin{L"CStreamSwitcherOutputPin", pFilter, &pFilter->m_csState, phr, L"Out"}
	, m_pSSF{static_cast<CStreamSwitcherFilter*>(m_pFilter)}
{
	//m_bCanReconnectWhenActive = true;
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherOutputPin::NonDelegatingQueryInterface(REFIID riid, void ** const ppv){
	CheckPointer(ppv,E_POINTER);
	ValidateReadWritePtr(ppv, sizeof(PVOID));
	*ppv = nullptr;

	if ((riid == IID_IMediaPosition) || (riid == IID_IMediaSeeking)) {
		if (m_pStreamSwitcherPassThru == nullptr) {
			HRESULT hr{ static_cast<HRESULT>(S_OK) };
			m_pStreamSwitcherPassThru = reinterpret_cast<IUnknown*>(const_cast<void*>(static_cast<const void*>(reinterpret_cast<INonDelegatingUnknown*>(const_cast<void*>(static_cast<const void*>(DNew CStreamSwitcherPassThru(GetOwner(), &hr, static_cast<CStreamSwitcherFilter*>(m_pFilter))))))));

			if (!m_pStreamSwitcherPassThru) {
				return E_OUTOFMEMORY;
			}
			if (FAILED(hr)) {
				return hr;
			}
		}

		return m_pStreamSwitcherPassThru->QueryInterface(riid, ppv);
	}
	/*
		else if(riid == IID_IStreamBuilder)
		{
			return GetInterface((IStreamBuilder*)this, ppv);
		}
	*/
	return CBaseOutputPin::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] HRESULT CStreamSwitcherOutputPin::QueryAcceptUpstream(const AM_MEDIA_TYPE* const pmt){
	HRESULT hr{ static_cast<HRESULT>(S_FALSE) };

	CStreamSwitcherInputPin* const pIn{ m_pSSF->GetInputPin() };

	if (pIn && (pIn->IsConnected()) && (pIn->IsUsingOwnAllocator() || (pIn->CurrentMediaType() == *pmt))) {
		if (CComQIPtr<IPin> pPinTo{ pIn->GetConnected() }) {
			if (S_OK != (hr = pPinTo->QueryAccept(pmt))) {
				return VFW_E_TYPE_NOT_ACCEPTED;
			}
		} else {
			return E_FAIL;
		}
	}

	return hr;
}

// pure virtual

[[nodiscard]] HRESULT CStreamSwitcherOutputPin::DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties){
	CStreamSwitcherInputPin* const pIn{ m_pSSF->GetInputPin() };
	if (!pIn || (!pIn->IsConnected())) {
		return E_UNEXPECTED;
	}

	CComPtr<IMemAllocator> pAllocatorIn;
	pIn->GetAllocator(&pAllocatorIn);
	if (!pAllocatorIn) {
		return E_UNEXPECTED;
	}

	HRESULT hr;
	if (FAILED(hr = pAllocatorIn->GetProperties(pProperties))) {
		return hr;
	}

	if ((pProperties->cBuffers < 8) && (pIn->CurrentMediaType().majortype == MEDIATYPE_Audio)) {
		pProperties->cBuffers = 8;
	}

	if (*m_mt.FormatType() == FORMAT_WaveFormatEx) {
		long cbBuffer{ static_cast<long>(pProperties->cbBuffer) };
		WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(m_mt.Format()))) };
		WAVEFORMATEX* const in_wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(pIn->CurrentMediaType().Format()))) };

		cbBuffer *= wfe->nChannels * wfe->wBitsPerSample;
		cbBuffer /= in_wfe->nChannels * in_wfe->wBitsPerSample;

		if (cbBuffer > pProperties->cbBuffer) {
			pProperties->cbBuffer = cbBuffer;
		}
	}

	ALLOCATOR_PROPERTIES Actual;
	if (FAILED(hr = pAllocator->SetProperties(pProperties, &Actual))) {
		return hr;
	}

	return((pProperties->cBuffers > Actual.cBuffers) || (pProperties->cbBuffer > Actual.cbBuffer)
		   ? E_FAIL
		   : NOERROR);
}

// virtual

[[nodiscard]] HRESULT CStreamSwitcherOutputPin::CheckConnect(IPin* const pPin){
	const CComPtr<IBaseFilter> pBF{ GetFilterFromPin(pPin) };
	const CLSID clsid{ GetCLSID(pBF) };

	return
		IsAudioWaveRenderer(pBF)
			|| (clsid == CLSID_InfTee)
			|| (clsid == CLSID_XySubFilter_AutoLoader)
			|| (clsid == GUIDFromCString(L"{B86F6BEE-E7C0-4D03-8D52-5B4430CF6C88}")) // ffdshow Audio Processor
			|| (clsid == GUIDFromCString(L"{A753A1EC-973E-4718-AF8E-A3F554D45C44}")) // AC3Filter
			|| (clsid == GUIDFromCString(L"{B38C58A0-1809-11D6-A458-EDAE78F1DF12}")) // DC-DSP Filter
			|| (clsid == GUIDFromCString(L"{36F74DF0-12FF-4881-8A55-E7CE4D12688E}")) // CyberLink TimeStretch Filter (PDVD10)
			|| (clsid == GUIDFromCString(L"{32F1FE49-F8EB-4102-9B2E-E2C016BC049C}")) // Acon Digital Media EffectChainer
			|| (clsid == GUIDFromCString(L"{94297043-BD82-4DFD-B0DE-8177739C6D20}")) // Resampler DMO
			//|| clsid == GUIDFromCString(L"{AEFA5024-215A-4FC7-97A4-1043C86FD0B8}") // MatrixMixer unstable when changing format
		? __super::CheckConnect(pPin)
		: E_FAIL;

	//	return CComQIPtr<IPinConnection>(pPin) ? CBaseOutputPin::CheckConnect(pPin) : E_NOINTERFACE;
	//	return CBaseOutputPin::CheckConnect(pPin);
}

[[nodiscard]] HRESULT CStreamSwitcherOutputPin::BreakConnect() {
	m_pPinConnection.Release();
	return __super::BreakConnect();
}

[[nodiscard]] HRESULT CStreamSwitcherOutputPin::CompleteConnect(IPin* const pReceivePin){
	m_pPinConnection = CComQIPtr<IPinConnection>(pReceivePin);
	HRESULT hr{ static_cast<HRESULT>(__super::CompleteConnect(pReceivePin)) };

	CStreamSwitcherInputPin* const pIn{ m_pSSF->GetInputPin() };
	CMediaType mt;
	if (SUCCEEDED(hr) && pIn && (pIn->IsConnected())
			&& (SUCCEEDED(pIn->GetConnected()->ConnectionMediaType(&mt)))) {
		m_pSSF->TransformMediaType(mt, m_bForce16Bit);
		if (m_mt != mt) {
			if (auto clsid{ GetCLSID(pReceivePin) }; (clsid != CLSID_MpcAudioRenderer) && (clsid != CLSID_SanearAudioRenderer)) {
				if (pIn->GetConnected()->QueryAccept(&m_mt) == S_OK) {
					hr = m_pFilter->ReconnectPin(pIn->GetConnected(), &m_mt);
				} else {
					hr = VFW_E_TYPE_NOT_ACCEPTED;
				}
			}
		}
	}

	if (SUCCEEDED(hr)) {
		m_bForce16Bit = false;
		m_pSSF->CompleteConnect(PINDIR_OUTPUT, this, pReceivePin);
	}

	return hr;
}

[[nodiscard]] HRESULT CStreamSwitcherOutputPin::SetMediaType(const CMediaType * const pmt) {
	const HRESULT hr{ static_cast<HRESULT>(m_mt.Set(*pmt)) };
	if (FAILED(hr)) {
		return hr;
	}

	m_pSSF->TransformMediaType(m_mt, m_bForce16Bit);

	return NOERROR;
}

[[nodiscard]] HRESULT CStreamSwitcherOutputPin::CheckMediaType(const CMediaType* const pmt){
	return m_pSSF->CheckMediaType(pmt);
}

[[nodiscard]] HRESULT CStreamSwitcherOutputPin::GetMediaType(const int iPosition, CMediaType* const pmt){
	CStreamSwitcherInputPin* const pIn{ m_pSSF->GetInputPin() };
	if (!pIn || (!pIn->IsConnected())) {
		return E_UNEXPECTED;
	}

	CComPtr<IEnumMediaTypes> pEM;
	if (FAILED(pIn->GetConnected()->EnumMediaTypes(&pEM))) {
		return VFW_S_NO_MORE_ITEMS;
	}

	if ((iPosition > 0) && (FAILED(pEM->Skip(iPosition)))) {
		return VFW_S_NO_MORE_ITEMS;
	}

	AM_MEDIA_TYPE* tmp{ nullptr };
	if ((S_OK != pEM->Next(1, &tmp, nullptr)) || !tmp) {
		if (mtLastFormat.IsValid()) {
			if (!IsConnected()) {
				m_bForce16Bit = true;
				*pmt = mtLastFormat;

				FreeMediaType(mtLastFormat);
				mtLastFormat.InitMediaType();
				m_pSSF->TransformMediaType(*pmt, true);

				return S_OK;
			}
			FreeMediaType(mtLastFormat);
			mtLastFormat.InitMediaType();
		}

		return VFW_S_NO_MORE_ITEMS;
	}

	m_bForce16Bit = false;

	CopyMediaType(pmt, tmp);
	DeleteMediaType(tmp);

	m_pSSF->TransformMediaType(*pmt);

	if (pmt && (pmt->pbFormat) && !IsConnected()) {
		const auto wfe{ reinterpret_cast<const WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))) };
		const auto sampleformat{ GetSampleFormat(wfe) };
		if ((sampleformat != SAMPLE_FMT_NONE) && (sampleformat != SAMPLE_FMT_S16)) {
			mtLastFormat = *pmt;
		}
	}

	return S_OK;
}

// IPin

[[nodiscard]] STDMETHODIMP CStreamSwitcherOutputPin::QueryAccept(const AM_MEDIA_TYPE* const pmt){
	const HRESULT hr{ static_cast<HRESULT>(__super::QueryAccept(pmt)) };
	if (S_OK != hr) {
		return hr;
	}

	return QueryAcceptUpstream(pmt);
}

// IQualityControl

[[nodiscard]] STDMETHODIMP CStreamSwitcherOutputPin::Notify([[maybe_unused]] IBaseFilter* const pSender, const Quality q) {
	CStreamSwitcherInputPin* const pIn{ m_pSSF->GetInputPin() };
	if (!pIn || (!pIn->IsConnected())) {
		return VFW_E_NOT_CONNECTED;
	}
	Quality quality{ q };
	return pIn->PassNotify(quality);
}

// IStreamBuilder

[[nodiscard]] STDMETHODIMP CStreamSwitcherOutputPin::Render(IPin* const ppinOut, IGraphBuilder* const pGraph){
	CComPtr<IBaseFilter> pBF;
	pBF.CoCreateInstance(CLSID_DSoundRender);
	if (!pBF || (FAILED(pGraph->AddFilter(pBF, L"Default DirectSound Device")))) {
		return E_FAIL;
	}

	if (FAILED(pGraph->ConnectDirect(ppinOut, GetFirstDisconnectedPin(pBF, PINDIR_INPUT), nullptr))) {
		pGraph->RemoveFilter(pBF);
		return E_FAIL;
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherOutputPin::Backout([[maybe_unused]] IPin* const ppinOut, [[maybe_unused]] IGraphBuilder* const pGraph) {
	return S_OK;
}

//
// CStreamSwitcherFilter
//

CStreamSwitcherFilter::CStreamSwitcherFilter(const LPUNKNOWN lpunk, HRESULT* const phr, const CLSID& clsid)
	: CBaseFilter{L"CStreamSwitcherFilter", lpunk, &m_csState, clsid}
{
	if (phr) {
		*phr = S_OK;
	}

	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	do {
		hr = S_OK;
		std::unique_ptr<CStreamSwitcherInputPin> pInput{DNew CStreamSwitcherInputPin(this, &hr, L"Channel 1")};
		if (!pInput || FAILED(hr)) {
			break;
		}

		hr = S_OK;
		std::unique_ptr<CStreamSwitcherOutputPin> pOutput{DNew CStreamSwitcherOutputPin(this, &hr)};
		if (!pOutput || FAILED(hr)) {
			break;
		}

		CAutoLock cAutoLock(&m_csPins);

		m_pInputs.push_front(m_pInput = pInput.release());
		m_pOutput = pOutput.release();

		return;
	} while (false);

	if (phr) {
		*phr = E_FAIL;
	}
}

CStreamSwitcherFilter::~CStreamSwitcherFilter()
{
	CAutoLock cAutoLock(&m_csPins);

	for (auto& pInput : m_pInputs) {
		delete pInput;
	}
	m_pInputs.clear();
	m_pInput = nullptr;

	delete m_pOutput;
	m_pOutput = nullptr;
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherFilter::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	return
		QI(IAMStreamSelect)
		__super::NonDelegatingQueryInterface(riid, ppv);
}

//

[[nodiscard]] int CStreamSwitcherFilter::GetPinCount() {
	CAutoLock cAutoLock(&m_csPins);

	return(1 + static_cast<int>(m_pInputs.size()));
}

[[nodiscard]] CBasePin* CStreamSwitcherFilter::GetPin(const int n) {
	CAutoLock cAutoLock(&m_csPins);

	if ((n < 0) || (n >= GetPinCount())) {
		return nullptr;
	}

	if (n == 0) {
		return m_pOutput;
	}

	auto it{ m_pInputs.begin() };
	for (int i{ 1 }; i < n; ++i) {
		++it;
	}

	return *it;
}

[[nodiscard]] int CStreamSwitcherFilter::GetConnectedInputPinCount() {
	CAutoLock cAutoLock(&m_csPins);

	int nConnected{ 0 };

	for (const auto& pInput : m_pInputs) {
		if (pInput->IsConnected()) {
			++nConnected;
		}
	}

	return(nConnected);
}

[[nodiscard]] CStreamSwitcherInputPin* CStreamSwitcherFilter::GetConnectedInputPin(const int n) {
	int connectedIndex{ n };
	if (connectedIndex >= 0) {
		for (const auto& pPin : m_pInputs) {
			if (pPin->IsConnected()) {
				if (connectedIndex == 0) {
					return pPin;
				}
				--connectedIndex;
			}
		}
	}

	return nullptr;
}

[[nodiscard]] CStreamSwitcherInputPin* CStreamSwitcherFilter::GetInputPin() const {
	return m_pInput;
}

[[nodiscard]] CStreamSwitcherOutputPin* CStreamSwitcherFilter::GetOutputPin() const {
	return m_pOutput;
}

//

[[nodiscard]] HRESULT CStreamSwitcherFilter::CompleteConnect(const PIN_DIRECTION dir, CBasePin* const pPin, [[maybe_unused]] IPin* const pReceivePin){
	if (dir == PINDIR_INPUT) {
		CAutoLock cAutoLock(&m_csPins);

		const int nConnected{ static_cast<int>(GetConnectedInputPinCount()) };

		if (nConnected == 1) {
			m_pInput = static_cast<CStreamSwitcherInputPin*>(pPin);
		}

		if (static_cast<std::size_t>(nConnected) == m_pInputs.size()) {
			CStringW name;
			name.Format(L"Channel %d", ++m_PinVersion);

			HRESULT hr{ static_cast<HRESULT>(S_OK) };
			CStreamSwitcherInputPin* const pInputPin{ DNew CStreamSwitcherInputPin(this, &hr, name) };
			if (!pInputPin || FAILED(hr)) {
				delete pInputPin;
				return E_FAIL;
			}
			m_pInputs.push_back(pInputPin);
		}
	} else if (dir == PINDIR_OUTPUT) {
		CheckSupportedOutputMediaType();
	}

	return S_OK;
}

// this should be very thread safe, I hope it is, it must be... :)

void CStreamSwitcherFilter::SelectInput(CStreamSwitcherInputPin* const pInput) {
	// make sure no input thinks it is active
	m_pInput = nullptr;

	// release blocked GetBuffer in our own allocator & block all Receive
	for (auto pInput: m_pInputs) {
		CStreamSwitcherInputPin* const pPin{ pInput };
		pPin->Block(false);
		// a few Receive calls can arrive here, but since m_pInput == NULL neighter of them gets delivered
		pPin->Block(true);
	}

	// this will let waiting GetBuffer() calls go on inside our Receive()
	if (m_pOutput) {
		m_pOutput->DeliverBeginFlush();
		m_pOutput->DeliverEndFlush();
	}

	if (!pInput) {
		return;
	}

	// set new input
	m_pInput = pInput;
	m_bInputPinChanged = true;

	// let it go
	m_pInput->Block(false);
}

//

[[nodiscard]] HRESULT CStreamSwitcherFilter::Transform(IMediaSample* const pIn, IMediaSample* const pOut){
	BYTE* pDataIn{ nullptr };
	BYTE* pDataOut{ nullptr };

	HRESULT hr;
	if (FAILED(hr = pIn->GetPointer(&pDataIn))) {
		return hr;
	}
	if (FAILED(hr = pOut->GetPointer(&pDataOut))) {
		return hr;
	}

	const long len{ static_cast<long>(pIn->GetActualDataLength()) };
	const long size{ static_cast<long>(pOut->GetSize()) };

	if (!pDataIn || !pDataOut /*|| len > size || len <= 0*/) {
		return S_FALSE; // FIXME
	}

	std::memcpy(pDataOut, pDataIn, std::min(len, size));
	pOut->SetActualDataLength(std::min(len, size));

	return S_OK;
}

[[nodiscard]] HRESULT CStreamSwitcherFilter::DeliverEndOfStream() {
	return m_pOutput ? m_pOutput->DeliverEndOfStream() : E_FAIL;
}

[[nodiscard]] HRESULT CStreamSwitcherFilter::DeliverBeginFlush() {
	return m_pOutput ? m_pOutput->DeliverBeginFlush() : E_FAIL;
}

[[nodiscard]] HRESULT CStreamSwitcherFilter::DeliverEndFlush() {
	return m_pOutput ? m_pOutput->DeliverEndFlush() : E_FAIL;
}

[[nodiscard]] HRESULT CStreamSwitcherFilter::DeliverNewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate) {
	m_dRate = dRate > 0.0 ? dRate : 1.0;
	return m_pOutput ? m_pOutput->DeliverNewSegment(tStart, tStop, dRate) : E_FAIL;
}

// IAMStreamSelect

[[nodiscard]] STDMETHODIMP CStreamSwitcherFilter::Count(DWORD* const pcStreams){
	CheckPointer(pcStreams, E_POINTER);

	CAutoLock cAutoLock(&m_csPins);

	*pcStreams = 0;
	for (const auto& pInputPin : m_pInputs) {

		if (pInputPin->IsConnected()) {
			if (CComPtr<IAMStreamSelect> pSSF{ pInputPin->GetStreamSelectionFilter() }) {
				DWORD cStreams{ 0U };
				HRESULT hr{ static_cast<HRESULT>(pSSF->Count(&cStreams)) };
				if (SUCCEEDED(hr)) {
					for (long i{ 0 }; i < static_cast<long>(cStreams); ++i) {
						AM_MEDIA_TYPE* pmt{ nullptr };
						hr = pSSF->Info(i, &pmt, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
						if (SUCCEEDED(hr) && pmt && (pmt->majortype == MEDIATYPE_Audio)) {
							(*pcStreams)++;
						}
						DeleteMediaType(pmt);
					}
				}
			} else {
				(*pcStreams)++;
			}
		}
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherFilter::Info(long lIndex, AM_MEDIA_TYPE** const ppmt, DWORD* const pdwFlags, LCID* const plcid, DWORD* const pdwGroup, WCHAR** const ppszName, [[maybe_unused]] IUnknown** const ppObject, IUnknown** const ppUnk){
	CAutoLock cAutoLock(&m_csPins);

	bool bFound{ false };

	for (const auto& pInputPin : m_pInputs) {

		if (pInputPin->IsConnected()) {
			if (CComPtr<IAMStreamSelect> pSSF{ pInputPin->GetStreamSelectionFilter() }) {
				DWORD cStreams{ 0U };
				HRESULT hr{ static_cast<HRESULT>(pSSF->Count(&cStreams)) };
				if (SUCCEEDED(hr)) {
					for (long i{ 0 }; i < static_cast<long>(cStreams); ++i) {
						AM_MEDIA_TYPE* pmt{ nullptr };
						DWORD dwFlags;
						LPWSTR pszName{ nullptr };
						hr = pSSF->Info(i, &pmt, &dwFlags, plcid, nullptr, &pszName, nullptr, nullptr);
						if (SUCCEEDED(hr) && pmt && (pmt->majortype == MEDIATYPE_Audio)) {
							if (lIndex == 0) {

								if (ppmt) {
									*ppmt = pmt;
								} else {
									DeleteMediaType(pmt);
								}

								if (pdwFlags) {
									*pdwFlags = (m_pInput == pInputPin) ? dwFlags : 0;
								}

								if (pdwGroup) {
									*pdwGroup = 0;
								}

								if (ppszName) {
									*ppszName = pszName;
								} else {
									::CoTaskMemFree(pszName);
								}

								bFound = true;
								break;
							} else {
								--lIndex;
							}
						}
						DeleteMediaType(pmt);
						::CoTaskMemFree(pszName);
					}
				}
			} else if (lIndex == 0) {

				if (ppmt) {
					*ppmt = CreateMediaType(&m_pOutput->CurrentMediaType());
				}

				if (pdwFlags) {
					*pdwFlags = (m_pInput == pInputPin) ? AMSTREAMSELECTINFO_EXCLUSIVE : 0;
				}

				if (plcid) {
					*plcid = 0;
				}

				if (pdwGroup) {
					*pdwGroup = 0;
				}

				if (ppszName) {
					*ppszName = reinterpret_cast<WCHAR*>(const_cast<void*>(static_cast<const void*>(::CoTaskMemAlloc((std::wcslen(pInputPin->Name()) + 1) * sizeof(WCHAR)))));
					if (*ppszName) {
						::wcscpy_s(*ppszName, std::wcslen(pInputPin->Name()) + 1, pInputPin->Name());
					}
				}

				bFound = true;
				break;
			} else {
				--lIndex;
			}
		}

		if (bFound) {
			break;
		}
	}

	if (!bFound) {
		return E_INVALIDARG;
	}

	if (ppUnk) {
		*ppUnk = nullptr;
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CStreamSwitcherFilter::Enable(long lIndex, const DWORD dwFlags) {
	if (dwFlags != AMSTREAMSELECTENABLE_ENABLE) {
		return E_NOTIMPL;
	}

	PauseGraph;

	long i{ 0 };
	CStreamSwitcherInputPin* pNewInputPin{ nullptr };

	for (const auto& pInputPin : m_pInputs) {
		if (pInputPin->IsConnected()) {
			if (CComPtr<IAMStreamSelect> pSSF{ pInputPin->GetStreamSelectionFilter() }) {
				DWORD cStreams{ 0U };
				HRESULT hr{ static_cast<HRESULT>(pSSF->Count(&cStreams)) };
				if (SUCCEEDED(hr)) {
					for (i = 0; i < static_cast<long>(cStreams); ++i) {
						AM_MEDIA_TYPE* pmt{ nullptr };
						hr = pSSF->Info(i, &pmt, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
						if (SUCCEEDED(hr) && pmt && (pmt->majortype == MEDIATYPE_Audio)) {
							if (lIndex == 0) {
								DeleteMediaType(pmt);
								pNewInputPin = pInputPin;
								break;
							} else {
								--lIndex;
							}
						}
						DeleteMediaType(pmt);
					}
				}
			} else if (lIndex == 0) {
				pNewInputPin = pInputPin;
				break;
			} else {
				--lIndex;
			}
		}

		if (pNewInputPin) {
			break;
		}
	}

	if (!pNewInputPin) {
		return E_INVALIDARG;
	}

	SelectInput(pNewInputPin);

	if (CComPtr<IAMStreamSelect> pSSF{ pNewInputPin->GetStreamSelectionFilter() }) {
		pSSF->Enable(i, dwFlags);
	}

	ResumeGraph;

	return S_OK;
}
