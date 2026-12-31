/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2021 see Authors.txt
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
#include <commdlg.h>
#include "../MainFrm.h"
#include "TextPassThruFilter.h"
#include <moreuuids.h>
#include "Subtitles/SubtitleInputPin.h"

//
// CTextPassThruInputPin
//

class CTextPassThruInputPin : public CSubtitleInputPin
{
	CTextPassThruFilter* m_pTPTFilter;
	CComPtr<ISubStream> m_pSubStreamOld;

protected:
	void AddSubStream(ISubStream* const pSubStream){
		if (m_pSubStreamOld) {
			if (pSubStream) {
				m_pTPTFilter->m_pMainFrame->ReplaceSubtitle(m_pSubStreamOld, pSubStream);
			}
			m_pSubStreamOld.Release();
		}
	}

	void RemoveSubStream(ISubStream* const pSubStream) {
		m_pSubStreamOld = pSubStream;
	}

	void InvalidateSubtitle(const REFERENCE_TIME rtStart, ISubStream* const pSubStream){
		m_pTPTFilter->m_pMainFrame->InvalidateSubtitle(reinterpret_cast<DWORD_PTR>(pSubStream), rtStart);
	}

public:
	CTextPassThruInputPin(CTextPassThruFilter* const pTPTFilter, CCritSec* const pLock, CCritSec* const pSubLock, HRESULT* const phr);
	[[nodiscard]] STDMETHODIMP NewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);
	[[nodiscard]] STDMETHODIMP Receive(IMediaSample* const pSample);
	[[nodiscard]] STDMETHODIMP EndOfStream();
	[[nodiscard]] STDMETHODIMP BeginFlush();
	[[nodiscard]] STDMETHODIMP EndFlush();

	[[nodiscard]] HRESULT CompleteConnect(IPin* const pReceivePin);
};

//
// CTextPassThruOutputPin
//

class CTextPassThruOutputPin : public CBaseOutputPin
{
	CTextPassThruFilter* m_pTPTFilter;

public:
	CTextPassThruOutputPin(CTextPassThruFilter* const pTPTFilter, CCritSec* const pLock, HRESULT* const phr);

	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const mtOut);
	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pmt);
	[[nodiscard]] STDMETHODIMP Notify([[maybe_unused]] IBaseFilter* const pSender, [[maybe_unused]] const Quality q) {
		return S_OK;
	}
};

CTextPassThruInputPin::CTextPassThruInputPin(CTextPassThruFilter* const pTPTFilter, CCritSec* const pLock, CCritSec* const pSubLock, HRESULT* const phr)
	: CSubtitleInputPin{pTPTFilter, pLock, pSubLock, phr}
	, m_pTPTFilter{pTPTFilter}
{
}

[[nodiscard]] STDMETHODIMP CTextPassThruInputPin::NewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate) {
	const HRESULT hr{ static_cast<HRESULT>(__super::NewSegment(tStart, tStop, dRate)) };
	if (FAILED(hr)) {
		return hr;
	}
	return m_pTPTFilter->m_pOutput->DeliverNewSegment(tStart, tStop, dRate);
}

[[nodiscard]] STDMETHODIMP CTextPassThruInputPin::Receive(IMediaSample* const pSample){
	const HRESULT hr{ static_cast<HRESULT>(__super::Receive(pSample)) };
	if (FAILED(hr)) {
		return hr;
	}
	return m_pTPTFilter->m_pOutput->Deliver(pSample);
}

[[nodiscard]] STDMETHODIMP CTextPassThruInputPin::EndOfStream() {
	const HRESULT hr{ static_cast<HRESULT>(__super::EndOfStream()) };
	if (FAILED(hr)) {
		return hr;
	}
	return m_pTPTFilter->m_pOutput->DeliverEndOfStream();
}

[[nodiscard]] STDMETHODIMP CTextPassThruInputPin::BeginFlush() {
	const HRESULT hr{ static_cast<HRESULT>(__super::BeginFlush()) };
	if (FAILED(hr)) {
		return hr;
	}
	return m_pTPTFilter->m_pOutput->DeliverBeginFlush();
}

[[nodiscard]] STDMETHODIMP CTextPassThruInputPin::EndFlush() {
	const HRESULT hr{ static_cast<HRESULT>(__super::EndFlush()) };
	if (FAILED(hr)) {
		return hr;
	}
	return m_pTPTFilter->m_pOutput->DeliverEndFlush();
}

[[nodiscard]] HRESULT CTextPassThruInputPin::CompleteConnect(IPin* const pReceivePin){
	const HRESULT hr{ static_cast<HRESULT>(__super::CompleteConnect(pReceivePin)) };
	if (FAILED(hr) || (!m_pTPTFilter->m_pOutput->IsConnected())) {
		return hr;
	}
	return m_pTPTFilter->ReconnectPin(m_pTPTFilter->m_pOutput, &m_mt);
}

CTextPassThruOutputPin::CTextPassThruOutputPin(CTextPassThruFilter* const pTPTFilter, CCritSec* const pLock, HRESULT* const phr)
	: CBaseOutputPin{L"", pTPTFilter, pLock, phr, L"Out"}
	, m_pTPTFilter{pTPTFilter}
{
}

[[nodiscard]] HRESULT CTextPassThruOutputPin::CheckMediaType(const CMediaType* const mtOut) {
	CMediaType mt;
	return (S_OK == m_pTPTFilter->m_pInput->ConnectionMediaType(&mt)) && (mt == *mtOut)
		   ? S_OK
		   : E_FAIL;
}

[[nodiscard]] HRESULT CTextPassThruOutputPin::DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties){
	if (m_pTPTFilter->m_pInput->IsConnected() == FALSE) {
		return E_UNEXPECTED;
	}

	CComPtr<IMemAllocator> pAllocatorIn;
	m_pTPTFilter->m_pInput->GetAllocator(&pAllocatorIn);
	if (!pAllocatorIn) {
		return E_UNEXPECTED;
	}

	pAllocatorIn->GetProperties(pProperties);

	HRESULT hr;
	ALLOCATOR_PROPERTIES Actual;
	if (FAILED(hr = pAllocator->SetProperties(pProperties, &Actual))) {
		return hr;
	}

	return((pProperties->cBuffers > Actual.cBuffers) || (pProperties->cbBuffer > Actual.cbBuffer)
		   ? E_FAIL
		   : NOERROR);
}

[[nodiscard]] HRESULT CTextPassThruOutputPin::GetMediaType(const int iPosition, CMediaType* const pmt){
	if (m_pTPTFilter->m_pInput->IsConnected() == FALSE) {
		return E_UNEXPECTED;
	}

	if (iPosition < 0) {
		return E_INVALIDARG;
	}
	if (iPosition > 0) {
		return VFW_S_NO_MORE_ITEMS;
	}

	m_pTPTFilter->m_pInput->ConnectionMediaType(pmt);

	return S_OK;
}

//
// CTextPassThruFilter
//

CTextPassThruFilter::CTextPassThruFilter(CMainFrame* const pMainFrame)
	: CBaseFilter{L"CTextPassThruFilter", nullptr, this, __uuidof(this)}
	, m_pMainFrame{pMainFrame}
{
	HRESULT hr;
	m_pInput = DNew CTextPassThruInputPin(this, this, &m_pMainFrame->m_csSubLock, &hr);
	m_pOutput = DNew CTextPassThruOutputPin(this, this, &hr);
}

CTextPassThruFilter::~CTextPassThruFilter()
{
	delete m_pInput;
	m_pInput = nullptr;
	delete m_pOutput;
	m_pOutput = nullptr;
}

[[nodiscard]] STDMETHODIMP CTextPassThruFilter::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	if (m_pInput && (riid == __uuidof(ISubStream))) {
		if (CComPtr<ISubStream> pSubStream{ m_pInput->GetSubStream() }) {
			*ppv = pSubStream.Detach();
			return S_OK;
		}
	}

	return __super::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] int CTextPassThruFilter::GetPinCount() {
	return 2;
}

[[nodiscard]] CBasePin* CTextPassThruFilter::GetPin(const int n) {
	if (n == 0) {
		return m_pInput;
	} else if (n == 1) {
		return m_pOutput;
	}
	return nullptr;
}
