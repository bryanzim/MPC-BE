/*
 * (C) 2019-2026 see Authors.txt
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
#include <cstdint>
#include <cstddef>

#include "MPCVRAllocatorPresenter.h"
#include "SubPic/DX9SubPic.h"
#include "SubPic/DX11SubPic.h"
#include "SubPic/SubPicQueueImpl.h"
#include "Variables.h"
#include <clsids.h>
#include "IPinHook.h"
#include <FilterInterfaces.h>

using namespace DSObjects;

//
// CMPCVRAllocatorPresenter
//

CMPCVRAllocatorPresenter::CMPCVRAllocatorPresenter(const HWND hWnd, HRESULT& hr, CString &_Error)
	: CAllocatorPresenterImpl{hWnd, hr, &_Error}
{
	if (FAILED(hr)) {
		_Error += L"IAllocatorPresenterImpl failed\n";
		return;
	}

	hr = S_OK;
}

CMPCVRAllocatorPresenter::~CMPCVRAllocatorPresenter()
{
	// the order is important here
	m_pSubPicQueue.Release();
	m_pSubPicAllocator.Release();
	m_pMPCVR.Release();
}

[[nodiscard]] STDMETHODIMP CMPCVRAllocatorPresenter::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	if (riid == __uuidof(IMediaSideData)) {
		return GetInterface(reinterpret_cast<IMediaSideData*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	}

	if ((riid != IID_IUnknown) && m_pMPCVR) {
		if (SUCCEEDED(m_pMPCVR->QueryInterface(riid, ppv))) {
			return S_OK;
		}
	}

	return QI(ISubRenderCallback)
		   QI(ISubRenderCallback2)
		   QI(ISubRenderCallback3)
		   QI(ISubRenderCallback4)
		   QI(ISubRender11Callback)
		   __super::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] HRESULT CMPCVRAllocatorPresenter::SetDevice(IDirect3DDevice9* const pD3DDev){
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
		m_pSubPicAllocator = DNew CDX9SubPicAllocator(pD3DDev, m_maxSubtitleTextureSize, 'MPC');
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

[[nodiscard]] HRESULT CMPCVRAllocatorPresenter::RenderEx3(const REFERENCE_TIME rtStart, [[maybe_unused]] const REFERENCE_TIME rtStop,
											const REFERENCE_TIME atpf,
											const RECT croppedVideoRect, [[maybe_unused]] const RECT originalVideoRect,
											const RECT viewportRect, [[maybe_unused]] const double videoStretchFactor,
											const int xOffsetInPixels, [[maybe_unused]] const DWORD flags) {
	CheckPointer(m_pSubPicQueue, E_UNEXPECTED);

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

	return AlphaBltSubPic(viewportRect, croppedVideoRect, offset);
}

// ISubRender11Callback

[[nodiscard]] HRESULT CMPCVRAllocatorPresenter::SetDevice11(ID3D11Device* const pD3DDev){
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
	}
	else {
		m_pSubPicAllocator = DNew CDX11SubPicAllocator(pD3DDev, m_maxSubtitleTextureSize);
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
	}
	else {
		m_pSubPicQueue->Invalidate();
	}

	if (SUCCEEDED(hr) && m_pSubPicQueue && m_pSubPicProvider) {
		m_pSubPicQueue->SetSubPicProvider(m_pSubPicProvider);
	}

	return hr;
}

[[nodiscard]] HRESULT CMPCVRAllocatorPresenter::Render11(
	const REFERENCE_TIME rtStart,
	const REFERENCE_TIME rtStop,
	const REFERENCE_TIME atpf,
	const RECT croppedVideoRect,
	const RECT originalVideoRect,
	const RECT viewportRect,
	const double videoStretchFactor,
	const int xOffsetInPixels, const DWORD flags) {
	return RenderEx3(rtStart, rtStop, atpf, croppedVideoRect, originalVideoRect, viewportRect, videoStretchFactor, xOffsetInPixels, flags);
}

// IMediaSideData

[[nodiscard]] STDMETHODIMP CMPCVRAllocatorPresenter::SetSideData(const GUID guidType, const BYTE* const pData, const std::size_t size){
	if (guidType == IID_MediaOffset3D) {
		return AddMediaOffset3D(pData, size);
	}

	if (CComQIPtr<IMediaSideData> pMediaSideData{ m_pMPCVR.p }) {
		return pMediaSideData->SetSideData(guidType, pData, size);
	}

	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CMPCVRAllocatorPresenter::GetSideData(const GUID guidType, const BYTE** const pData, std::size_t* const pSize){
	if (CComQIPtr<IMediaSideData> pMediaSideData{ m_pMPCVR.p }) {
		return pMediaSideData->GetSideData(guidType, pData, pSize);
	}

	return E_NOTIMPL;
}

// IAllocatorPresenter

STDMETHODIMP_(void) CMPCVRAllocatorPresenter::SetSubPicProvider(ISubPicProvider* const pSubPicProvider)
{
	__super::SetSubPicProvider(pSubPicProvider);

	UpdateStereoProperties(CComQIPtr<IBaseFilter>(m_pMPCVR.p));
}

[[nodiscard]] STDMETHODIMP CMPCVRAllocatorPresenter::CreateRenderer(IUnknown** const ppRenderer){
	CheckPointer(ppRenderer, E_POINTER);
	ASSERT(!m_pMPCVR);

	HRESULT hr{ static_cast<HRESULT>(m_pMPCVR.CoCreateInstance(CLSID_MPCVR, GetOwner())) };
	if (FAILED(hr)) {
		return hr;
	}

	if (CComQIPtr<ISubRender> pSR{ m_pMPCVR.p }) {
		VERIFY(SUCCEEDED(pSR->SetCallback(this)));
	}
	if (CComQIPtr<ISubRender11> pSR11{ m_pMPCVR.p }) {
		VERIFY(SUCCEEDED(pSR11->SetCallback11(this)));
	}

	(*ppRenderer = reinterpret_cast<IUnknown*>(const_cast<void*>(static_cast<const void*>(reinterpret_cast<INonDelegatingUnknown*>(const_cast<void*>(static_cast<const void*>((this))))))))->AddRef();

	if (CComQIPtr<IExFilterConfig> pIExFilterConfig{ m_pMPCVR.p }) {
		hr = pIExFilterConfig->Flt_SetBool("lessRedraws", true);
		hr = pIExFilterConfig->Flt_SetBool("d3dFullscreenControl", m_bMPCVRFullscreenControl);
		hr = pIExFilterConfig->Flt_SetBool("allowDeepColorBitmaps", true);
	}

	const CComQIPtr<IBaseFilter> pBF{m_pMPCVR};
	HookNewSegmentAndReceive(GetFirstPin(pBF), true);

	return S_OK;
}

STDMETHODIMP_(CLSID) CMPCVRAllocatorPresenter::GetAPCLSID()
{
	return CLSID_MPCVRAllocatorPresenter;
}

STDMETHODIMP_(void) CMPCVRAllocatorPresenter::SetPosition(const RECT w, const RECT v)
{
	if (CComQIPtr<IBasicVideo> pBV{ m_pMPCVR.p }) {
		pBV->SetDefaultSourcePosition();
		pBV->SetDestinationPosition(v.left, v.top, v.right - v.left, v.bottom - v.top);
	}

	if (CComQIPtr<IVideoWindow> pVW{ m_pMPCVR.p }) {
		pVW->SetWindowPosition(w.left, w.top, w.right - w.left, w.bottom - w.top);
	}

	__super::SetPosition(w, v);
}

[[nodiscard]] STDMETHODIMP CMPCVRAllocatorPresenter::SetRotation(const int rotation) {
	int angle{ rotation };
	if (AngleStep90(angle)) {
		HRESULT hr{ static_cast<HRESULT>(E_NOTIMPL) };
		if (CComQIPtr<IExFilterConfig> pIExFilterConfig{ m_pMPCVR.p }) {
			int curRotation{ angle };
			hr = pIExFilterConfig->Flt_GetInt("rotation", &curRotation);
			if (SUCCEEDED(hr) && (angle != curRotation)) {
				hr = pIExFilterConfig->Flt_SetInt("rotation", angle);
				if (SUCCEEDED(hr)) {
					m_bOtherTransform = true;
				}
			}
		}
		return hr;
	}
	return E_INVALIDARG;
}

STDMETHODIMP_(int) CMPCVRAllocatorPresenter::GetRotation()
{
	if (CComQIPtr<IExFilterConfig> pIExFilterConfig{ m_pMPCVR.p }) {
		int rotation{ 0 };
		if (SUCCEEDED(pIExFilterConfig->Flt_GetInt("rotation", &rotation))) {
			return rotation;
		}
	}
	return 0;
}

[[nodiscard]] STDMETHODIMP CMPCVRAllocatorPresenter::SetFlip(const bool flip) {
	HRESULT hr{ static_cast<HRESULT>(E_NOTIMPL) };
	if (CComQIPtr<IExFilterConfig> pIExFilterConfig{ m_pMPCVR.p }) {
		bool curFlip{ false };
		hr = pIExFilterConfig->Flt_GetBool("flip", &curFlip);
		if (SUCCEEDED(hr) && (flip != curFlip)) {
			hr = pIExFilterConfig->Flt_SetBool("flip", flip);
			if (SUCCEEDED(hr)) {
				m_bOtherTransform = true;
			}
		}
	}
	return hr;
}

STDMETHODIMP_(bool) CMPCVRAllocatorPresenter::GetFlip()
{
	if (CComQIPtr<IExFilterConfig> pIExFilterConfig{ m_pMPCVR.p }) {
		bool flip{ false };
		if (SUCCEEDED(pIExFilterConfig->Flt_GetBool("flip", &flip))) {
			return flip;
		}
	}
	return false;
}

STDMETHODIMP_(SIZE) CMPCVRAllocatorPresenter::GetVideoSize()
{
	alignas(8) SIZE size{};
	if (CComQIPtr<IExFilterConfig> pIExFilterConfig{ m_pMPCVR.p }) {
		static_assert(sizeof(__int64) == sizeof(size));
		if (SUCCEEDED(pIExFilterConfig->Flt_GetInt64("originalVideoSize", reinterpret_cast<__int64*>(const_cast<void*>(static_cast<const void*>(&size)))))) {
			return size;
		}
	}
	if (CComQIPtr<IBasicVideo> pBV{ m_pMPCVR.p }) {
		// Final size of the video, after all scaling and cropping operations
		// This is also aspect ratio adjusted
		pBV->GetVideoSize(&size.cx, &size.cy);
	}
	return size;
}

STDMETHODIMP_(SIZE) CMPCVRAllocatorPresenter::GetVideoSizeAR()
{
	SIZE size {0, 0};
	if (CComQIPtr<IBasicVideo2> pBV2{ m_pMPCVR.p }) {
		pBV2->GetPreferredAspectRatio(&size.cx, &size.cy);
	}
	return size;
}

STDMETHODIMP_(bool) CMPCVRAllocatorPresenter::Paint([[maybe_unused]] const bool bAll)
{
	if (CComQIPtr<IExFilterConfig> pIExFilterConfig{ m_pMPCVR.p }) {
		return SUCCEEDED(pIExFilterConfig->Flt_SetBool("cmd_redraw", true));
	}
	return false;
}

[[nodiscard]] STDMETHODIMP CMPCVRAllocatorPresenter::GetDIB(BYTE* const lpDib, DWORD* const size){
	HRESULT hr{ static_cast<HRESULT>(E_NOTIMPL) };
	if (CComQIPtr<IBasicVideo> pBV{ m_pMPCVR.p }) {
		hr = pBV->GetCurrentImage(reinterpret_cast<long*>(const_cast<void*>(static_cast<const void*>(size))), reinterpret_cast<long*>(const_cast<void*>(static_cast<const void*>(lpDib))));
	}
	return hr;
}

[[nodiscard]] STDMETHODIMP CMPCVRAllocatorPresenter::GetDisplayedImage(LPVOID* const dibImage){
	if (CComQIPtr<IExFilterConfig> pIExFilterConfig{ m_pMPCVR.p }) {
		unsigned size{ 0U };
		const HRESULT hr{ static_cast<HRESULT>(pIExFilterConfig->Flt_GetBin("displayedImage", dibImage, &size)) };

		return hr;
	}

	return E_FAIL;
}

STDMETHODIMP_(int) CMPCVRAllocatorPresenter::GetPixelShaderMode()
{
	if (CComQIPtr<IExFilterConfig> pIExFilterConfig{ m_pMPCVR.p }) {
		int rtype{ 0 };
		if (S_OK == pIExFilterConfig->Flt_GetInt("renderType", &rtype)) {
			return rtype;
		}
	}
	return -1;
}

[[nodiscard]] STDMETHODIMP CMPCVRAllocatorPresenter::ClearPixelShaders(const int target) {
	HRESULT hr{ static_cast<HRESULT>(E_FAIL) };

	if (TARGET_SCREEN == target) {
		if (CComQIPtr<IExFilterConfig> pIExFilterConfig{ m_pMPCVR.p }) {
			hr = pIExFilterConfig->Flt_SetBool("cmd_clearPostScaleShaders", true);
		}
	}
	return hr;
}

[[nodiscard]] static BYTE* WriteChunk(BYTE* const dst, const std::uint32_t code, const std::int32_t size, BYTE* const data){
	BYTE* dstPtr{ dst };
	std::memcpy(dstPtr, &code, 4);
	dstPtr += 4;
	std::memcpy(dstPtr, &size, 4);
	dstPtr += 4;
	std::memcpy(dstPtr, data, size);
	dstPtr += size;

	return dstPtr;
}

[[nodiscard]] STDMETHODIMP CMPCVRAllocatorPresenter::AddPixelShader(const int target, const LPCWSTR name, const LPCSTR profile, const LPCSTR sourceCode) {
	int iProfile{ 0 };
	if ((std::strcmp(profile, "ps_3_0") == 0)
			|| (std::strcmp(profile, "ps_2_0") == 0)
			|| (std::strcmp(profile, "ps_2_a") == 0)
			|| (std::strcmp(profile, "ps_2_b") == 0)) {
		iProfile = 3;
	}
	else if (!std::strcmp(profile, "ps_4_0")) {
		iProfile = 4;
	}
	else {
		return E_INVALIDARG;
	}

	HRESULT hr{ static_cast<HRESULT>(E_ABORT) };
	const int namesize{ static_cast<int>(std::wcslen(name) * sizeof(wchar_t)) };
	const int codesize{ static_cast<int>(std::strlen(sourceCode)) };

	if (codesize && (TARGET_SCREEN == target)) {
		if (CComQIPtr<IExFilterConfig> pIExFilterConfig{ m_pMPCVR.p }) {
			int rtype{ 0 };
			hr = pIExFilterConfig->Flt_GetInt("renderType", &rtype);
			if ((S_OK == hr) && (((rtype == 9) && (iProfile == 3)) || ((rtype == 11) && (iProfile == 4)))) {
				int size{ static_cast<int>(8 + codesize) };
				if (namesize) {
					size += 8 + namesize;
				}

				BYTE* const pBuf{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(::LocalAlloc(LMEM_FIXED, size)))) };
				if (pBuf) {
					BYTE* p{ pBuf };
					if (namesize) {
						p = WriteChunk(p, FCC('NAME'), namesize, reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(name))));
					}
					p = WriteChunk(p, FCC('CODE'), codesize, reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(sourceCode))));

					hr = pIExFilterConfig->Flt_SetBin("cmd_addPostScaleShader", reinterpret_cast<LPVOID>(const_cast<void*>(static_cast<const void*>(pBuf))), size);
					::LocalFree(pBuf);
				}
			}
		}
	}

	return hr;
}

STDMETHODIMP_(bool) CMPCVRAllocatorPresenter::IsRendering()
{
	if (CComQIPtr<IExFilterConfig> pIExFilterConfig{ m_pMPCVR.p }) {
		int playbackState;
		if (SUCCEEDED(pIExFilterConfig->Flt_GetInt("playbackState", &playbackState))) {
			return playbackState == State_Running;
		}
	}

	return false;
}

STDMETHODIMP_(void) CMPCVRAllocatorPresenter::SetStereo3DSettings(Stereo3DSettings* const pStereo3DSets)
{
	if (pStereo3DSets) {
		m_Stereo3DSets = *pStereo3DSets;
		if (CComQIPtr<IExFilterConfig> pIExFilterConfig{ m_pMPCVR.p }) {
			pIExFilterConfig->Flt_SetInt("stereo3dTransform", m_Stereo3DSets.iTransform);
		}
	}

	// SetSubPicProvider() is not called when an external subtitle renderer is connected
	UpdateStereoProperties(CComQIPtr<IBaseFilter>(m_pMPCVR.p));
}

STDMETHODIMP_(void) CMPCVRAllocatorPresenter::SetExtraSettings(ExtraRendererSettings* const pExtraSets)
{
	if (pExtraSets && !m_pMPCVR) {
		m_bMPCVRFullscreenControl = pExtraSets->bMPCVRFullscreenControl;
	}
}
