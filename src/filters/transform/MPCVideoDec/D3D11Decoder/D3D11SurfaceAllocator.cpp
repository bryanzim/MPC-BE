/*
 *      Copyright (C) 2019 Hendrik Leppkes
 *      http://www.1f0.de
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License along
 *  with this program; if not, write to the Free Software Foundation, Inc.,
 *  51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */

#include "stdafx.h"
#include <cstdint>

#include "DSUtil/DSUtil.h"
#include "D3D11SurfaceAllocator.h"
#include "D3D11Decoder.h"

extern "C"
{
#include "libavutil/hwcontext.h"
}

CD3D11MediaSample::CD3D11MediaSample(CD3D11SurfaceAllocator * const pAllocator, AVFrame * const pFrame, HRESULT * const phr)
    : CMediaSampleSideData{NAME("CD3D11MediaSample"), reinterpret_cast<CBaseAllocator *>(const_cast<void*>(static_cast<const void*>(pAllocator))), phr, nullptr, 0}
    , m_pFrame{pFrame}
{
    ASSERT(m_pFrame && (m_pFrame->format == AV_PIX_FMT_D3D11));
    pAllocator->AddRef();

    m_pAllocatorCookie = pAllocator->m_pFramesCtx;
}

CD3D11MediaSample::~CD3D11MediaSample()
{
    av_frame_free(&m_pFrame);
    SAFE_RELEASE(m_pAllocator);
}

// Note: CMediaSample does not derive from CUnknown, so we cannot use the
//		DECLARE_IUNKNOWN macro that is used by most of the filter classes.

[[nodiscard]] STDMETHODIMP CD3D11MediaSample::QueryInterface(REFIID riid, __deref_out void ** const ppv){
    CheckPointer(ppv, E_POINTER);
    ValidateReadWritePtr(ppv, sizeof(PVOID));

    if (riid == __uuidof(IMediaSampleD3D11))
    {
        return GetInterface(reinterpret_cast<IMediaSampleD3D11 *>(const_cast<void*>(static_cast<const void*>(this))), ppv);
    }
    else
    {
        return __super::QueryInterface(riid, ppv);
    }
}

STDMETHODIMP_(ULONG) CD3D11MediaSample::AddRef()
{
    return __super::AddRef();
}

STDMETHODIMP_(ULONG) CD3D11MediaSample::Release()
{
    // Return a temporary variable for thread safety.
    const ULONG cRef{ static_cast<ULONG>(__super::Release()) };
    return cRef;
}

[[nodiscard]] STDMETHODIMP CD3D11MediaSample::GetD3D11Texture(const int nView, ID3D11Texture2D ** const ppTexture, UINT * const pArraySlice){
    CheckPointer(ppTexture, E_POINTER);
    CheckPointer(pArraySlice, E_POINTER);

    // only view 0 is implemented at this time
    if (nView != 0)
        { return E_INVALIDARG; }

    if (m_pFrame)
    {
        *ppTexture = reinterpret_cast<ID3D11Texture2D *>(const_cast<void*>(static_cast<const void*>(m_pFrame->data[0])));
        *pArraySlice = static_cast<UINT>(reinterpret_cast<std::intptr_t>(m_pFrame->data[1]));

        (*ppTexture)->AddRef();

        return S_OK;
    }

    return E_FAIL;
}

static void bufref_release_sample(void * const opaque, [[maybe_unused]] std::uint8_t * const data){
    CD3D11MediaSample *pSample = reinterpret_cast<CD3D11MediaSample *>(const_cast<void*>(static_cast<const void*>(opaque)));
    pSample->Release();
}

[[nodiscard]] STDMETHODIMP CD3D11MediaSample::GetAVFrameBuffer(AVFrame * const pFrame){
    CheckPointer(pFrame, E_POINTER);

    // reference bufs
    for (int i{ 0 }; i < AV_NUM_DATA_POINTERS; ++i)
    {
        // copy existing refs
        if (m_pFrame->buf[i])
        {
            pFrame->buf[i] = av_buffer_ref(m_pFrame->buf[i]);
            if (pFrame->buf[i] == 0)
                { return E_OUTOFMEMORY; }
        }
        else
        {
            // and add a ref to this sample
            pFrame->buf[i] = av_buffer_create(reinterpret_cast<std::uint8_t *>(const_cast<void*>(static_cast<const void*>(this))), 1, bufref_release_sample, this, 0);
            if (pFrame->buf[i] == 0)
                { return E_OUTOFMEMORY; }

            AddRef();
            break;
        }
    }

    // ref the hwframes ctx
    pFrame->hw_frames_ctx = av_buffer_ref(m_pFrame->hw_frames_ctx);

    // copy data into the new frame
    pFrame->data[0] = m_pFrame->data[0];
    pFrame->data[1] = m_pFrame->data[1];
    pFrame->data[3] = reinterpret_cast<std::uint8_t *>(const_cast<void*>(static_cast<const void*>(this)));

    pFrame->format = AV_PIX_FMT_D3D11;

    return S_OK;
}

CD3D11SurfaceAllocator::CD3D11SurfaceAllocator(CD3D11Decoder* const pDec, HRESULT * const phr)
    : CBaseAllocator{L"CD3D11SurfaceAllocator", nullptr, phr}
    , m_pDec{pDec}
{
}

[[nodiscard]] HRESULT CD3D11SurfaceAllocator::Alloc(void) {
    DLog(L"CD3D11SurfaceAllocator::Alloc()");
    HRESULT hr{ static_cast<HRESULT>(S_OK) };

    CAutoLock cObjectLock(this);

    if (m_pDec == nullptr)
        { return E_FAIL; }

    hr = __super::Alloc();
    if (FAILED(hr))
        { return hr; }

    // free old resources
    // m_pDec->FlushFromAllocator();
    Free();

    // get the frames context from the decoder
    AVBufferRef *pDecoderFramesCtx = m_pDec->m_pFramesCtx;
    if (pDecoderFramesCtx == nullptr)
        { return S_FALSE; }

    m_pFramesCtx = av_buffer_ref(pDecoderFramesCtx);
    if (m_pFramesCtx == nullptr)
        { return E_FAIL; }

    // create samples
    for (int i{ 0 }; i < m_lCount; ++i)
    {
        AVFrame *pFrame = av_frame_alloc();
        const int ret{ static_cast<int>(av_hwframe_get_buffer(m_pFramesCtx, pFrame, 0)) };
        if (ret < 0)
        {
            av_frame_free(&pFrame);
            Free();
            return E_FAIL;
        }

        CD3D11MediaSample *pSample = new CD3D11MediaSample(this, pFrame, &hr);
        if ((pSample == nullptr) || FAILED(hr))
        {
            delete pSample;
            Free();
            return E_FAIL;
        }

        m_lFree.Add(pSample);
    }

    m_lAllocated = m_lCount;
    m_bChanged = FALSE;

    return S_OK;
}

void CD3D11SurfaceAllocator::Free(void) {
    CAutoLock lock(this);
    CMediaSample *pSample = nullptr;

    do
    {
        pSample = m_lFree.RemoveHead();
        if (pSample)
        {
            delete pSample;
        }
    } while (pSample);

    m_lAllocated = 0;
    av_buffer_unref(&m_pFramesCtx);
}

[[nodiscard]] STDMETHODIMP CD3D11SurfaceAllocator::ReleaseBuffer(IMediaSample * const pSample){
    CD3D11MediaSample *pD3D11Sample = dynamic_cast<CD3D11MediaSample *>(pSample);
    if (pD3D11Sample && (pD3D11Sample->m_pAllocatorCookie != m_pFramesCtx))
    {
        DLog(L"CD3D11SurfaceAllocator::ReleaseBuffer: Freeing late sample");
        delete pD3D11Sample;
        return S_OK;
    }
    else
    {
        return __super::ReleaseBuffer(pSample);
    }
}

STDMETHODIMP_(void) CD3D11SurfaceAllocator::ForceDecommit()
{
    {
        CAutoLock lock(this);

        if (m_bCommitted || !m_bDecommitInProgress)
            { return; }

        // actually free all the samples that are already back
        Free();

        // finish decommit, so that Alloc works again
        m_bDecommitInProgress = FALSE;
    }

    if (m_pNotify)
    {
        m_pNotify->NotifyRelease();
    }

    // alloc holds one reference, we need free that here
    Release();
}
