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

#pragma once

#include <d3d11.h>

#include "../DXVADecoder/MediaSampleSideData.h"
#include "ID3DVideoMemoryConfiguration.h"

class CD3D11Decoder;
struct AVFrame;
struct AVBufferRef;

class CD3D11MediaSample
    : public CMediaSampleSideData
    , public IMediaSampleD3D11
{
    friend class CD3D11SurfaceAllocator;

  public:
    CD3D11MediaSample(CD3D11SurfaceAllocator * const pAllocator, AVFrame * const pFrame, HRESULT * const phr);
    virtual ~CD3D11MediaSample();

    // IUnknown
    [[nodiscard]] STDMETHODIMP QueryInterface(REFIID riid, __deref_out void ** const ppv);
    STDMETHODIMP_(ULONG) AddRef();
    STDMETHODIMP_(ULONG) Release();

    // IMediaSample
    [[nodiscard]] STDMETHODIMP GetPointer([[maybe_unused]] BYTE ** const ppBuffer) { return E_NOTIMPL; }

    // IMediaSampleD3D11
    [[nodiscard]] STDMETHODIMP GetD3D11Texture(const int nView, ID3D11Texture2D ** const ppTexture, UINT * const pArraySlice);

    // LAV Interface
    [[nodiscard]] STDMETHODIMP GetAVFrameBuffer(AVFrame * const pFrame);

  private:
    AVFrame *m_pFrame = nullptr;
    void *m_pAllocatorCookie = nullptr;
};

class CD3D11SurfaceAllocator : public CBaseAllocator
{
  public:
    CD3D11SurfaceAllocator(CD3D11Decoder* const pDec, HRESULT * const phr);
    ~CD3D11SurfaceAllocator() = default;

    [[nodiscard]] STDMETHODIMP ReleaseBuffer(IMediaSample * const pSample);

    STDMETHODIMP_(BOOL) DecommitInProgress()
    {
        CAutoLock cal(this);
        return m_bDecommitInProgress;
    }
    STDMETHODIMP_(BOOL) IsCommited()
    {
        CAutoLock cal(this);
        return m_bCommitted;
    }

    STDMETHODIMP_(void) ForceDecommit();

    // LAV interface
    STDMETHODIMP_(void) DecoderDestruct()
    {
        CAutoLock cal(this);
        m_pDec = nullptr;
    }

  protected:
    virtual void Free(void);
    [[nodiscard]] virtual HRESULT Alloc(void);

  private:
    CD3D11Decoder* m_pDec{ nullptr };
    AVBufferRef *m_pFramesCtx = nullptr;

    friend class CD3D11MediaSample;
};
