/*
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
#include <cmath>
#include <cstdint>

#include <dxva2_guids.h>
#include "DXVA2Decoder.h"
#include "../MPCVideoDec.h"
#include "DXVAAllocator.h"
#include "../FfmpegContext.h"
#include "DSUtil/DSUtil.h"

#define FF_DXVA2_WORKAROUND_SCALING_LIST_ZIGZAG 1 ///< Work around for DXVA2/Direct3D11 and old UVD/UVD+ ATI video cards
#define FF_DXVA2_WORKAROUND_INTEL_CLEARVIDEO    2 ///< Work around for DXVA2/Direct3D11 and old Intel GPUs with ClearVideo interface

extern "C" {
	#include <ExtLib/ffmpeg/libavcodec/avcodec.h>
	#include <ExtLib/ffmpeg/libavcodec/dxva2.h>
}

CDXVA2Decoder::CDXVA2Decoder(CMPCVideoDecFilter* const pFilter, IDirectXVideoDecoder* const pDirectXVideoDec, const GUID* const guidDecoder, DXVA2_ConfigPictureDecode* const pDXVA2Config, LPDIRECT3DSURFACE9* const ppD3DSurface, const UINT numSurfaces)
	: m_pDirectXVideoDec{pDirectXVideoDec}
	, m_guidDecoder{*guidDecoder}
	, m_pFilter{pFilter}
	, m_nNumSurfaces{numSurfaces}
{
	std::memset(&m_pD3DSurface, 0, sizeof(m_pD3DSurface));
	for (UINT i{ 0U }; i < m_nNumSurfaces; ++i) {
		m_pD3DSurface[i] = ppD3DSurface[i];
	}

	std::memcpy(&m_DXVA2Config, pDXVA2Config, sizeof(DXVA2_ConfigPictureDecode));

	FillHWContext();
};

void CDXVA2Decoder::FillHWContext() {
	dxva_context *ctx = reinterpret_cast<dxva_context *>(const_cast<void*>(static_cast<const void*>(m_pFilter->m_pAVCtx->hwaccel_context)));
	ctx->cfg           = &m_DXVA2Config;
	ctx->decoder       = m_pDirectXVideoDec;
	ctx->surface       = m_pD3DSurface.data();
	ctx->surface_count = m_nNumSurfaces;

	if ((m_pFilter->m_nPCIVendor == PCIV_Intel) && (m_guidDecoder == DXVA2_H264_VLD_Intel)) {
		ctx->workaround = FF_DXVA2_WORKAROUND_INTEL_CLEARVIDEO;
	} else if (IsATIUVD(m_pFilter->m_nPCIVendor, m_pFilter->m_nPCIDevice)) {
		ctx->workaround = FF_DXVA2_WORKAROUND_SCALING_LIST_ZIGZAG;
	}
}

[[nodiscard]] HRESULT CDXVA2Decoder::DeliverFrame() {
	CheckPointer(m_pFilter->m_pFrame, S_FALSE);
	AVFrame* const pFrame{ m_pFilter->m_pFrame };

	IMediaSample* const pSample{ reinterpret_cast<IMediaSample *>(const_cast<void*>(static_cast<const void*>(pFrame->data[4]))) };
	CheckPointer(pSample, S_FALSE);

	REFERENCE_TIME rtStop, rtStart;
	m_pFilter->GetFrameTimeStamp(pFrame, rtStart, rtStop);
	m_pFilter->UpdateFrameTime(rtStart, rtStop);

	if (rtStart < 0) {
		return S_OK;
	}

	DXVA2_ExtendedFormat dxvaExtFormat{ m_pFilter->GetDXVA2ExtendedFormat(m_pFilter->m_pAVCtx, pFrame) };

	int w, h;
	m_pFilter->GetPictSize(w, h);
	m_pFilter->ReconnectOutput(w, h, false, m_pFilter->GetFrameDuration(), &dxvaExtFormat);

	m_pFilter->SetTypeSpecificFlags(pSample);
	pSample->SetTime(&rtStart, &rtStop);
	pSample->SetMediaTime(nullptr, nullptr);

	bool bSizeChanged{ false };
	LONG biWidth, biHeight = 0;

	CMediaType& mt{ m_pFilter->GetOutputPin()->CurrentMediaType() };
	if (m_pFilter->m_bSendMediaType) {
		AM_MEDIA_TYPE *sendmt = CreateMediaType(&mt);
		BITMAPINFOHEADER *pBMI = nullptr;
		if (sendmt->formattype == FORMAT_VideoInfo) {
			VIDEOINFOHEADER *vih   = reinterpret_cast<VIDEOINFOHEADER *>(const_cast<void*>(static_cast<const void*>(sendmt->pbFormat)));
			pBMI                   = &vih->bmiHeader;
		} else if (sendmt->formattype == FORMAT_VideoInfo2) {
			VIDEOINFOHEADER2 *vih2 = reinterpret_cast<VIDEOINFOHEADER2 *>(const_cast<void*>(static_cast<const void*>(sendmt->pbFormat)));
			pBMI                   = &vih2->bmiHeader;
		} else {
			return E_FAIL;
		}

		biWidth  = pBMI->biWidth;
		biHeight = std::abs(pBMI->biHeight);
		pSample->SetMediaType(sendmt);
		DeleteMediaType(sendmt);
		m_pFilter->m_bSendMediaType = false;
		bSizeChanged = true;
	}

	m_pFilter->AddFrameSideData(pSample, pFrame);

	const HRESULT hr{ static_cast<HRESULT>(m_pFilter->GetOutputPin()->Deliver(pSample)) };

	if (bSizeChanged && biHeight) {
		m_pFilter->NotifyEvent(EC_VIDEO_SIZE_CHANGED, MAKELPARAM(biWidth, std::abs(biHeight)), 0);
	}

	return hr;
}

[[nodiscard]] int CDXVA2Decoder::get_buffer_dxva(AVFrame * const pic) {
	IMediaSample* pSample{ nullptr };
	const HRESULT hr{ static_cast<HRESULT>(m_pFilter->m_pDXVA2Allocator->GetBuffer(&pSample, nullptr, nullptr, 0)) };
	if (FAILED(hr)) {
		DLog(L"DXVA2Allocator->GetBuffer() failed: %s", HR2Str(hr));
		return -1;
	}

	const CComQIPtr<IMPCDXVA2Sample> pMPCDXVA2Sample{ pSample };
	if (!pMPCDXVA2Sample) {
		DLog(L"Something went wrong, it's not CDXVA2Sample");
		SAFE_RELEASE(pSample);
		return -1;
	}

	const int nSurfaceIndex{ static_cast<int>(pMPCDXVA2Sample->GetDXSurfaceId()) };

	LPDIRECT3DSURFACE9 pSurface{ m_pD3DSurface[nSurfaceIndex] };

	std::memset(pic->data, 0, sizeof(pic->data));
	std::memset(pic->linesize, 0, sizeof(pic->linesize));
	std::memset(pic->buf, 0, sizeof(pic->buf));

	pic->data[0] = pic->data[3] = reinterpret_cast<std::uint8_t *>(pSurface);
	pic->data[4] = reinterpret_cast<std::uint8_t *>(const_cast<void*>(static_cast<const void*>(pSample)));

	pic->buf[0]  = av_buffer_create(nullptr, 0, release_buffer_dxva, pSample, 0);

	return 0;
}

void CDXVA2Decoder::release_buffer_dxva(void * const opaque, [[maybe_unused]] std::uint8_t * const data){
	IMediaSample* pSample{ reinterpret_cast<IMediaSample*>(const_cast<void*>(static_cast<const void*>(opaque))) };
	SAFE_RELEASE(pSample);
}
