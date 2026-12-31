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

#include "stdafx.h"
#include <cmath>

#include <wmcodecdsp.h>
#include <moreuuids.h>
#include "DSUtil/PixelUtils.h"
#include "DeinterlacerFilter.h"

CDeinterlacerFilter::CDeinterlacerFilter(const LPUNKNOWN punk, HRESULT* const phr)
	: CTransformFilter{L"CDeinterlacerFilter", punk, __uuidof(CDeinterlacerFilter)}
{
	if (phr) {
		*phr = S_OK;
	}
}

[[nodiscard]] HRESULT CDeinterlacerFilter::CheckConnect([[maybe_unused]] const PIN_DIRECTION dir, IPin* const pPin){
	return GetCLSID(pPin) == __uuidof(*this) ? E_FAIL : S_OK;
}

[[nodiscard]] HRESULT CDeinterlacerFilter::CheckInputType(const CMediaType* const mtIn){
	const auto pBIH{ GetBitmapInfoHeader(mtIn) };

	if (!pBIH || (pBIH->biHeight <= 288)) {
		return E_FAIL;
	}

	return (mtIn->subtype == MEDIASUBTYPE_YUY2) || (mtIn->subtype == MEDIASUBTYPE_UYVY)
		   || (mtIn->subtype == MEDIASUBTYPE_I420) || (mtIn->subtype == MEDIASUBTYPE_YV12) || (mtIn->subtype == MEDIASUBTYPE_IYUV)
		   || (mtIn->subtype == MEDIASUBTYPE_NV12)
		   ? S_OK
		   : E_FAIL;
}

[[nodiscard]] HRESULT CDeinterlacerFilter::CheckTransform(const CMediaType* const mtIn, const CMediaType* const mtOut) {
	return mtIn->subtype == mtOut->subtype ? S_OK : E_FAIL;
}

[[nodiscard]] HRESULT CDeinterlacerFilter::Transform(IMediaSample* const pIn, IMediaSample* const pOut){
	HRESULT hr;

	AM_MEDIA_TYPE* pmt{ nullptr };

	if ((SUCCEEDED(pOut->GetMediaType(&pmt))) && pmt) {
		CMediaType mt{ *pmt };
		m_pOutput->SetMediaType(&mt);
		DeleteMediaType(pmt);
	}

	BYTE* pDataIn{ nullptr };

	if ((FAILED(pIn->GetPointer(&pDataIn))) || !pDataIn) {
		return S_FALSE;
	}

	BYTE* pDataOut{ nullptr };

	if ((FAILED(hr = pOut->GetPointer(&pDataOut))) || !pDataOut) {
		return hr;
	}

	const CMediaType& mtIn{ m_pInput->CurrentMediaType() };
	const CMediaType& mtOut{ m_pOutput->CurrentMediaType() };

	BITMAPINFOHEADER bihIn, bihOut;
	ExtractBIH(&mtIn, &bihIn);
	ExtractBIH(&mtOut, &bihOut);

	const bool fInputFlipped{ static_cast<bool>((bihIn.biHeight >= 0) && (bihIn.biCompression <= 3)) };
	const bool fOutputFlipped{ static_cast<bool>((bihOut.biHeight >= 0) && (bihOut.biCompression <= 3)) };
	const bool fFlip{ static_cast<bool>(fInputFlipped != fOutputFlipped) };

	const int bppIn{ static_cast<int>(!(bihIn.biBitCount&7) ? bihIn.biBitCount : 8) };
	const int bppOut{ static_cast<int>(!(bihOut.biBitCount&7) ? bihOut.biBitCount : 8) };
	int pitchIn{ static_cast<int>(bihIn.biWidth*bppIn>>3) };
	int pitchOut{ static_cast<int>(bihOut.biWidth*bppOut>>3) };

	if (fFlip) {
		pitchOut = -pitchOut;
	}

	if ((mtIn.subtype == MEDIASUBTYPE_YUY2) || (mtIn.subtype == MEDIASUBTYPE_UYVY)) {
		BlendPlane(pDataOut, pDataIn, pitchIn, bihIn.biHeight, pitchOut, pitchIn);
	} else if ((mtIn.subtype == MEDIASUBTYPE_I420) || (mtIn.subtype == MEDIASUBTYPE_YV12) || (mtIn.subtype == MEDIASUBTYPE_IYUV) || (mtIn.subtype == MEDIASUBTYPE_NV12)) {
		BlendPlane(pDataOut, pDataIn, pitchIn, bihIn.biHeight, pitchOut, pitchIn);

		const int sizeIn{ bihIn.biHeight*pitchIn }, sizeOut{ std::abs(bihOut.biHeight)*pitchOut };
		pitchIn /= 2;
		pitchOut /= 2;
		bihIn.biHeight /= 2;
		pDataIn += sizeIn;
		pDataOut += sizeOut;
		BlendPlane(pDataOut, pDataIn, pitchIn, bihIn.biHeight, pitchOut, pitchIn);

		pDataIn += sizeIn/4;
		pDataOut += sizeOut/4;
		BlendPlane(pDataOut, pDataIn, pitchIn, bihIn.biHeight, pitchOut, pitchIn);
	}

	return S_OK;
}

[[nodiscard]] HRESULT CDeinterlacerFilter::DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties){
	if (m_pInput->IsConnected() == FALSE) {
		return E_UNEXPECTED;
	}

	const auto pBIH{ GetBitmapInfoHeader(&m_pOutput->CurrentMediaType()) };
	if (!pBIH) {
		return E_UNEXPECTED;
	}

	pProperties->cBuffers = 1;
	pProperties->cbBuffer = pBIH->biSizeImage;
	pProperties->cbAlign = 1;
	pProperties->cbPrefix = 0;

	HRESULT hr;
	ALLOCATOR_PROPERTIES Actual;

	if (FAILED(hr = pAllocator->SetProperties(pProperties, &Actual))) {
		return hr;
	}

	return (pProperties->cBuffers > Actual.cBuffers) || (pProperties->cbBuffer > Actual.cbBuffer)
		   ? E_FAIL
		   : NOERROR;
}

[[nodiscard]] HRESULT CDeinterlacerFilter::GetMediaType(const int iPosition, CMediaType* const pmt) {
	if (m_pInput->IsConnected() == FALSE) {
		return E_UNEXPECTED;
	}

	if (iPosition < 0) {
		return E_INVALIDARG;
	}

	if (iPosition > 0) {
		return VFW_S_NO_MORE_ITEMS;
	}

	*pmt = m_pInput->CurrentMediaType();

	return S_OK;
}
