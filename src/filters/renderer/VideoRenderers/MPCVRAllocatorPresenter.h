/*
 * (C) 2019-2023 see Authors.txt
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

#pragma once

#include <cstddef>


#include "AllocatorCommon.h"
#include "AllocatorPresenterImpl.h"
#include "SubPic/ISubRender.h"
#include <d3d11_1.h>
#include "SubPic/ISubRender11.h"

namespace DSObjects
{
	class CMPCVRAllocatorPresenter
		: public CAllocatorPresenterImpl
		, ISubRenderCallback4
		, ISubRender11Callback
		, IMediaSideData
	{
		CComPtr<IUnknown> m_pMPCVR;
		bool m_bMPCVRFullscreenControl{ false };

	public:
		CMPCVRAllocatorPresenter(const HWND hWnd, HRESULT& hr, CString& _Error);
		virtual ~CMPCVRAllocatorPresenter();

		DECLARE_IUNKNOWN
		[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv)override;

		// IMediaSideData
		[[nodiscard]] STDMETHODIMP SetSideData(const GUID guidType, const BYTE * const pData, const std::size_t size)override;
		[[nodiscard]] STDMETHODIMP GetSideData(const GUID guidType, const BYTE ** const pData, std::size_t * const pSize)override;

		// ISubRenderCallback
		[[nodiscard]] STDMETHODIMP SetDevice(IDirect3DDevice9* const pD3DDev)override;
		[[nodiscard]] STDMETHODIMP Render(const REFERENCE_TIME rtStart, const int left, const int top, const int right,
							const int bottom, const int width, const int height)override   {
			return RenderEx(rtStart, 0, 0, left, top, right, bottom, width, height);
		};

		// ISubRenderCallback2
		[[nodiscard]] STDMETHODIMP RenderEx(const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop, const REFERENCE_TIME atpf,
							  const int left, const int top, const int right, const int bottom, const int width, const int height)override   {
			return RenderEx2(rtStart, rtStop, atpf, { left, top, right, bottom },
			{ left, top, right, bottom }, { 0, 0, width, height });
		};

		// ISubRenderCallback3
		[[nodiscard]] STDMETHODIMP RenderEx2(const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop,
							   const REFERENCE_TIME atpf, const RECT croppedVideoRect,
							   const RECT originalVideoRect, const RECT viewportRect,
							   const double videoStretchFactor = 1.0)override   {
			return RenderEx3(rtStart, rtStop, atpf, croppedVideoRect, originalVideoRect, viewportRect, videoStretchFactor);
		}

		// ISubRenderCallback4
		[[nodiscard]] STDMETHODIMP RenderEx3(const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop,
							   const REFERENCE_TIME atpf, const RECT croppedVideoRect,
							   const RECT originalVideoRect, const RECT viewportRect,
							   const double videoStretchFactor = 1.0,
							   const int xOffsetInPixels = 0, const DWORD flags = 0U)override;


		// ISubRender11Callback
		[[nodiscard]] STDMETHODIMP SetDevice11(ID3D11Device* const pD3DDev);

		[[nodiscard]] STDMETHODIMP Render11(const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop,
							  const REFERENCE_TIME atpf, const RECT croppedVideoRect,
							  const RECT originalVideoRect, const RECT viewportRect,
							  const double videoStretchFactor = 1.0,
							  const int xOffsetInPixels = 0, const DWORD flags = 0U)override;

		// IAllocatorPresenter
		[[nodiscard]] STDMETHODIMP CreateRenderer(IUnknown** const ppRenderer)override;
		STDMETHODIMP_(CLSID) GetAPCLSID() override;
		STDMETHODIMP_(SIZE) GetVideoSize() override;
		STDMETHODIMP_(SIZE) GetVideoSizeAR() override;
		STDMETHODIMP_(void) SetPosition(const RECT w, const RECT v) override;
		[[nodiscard]] STDMETHODIMP SetRotation(const int rotation)override;
		STDMETHODIMP_(int) GetRotation() override;
		[[nodiscard]] STDMETHODIMP SetFlip(const bool flip)override;
		STDMETHODIMP_(bool) GetFlip() override;
		STDMETHODIMP_(bool) Paint(const bool bAll) override;
		[[nodiscard]] STDMETHODIMP GetDIB(BYTE* const lpDib, DWORD* const size)override;
		[[nodiscard]] STDMETHODIMP GetDisplayedImage(LPVOID* const dibImage)override;
		STDMETHODIMP_(int) GetPixelShaderMode() override;
		[[nodiscard]] STDMETHODIMP ClearPixelShaders(const int target)override;
		[[nodiscard]] STDMETHODIMP AddPixelShader(const int target, const LPCWSTR name, const LPCSTR profile, const LPCSTR sourceCode)override;
		STDMETHODIMP_(bool) IsRendering() override;
		STDMETHODIMP_(void) SetStereo3DSettings(Stereo3DSettings* const pStereo3DSets) override;
		STDMETHODIMP_(void) SetExtraSettings(ExtraRendererSettings* const pExtraSets) override;
		STDMETHODIMP_(void) SetSubPicProvider(ISubPicProvider* const pSubPicProvider) override;
	};
}
