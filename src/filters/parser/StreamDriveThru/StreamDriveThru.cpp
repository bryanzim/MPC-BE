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
#include <array>

#include "StreamDriveThru.h"
#include "DSUtil/DSUtil.h"

#ifdef REGISTER_FILTER

const AMOVIESETUP_MEDIATYPE sudPinTypesIn[] = {
	{&MEDIATYPE_Stream, &MEDIASUBTYPE_NULL},
};

const AMOVIESETUP_MEDIATYPE sudPinTypesOut[] = {
	{&MEDIATYPE_Stream, &MEDIASUBTYPE_NULL},
};

const AMOVIESETUP_PIN sudpPins[] = {
	{const_cast<LPWSTR>(L"Input"), FALSE, FALSE, FALSE, FALSE, &CLSID_NULL, nullptr, std::size(sudPinTypesIn), sudPinTypesIn},
	{const_cast<LPWSTR>(L"Output"), FALSE, TRUE, FALSE, FALSE, &CLSID_NULL, nullptr, std::size(sudPinTypesOut), sudPinTypesOut}
};

const AMOVIESETUP_FILTER sudFilter[] = {
	{&__uuidof(CStreamDriveThruFilter), StreamDriveThruName, MERIT_DO_NOT_USE, std::size(sudpPins), sudpPins, CLSID_LegacyAmFilterCategory}
};

CFactoryTemplate g_Templates[] = {
	{sudFilter[0].strName, sudFilter[0].clsID, CreateInstance<CStreamDriveThruFilter>, nullptr, &sudFilter[0]}
};

int g_cTemplates{ static_cast<int>(std::size(g_Templates)) };

STDAPI DllRegisterServer() {
	return AMovieDllRegisterServer2(TRUE);
}

STDAPI DllUnregisterServer() {
	return AMovieDllRegisterServer2(FALSE);
}

#include "filters/filters/Filters.h"

CFilterApp theApp;

#endif

//
// CStreamDriveThruFilter
//

CStreamDriveThruFilter::CStreamDriveThruFilter(const LPUNKNOWN pUnk, HRESULT* const phr)
	: CBaseFilter{L"CStreamDriveThruFilter", pUnk, &m_csLock, __uuidof(this)}
	, m_position{0}
{
	if (phr) {
		*phr = S_OK;
	}

	m_pInput = DNew CStreamDriveThruInputPin(L"CStreamDriveThruInputPin", this, &m_csLock, phr);
	m_pOutput = DNew CStreamDriveThruOutputPin(L"CStreamDriveThruOutputPin", this, &m_csLock, phr);

	CAMThread::Create();
}

CStreamDriveThruFilter::~CStreamDriveThruFilter()
{
	CAutoLock csAutoLock(&m_csLock);

	CAMThread::CallWorker(CMD_EXIT);
	CAMThread::Close();

	delete m_pInput;
	delete m_pOutput;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	CheckPointer(ppv, E_POINTER);

	return
		QI(IMediaSeeking)
		__super::NonDelegatingQueryInterface(riid, ppv);
}

#define PACKETSIZE 65536

[[nodiscard]] DWORD CStreamDriveThruFilter::ThreadProc() {
	for (;;) {
		DWORD cmd{ static_cast<DWORD>(GetRequest()) };

		switch (cmd) {
			default:
			case CMD_EXIT:
				Reply(S_OK);
				return 0;
			case CMD_STOP:
				Reply(S_OK);
				break;
			case CMD_PAUSE:
				Reply(S_OK);
				break;
			case CMD_RUN:
				Reply(S_OK);

				{
					CComPtr<IAsyncReader> pAsyncReader;
					CComPtr<IStream> pStream;

					if (!m_pInput || (!m_pInput->IsConnected()) || (FAILED(m_pInput->GetAsyncReader(&pAsyncReader)))
							|| !m_pOutput || (!m_pOutput->IsConnected()) || (FAILED(m_pOutput->GetStream(&pStream)))) {
						break;
					}

					LARGE_INTEGER li {0};
					ULARGE_INTEGER uli {0};

					if ((FAILED(pStream->Seek(li, STREAM_SEEK_SET, nullptr)))
							|| (FAILED(pStream->SetSize(uli)))) {
						break;
					}

					if (CComQIPtr<IFileSinkFilter2> pFSF{ GetFilterFromPin(m_pOutput->GetConnected()) }) {
						pFSF->SetMode(AM_FILE_OVERWRITE);

						LPOLESTR pfn;
						if (SUCCEEDED(pFSF->GetCurFile(&pfn, nullptr))) {
							pFSF->SetFileName(pfn, nullptr);
							::CoTaskMemFree(pfn);
						}
					}

					m_position = 0;
					std::array<BYTE, PACKETSIZE> buff{};

					do {
						while (!CheckRequest(&cmd)) {
							CAutoLock csAutoLock(&m_csLock);

							LONGLONG total{ 0 }, available{ 0 };
							if ((FAILED(pAsyncReader->Length(&total, &available))) || (m_position >= total)) {
								cmd = CMD_STOP;
								break;
							}

							const LONG size{ static_cast<LONG>(std::min(static_cast<LONGLONG>(PACKETSIZE), total - m_position)) };
							if (FAILED(pAsyncReader->SyncRead(m_position, size, buff.data()))) {
								cmd = CMD_STOP;
								break;
							}

							ULONG written{ 0U };
							if ((FAILED(pStream->Write(buff.data(), static_cast<ULONG>(size), &written))) || (static_cast<ULONG>(size) != written)) {
								cmd = CMD_STOP;
								break;
							}

							m_position += size;
						}

						if (cmd == CMD_PAUSE) {
							Reply(S_OK); // reply to CMD_PAUSE

							while (!CheckRequest(&cmd)) {
								::Sleep(50);
							}

							Reply(S_OK); // reply to something
						}
					} while (cmd == CMD_RUN);

					uli.QuadPart = m_position;
					pStream->SetSize(uli);

					if (CComPtr<IPin> pPin{ m_pOutput->GetConnected() }) {
						pPin->EndOfStream();
					}
				}

				break;
		}
	}

	return 0;
}

[[nodiscard]] int CStreamDriveThruFilter::GetPinCount() {
	return 2;
}

[[nodiscard]] CBasePin* CStreamDriveThruFilter::GetPin(const int n) {
	CAutoLock csAutoLock(&m_csLock);

	if (n == 0) {
		return m_pInput;
	} else if (n == 1) {
		return m_pOutput;
	}

	return nullptr;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::Stop() {
	HRESULT hr;

	if (FAILED(hr = __super::Stop())) {
		return hr;
	}

	CallWorker(CMD_STOP);

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::Pause() {
	HRESULT hr;

	if (FAILED(hr = __super::Pause())) {
		return hr;
	}

	CallWorker(CMD_PAUSE);

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::Run(const REFERENCE_TIME tStart) {
	HRESULT hr;

	if (FAILED(hr = __super::Run(tStart))) {
		return hr;
	}

	CallWorker(CMD_RUN);

	return S_OK;
}

// IMediaSeeking

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::GetCapabilities(DWORD* const pCapabilities) {
	return pCapabilities ? *pCapabilities = AM_SEEKING_CanGetCurrentPos|AM_SEEKING_CanGetStopPos|AM_SEEKING_CanGetDuration, S_OK : E_POINTER;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::CheckCapabilities(DWORD* const pCapabilities){
	CheckPointer(pCapabilities, E_POINTER);

	if (*pCapabilities == 0) {
		return S_OK;
	}

	DWORD caps;
	GetCapabilities(&caps);

	const DWORD caps2{ static_cast<DWORD>(caps & *pCapabilities) };

	return caps2 == 0 ? E_FAIL : caps2 == *pCapabilities ? S_OK : S_FALSE;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::IsFormatSupported(const GUID* const pFormat) {
	return !pFormat ? E_POINTER : *pFormat == TIME_FORMAT_MEDIA_TIME ? S_OK : S_FALSE;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::QueryPreferredFormat(GUID* const pFormat){
	return GetTimeFormat(pFormat);
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::GetTimeFormat(GUID* const pFormat) {
	return pFormat ? *pFormat = TIME_FORMAT_MEDIA_TIME, S_OK : E_POINTER;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::IsUsingTimeFormat(const GUID* const pFormat){
	return IsFormatSupported(pFormat);
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::SetTimeFormat(const GUID* const pFormat){
	return S_OK == IsFormatSupported(pFormat) ? S_OK : E_INVALIDARG;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::GetDuration(LONGLONG* const pDuration){
	CheckPointer(pDuration, E_POINTER);
	CheckPointer(m_pInput, VFW_E_NOT_CONNECTED);

	if (CComQIPtr<IAsyncReader> pAsyncReader{ m_pInput->GetConnected() }) {
		LONGLONG total, available;
		if (SUCCEEDED(pAsyncReader->Length(&total, &available))) {
			*pDuration = total;
			return S_OK;
		}
	}

	return E_NOINTERFACE;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::GetStopPosition(LONGLONG* const pStop){
	return GetDuration(pStop);
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::GetCurrentPosition(LONGLONG* const pCurrent) {
	return pCurrent ? *pCurrent = m_position, S_OK : E_POINTER;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::ConvertTimeFormat([[maybe_unused]] LONGLONG* const pTarget, [[maybe_unused]] const GUID* const pTargetFormat, [[maybe_unused]] const LONGLONG Source, [[maybe_unused]] const GUID* const pSourceFormat) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::SetPositions([[maybe_unused]] LONGLONG* const pCurrent, [[maybe_unused]] const DWORD dwCurrentFlags, [[maybe_unused]] LONGLONG* const pStop, [[maybe_unused]] const DWORD dwStopFlags) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::GetPositions([[maybe_unused]] LONGLONG* const pCurrent, [[maybe_unused]] LONGLONG* const pStop) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::GetAvailable([[maybe_unused]] LONGLONG* const pEarliest, [[maybe_unused]] LONGLONG* const pLatest) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::SetRate([[maybe_unused]] const double dRate) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::GetRate([[maybe_unused]] double* const pdRate) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruFilter::GetPreroll(LONGLONG* const pllPreroll) {
	return pllPreroll ? *pllPreroll = 0, S_OK : E_POINTER;
}

//
// CStreamDriveThruInputPin
//

CStreamDriveThruInputPin::CStreamDriveThruInputPin(const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr)
	: CBasePin{pName, pFilter, pLock, phr, L"Input", PINDIR_INPUT}
{
}

CStreamDriveThruInputPin::~CStreamDriveThruInputPin()
{
}

[[nodiscard]] HRESULT CStreamDriveThruInputPin::GetAsyncReader(IAsyncReader** const ppAsyncReader) const {
	CheckPointer(ppAsyncReader, E_POINTER);

	*ppAsyncReader = nullptr;

	CheckPointer(m_pAsyncReader, VFW_E_NOT_CONNECTED);

	(*ppAsyncReader = m_pAsyncReader)->AddRef();

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruInputPin::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	CheckPointer(ppv, E_POINTER);

	return
		__super::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] HRESULT CStreamDriveThruInputPin::CheckMediaType(const CMediaType* const pmt) {
	return pmt->majortype == MEDIATYPE_Stream
		   ? S_OK
		   : E_INVALIDARG;
}

[[nodiscard]] HRESULT CStreamDriveThruInputPin::CheckConnect(IPin* const pPin){
	HRESULT hr;

	if (FAILED(hr = __super::CheckConnect(pPin))) {
		return hr;
	}

	if (!CComQIPtr<IAsyncReader>(pPin)) {
		return E_NOINTERFACE;
	}

	return S_OK;
}

[[nodiscard]] HRESULT CStreamDriveThruInputPin::BreakConnect() {
	HRESULT hr;

	if (FAILED(hr = __super::BreakConnect())) {
		return hr;
	}

	m_pAsyncReader.Release();

	return S_OK;
}

[[nodiscard]] HRESULT CStreamDriveThruInputPin::CompleteConnect(IPin* const pPin){
	HRESULT hr;

	if (FAILED(hr = __super::CompleteConnect(pPin))) {
		return hr;
	}

	CheckPointer(pPin, E_POINTER);
	m_pAsyncReader = pPin;
	CheckPointer(m_pAsyncReader, E_NOINTERFACE);

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruInputPin::BeginFlush() {
	return E_UNEXPECTED;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruInputPin::EndFlush() {
	return E_UNEXPECTED;
}

//
// CStreamDriveThruOutputPin
//

CStreamDriveThruOutputPin::CStreamDriveThruOutputPin(const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr)
	: CBaseOutputPin{pName, pFilter, pLock, phr, L"Output"}
{
}

CStreamDriveThruOutputPin::~CStreamDriveThruOutputPin()
{
}

[[nodiscard]] HRESULT CStreamDriveThruOutputPin::GetStream(IStream** const ppStream) const {
	CheckPointer(ppStream, E_POINTER);

	*ppStream = nullptr;

	CheckPointer(m_pStream, VFW_E_NOT_CONNECTED);

	(*ppStream = m_pStream)->AddRef();

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruOutputPin::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	CheckPointer(ppv, E_POINTER);

	return
		__super::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] HRESULT CStreamDriveThruOutputPin::DecideBufferSize(IMemAllocator* const pAlloc, ALLOCATOR_PROPERTIES* const pProperties){
	ASSERT(pAlloc);
	ASSERT(pProperties);

	HRESULT hr{ static_cast<HRESULT>(NOERROR) };

	pProperties->cBuffers = 1;
	pProperties->cbBuffer = PACKETSIZE;

	ALLOCATOR_PROPERTIES Actual;
	if (FAILED(hr = pAlloc->SetProperties(pProperties, &Actual))) {
		return hr;
	}

	if (Actual.cbBuffer < pProperties->cbBuffer) {
		return E_FAIL;
	}
	ASSERT(Actual.cBuffers == pProperties->cBuffers);

	return NOERROR;
}

[[nodiscard]] HRESULT CStreamDriveThruOutputPin::CheckMediaType(const CMediaType* const pmt) {
	return pmt->majortype == MEDIATYPE_Stream
		   ? S_OK
		   : E_INVALIDARG;
}

[[nodiscard]] HRESULT CStreamDriveThruOutputPin::GetMediaType(const int iPosition, CMediaType* const pmt) {
	CAutoLock cAutoLock(m_pLock);

	if (iPosition < 0) {
		return E_INVALIDARG;
	}
	if (iPosition > 0) {
		return VFW_S_NO_MORE_ITEMS;
	}

	pmt->majortype = MEDIATYPE_Stream;
	pmt->subtype = GUID_NULL;
	pmt->formattype = GUID_NULL;
	pmt->SetSampleSize(PACKETSIZE);

	return S_OK;
}

[[nodiscard]] HRESULT CStreamDriveThruOutputPin::CheckConnect(IPin* const pPin){
	HRESULT hr;

	if (FAILED(hr = __super::CheckConnect(pPin))) {
		return hr;
	}

	if (!CComQIPtr<IStream>(pPin)) {
		return E_NOINTERFACE;
	}

	return S_OK;
}

[[nodiscard]] HRESULT CStreamDriveThruOutputPin::BreakConnect() {
	HRESULT hr;

	if (FAILED(hr = __super::BreakConnect())) {
		return hr;
	}

	m_pStream.Release();

	return S_OK;
}

[[nodiscard]] HRESULT CStreamDriveThruOutputPin::CompleteConnect(IPin* const pPin){
	HRESULT hr;

	if (FAILED(hr = __super::CompleteConnect(pPin))) {
		return hr;
	}

	CheckPointer(pPin, E_POINTER);
	m_pStream = pPin;
	CheckPointer(m_pStream, E_NOINTERFACE);

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruOutputPin::BeginFlush() {
	return E_UNEXPECTED;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruOutputPin::EndFlush() {
	return E_UNEXPECTED;
}

[[nodiscard]] STDMETHODIMP CStreamDriveThruOutputPin::Notify([[maybe_unused]] IBaseFilter* const pSender, [[maybe_unused]] const Quality q) {
	return E_NOTIMPL;
}
