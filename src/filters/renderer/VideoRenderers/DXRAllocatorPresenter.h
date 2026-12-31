/*
 * (C) 2006-2022 see Authors.txt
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

#include "AllocatorCommon.h"
#include "AllocatorPresenterImpl.h"
#include "SubPic/ISubRender.h"

namespace DSObjects
{
	class CDXRAllocatorPresenter
		: public CAllocatorPresenterImpl
	{
		class CSubRenderCallback : public CUnknown, public ISubRenderCallback, public CCritSec
		{
			CDXRAllocatorPresenter* m_pDXRAP;

		public:
			explicit CSubRenderCallback(CDXRAllocatorPresenter* const pDXRAP)
				: CUnknown{L"CSubRender", nullptr}
				, m_pDXRAP{pDXRAP} {
			}

			DECLARE_IUNKNOWN
			[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv){
				return
					QI(ISubRenderCallback)
					__super::NonDelegatingQueryInterface(riid, ppv);
			}

			void SetDXRAP(CDXRAllocatorPresenter* const pDXRAP) {
				CAutoLock cAutoLock(this);
				m_pDXRAP = pDXRAP;
			}

			// ISubRenderCallback

			[[nodiscard]] STDMETHODIMP SetDevice(IDirect3DDevice9* const pD3DDev){
				CAutoLock cAutoLock(this);
				return m_pDXRAP ? m_pDXRAP->SetDevice(pD3DDev) : E_UNEXPECTED;
			}

			[[nodiscard]] STDMETHODIMP Render(const REFERENCE_TIME rtStart, const int left, const int top, const int right, const int bottom, const int width, const int height) {
				CAutoLock cAutoLock(this);
				return m_pDXRAP ? m_pDXRAP->Render(rtStart, 0, 0, left, top, right, bottom, width, height) : E_UNEXPECTED;
			}

			// ISubRendererCallback2

			[[nodiscard]] STDMETHODIMP RenderEx(const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop, const REFERENCE_TIME AvgTimePerFrame, const int left, const int top, const int right, const int bottom, const int width, const int height) {
				CAutoLock cAutoLock(this);
				return m_pDXRAP ? m_pDXRAP->Render(rtStart, rtStop, AvgTimePerFrame, left, top, right, bottom, width, height) : E_UNEXPECTED;
			}
		};

		CComPtr<IUnknown> m_pDXR;
		CComPtr<ISubRenderCallback> m_pSRCB;
		CSize m_ScreenSize;

	public:
		CDXRAllocatorPresenter(const HWND hWnd, HRESULT& hr, CString &_Error);
		virtual ~CDXRAllocatorPresenter();

		DECLARE_IUNKNOWN
		[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

		[[nodiscard]] HRESULT SetDevice(IDirect3DDevice9* const pD3DDev);
		[[nodiscard]] HRESULT Render(
			const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop, const REFERENCE_TIME atpf,
			const int left, const int top, const int right, const int bottom, const int width, const int height);

		// IAllocatorPresenter
		[[nodiscard]] STDMETHODIMP CreateRenderer(IUnknown** const ppRenderer)override;
		STDMETHODIMP_(CLSID) GetAPCLSID() override;
		STDMETHODIMP_(SIZE) GetVideoSize() override;
		STDMETHODIMP_(SIZE) GetVideoSizeAR() override;
		STDMETHODIMP_(void) SetPosition(const RECT w, const RECT v) override;
		[[nodiscard]] STDMETHODIMP GetDIB(BYTE* const lpDib, DWORD* const size)override;
		STDMETHODIMP_(bool) IsRendering() override {
			return true; // We don't know so we always pretend to be rendering
		}
	};
}
