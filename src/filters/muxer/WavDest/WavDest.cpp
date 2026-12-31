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

#include "ExtLib/BaseClasses/streams.h"
#include <aviriff.h>
#include "WavDest.h"
#include "DSUtil/DSUtil.h"

#ifdef REGISTER_FILTER

const AMOVIESETUP_MEDIATYPE sudPinTypesIn[] = {
	{&MEDIATYPE_Audio, &MEDIASUBTYPE_WAVE},
};

const AMOVIESETUP_MEDIATYPE sudPinTypesOut[] = {
	{&MEDIATYPE_Stream, &MEDIASUBTYPE_WAVE},
};

const AMOVIESETUP_PIN sudpPins[] = {
	{const_cast<LPWSTR>(L"Input"), FALSE, FALSE, FALSE, FALSE, &CLSID_NULL, nullptr, std::size(sudPinTypesIn), sudPinTypesIn},
	{const_cast<LPWSTR>(L"Output"), FALSE, TRUE, FALSE, FALSE, &CLSID_NULL, nullptr, std::size(sudPinTypesOut), sudPinTypesOut}
};

const AMOVIESETUP_FILTER sudFilter[] = {
	{&__uuidof(CWavDestFilter), WavDestName, MERIT_DO_NOT_USE, std::size(sudpPins), sudpPins, CLSID_LegacyAmFilterCategory}
};

CFactoryTemplate g_Templates[] = {
	{L"WavDest", &__uuidof(CWavDestFilter), CreateInstance<CWavDestFilter>, nullptr, &sudFilter[0]}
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
// CWavDestFilter
//

CWavDestFilter::CWavDestFilter(const LPUNKNOWN pUnk, HRESULT* const phr)
	: CTransformFilter{L"WavDest filter", pUnk, __uuidof(this)}
{
	if (CWavDestOutputPin* pOut{ DNew CWavDestOutputPin(this, phr) }) {
		if (SUCCEEDED(*phr)) {
			m_pOutput = pOut;
		} else {
			delete pOut;
		}
	} else {
		*phr = E_OUTOFMEMORY;
		return;
	}

	if (CTransformInputPin* pIn{ DNew CTransformInputPin(L"Transform input pin", this, phr, L"In") }) {
		if (SUCCEEDED(*phr)) {
			m_pInput = pIn;
		} else {
			delete pIn;
		}
	} else {
		*phr = E_OUTOFMEMORY;
		return;
	}
}

CWavDestFilter::~CWavDestFilter()
{
}

[[nodiscard]] HRESULT CWavDestFilter::CheckTransform(const CMediaType* const mtIn, [[maybe_unused]] const CMediaType* const mtOut){
	return CheckInputType(mtIn);
}

[[nodiscard]] HRESULT CWavDestFilter::Receive(IMediaSample* const pSample){
	const ULONG cbOld{ static_cast<ULONG>(m_cbWavData) };
	const HRESULT hr{ static_cast<HRESULT>(CTransformFilter::Receive(pSample)) };

	// don't update the count if Deliver() downstream fails.
	if (hr != S_OK) {
		m_cbWavData = cbOld;
	}

	return hr;
}

[[nodiscard]] HRESULT CWavDestFilter::Transform(IMediaSample* const pIn, IMediaSample* const pOut){
	REFERENCE_TIME rtStart, rtEnd;

	const HRESULT hr{ static_cast<HRESULT>(Copy(pIn, pOut)) };
	if (FAILED(hr)) {
		return hr;
	}

	// Prepare it for writing
	const LONG lActual{ static_cast<LONG>(pOut->GetActualDataLength()) };

	if (m_cbWavData + m_cbHeader + lActual < m_cbWavData + m_cbHeader) { // overflow
		return E_FAIL;
	}

	rtStart = m_cbWavData + m_cbHeader;
	rtEnd = rtStart + lActual;
	m_cbWavData += lActual;

	EXECUTE_ASSERT(pOut->SetTime(&rtStart, &rtEnd) == S_OK);

	return S_OK;
}

[[nodiscard]] HRESULT CWavDestFilter::Copy(IMediaSample* const pSource, IMediaSample* const pDest) const   {
	BYTE* pSourceBuffer, * pDestBuffer;
	const long lSourceSize{ static_cast<long>(pSource->GetActualDataLength()) };

#ifdef _DEBUG
	const long lDestSize{ static_cast<long>(pDest->GetSize()) };
	ASSERT(lDestSize >= lSourceSize);
#endif

	if ((FAILED(pSource->GetPointer(&pSourceBuffer))) || !pSourceBuffer) {
		return E_FAIL;
	}
	if ((FAILED(pDest->GetPointer(&pDestBuffer))) || !pDestBuffer) {
		return E_FAIL;
	}

	std::memcpy(reinterpret_cast<PVOID>(pDestBuffer), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(pSourceBuffer))), lSourceSize);

	// Copy the sample times

	REFERENCE_TIME rtTimeStart, rtTimeEnd;
	if (SUCCEEDED(pSource->GetTime(&rtTimeStart, &rtTimeEnd))) {
		pDest->SetTime(&rtTimeStart, &rtTimeEnd);
	}

	LONGLONG rtMediaStart, rtMediaEnd;
	if (SUCCEEDED(pSource->GetMediaTime(&rtMediaStart, &rtMediaEnd))) {
		pDest->SetMediaTime(&rtMediaStart, &rtMediaEnd);
	}

	// Copy the media type
	AM_MEDIA_TYPE* pMediaType;
	if ((SUCCEEDED(pSource->GetMediaType(&pMediaType))) && pMediaType) {
		pDest->SetMediaType(pMediaType);
		DeleteMediaType(pMediaType);
	}

	// Copy the actual data length
	const long lDataLength{ static_cast<long>(pSource->GetActualDataLength()) };
	pDest->SetActualDataLength(lDataLength);

	return NOERROR;
}

[[nodiscard]] HRESULT CWavDestFilter::CheckInputType(const CMediaType* const mtIn) {
	return mtIn->formattype == FORMAT_WaveFormatEx ? S_OK : S_FALSE;
}

[[nodiscard]] HRESULT CWavDestFilter::GetMediaType(const int iPosition, CMediaType* const pMediaType) {
	ASSERT((iPosition == 0) || (iPosition == 1));

	if (iPosition == 0) {
		pMediaType->SetType(&MEDIATYPE_Stream);
		pMediaType->SetSubtype(&MEDIASUBTYPE_WAVE);
		return S_OK;
	}

	return VFW_S_NO_MORE_ITEMS;
}

[[nodiscard]] HRESULT CWavDestFilter::DecideBufferSize(IMemAllocator* const pAlloc, ALLOCATOR_PROPERTIES* const pProperties){
	if (m_pInput->IsConnected() == FALSE) {
		return E_UNEXPECTED;
	}

	ASSERT(pAlloc);
	ASSERT(pProperties);

	HRESULT hr{ static_cast<HRESULT>(NOERROR) };

	pProperties->cBuffers = 1;
	pProperties->cbAlign = 1;

	CComPtr<IMemAllocator> pInAlloc;
	ALLOCATOR_PROPERTIES InProps;
	if ((SUCCEEDED(hr = m_pInput->GetAllocator(&pInAlloc)))
			&& (SUCCEEDED(hr = pInAlloc->GetProperties(&InProps)))) {
		pProperties->cbBuffer = InProps.cbBuffer;
	} else {
		return hr;
	}

	ASSERT(pProperties->cbBuffer);

	ALLOCATOR_PROPERTIES Actual;
	if (FAILED(hr = pAlloc->SetProperties(pProperties, &Actual))) {
		return hr;
	}

	ASSERT(Actual.cBuffers == 1);

	if ((pProperties->cBuffers > Actual.cBuffers)
			|| (pProperties->cbBuffer > Actual.cbBuffer)) {
		return E_FAIL;
	}

	return NOERROR;
}

// Compute the header size to allow space for us to write it at the end.
//
// 00000000    RIFF (00568BFE) 'WAVE'
// 0000000C        fmt  (00000010)
// 00000024        data (00568700)
// 0056872C
//

[[nodiscard]] HRESULT CWavDestFilter::StartStreaming() {
	// leave space for the header
	m_cbHeader = sizeof(RIFFLIST) +
				 sizeof(RIFFCHUNK) +
				 m_pInput->CurrentMediaType().FormatLength() +
				 sizeof(RIFFCHUNK);

	m_cbWavData = 0;

	return S_OK;
}

[[nodiscard]] HRESULT CWavDestFilter::StopStreaming() {
	IStream* pStream;
	if (m_pOutput->IsConnected() == FALSE) {
		return E_FAIL;
	}

	IPin* const pDwnstrmInputPin{ m_pOutput->GetConnected() };

	if (!pDwnstrmInputPin) {
		return E_FAIL;
	}

	HRESULT hr{ static_cast<HRESULT>((reinterpret_cast<IMemInputPin*>(const_cast<void*>(static_cast<const void*>(pDwnstrmInputPin))))->QueryInterface(IID_PPV_ARGS(&pStream))) };
	if (SUCCEEDED(hr)) {
		const auto pb{ std::make_unique<BYTE[]>(m_cbHeader) };

		RIFFLIST* const pRiffWave{ reinterpret_cast<RIFFLIST*>(const_cast<void*>(static_cast<const void*>(pb.get()))) };
		RIFFCHUNK* const pRiffFmt{ reinterpret_cast<RIFFCHUNK*>(const_cast<void*>(static_cast<const void*>((pRiffWave + 1)))) };
		RIFFCHUNK* const pRiffData{ reinterpret_cast<RIFFCHUNK*>(const_cast<void*>(static_cast<const void*>(((reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((pRiffFmt + 1))))) + m_pInput->CurrentMediaType().FormatLength())))) };

		pRiffData->fcc = FCC('data');
		pRiffData->cb = m_cbWavData;

		pRiffFmt->fcc = FCC('fmt ');
		pRiffFmt->cb = m_pInput->CurrentMediaType().FormatLength();
		std::memcpy(pRiffFmt + 1, m_pInput->CurrentMediaType().Format(), pRiffFmt->cb);

		pRiffWave->fcc = FCC('RIFF');
		pRiffWave->cb = m_cbWavData + m_cbHeader - sizeof(RIFFCHUNK);
		pRiffWave->fccListType = FCC('WAVE');

		LARGE_INTEGER li;
		li.QuadPart = 0;

		hr = pStream->Seek(li, STREAM_SEEK_SET, 0);
		if (SUCCEEDED(hr)) {
			hr = pStream->Write(pb.get(), m_cbHeader, 0);
		}
		pStream->Release();
	}

	return hr;
}

CWavDestOutputPin::CWavDestOutputPin(CTransformFilter* const pFilter, HRESULT* const phr)
	: CTransformOutputPin{L"WavDest output pin", pFilter, phr, L"Out"}
{
}

[[nodiscard]] STDMETHODIMP CWavDestOutputPin::EnumMediaTypes(IEnumMediaTypes** const ppEnum){
	return CBaseOutputPin::EnumMediaTypes(ppEnum);
}

[[nodiscard]] HRESULT CWavDestOutputPin::CheckMediaType(const CMediaType* const pmt) {
	if ((pmt->majortype == MEDIATYPE_Stream) && (pmt->subtype == MEDIASUBTYPE_WAVE)) {
		return S_OK;
	} else {
		return S_FALSE;
	}
}
