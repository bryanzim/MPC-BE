/*
*      Copyright (C) 2017-2019 Hendrik Leppkes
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
*
*  Adaptation for MPC-BE (C) 2021 Alexandr Vodiannikov aka "Aleksoid1978" (Aleksoid1978@mail.ru)
*/

#pragma once

#include <d3d11.h>
#include <dxgi.h>
#include "./D3D11Decoder/D3D11SurfaceAllocator.h"

class CMPCVideoDecFilter;
struct AVCodecContext;
struct AVD3D11VAContext;
struct AVBufferRef;

class CD3D11Decoder
{
public:
	explicit CD3D11Decoder(CMPCVideoDecFilter* const pFilter);
	virtual ~CD3D11Decoder();

	[[nodiscard]] HRESULT Init();

	void AdditionaDecoderInit(AVCodecContext* const c);
	void PostInitDecoder(AVCodecContext* const c);

	[[nodiscard]] HRESULT PostConnect(AVCodecContext* const c, IPin* const pPin);
	[[nodiscard]] HRESULT DeliverFrame();

	[[nodiscard]] HRESULT InitAllocator(IMemAllocator ** const ppAlloc);

	[[nodiscard]] constexpr GUID* GetDecoderGuid() noexcept { return m_DecoderGUID != GUID_NULL ? &m_DecoderGUID : nullptr; }
	[[nodiscard]] constexpr DXGI_ADAPTER_DESC* GetAdapterDesc() noexcept { return &m_AdapterDesc; }

private:
	friend class CD3D11SurfaceAllocator;
	CMPCVideoDecFilter *m_pFilter = nullptr;

	struct {
		HMODULE d3d11lib;
		PFN_D3D11_CREATE_DEVICE mD3D11CreateDevice;
	} m_dxLib{};

	DXGI_ADAPTER_DESC m_AdapterDesc{};

	CD3D11SurfaceAllocator* m_pAllocator{ nullptr };

	AVBufferRef* m_pDevCtx{ nullptr };
	AVBufferRef* m_pFramesCtx{ nullptr };

	D3D11_VIDEO_DECODER_CONFIG m_DecoderConfig{};
	ID3D11VideoDecoder* m_pDecoder{ nullptr };

	int m_nOutputViews{ 0 };
	ID3D11VideoDecoderOutputView** m_pOutputViews{ nullptr };

	DWORD m_dwSurfaceWidth{ 0U };
	DWORD m_dwSurfaceHeight{ 0U };
	DWORD m_dwSurfaceCount{ 0U };
	DXGI_FORMAT m_SurfaceFormat{ DXGI_FORMAT_UNKNOWN };
	GUID m_DecoderGUID{ GUID_NULL };

	[[nodiscard]] HRESULT CreateD3D11Device(const UINT nDeviceIndex, ID3D11Device** const ppDevice, DXGI_ADAPTER_DESC* const pDesc);
	[[nodiscard]] HRESULT CreateD3D11Decoder(AVCodecContext* const c);
	[[nodiscard]] HRESULT AllocateFramesContext(AVCodecContext* const c, const int width, const int height, const enum AVPixelFormat format, const int nSurfaces, AVBufferRef** const pFramesCtx);

	[[nodiscard]] HRESULT FindVideoServiceConversion(AVCodecContext* const c, const enum AVCodecID codec, const int profile, const DXGI_FORMAT surface_format, GUID* const input);
	[[nodiscard]] HRESULT FindDecoderConfiguration(AVCodecContext* const c, const D3D11_VIDEO_DECODER_DESC* const desc, D3D11_VIDEO_DECODER_CONFIG* const pConfig) const;

	[[nodiscard]] HRESULT ReInitD3D11Decoder(AVCodecContext* const c);

	void DestroyDecoder(const bool bFull);

	void FillHWContext(AVD3D11VAContext* const ctx);

	static enum AVPixelFormat get_d3d11_format(struct AVCodecContext* const s, const enum AVPixelFormat* const pix_fmts);
	[[nodiscard]] static int get_d3d11_buffer(struct AVCodecContext* const c, AVFrame* const pic, const int flags);
};
