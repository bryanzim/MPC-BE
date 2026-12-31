/*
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
#include "DXRAllocatorPresenter.h"
#include "SubPic/DX9SubPic.h"
#include "SubPic/SubPicQueueImpl.h"
#include <clsids.h>

using namespace DSObjects;

//
// CDXRAllocatorPresenter
//

CDXRAllocatorPresenter::CDXRAllocatorPresenter(const HWND hWnd, HRESULT& hr, CString &_Error)
	: CAllocatorPresenterImpl{hWnd, hr, &_Error}
{
	if (FAILED(hr)) {
		_Error += L"IAllocatorPresenterImpl failed\n";
		return;
	}

	hr = S_OK;
}

CDXRAllocatorPresenter::~CDXRAllocatorPresenter()
{
	if (m_pSRCB) {
		// nasty, but we have to let it know about our death somehow
		(reinterpret_cast<CSubRenderCallback*>(static_cast<void*>(reinterpret_cast<ISubRenderCallback*>(static_cast<void*>(m_pSRCB)))))->SetDXRAP(nullptr);
	}

	// the order is important here
	m_pSubPicQueue.Release();
	m_pSubPicAllocator.Release();
	m_pDXR.Release();
}

[[nodiscard]] STDMETHODIMP CDXRAllocatorPresenter::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	if ((riid != IID_IUnknown) && m_pDXR) {
		if (SUCCEEDED(m_pDXR->QueryInterface(riid, ppv))) {
			return S_OK;
		}
	}

	return __super::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] HRESULT CDXRAllocatorPresenter::SetDevice(IDirect3DDevice9* const pD3DDev){
	CheckPointer(pD3DDev, E_POINTER);

	InitMaxSubtitleTextureSize(m_SubpicSets.iMaxTexWidth, m_ScreenSize);

	if (m_pSubPicAllocator) {
		m_pSubPicAllocator->ChangeDevice(pD3DDev);
	} else {
		m_pSubPicAllocator = DNew CDX9SubPicAllocator(pD3DDev, m_maxSubtitleTextureSize, 'DXR');
		if (!m_pSubPicAllocator) {
			return E_FAIL;
		}
	}

	HRESULT hr{ static_cast<HRESULT>(S_OK) };
	if (!m_pSubPicQueue) {
		CAutoLock cAutoLock(this);
		m_pSubPicQueue = m_SubpicSets.nCount > 0
						 ? reinterpret_cast<ISubPicQueue*>(const_cast<void*>(static_cast<const void*>(DNew CSubPicQueue(m_SubpicSets.nCount, !m_SubpicSets.bAnimationWhenBuffering, m_SubpicSets.bAllowDrop, m_pSubPicAllocator, &hr))))
						 : reinterpret_cast<ISubPicQueue*>(const_cast<void*>(static_cast<const void*>(DNew CSubPicQueueNoThread(!m_SubpicSets.bAnimationWhenBuffering, m_pSubPicAllocator, &hr))));
	} else {
		m_pSubPicQueue->Invalidate();
	}
	if (!m_pSubPicQueue || FAILED(hr)) {
		return E_FAIL;
	}

	if (m_pSubPicProvider) {
		m_pSubPicQueue->SetSubPicProvider(m_pSubPicProvider);
	}

	return S_OK;
}

[[nodiscard]] HRESULT CDXRAllocatorPresenter::Render(
	const REFERENCE_TIME rtStart, [[maybe_unused]] const REFERENCE_TIME rtStop, const REFERENCE_TIME atpf,
	const int left, const int top, const int right, const int bottom, const int width, const int height) {
	CRect wndRect{0, 0, width, height};
	CRect videoRect{left, top, right, bottom};
	__super::SetPosition(wndRect, videoRect); // needed? should be already set by the player
	SetTime(rtStart);
	if ((atpf > 0) && m_pSubPicQueue) {
		m_pSubPicQueue->SetFPS(10000000.0 / atpf);
	}

	AlphaBltSubPic(wndRect, videoRect);

	return S_OK;
}

// IAllocatorPresenter

[[nodiscard]] STDMETHODIMP CDXRAllocatorPresenter::CreateRenderer(IUnknown** const ppRenderer){
	CheckPointer(ppRenderer, E_POINTER);

	if (m_pDXR) {
		return E_UNEXPECTED;
	}
	m_pDXR.CoCreateInstance(CLSID_DXR, GetOwner());
	if (!m_pDXR) {
		return E_FAIL;
	}

	const CComQIPtr<ISubRender> pSR{m_pDXR};
	if (!pSR) {
		m_pDXR.Release();
		return E_FAIL;
	}

	m_pSRCB = DNew CSubRenderCallback(this);
	if (FAILED(pSR->SetCallback(m_pSRCB))) {
		m_pDXR.Release();
		return E_FAIL;
	}

	(*ppRenderer = reinterpret_cast<IUnknown*>(const_cast<void*>(static_cast<const void*>(reinterpret_cast<INonDelegatingUnknown*>(const_cast<void*>(static_cast<const void*>((this))))))))->AddRef();

	MONITORINFO mi;
	mi.cbSize = sizeof(MONITORINFO);
	if (::GetMonitorInfoW(::MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST), &mi)) {
		m_ScreenSize.SetSize(mi.rcMonitor.right-mi.rcMonitor.left, mi.rcMonitor.bottom-mi.rcMonitor.top);
	}

	return S_OK;
}

STDMETHODIMP_(CLSID) CDXRAllocatorPresenter::GetAPCLSID()
{
	return CLSID_DXRAllocatorPresenter;
}

STDMETHODIMP_(void) CDXRAllocatorPresenter::SetPosition(const RECT w, const RECT v)
{
	if (CComQIPtr<IBasicVideo> pBV{ m_pDXR.p }) {
		pBV->SetDefaultSourcePosition();
		pBV->SetDestinationPosition(v.left, v.top, v.right - v.left, v.bottom - v.top);
	}

	if (CComQIPtr<IVideoWindow> pVW{ m_pDXR.p }) {
		pVW->SetWindowPosition(w.left, w.top, w.right - w.left, w.bottom - w.top);
	}
}

STDMETHODIMP_(SIZE) CDXRAllocatorPresenter::GetVideoSize()
{
	SIZE size {0, 0};
	if (CComQIPtr<IBasicVideo> pBV{ m_pDXR.p }) {
		// Final size of the video, after all scaling and cropping operations
		// This is also aspect ratio adjusted
		pBV->GetVideoSize(&size.cx, &size.cy);
	}
	return size;
}

STDMETHODIMP_(SIZE) CDXRAllocatorPresenter::GetVideoSizeAR()
{
	SIZE size {0, 0};
	if (CComQIPtr<IBasicVideo2> pBV2{ m_pDXR.p }) {
		pBV2->GetPreferredAspectRatio(&size.cx, &size.cy);
	}
	return size;
}

[[nodiscard]] STDMETHODIMP CDXRAllocatorPresenter::GetDIB(BYTE* const lpDib, DWORD* const size){
	HRESULT hr{ static_cast<HRESULT>(E_NOTIMPL) };
	if (CComQIPtr<IBasicVideo> pBV{ m_pDXR.p }) {
		hr = pBV->GetCurrentImage(reinterpret_cast<long*>(const_cast<void*>(static_cast<const void*>(size))), reinterpret_cast<long*>(const_cast<void*>(static_cast<const void*>(lpDib))));
	}
	return hr;
}
