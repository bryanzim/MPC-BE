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
#include <cstddef>

#include "madVRAllocatorPresenter.h"
#include "SubPic/DX9SubPic.h"
#include "SubPic/SubPicQueueImpl.h"
#include "Variables.h"
#include <clsids.h>
#include <mvrInterfaces.h>
#include "IPinHook.h"

using namespace DSObjects;

//
// CmadVRAllocatorPresenter
//

CmadVRAllocatorPresenter::CmadVRAllocatorPresenter(const HWND hWnd, HRESULT& hr, CString &_Error)
	: CAllocatorPresenterImpl{hWnd, hr, &_Error}
{
	if (FAILED(hr)) {
		_Error += L"IAllocatorPresenterImpl failed\n";
		return;
	}

	hr = S_OK;
}

CmadVRAllocatorPresenter::~CmadVRAllocatorPresenter()
{
	// the order is important here
	m_pSubPicQueue.Release();
	m_pSubPicAllocator.Release();
	m_pMVR.Release();
}

[[nodiscard]] STDMETHODIMP CmadVRAllocatorPresenter::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	if (riid == __uuidof(IMediaSideData)) {
		return GetInterface(reinterpret_cast<IMediaSideData*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	}

	if ((riid != IID_IUnknown) && m_pMVR) {
		if (SUCCEEDED(m_pMVR->QueryInterface(riid, ppv))) {
			return S_OK;
		}
	}

	return QI(ISubRenderCallback)
		   QI(ISubRenderCallback2)
		   QI(ISubRenderCallback3)
		   QI(ISubRenderCallback4)
		   __super::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] HRESULT CmadVRAllocatorPresenter::SetDevice(IDirect3DDevice9* const pD3DDev){
	if (!pD3DDev) {
		// release all resources
		m_pSubPicQueue.Release();
		m_pSubPicAllocator.Release();
		return S_OK;
	}

	CSize screenSize;
	MONITORINFO mi { sizeof(MONITORINFO) };
	if (::GetMonitorInfoW(::MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST), &mi)) {
		screenSize.SetSize(mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top);
	}
	InitMaxSubtitleTextureSize(m_SubpicSets.iMaxTexWidth, screenSize);

	if (m_pSubPicAllocator) {
		m_pSubPicAllocator->ChangeDevice(pD3DDev);
	} else {
		m_pSubPicAllocator = DNew CDX9SubPicAllocator(pD3DDev, m_maxSubtitleTextureSize, 'MAD');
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

	if (SUCCEEDED(hr) && m_pSubPicQueue && m_pSubPicProvider) {
		m_pSubPicQueue->SetSubPicProvider(m_pSubPicProvider);
	}

	return hr;
}

// ISubRenderCallback4

[[nodiscard]] HRESULT CmadVRAllocatorPresenter::RenderEx3(const REFERENCE_TIME rtStart, [[maybe_unused]] const REFERENCE_TIME rtStop,
											const REFERENCE_TIME atpf,
											const RECT croppedVideoRect, [[maybe_unused]] const RECT originalVideoRect,
											const RECT viewportRect, [[maybe_unused]] const double videoStretchFactor,
											const int xOffsetInPixels, [[maybe_unused]] const DWORD flags) {
	CheckPointer(m_pSubPicQueue, E_UNEXPECTED);

	__super::SetPosition(viewportRect, croppedVideoRect);
	if (!g_bExternalSubtitleTime) {
		if (g_bExternalSubtitle && (g_dRate != 0.0)) {
			const REFERENCE_TIME sampleTime{ rtStart - g_tSegmentStart };
			SetTime(g_tSegmentStart + sampleTime * g_dRate);
		} else {
			SetTime(rtStart);
		}
	}
	if (atpf > 0) {
		m_fps = 10000000.0 / atpf;
		m_pSubPicQueue->SetFPS(m_fps);
	}

	int offset{ xOffsetInPixels };
	const int stereoOffset{ static_cast<int>(GetStereoSubtitlesOffset(rtStart)) };
	if (!offset) {
		offset = stereoOffset;
	}

	AlphaBltSubPic(viewportRect, croppedVideoRect, offset);
	return S_OK;
}

// IMediaSideData

[[nodiscard]] STDMETHODIMP CmadVRAllocatorPresenter::SetSideData(const GUID guidType, const BYTE* const pData, const std::size_t size){
	if (guidType == IID_MediaOffset3D) {
		return AddMediaOffset3D(pData, size);
	}

	if (CComQIPtr<IMediaSideData> pMediaSideData{ m_pMVR.p }) {
		return pMediaSideData->SetSideData(guidType, pData, size);
	}

	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CmadVRAllocatorPresenter::GetSideData(const GUID guidType, const BYTE** const pData, std::size_t* const pSize){
	if (CComQIPtr<IMediaSideData> pMediaSideData{ m_pMVR.p }) {
		return pMediaSideData->GetSideData(guidType, pData, pSize);
	}

	return E_NOTIMPL;
}

// IAllocatorPresenter

STDMETHODIMP_(void) CmadVRAllocatorPresenter::SetSubPicProvider(ISubPicProvider* const pSubPicProvider)
{
	__super::SetSubPicProvider(pSubPicProvider);

	UpdateStereoProperties(CComQIPtr<IBaseFilter>(m_pMVR.p));
}

[[nodiscard]] STDMETHODIMP CmadVRAllocatorPresenter::CreateRenderer(IUnknown** const ppRenderer){
	CheckPointer(ppRenderer, E_POINTER);
	ASSERT(!m_pMVR);

	HRESULT hr{ static_cast<HRESULT>(S_FALSE) };

	CHECK_HR(m_pMVR.CoCreateInstance(CLSID_madVR, GetOwner()));

	if (CComQIPtr<ISubRender> pSR{ m_pMVR.p }) {
		VERIFY(SUCCEEDED(pSR->SetCallback(this)));
	}

	(*ppRenderer = reinterpret_cast<IUnknown*>(const_cast<void*>(static_cast<const void*>(reinterpret_cast<INonDelegatingUnknown*>(const_cast<void*>(static_cast<const void*>((this))))))))->AddRef();

	const CComQIPtr<IBaseFilter> pBF{m_pMVR};
	HookNewSegmentAndReceive(GetFirstPin(pBF), true);

	return S_OK;
}

STDMETHODIMP_(CLSID) CmadVRAllocatorPresenter::GetAPCLSID()
{
	return CLSID_madVRAllocatorPresenter;
}

STDMETHODIMP_(void) CmadVRAllocatorPresenter::SetPosition(const RECT w, const RECT v)
{
	if (CComQIPtr<IBasicVideo> pBV{ m_pMVR.p }) {
		pBV->SetDefaultSourcePosition();
		pBV->SetDestinationPosition(v.left, v.top, v.right - v.left, v.bottom - v.top);
	}

	if (CComQIPtr<IVideoWindow> pVW{ m_pMVR.p }) {
		pVW->SetWindowPosition(w.left, w.top, w.right - w.left, w.bottom - w.top);
	}
}

[[nodiscard]] STDMETHODIMP CmadVRAllocatorPresenter::SetRotation(const int rotation) {
	int angle{ rotation };
	if (AngleStep90(angle)) {
		HRESULT hr{ static_cast<HRESULT>(E_NOTIMPL) };
		int curRotation{ angle };
		if (CComQIPtr<IMadVRInfo> pMVRI{ m_pMVR.p }) {
			pMVRI->GetInt("rotation", &curRotation);
		}
		if (CComQIPtr<IMadVRCommand> pMVRC{ m_pMVR.p }) {
			hr = pMVRC->SendCommandInt("rotate", angle);
			if (SUCCEEDED(hr) && (curRotation != angle)) {
				hr = pMVRC->SendCommand("redraw");
			}
		}
		return hr;
	}
	return E_INVALIDARG;
}

STDMETHODIMP_(int) CmadVRAllocatorPresenter::GetRotation()
{
	if (CComQIPtr<IMadVRInfo> pMVRI{ m_pMVR.p }) {
		int rotation{ 0 };
		if (SUCCEEDED(pMVRI->GetInt("rotation", &rotation))) {
			return rotation;
		}
	}
	return 0;
}

STDMETHODIMP_(SIZE) CmadVRAllocatorPresenter::GetVideoSize()
{
	SIZE size{};
	if (CComQIPtr<IMadVRInfo> pMVRI{ m_pMVR.p }) {
		if (SUCCEEDED(pMVRI->GetSize("originalVideoSize", &size))) {
			return size;
		}
	}
	if (CComQIPtr<IBasicVideo> pBV{ m_pMVR.p }) {
		// Final size of the video, after all scaling and cropping operations
		// This is also aspect ratio adjusted
		pBV->GetVideoSize(&size.cx, &size.cy);
	}
	return size;
}

STDMETHODIMP_(SIZE) CmadVRAllocatorPresenter::GetVideoSizeAR()
{
	SIZE size {0, 0};
	if (CComQIPtr<IBasicVideo2> pBV2{ m_pMVR.p }) {
		pBV2->GetPreferredAspectRatio(&size.cx, &size.cy);
	}
	return size;
}

STDMETHODIMP_(bool) CmadVRAllocatorPresenter::Paint([[maybe_unused]] const bool bAll)
{
	if (CComQIPtr<IMadVRCommand> pMVRC{ m_pMVR.p }) {
		return SUCCEEDED(pMVRC->SendCommand("redraw"));
	}
	return false;
}

[[nodiscard]] STDMETHODIMP CmadVRAllocatorPresenter::GetDIB(BYTE* const lpDib, DWORD* const size){
	HRESULT hr{ static_cast<HRESULT>(E_NOTIMPL) };
	if (CComQIPtr<IBasicVideo> pBV{ m_pMVR.p }) {
		hr = pBV->GetCurrentImage(reinterpret_cast<long*>(const_cast<void*>(static_cast<const void*>(size))), reinterpret_cast<long*>(const_cast<void*>(static_cast<const void*>(lpDib))));
	}
	return hr;
}

[[nodiscard]] STDMETHODIMP CmadVRAllocatorPresenter::GetDisplayedImage(LPVOID* const dibImage){
	if (CComQIPtr<IMadVRFrameGrabber> pMadVRFrameGrabber{ m_pMVR.p }) {
		const HRESULT hr{ static_cast<HRESULT>(pMadVRFrameGrabber->GrabFrame(ZOOM_PLAYBACK_SIZE, 0, 0, 0, 0, 0, dibImage, 0)) };

		return hr;
	}

	return E_FAIL;
}

[[nodiscard]] STDMETHODIMP CmadVRAllocatorPresenter::ClearPixelShaders(const int target) {
	ASSERT((TARGET_FRAME == ShaderStage_PreScale) && (TARGET_SCREEN == ShaderStage_PostScale));
	HRESULT hr{ static_cast<HRESULT>(E_NOTIMPL) };

	if (CComQIPtr<IMadVRExternalPixelShaders> pMVREPS{ m_pMVR.p }) {
		hr = pMVREPS->ClearPixelShaders(target);
	}
	return hr;
}

[[nodiscard]] STDMETHODIMP CmadVRAllocatorPresenter::AddPixelShader(const int target, [[maybe_unused]] const LPCWSTR name, const LPCSTR profile, const LPCSTR sourceCode) {
	ASSERT((TARGET_FRAME == ShaderStage_PreScale) && (TARGET_SCREEN == ShaderStage_PostScale));
	HRESULT hr{ static_cast<HRESULT>(E_NOTIMPL) };

	if (CComQIPtr<IMadVRExternalPixelShaders> pMVREPS{ m_pMVR.p }) {
		hr = pMVREPS->AddPixelShader(sourceCode, profile, target, nullptr);
	}
	return hr;
}

// IAllocatorPresenter

STDMETHODIMP_(bool) CmadVRAllocatorPresenter::IsRendering()
{
	if (CComQIPtr<IMadVRInfo> pMVRI{ m_pMVR.p }) {
		int playbackState;
		if (SUCCEEDED(pMVRI->GetInt("playbackState", &playbackState))) {
			return playbackState == State_Running;
		}
	}
	return false;
}
