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
#include <array>

#include <cstring>
#include <cmath>
#include <cstdint>
#include <cstddef>

#include <strsafe.h> // Required in CGenlock
#include <d3d9.h>
#include <dx/d3dx9.h>
#include <evr9.h>
#include <evr.h>
#include <mfapi.h>
#include <Mferror.h>
#include "SubPic/DX9SubPic.h"
#include "SubPic/SubPicQueueImpl.h"
#include <clsids.h>
#include "MacrovisionKicker.h"
#include "IPinHook.h"
#include "PixelShaderCompiler.h"
#include "SyncRenderer.h"
#include "FocusThread.h"
#include "Variables.h"
#include "Utils.h"
#include "DSUtil/D3D9Helper.h"
#include "DSUtil/DXVAState.h"
#include "apps/mplayerc/resource.h"
#include "apps/mplayerc/mpc_messages.h"

using namespace GothSync;

//#undef DLog
//#define DLog(...) Log2File(__VA_ARGS__)

// Guid to tag IMFSample with DirectX surface index
static const GUID GUID_SURFACE_INDEX { 0x30c8e9f6, 0x415, 0x4b81, { 0xa3, 0x15, 0x1, 0xa, 0xc6, 0xa9, 0xda, 0x19 } };

//
// CBaseAP
//

CBaseAP::CBaseAP(const HWND hWnd, const bool bFullscreen, HRESULT& hr, CString &_Error)
	: CAllocatorPresenterImpl{hWnd, hr, &_Error}
	, m_bIsFullscreen{bFullscreen}
{
	DLog(L"CBaseAP::CBaseAP()");

	if (FAILED(hr)) {
		_Error += L"IAllocatorPresenterImpl failed\n";
		return;
	}

	HINSTANCE hDll{ D3D9Helper::GetD3X9Dll() };
	if (hDll) {
		const_cast<FARPROC&>(reinterpret_cast<const FARPROC&>(m_pfD3DXCreateLine)) = ::GetProcAddress(hDll, "D3DXCreateLine");
	}

	m_hD3D9 = ::LoadLibraryW(L"d3d9.dll");
	if (m_hD3D9) {
		const_cast<FARPROC&>(reinterpret_cast<const FARPROC&>(m_pfDirect3DCreate9Ex)) = ::GetProcAddress(m_hD3D9, "Direct3DCreate9Ex");
	}

	if (m_pfDirect3DCreate9Ex) {
		m_pfDirect3DCreate9Ex(D3D_SDK_VERSION, &m_pD3D9Ex);
		if (!m_pD3D9Ex) {
			m_pfDirect3DCreate9Ex(D3D9b_SDK_VERSION, &m_pD3D9Ex);
		}
	}

	if (!m_pD3D9Ex) {
		hr = E_FAIL;
		_Error += L"Failed to create Direct3D 9Ex\n";
		return;
	}
}

CBaseAP::~CBaseAP()
{
	DLog(L"CBaseAP::~CBaseAP()");

	m_pLine.Release();
	m_Font3D.InvalidateDeviceObjects();
	m_pAlphaBitmapTexture.Release();

	m_pDevice9Ex.Release();
	m_pPSC.reset();
	m_pD3D9Ex.Release();
	if (m_hD3D9) {
		::FreeLibrary(m_hD3D9);
		m_hD3D9 = nullptr;
	}
	m_pAudioStats.Release();
	SAFE_DELETE(m_pGenlock);

	if (m_FocusThread) {
		m_FocusThread->PostThreadMessageW(WM_QUIT, 0, 0);
		if (::WaitForSingleObject(m_FocusThread->m_hThread, 10000) == WAIT_TIMEOUT) {
			ASSERT(FALSE);
			TerminateThread(m_FocusThread->m_hThread, 0xDEAD);
		}
	}
}

template<unsigned texcoords>
HRESULT CBaseAP::TextureBlt(IDirect3DDevice9* const pD3DDev, MYD3DVERTEX<texcoords> v[4], const D3DTEXTUREFILTERTYPE filter)
{
	if (!pD3DDev) {
		return E_POINTER;
	}

	DWORD FVF{ 0U };
	switch (texcoords) {
		case 1: FVF = D3DFVF_TEX1; break;
		case 2: FVF = D3DFVF_TEX2; break;
		case 3: FVF = D3DFVF_TEX3; break;
		case 4: FVF = D3DFVF_TEX4; break;
		case 5: FVF = D3DFVF_TEX5; break;
		case 6: FVF = D3DFVF_TEX6; break;
		case 7: FVF = D3DFVF_TEX7; break;
		case 8: FVF = D3DFVF_TEX8; break;
		default:
			return E_FAIL;
	}

	HRESULT hr;
	hr = pD3DDev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	hr = pD3DDev->SetRenderState(D3DRS_LIGHTING, FALSE);
	hr = pD3DDev->SetRenderState(D3DRS_ZENABLE, FALSE);
	hr = pD3DDev->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	hr = pD3DDev->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	hr = pD3DDev->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	hr = pD3DDev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	hr = pD3DDev->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA|D3DCOLORWRITEENABLE_BLUE|D3DCOLORWRITEENABLE_GREEN|D3DCOLORWRITEENABLE_RED);

	for (unsigned i{ 0U }; i < texcoords; ++i) {
		hr = pD3DDev->SetSamplerState(i, D3DSAMP_MAGFILTER, filter);
		hr = pD3DDev->SetSamplerState(i, D3DSAMP_MINFILTER, filter);
		hr = pD3DDev->SetSamplerState(i, D3DSAMP_MIPFILTER, D3DTEXF_NONE);

		hr = pD3DDev->SetSamplerState(i, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		hr = pD3DDev->SetSamplerState(i, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	}

	hr = pD3DDev->SetFVF(D3DFVF_XYZRHW | FVF);
	// hr = m_pD3DDev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(v[0]));
	std::swap(v[2], v[3]);
	hr = pD3DDev->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, v, sizeof(v[0]));

	for (unsigned i{ 0U }; i < texcoords; ++i) {
		pD3DDev->SetTexture(i, nullptr);
	}

	return S_OK;
}

HRESULT CBaseAP::DrawRectBase(IDirect3DDevice9* const pD3DDev, MYD3DVERTEX<0> v[4])
{
	if (!pD3DDev) {
		return E_POINTER;
	}

	HRESULT hr{ static_cast<HRESULT>(pD3DDev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE)) };
	hr = pD3DDev->SetRenderState(D3DRS_LIGHTING, FALSE);
	hr = pD3DDev->SetRenderState(D3DRS_ZENABLE, FALSE);
	hr = pD3DDev->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	hr = pD3DDev->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	hr = pD3DDev->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	hr = pD3DDev->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	hr = pD3DDev->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	hr = pD3DDev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);

	hr = pD3DDev->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA|D3DCOLORWRITEENABLE_BLUE|D3DCOLORWRITEENABLE_GREEN|D3DCOLORWRITEENABLE_RED);

	hr = pD3DDev->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX0 | D3DFVF_DIFFUSE);
	// hr = m_pD3DDev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(v[0]));
	std::swap(v[2], v[3]);
	hr = pD3DDev->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, v, sizeof(v[0]));

	return S_OK;
}

[[nodiscard]] MFOffset CBaseAP::GetOffset(const float v) const {
	MFOffset offset;
	offset.value = static_cast<short>(v);
	offset.fract = static_cast<WORD>(65536 * (v-offset.value));
	return offset;
}

[[nodiscard]] MFVideoArea CBaseAP::GetArea(const float x, const float y, const DWORD width, const DWORD height) const {
	MFVideoArea area;
	area.OffsetX = GetOffset(x);
	area.OffsetY = GetOffset(y);
	area.Area.cx = width;
	area.Area.cy = height;
	return area;
}

static void GetMaxResolution(IDirect3D9Ex* const pD3DEx, CSize& size){
	UINT cx{ 0U };
	UINT cy{ 0U };
	for (UINT adp{ 0U }, num_adp{ pD3DEx->GetAdapterCount() }; adp < num_adp; ++adp) {
		D3DDISPLAYMODE d3ddm { sizeof(d3ddm) };
		if (SUCCEEDED(pD3DEx->GetAdapterDisplayMode(adp, &d3ddm))) {
			cx = std::max(cx, d3ddm.Width);
			cy = std::max(cy, d3ddm.Height);
		}
	}

	size.SetSize(cx, cy);
}

[[nodiscard]] HRESULT CBaseAP::CreateDXDevice(CString &_Error) {
	DLog(L"--> CBaseAP::CreateDXDevice on thread: %u", ::GetCurrentThreadId());

	CAutoLock cRenderLock(&m_allocatorLock);

	HRESULT hr{ static_cast<HRESULT>(E_FAIL) };

	m_pLine.Release();
	m_Font3D.InvalidateDeviceObjects();

	m_pPSC.reset();
	m_pDevice9Ex.Release();

	for (auto& resizerShader : m_pResizerPixelShaders) {
		resizerShader.Release();
	}

	for (auto& Shader : m_pPixelShadersScreenSpace) {
		Shader.m_pPixelShader.Release();
	}

	for (auto& Shader : m_pPixelShaders) {
		Shader.m_pPixelShader.Release();
	}

	const UINT currentAdapter{ static_cast<UINT>(D3D9Helper::GetAdapter(m_pD3D9Ex, m_hWnd)) };
	bool bTryToReset{ static_cast<bool>((currentAdapter == m_CurrentAdapter)) };

	if (!bTryToReset) {
		m_pDevice9Ex.Release();
		m_CurrentAdapter = currentAdapter;
	}

	if (!m_pD3D9Ex) {
		_Error += L"Failed to create Direct3D device\n";
		return E_UNEXPECTED;
	}

	D3DDISPLAYMODE d3ddm;
	std::memset(&d3ddm, 0, sizeof(d3ddm));
	if (FAILED(m_pD3D9Ex->GetAdapterDisplayMode(m_CurrentAdapter, &d3ddm))) {
		_Error += L"Can not retrieve display mode data\n";
		return E_UNEXPECTED;
	}

	if (FAILED(m_pD3D9Ex->GetDeviceCaps(m_CurrentAdapter, D3DDEVTYPE_HAL, &m_Caps))) {
		if ((m_Caps.Caps & D3DCAPS_READ_SCANLINE) == 0) {
			_Error += L"Video card does not have scanline access. Display synchronization is not possible.\n";
			return E_UNEXPECTED;
		}
	}

	m_refreshRate = d3ddm.RefreshRate;
	m_ScreenSize.SetSize(d3ddm.Width, d3ddm.Height);
	m_pGenlock->SetDisplayResolution(d3ddm.Width, d3ddm.Height);

	DwmIsCompositionEnabled(&m_bCompositionEnabled);

	CSize backBufferSize;
	GetMaxResolution(m_pD3D9Ex, backBufferSize);

	m_b10BitOutput = m_ExtraSets.b10BitOutput;

	{
		const HMONITOR hMonitor{ ::MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST) };
		MONITORINFOEXW mi { sizeof(mi) };
		::GetMonitorInfoW(hMonitor, reinterpret_cast<MONITORINFO*>(const_cast<void*>(static_cast<const void*>(&mi))));
		DisplayConfig_t dc{};
		[[maybe_unused]] const bool ret{ static_cast<bool>(GetDisplayConfig(mi.szDevice, dc)) };

		if (dc.refreshRate.Numerator && dc.refreshRate.Denominator) {
			m_dRefreshRate = static_cast<double>(dc.refreshRate.Numerator) / static_cast<double>(dc.refreshRate.Denominator);
		} else {
			m_dRefreshRate = d3ddm.RefreshRate;
		}
		m_dD3DRefreshCycle = 1000.0 / m_dRefreshRate; // In ms

		if (m_b10BitOutput) {
			m_b10BitOutput = (dc.bitsPerChannel >= 10);
			if (!m_b10BitOutput) {
				m_strMsgError = L"10 bit RGB is not enabled on this display or is not supported.";
			}
		}
	}

	std::memset(&m_pp, 0, sizeof(m_pp));
	if (m_bIsFullscreen) { // Exclusive mode fullscreen
		m_pp.Windowed = FALSE;
		m_pp.BackBufferWidth = d3ddm.Width;
		m_pp.BackBufferHeight = d3ddm.Height;
		m_pp.hDeviceWindow = m_hWnd;
		DLog(L"CBaseAP::CreateDXDevice : m_hWnd = %p", m_hWnd);
		m_pp.BackBufferCount = 3;
		m_pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
		m_pp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
		m_pp.Flags = D3DPRESENTFLAG_VIDEO;

		if (m_b10BitOutput) {
			if (FAILED(m_pD3D9Ex->CheckDeviceType(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, D3DFMT_A2R10G10B10, D3DFMT_A2R10G10B10, false))) {
				m_strMsgError = L"10 bit RGB is not supported by this graphics device in this resolution.";
				m_b10BitOutput = false;
			}
		}

		if (m_b10BitOutput) {
			m_pp.BackBufferFormat = D3DFMT_A2R10G10B10;
		} else {
			m_pp.BackBufferFormat = d3ddm.Format;
		}

		if (!m_FocusThread) {
			m_FocusThread = reinterpret_cast<CFocusThread*>(const_cast<void*>(static_cast<const void*>(AfxBeginThread(RUNTIME_CLASS(CFocusThread), 0, 0, 0))));
		}

		D3DDISPLAYMODEEX DisplayMode;
		std::memset(&DisplayMode, 0, sizeof(DisplayMode));
		DisplayMode.Size = sizeof(DisplayMode);
		m_pD3D9Ex->GetAdapterDisplayModeEx(m_CurrentAdapter, &DisplayMode, nullptr);

		DisplayMode.Format = m_pp.BackBufferFormat;
		m_pp.FullScreen_RefreshRateInHz = DisplayMode.RefreshRate;

		bTryToReset = bTryToReset && m_pDevice9Ex && SUCCEEDED(hr = m_pDevice9Ex->ResetEx(&m_pp, &DisplayMode));

		if (!bTryToReset) {
			m_pDevice9Ex.Release();

			hr = m_pD3D9Ex->CreateDeviceEx(
					m_CurrentAdapter, D3DDEVTYPE_HAL, m_FocusThread->GetFocusWindow(),
					D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE | D3DCREATE_MULTITHREADED | D3DCREATE_ENABLE_PRESENTSTATS | D3DCREATE_NOWINDOWCHANGES,
					&m_pp, &DisplayMode, &m_pDevice9Ex);
		}

		if (m_pDevice9Ex) {
			m_BackbufferFmt = m_pp.BackBufferFormat;
			m_DisplayFmt = DisplayMode.Format;
		}
	} else { // Windowed
		m_pp.Windowed = TRUE;
		m_pp.hDeviceWindow = m_hWnd;
		m_pp.SwapEffect = D3DSWAPEFFECT_COPY;
		m_pp.Flags = D3DPRESENTFLAG_VIDEO;
		m_pp.BackBufferCount = 1;
		m_pp.BackBufferWidth = backBufferSize.cx;
		m_pp.BackBufferHeight = backBufferSize.cy;
		m_BackbufferFmt = d3ddm.Format;
		m_DisplayFmt = d3ddm.Format;

		if (m_b10BitOutput) {
			if (FAILED(m_pD3D9Ex->CheckDeviceType(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, D3DFMT_A2R10G10B10, D3DFMT_A2R10G10B10, true))) {
				m_strMsgError = L"10 bit RGB is not supported by this graphics device in windowed mode.";
				m_b10BitOutput = false;
			}
		}

		if (m_b10BitOutput) {
			m_BackbufferFmt = D3DFMT_A2R10G10B10;
			m_pp.BackBufferFormat = D3DFMT_A2R10G10B10;
		}
		if (m_bCompositionEnabled) {
			// Desktop composition presents the whole desktop
			m_pp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
		} else {
			m_pp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
		}

		bTryToReset = bTryToReset && m_pDevice9Ex && SUCCEEDED(hr = m_pDevice9Ex->ResetEx(&m_pp, nullptr));

		if (!bTryToReset) {
			m_pDevice9Ex.Release();

			hr = m_pD3D9Ex->CreateDeviceEx(
					m_CurrentAdapter, D3DDEVTYPE_HAL, m_hWnd,
					D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE | D3DCREATE_MULTITHREADED | D3DCREATE_ENABLE_PRESENTSTATS,
					&m_pp, nullptr, &m_pDevice9Ex);
		}
	}

	if (m_pDevice9Ex) {
		while (hr == D3DERR_DEVICELOST) {
			DLog(L"D3DERR_DEVICELOST. Trying to Reset.");
			hr = m_pDevice9Ex->TestCooperativeLevel();
		}
		if (hr == D3DERR_DEVICENOTRESET) {
			DLog(L"D3DERR_DEVICENOTRESET");
			hr = m_pDevice9Ex->Reset(&m_pp);
		}

		if (m_pDevice9Ex) {
			m_pDevice9Ex->SetGPUThreadPriority(7);
		}
	}

	if (FAILED(hr)) {
		_Error.AppendFormat(L"CreateDevice() failed: %s\n", GetWindowsErrorMessage(hr, m_hD3D9));
		return hr;
	}

	m_pPSC.reset(DNew CPixelShaderCompiler(m_pDevice9Ex, true));

	if (m_Caps.StretchRectFilterCaps&D3DPTFILTERCAPS_MINFLINEAR && m_Caps.StretchRectFilterCaps&D3DPTFILTERCAPS_MAGFLINEAR) {
		m_filter = D3DTEXF_LINEAR;
	} else {
		m_filter = D3DTEXF_NONE;
	}

	InitMaxSubtitleTextureSize(m_SubpicSets.iMaxTexWidth, m_bIsFullscreen ? m_ScreenSize : backBufferSize);

	if (m_pSubPicAllocator) {
		m_pSubPicAllocator->ChangeDevice(m_pDevice9Ex);
	} else {
		m_pSubPicAllocator = DNew CDX9SubPicAllocator(m_pDevice9Ex, m_maxSubtitleTextureSize, 0);
		if (!m_pSubPicAllocator) {
			_Error += L"CDX9SubPicAllocator failed\n";
			return E_FAIL;
		}
	}

	CComPtr<ISubPicProvider> pSubPicProvider;
	if (m_pSubPicQueue) {
		m_pSubPicQueue->GetSubPicProvider(&pSubPicProvider);
	}

	hr = S_OK;
	if (!m_pSubPicQueue) {
		CAutoLock cAutoLock(this);
		m_pSubPicQueue = m_SubpicSets.nCount > 0
						 ? reinterpret_cast<ISubPicQueue*>(const_cast<void*>(static_cast<const void*>(DNew CSubPicQueue(m_SubpicSets.nCount, !m_SubpicSets.bAnimationWhenBuffering, m_SubpicSets.bAllowDrop, m_pSubPicAllocator, &hr))))
						 : reinterpret_cast<ISubPicQueue*>(const_cast<void*>(static_cast<const void*>(DNew CSubPicQueueNoThread(!m_SubpicSets.bAnimationWhenBuffering, m_pSubPicAllocator, &hr))));
	} else {
		m_pSubPicQueue->Invalidate();
	}
	if (!m_pSubPicQueue || FAILED(hr)) {
		_Error += L"m_pSubPicQueue failed\n";
		return E_FAIL;
	}

	if (pSubPicProvider) {
		m_pSubPicQueue->SetSubPicProvider(pSubPicProvider);
	}

	HRESULT hr2{ static_cast<HRESULT>(m_Font3D.InitDeviceObjects(m_pDevice9Ex)) };
	if (SUCCEEDED(hr2)) {
		const long minWidth{ 1600 };
		const int baseWidth{ static_cast<int>(std::min(m_ScreenSize.cx, minWidth)) };
		m_TextScale = static_cast<double>(baseWidth) / static_cast<double>(minWidth);
		const UINT fontH{ static_cast<UINT>((24 * m_TextScale)) };
		const UINT fontW{ static_cast<UINT>((11 * m_TextScale)) };
		hr2 = m_Font3D.CreateFontBitmap(L"Lucida Console", fontH, fontW, baseWidth < 800 ? 0 : D3DFONT_BOLD);
		SIZE charSize{};
		if (SUCCEEDED(hr2)) {
			charSize = m_Font3D.GetMaxCharMetric();
		}
	}
	DLogIf(FAILED(hr2), L"m_Font3D failed with error %s", HR2Str(hr2));

	if (m_pfD3DXCreateLine) {
		m_pfD3DXCreateLine (m_pDevice9Ex, &m_pLine);
	}
	m_LastAdapterCheck = GetPerfCounter();
	return S_OK;
}

[[nodiscard]] HRESULT CBaseAP::AllocSurfaces(const D3DFORMAT Format) {
	CAutoLock cAutoLock(this);
	CAutoLock cRenderLock(&m_allocatorLock);

	for (unsigned i{ 0U }; i < m_nSurfaces+2; ++i) {
		m_pVideoTextures[i].Release();
		m_pVideoSurfaces[i].Release();
	}
	m_pResizeTexture.Release();
	m_pScreenSizeTextures[0].Release();
	m_pScreenSizeTextures[1].Release();
	m_SurfaceFmt = Format;
	m_strMixerOutputFmt.Format(L"Mixer output : %s", GetD3DFormatStr(m_SurfaceFmt));

	HRESULT hr;
	const unsigned nTexturesNeeded{ static_cast<unsigned>(m_nSurfaces+2) };

	for (unsigned i{ 0U }; i < nTexturesNeeded; ++i) {
		if (FAILED(hr = m_pDevice9Ex->CreateTexture(
							m_nativeVideoSize.cx, m_nativeVideoSize.cy, 1, D3DUSAGE_RENDERTARGET, Format, D3DPOOL_DEFAULT, &m_pVideoTextures[i], nullptr))) {
			return hr;
		}

		if (FAILED(hr = m_pVideoTextures[i]->GetSurfaceLevel(0, &m_pVideoSurfaces[i]))) {
			return hr;
		}
	}

	hr = m_pDevice9Ex->ColorFill(m_pVideoSurfaces[m_iCurSurface], nullptr, 0);
	return S_OK;
}

void CBaseAP::DeleteSurfaces() {
	CAutoLock cAutoLock(this);
	CAutoLock cRenderLock(&m_allocatorLock);

	for (unsigned i{ 0U }; i < m_nSurfaces+2; ++i) {
		m_pVideoTextures[i].Release();
		m_pVideoSurfaces[i].Release();
	}
	m_pResizeTexture.Release();
}

// IAllocatorPresenter

[[nodiscard]] STDMETHODIMP CBaseAP::DisableSubPicInitialization() {
	if (m_pDevice9Ex) {
		// must be called before calling CreateRenderer
		return E_ILLEGAL_METHOD_CALL;
	}

	m_bEnableSubPic = false;

	return S_OK;
}

STDMETHODIMP_(SIZE) CBaseAP::GetVideoSize()
{
	SIZE size{ __super::GetVideoSize() };

	if ((m_iRotation == 90) || (m_iRotation == 270)) {
		std::swap(size.cx, size.cy);
	}

	return size;
}

STDMETHODIMP_(SIZE) CBaseAP::GetVideoSizeAR()
{
	SIZE size{ __super::GetVideoSizeAR() };

	if ((m_iRotation == 90) || (m_iRotation == 270)) {
		std::swap(size.cx, size.cy);
	}

	return size;
}

[[nodiscard]] STDMETHODIMP CBaseAP::SetRotation(const int rotation) {
	int angle{ rotation };
	if (AngleStep90(angle)) {
		if (angle != m_iRotation) {
			m_iRotation = angle;
			m_bOtherTransform = true;
		}

		return S_OK;
	}

	return  E_INVALIDARG;
}

STDMETHODIMP_(int) CBaseAP::GetRotation()
{
	return m_iRotation;
}

[[nodiscard]] STDMETHODIMP CBaseAP::SetFlip(const bool flip) {
	if (flip != m_bFlip) {
		m_bFlip = flip;
		m_bOtherTransform = true;
	}

	return S_OK;
}

STDMETHODIMP_(bool) CBaseAP::GetFlip()
{
	return m_bFlip;
}

[[nodiscard]] bool CBaseAP::ClipToSurface(IDirect3DSurface9* const pSurface, CRect& s, CRect& d){
	D3DSURFACE_DESC d3dsd;
	std::memset(&d3dsd, 0, sizeof(d3dsd));
	if (FAILED(pSurface->GetDesc(&d3dsd))) {
		return false;
	}

	const int w{ static_cast<int>(d3dsd.Width) }, h{ static_cast<int>(d3dsd.Height) };
	const int sw{ s.Width() }, sh{ s.Height() };
	const int dw{ d.Width() }, dh{ d.Height() };

	if ((d.left >= w) || (d.right < 0) || (d.top >= h) || (d.bottom < 0)
			|| (sw <= 0) || (sh <= 0) || (dw <= 0) || (dh <= 0)) {
		s.SetRectEmpty();
		d.SetRectEmpty();
		return true;
	}
	if (d.right > w) {
		s.right -= (d.right-w)*sw/dw;
		d.right = w;
	}
	if (d.bottom > h) {
		s.bottom -= (d.bottom-h)*sh/dh;
		d.bottom = h;
	}
	if (d.left < 0) {
		s.left += (0-d.left)*sw/dw;
		d.left = 0;
	}
	if (d.top < 0) {
		s.top += (0-d.top)*sh/dh;
		d.top = 0;
	}
	return true;
}

[[nodiscard]] HRESULT CBaseAP::InitShaderResizer() {
	int iShader{ -1 };

	switch (m_ExtraSets.iResizer) {
	case RESIZER_NEAREST:
	case RESIZER_BILINEAR:
		return S_FALSE;
	case RESIZER_SHADER_BSPLINE:   iShader = shader_bspline_x;   break;
	case RESIZER_SHADER_MITCHELL:  iShader = shader_mitchell_x;  break;
	case RESIZER_SHADER_CATMULL:   iShader = shader_catmull_x;   break;
	case RESIZER_SHADER_BICUBIC06: iShader = shader_bicubic06_x; break;
	case RESIZER_SHADER_BICUBIC08: iShader = shader_bicubic08_x; break;
	case RESIZER_SHADER_BICUBIC10: iShader = shader_bicubic10_x; break;
	case RESIZER_SHADER_LANCZOS2:  iShader = shader_lanczos2_x;  break;
	case RESIZER_SHADER_LANCZOS3:  iShader = shader_lanczos3_x;  break;
	case RESIZER_DXVA2:
	case RESIZER_DXVAHD:
	default:
		m_ExtraSets.iResizer = RESIZER_BILINEAR;
		return E_INVALIDARG;
	}

	if (m_pResizerPixelShaders[iShader]) {
		return S_OK;
	}

	if (m_Caps.PixelShaderVersion < D3DPS_VERSION(3, 0)) {
		return E_FAIL;
	}

	UINT resid{ 0U };

	switch (iShader) {
	case shader_bspline_x:   resid = IDF_SHADER_RESIZER_BSPLINE4_X;  break;
	case shader_mitchell_x:  resid = IDF_SHADER_RESIZER_MITCHELL4_X; break;
	case shader_catmull_x:   resid = IDF_SHADER_RESIZER_CATMULL4_X;  break;
	case shader_bicubic06_x: resid = IDF_SHADER_RESIZER_BICUBIC06_X; break;
	case shader_bicubic08_x: resid = IDF_SHADER_RESIZER_BICUBIC08_X; break;
	case shader_bicubic10_x: resid = IDF_SHADER_RESIZER_BICUBIC10_X; break;
	case shader_lanczos2_x:  resid = IDF_SHADER_RESIZER_LANCZOS2_X;  break;
	case shader_lanczos3_x:  resid = IDF_SHADER_RESIZER_LANCZOS3_X;  break;
	default:
		return E_INVALIDARG;
	}

	HRESULT hr{ static_cast<HRESULT>(CreateShaderFromResource(m_pDevice9Ex, &m_pResizerPixelShaders[iShader], resid)) };
	if (S_OK == hr) {
		hr = CreateShaderFromResource(m_pDevice9Ex, &m_pResizerPixelShaders[iShader + 1], resid + 1);
	}
	if (FAILED(hr)) {
		ASSERT(0);
		return hr;
	}

	if (!m_pResizerPixelShaders[shader_downscaling_x] || !m_pResizerPixelShaders[shader_downscaling_y]) {
		resid = IDF_SHADER_DOWNSCALER_SIMPLE_X;
		hr = CreateShaderFromResource(m_pDevice9Ex, &m_pResizerPixelShaders[shader_downscaling_x], resid);
		if (S_OK == hr) {
			hr = CreateShaderFromResource(m_pDevice9Ex, &m_pResizerPixelShaders[shader_downscaling_y], resid + 1);
		}
		ASSERT(S_OK == hr);
	}

	return S_OK;
}

[[nodiscard]] HRESULT CBaseAP::TextureCopy(IDirect3DTexture9* const pTexture){
	HRESULT hr;

	D3DSURFACE_DESC desc;
	if (!pTexture || (FAILED(pTexture->GetLevelDesc(0, &desc)))) {
		return E_FAIL;
	}

	const float w{ static_cast<float>(desc.Width) };
	const float h{ static_cast<float>(desc.Height) };
	std::array<MYD3DVERTEX<1>, 4U> v{{
		{0, 0, 0.5f, 2.0f, 0, 0},
		{w, 0, 0.5f, 2.0f, 1, 0},
		{0, h, 0.5f, 2.0f, 0, 1},
		{w, h, 0.5f, 2.0f, 1, 1},
	}};
	for (auto& item : v) {
		item.x -= 0.5;
		item.y -= 0.5;
	}
	hr = m_pDevice9Ex->SetTexture(0, pTexture);
	return TextureBlt(m_pDevice9Ex, v.data(), D3DTEXF_POINT);
}

[[nodiscard]] HRESULT CBaseAP::TextureCopyRect(
	IDirect3DTexture9* const pTexture,
	const CRect& srcRect, const CRect& dstRect,
	const D3DTEXTUREFILTERTYPE filter,
	const int iRotation, const bool bFlip){
	HRESULT hr;

	D3DSURFACE_DESC desc;
	if (!pTexture || (FAILED(pTexture->GetLevelDesc(0, &desc)))) {
		return E_FAIL;
	}

	const float dx{ static_cast<float>(1.0f / desc.Width) };
	const float dy{ static_cast<float>(1.0f / desc.Height) };

	std::array<POINT, 4U> points{};
	switch (iRotation) {
	case 90:
		points[0] = { dstRect.right, dstRect.top };
		points[1] = { dstRect.right, dstRect.bottom };
		points[2] = { dstRect.left,  dstRect.top };
		points[3] = { dstRect.left,  dstRect.bottom };
		break;
	case 180:
		points[0] = { dstRect.right, dstRect.bottom };
		points[1] = { dstRect.left,  dstRect.bottom };
		points[2] = { dstRect.right, dstRect.top };
		points[3] = { dstRect.left,  dstRect.top };
		break;
	case 270:
		points[0] = { dstRect.left,  dstRect.bottom };
		points[1] = { dstRect.left,  dstRect.top };
		points[2] = { dstRect.right, dstRect.bottom };
		points[3] = { dstRect.right, dstRect.top };
		break;
	default:
		points[0] = { dstRect.left,  dstRect.top };
		points[1] = { dstRect.right, dstRect.top };
		points[2] = { dstRect.left,  dstRect.bottom };
		points[3] = { dstRect.right, dstRect.bottom };
		break;
	}

	if (bFlip) {
		std::swap(points[0], points[1]);
		std::swap(points[2], points[3]);
	}

	std::array<MYD3DVERTEX<1>, 4U> v{{
		{static_cast<float>(points[0].x) - 0.5f, static_cast<float>(points[0].y) - 0.5f, 0.5f, 2.0f, {srcRect.left * dx, srcRect.top * dy} },
		{static_cast<float>(points[1].x) - 0.5f, static_cast<float>(points[1].y) - 0.5f, 0.5f, 2.0f, {srcRect.right * dx, srcRect.top * dy} },
		{static_cast<float>(points[2].x) - 0.5f, static_cast<float>(points[2].y) - 0.5f, 0.5f, 2.0f, {srcRect.left * dx, srcRect.bottom * dy} },
		{static_cast<float>(points[3].x) - 0.5f, static_cast<float>(points[3].y) - 0.5f, 0.5f, 2.0f, {srcRect.right * dx, srcRect.bottom * dy} },
	}};

	hr = m_pDevice9Ex->SetTexture(0, pTexture);
	hr = m_pDevice9Ex->SetPixelShader(nullptr);
	hr = TextureBlt(m_pDevice9Ex, v.data(), filter);

	return hr;
}

[[nodiscard]] HRESULT CBaseAP::DrawRect(const D3DCOLOR _Color, const CRect &_Rect) {
	std::array<MYD3DVERTEX<0>, 4U> v{{
		{static_cast<float>(_Rect.left), static_cast<float>(_Rect.top), 0.5f, 2.0f, _Color},
		{static_cast<float>(_Rect.right), static_cast<float>(_Rect.top), 0.5f, 2.0f, _Color},
		{static_cast<float>(_Rect.left), static_cast<float>(_Rect.bottom), 0.5f, 2.0f, _Color},
		{static_cast<float>(_Rect.right), static_cast<float>(_Rect.bottom), 0.5f, 2.0f, _Color},
	}};
	for (auto& item : v) {
		item.x -= 0.5;
		item.y -= 0.5;
	}
	return DrawRectBase(m_pDevice9Ex, v.data());
}

[[nodiscard]] HRESULT CBaseAP::TextureResizeShader(
	IDirect3DTexture9* const pTexture,
	const CRect& srcRect, const CRect& dstRect,
	IDirect3DPixelShader9* const pShader,
	const int iRotation, const bool bFlip){
	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	D3DSURFACE_DESC desc;
	if (!pTexture || (FAILED(pTexture->GetLevelDesc(0, &desc)))) {
		return E_FAIL;
	}

	const float dx{ static_cast<float>(1.0f / desc.Width) };
	const float dy{ static_cast<float>(1.0f / desc.Height) };

	float scale_x{ static_cast<float>(srcRect.Width()) };
	float scale_y{ static_cast<float>(srcRect.Height()) };
	if ((iRotation == 90) || (iRotation == 270)) {
		scale_x /= dstRect.Height();
		scale_y /= dstRect.Width();
	} else {
		scale_x /= dstRect.Width();
		scale_y /= dstRect.Height();
	}

	//const float steps_x = floor(scale_x + 0.5f);
	//const float steps_y = floor(scale_y + 0.5f);

	const float tx0{ static_cast<float>(static_cast<float>(srcRect.left) - 0.5f) };
	const float ty0{ static_cast<float>(static_cast<float>(srcRect.top) - 0.5f) };
	const float tx1{ static_cast<float>(static_cast<float>(srcRect.right) - 0.5f) };
	const float ty1{ static_cast<float>(static_cast<float>(srcRect.bottom) - 0.5f) };

	std::array<POINT, 4U> points{};
	switch (iRotation) {
	case 90:
		points[0] = { dstRect.right, dstRect.top };
		points[1] = { dstRect.right, dstRect.bottom };
		points[2] = { dstRect.left,  dstRect.top };
		points[3] = { dstRect.left,  dstRect.bottom };
		break;
	case 180:
		points[0] = { dstRect.right, dstRect.bottom };
		points[1] = { dstRect.left,  dstRect.bottom };
		points[2] = { dstRect.right, dstRect.top };
		points[3] = { dstRect.left,  dstRect.top };
		break;
	case 270:
		points[0] = { dstRect.left,  dstRect.bottom };
		points[1] = { dstRect.left,  dstRect.top };
		points[2] = { dstRect.right, dstRect.bottom };
		points[3] = { dstRect.right, dstRect.top };
		break;
	default:
		points[0] = { dstRect.left,  dstRect.top };
		points[1] = { dstRect.right, dstRect.top };
		points[2] = { dstRect.left,  dstRect.bottom };
		points[3] = { dstRect.right, dstRect.bottom };
		break;
	}

	if (bFlip) {
		std::swap(points[0], points[1]);
		std::swap(points[2], points[3]);
	}

	std::array<MYD3DVERTEX<1>, 4U> v{{
		{ static_cast<float>(points[0].x) - 0.5f, static_cast<float>(points[0].y) - 0.5f, 0.5f, 2.0f, {tx0, ty0} },
		{ static_cast<float>(points[1].x) - 0.5f, static_cast<float>(points[1].y) - 0.5f, 0.5f, 2.0f, {tx1, ty0} },
		{ static_cast<float>(points[2].x) - 0.5f, static_cast<float>(points[2].y) - 0.5f, 0.5f, 2.0f, {tx0, ty1} },
		{ static_cast<float>(points[3].x) - 0.5f, static_cast<float>(points[3].y) - 0.5f, 0.5f, 2.0f, {tx1, ty1} },
	}};

	std::array<std::array<float, 4U>, 2U> fConstData{{
		{ dx, dy, 0, 0 },
		{ scale_x, scale_y, 0, 0 },
	}};
	hr = m_pDevice9Ex->SetPixelShaderConstantF(0, reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(fConstData.data()))), std::size(fConstData));
	hr = m_pDevice9Ex->SetPixelShader(pShader);

	hr = m_pDevice9Ex->SetTexture(0, pTexture);
	hr = TextureBlt(m_pDevice9Ex, v.data(), D3DTEXF_POINT);
	m_pDevice9Ex->SetPixelShader(nullptr);

	return hr;
}

[[nodiscard]] HRESULT CBaseAP::ResizeShaderPass(
	IDirect3DTexture9* const pTexture, IDirect3DSurface9* const pRenderTarget,
	const CRect& srcRect, const CRect& dstRect,
	const int iShaderX){
	HRESULT hr{ static_cast<HRESULT>(S_OK) };
	const int w2{ static_cast<int>(dstRect.Width()) };
	const int h2{ static_cast<int>(dstRect.Height()) };
	[[maybe_unused]] const int k{ 2 };

	IDirect3DPixelShader9* const pShaderUpscaleX{ m_pResizerPixelShaders[iShaderX] };
	IDirect3DPixelShader9* const pShaderUpscaleY{ m_pResizerPixelShaders[iShaderX+1] };
	IDirect3DPixelShader9* const pShaderDownscaleX{ m_pResizerPixelShaders[shader_downscaling_x] };
	IDirect3DPixelShader9* const pShaderDownscaleY{ m_pResizerPixelShaders[shader_downscaling_y] };

	int w1, h1;
	IDirect3DPixelShader9* resizerX;
	IDirect3DPixelShader9* resizerY;
	if ((m_iRotation == 90) || (m_iRotation == 270)) {
		w1 = srcRect.Height();
		h1 = srcRect.Width();
		resizerX = (w1 == w2) ? nullptr : (w1 > 2 * w2) ? pShaderDownscaleY : pShaderUpscaleY; // use Y scaling here
		if (resizerX) {
			resizerY = (h1 == h2) ? nullptr : (h1 > 2 * h2) ? pShaderDownscaleY : pShaderUpscaleY;
		} else {
			resizerY = (h1 == h2) ? nullptr : (h1 > 2 * h2) ? pShaderDownscaleX : pShaderUpscaleX; // use X scaling here
		}
	} else {
		w1 = srcRect.Width();
		h1 = srcRect.Height();
		resizerX = (w1 == w2) ? nullptr : (w1 > 2 * w2) ? pShaderDownscaleX : pShaderUpscaleX;
		resizerY = (h1 == h2) ? nullptr : (h1 > 2 * h2) ? pShaderDownscaleY : pShaderUpscaleY;
	}

	if (resizerX && resizerY) {
		// two pass resize

		D3DSURFACE_DESC desc;
		pRenderTarget->GetDesc(&desc);

		// check intermediate texture
		const UINT texWidth{ static_cast<UINT>(desc.Width) };
		const UINT texHeight{ static_cast<UINT>(h1) };

		if (m_pResizeTexture && (m_pResizeTexture->GetLevelDesc(0, &desc) == D3D_OK)) {
			if ((texWidth != desc.Width) || (texHeight != desc.Height)) {
				m_pResizeTexture.Release(); // need new texture
			}
		}

		if (!m_pResizeTexture) {
			hr = m_pDevice9Ex->CreateTexture(
				texWidth, texHeight, 1, D3DUSAGE_RENDERTARGET,
				D3DFMT_A16B16G16R16F, // use only float textures here
				D3DPOOL_DEFAULT, &m_pResizeTexture, nullptr);
			if (FAILED(hr) || (FAILED(m_pResizeTexture->GetLevelDesc(0, &desc)))) {
				m_pResizeTexture.Release();
				DLog(L"CDX9VideoProcessor::ProcessTex() : m_TexResize.Create() failed with error %s", HR2Str(hr));
				return TextureCopyRect(pTexture, srcRect, dstRect, D3DTEXF_LINEAR, m_iRotation, m_bFlip);
			}
		}

		CRect resizeRect{dstRect.left, 0, dstRect.right, static_cast<int>(texHeight)};
		CComPtr<IDirect3DSurface9> pResizeSurface;
		hr = m_pResizeTexture->GetSurfaceLevel(0, &pResizeSurface);

		// resize width
		hr = m_pDevice9Ex->SetRenderTarget(0, pResizeSurface);
		hr = TextureResizeShader(pTexture, srcRect, resizeRect, resizerX, m_iRotation, m_bFlip);

		// resize height
		hr = m_pDevice9Ex->SetRenderTarget(0, pRenderTarget);
		hr = TextureResizeShader(m_pResizeTexture, resizeRect, dstRect, resizerY, 0, false);
	}
	else {
		hr = m_pDevice9Ex->SetRenderTarget(0, pRenderTarget);

		if (resizerX) {
			// one pass resize for width
			hr = TextureResizeShader(pTexture, srcRect, dstRect, resizerX, m_iRotation, m_bFlip);
		}
		else if (resizerY) {
			// one pass resize for height
			hr = TextureResizeShader(pTexture, srcRect, dstRect, resizerY, m_iRotation, m_bFlip);
		}
		else {
			// no resize
			hr = m_pDevice9Ex->SetRenderTarget(0, pRenderTarget);
			hr = TextureCopyRect(pTexture, srcRect, dstRect, D3DTEXF_POINT, m_iRotation, m_bFlip);
		}
	}

	DLogIf(FAILED(hr), L"CDX9VideoProcessor::ResizeShaderPass() : failed with error %s", HR2Str(hr));

	return hr;
}

[[nodiscard]] HRESULT CBaseAP::AlphaBlt(RECT* const pSrc, RECT* const pDst, IDirect3DTexture9* const pTexture){
	if (!pSrc || !pDst) {
		return E_POINTER;
	}

	CRect src{*pSrc}, dst{*pDst};

	HRESULT hr;

	do {
		D3DSURFACE_DESC d3dsd;
		std::memset(&d3dsd, 0, sizeof(d3dsd));
		if (FAILED(pTexture->GetLevelDesc(0, &d3dsd)) /*|| d3dsd.Type != D3DRTYPE_TEXTURE*/) {
			break;
		}

		const float w{ static_cast<float>(d3dsd.Width) };
		const float h{ static_cast<float>(d3dsd.Height) };

		struct pVertices_t {
			float x, y, z, rhw;
			float tu, tv;
		};

		std::array<pVertices_t, 4U> pVertices{{
			{static_cast<float>(dst.left),  static_cast<float>(dst.top),    0.5f, 2.0f, static_cast<float>(src.left) / w,  static_cast<float>(src.top) / h},
			{static_cast<float>(dst.right), static_cast<float>(dst.top),    0.5f, 2.0f, static_cast<float>(src.right) / w, static_cast<float>(src.top) / h},
			{static_cast<float>(dst.left),  static_cast<float>(dst.bottom), 0.5f, 2.0f, static_cast<float>(src.left) / w,  static_cast<float>(src.bottom) / h},
			{static_cast<float>(dst.right), static_cast<float>(dst.bottom), 0.5f, 2.0f, static_cast<float>(src.right) / w, static_cast<float>(src.bottom) / h},
		}};

		hr = m_pDevice9Ex->SetTexture(0, pTexture);

		// GetRenderState fails for devices created with D3DCREATE_PUREDEVICE
		// so we need to provide default values in case GetRenderState fails
		DWORD abe, sb, db;
		if (FAILED(m_pDevice9Ex->GetRenderState(D3DRS_ALPHABLENDENABLE, &abe)))
			{ abe = FALSE; }
		if (FAILED(m_pDevice9Ex->GetRenderState(D3DRS_SRCBLEND, &sb)))
			{ sb = D3DBLEND_ONE; }
		if (FAILED(m_pDevice9Ex->GetRenderState(D3DRS_DESTBLEND, &db)))
			{ db = D3DBLEND_ZERO; }

		hr = m_pDevice9Ex->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		hr = m_pDevice9Ex->SetRenderState(D3DRS_LIGHTING, FALSE);
		hr = m_pDevice9Ex->SetRenderState(D3DRS_ZENABLE, FALSE);
		hr = m_pDevice9Ex->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
		hr = m_pDevice9Ex->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE); // pre-multiplied src and ...
		hr = m_pDevice9Ex->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA); // ... inverse alpha channel for dst

		hr = m_pDevice9Ex->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
		hr = m_pDevice9Ex->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
		hr = m_pDevice9Ex->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);

		hr = m_pDevice9Ex->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		hr = m_pDevice9Ex->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		hr = m_pDevice9Ex->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);

		hr = m_pDevice9Ex->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		hr = m_pDevice9Ex->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);

		hr = m_pDevice9Ex->SetPixelShader(nullptr);

		hr = m_pDevice9Ex->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
		hr = m_pDevice9Ex->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, pVertices.data(), sizeof(pVertices[0]));

		m_pDevice9Ex->SetTexture(0, nullptr);

		m_pDevice9Ex->SetRenderState(D3DRS_ALPHABLENDENABLE, abe);
		m_pDevice9Ex->SetRenderState(D3DRS_SRCBLEND, sb);
		m_pDevice9Ex->SetRenderState(D3DRS_DESTBLEND, db);

		return S_OK;
	} while (0);
	return E_FAIL;
}

// Update the array m_llJitters with a new vsync period. Calculate min, max and stddev.
void CBaseAP::SyncStats(const LONGLONG syncTime) {
	m_nNextJitter = (m_nNextJitter+1) % NB_JITTER;
	const LONGLONG jitter{ static_cast<LONGLONG>(syncTime - m_llLastSyncTime) };
	m_llJitters[m_nNextJitter] = jitter;
	const double syncDeviation{ static_cast<double>((m_llJitters[m_nNextJitter] - m_fJitterMean) / 10000.0) };
	if (std::abs(syncDeviation) > (GetDisplayCycle() / 2)) {
		++m_uSyncGlitches;
	}

	LONGLONG llJitterSum{ 0 };
	for (const auto& jitter : m_llJitters) {
		llJitterSum += jitter;
	}
	m_fJitterMean = static_cast<double>(llJitterSum) / NB_JITTER;

	double DeviationSum{ 0 };
	for (const auto& jitter : m_llJitters) {
		const double deviation{ static_cast<double>(jitter - m_fJitterMean) };
		DeviationSum += deviation * deviation;
		LONGLONG deviationInt{ static_cast<LONGLONG>(std::llround(deviation)) };
		expand_range(deviationInt, m_MinJitter, m_MaxJitter);
	}

	m_fJitterStdDev = std::sqrt(DeviationSum/NB_JITTER);
	m_fAvrFps = 10000000.0/(static_cast<double>(llJitterSum)/NB_JITTER);
	m_llLastSyncTime = syncTime;
}

// Collect the difference between periodEnd and periodStart in an array, calculate mean and stddev.
void CBaseAP::SyncOffsetStats(const LONGLONG syncOffset) {
	m_nNextSyncOffset = (m_nNextSyncOffset+1) % NB_JITTER;
	m_llSyncOffsets[m_nNextSyncOffset] = syncOffset;

	LONGLONG AvrageSum{ 0 };
	for (const auto& offset : m_llSyncOffsets) {
		AvrageSum += offset;
		expand_range(offset, m_MinSyncOffset, m_MaxSyncOffset);
	}
	const double MeanOffset{ static_cast<double>(static_cast<double>(AvrageSum)/NB_JITTER) };

	double DeviationSum{ 0 };
	for (const auto& offset : m_llSyncOffsets) {
		const double Deviation{ static_cast<double>(static_cast<double>(offset) - MeanOffset) };
		DeviationSum += Deviation*Deviation;
	}
	const double StdDev{ static_cast<double>(std::sqrt(DeviationSum/NB_JITTER)) };

	m_fSyncOffsetAvr = MeanOffset;
	m_fSyncOffsetStdDev = StdDev;
}

// Present a sample (frame) using DirectX.
STDMETHODIMP_(bool) CBaseAP::Paint([[maybe_unused]] const bool fAll)
{
	if (m_bPendingResetDevice) {
		SendResetRequest();
		return false;
	}

	D3DRASTER_STATUS rasterStatus;
	REFERENCE_TIME llCurRefTime{ 0 };
	REFERENCE_TIME llSyncOffset{ 0 };
	double dSyncOffset{ 0.0 };

	CAutoLock cRenderLock(&m_allocatorLock);

	// Estimate time for next vblank based on number of remaining lines in this frame. This algorithm seems to be
	// accurate within one ms why there should not be any need for a more accurate one. The wiggly line seen
	// when using sync to nearest and sync display is most likely due to inaccuracies in the audio-card-based
	// reference clock. The wiggles are not seen with the perfcounter-based reference clock of the sync to video option.
	m_pDevice9Ex->GetRasterStatus(0, &rasterStatus);
	m_uScanLineEnteringPaint = rasterStatus.ScanLine;
	if (m_pRefClock) {
		m_pRefClock->GetTime(&llCurRefTime);
	}
	const int dScanLines{ static_cast<int>(std::max(m_ScreenSize.cy - static_cast<LONG>(m_uScanLineEnteringPaint), 0L)) };
	dSyncOffset = dScanLines * m_dDetectedScanlineTime; // ms
	llSyncOffset = static_cast<REFERENCE_TIME>(10000.0 * dSyncOffset); // Reference time units (100 ns)
	m_llEstVBlankTime = llCurRefTime + llSyncOffset; // Estimated time for the start of next vblank

	if ((m_windowRect.right <= m_windowRect.left) || (m_windowRect.bottom <= m_windowRect.top)
			|| (m_nativeVideoSize.cx <= 0) || (m_nativeVideoSize.cy <= 0)
			|| !m_pVideoSurfaces[0]) {
		return false;
	}

	HRESULT hr;
	CRect rSrcVid{CPoint{0, 0}, m_nativeVideoSize};
	CRect rDstVid{m_videoRect};
	CRect rSrcPri{CPoint{0, 0}, m_windowRect.Size()};
	CRect rDstPri{m_windowRect};

	m_pDevice9Ex->BeginScene();

	CComPtr<IDirect3DSurface9> pBackBuffer;
	m_pDevice9Ex->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pBackBuffer);
	m_pDevice9Ex->SetRenderTarget(0, pBackBuffer);
	hr = m_pDevice9Ex->Clear(0, nullptr, D3DCLEAR_TARGET, 0, 1.0f, 0);

	if (!rDstVid.IsRectEmpty()) {
		if (m_pVideoTextures[m_iCurSurface]) {
			CComPtr<IDirect3DTexture9> pVideoTexture{ m_pVideoTextures[m_iCurSurface] };

			unsigned src{ static_cast<unsigned>(m_iCurSurface) };
			unsigned dst{ static_cast<unsigned>(m_nSurfaces) };

			if (m_inputExtFormat.VideoTransferMatrix == VIDEOTRANSFERMATRIX_YCgCo) {
				if (!m_pPSCorrectionYCgCo) {
					hr = CreateShaderFromResource(m_pDevice9Ex, &m_pPSCorrectionYCgCo, IDF_SHADER_CORRECTION_YCGCO);
				}

				if (m_pPSCorrectionYCgCo) {
					hr = m_pDevice9Ex->SetRenderTarget(0, m_pVideoSurfaces[dst]);
					hr = m_pDevice9Ex->SetPixelShader(m_pPSCorrectionYCgCo);
					TextureCopy(m_pVideoTextures[src]);
					pVideoTexture = m_pVideoTextures[dst];
					src = dst;
					++dst;

					hr = m_pDevice9Ex->SetRenderTarget(0, pBackBuffer);
					hr = m_pDevice9Ex->SetPixelShader(nullptr);
				}
			}

			// pre-resize pixel shaders
			if (m_pPixelShaders.size()) {
				static __int64 counter{ 0 };
				static long start{ static_cast<long>(std::clock()) };

				const long stop{ static_cast<long>(std::clock()) };
				const long diff{ static_cast<long>(stop - start) };

				if (diff >= 10*60*CLOCKS_PER_SEC) {
					start = stop;    // reset after 10 min (ps float has its limits in both range and accuracy)
				}

				D3DSURFACE_DESC desc;
				m_pVideoTextures[src]->GetLevelDesc(0, &desc);

				std::array<std::array<float, 4U>, 2U> fConstData{{
					{static_cast<float>(desc.Width), static_cast<float>(desc.Height), static_cast<float>((counter++)), static_cast<float>(diff) / CLOCKS_PER_SEC},
					{1.0f / desc.Width, 1.0f / desc.Height, 0, 0},
				}};
				hr = m_pDevice9Ex->SetPixelShaderConstantF(0, reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(fConstData.data()))), std::size(fConstData));

				for (auto& Shader : m_pPixelShaders) {
					hr = m_pDevice9Ex->SetRenderTarget(0, m_pVideoSurfaces[dst]);
					if (!Shader.m_pPixelShader) {
						Shader.Compile(m_pPSC.get());
					}
					hr = m_pDevice9Ex->SetPixelShader(Shader.m_pPixelShader);
					TextureCopy(m_pVideoTextures[src]);
					pVideoTexture = m_pVideoTextures[dst];

					src = dst;
					if (++dst >= m_nSurfaces+2) {
						dst = m_nSurfaces;
					}
				}

				hr = m_pDevice9Ex->SetRenderTarget(0, pBackBuffer);
				hr = m_pDevice9Ex->SetPixelShader(nullptr);
			}

			// init post-resize pixel shaders
			bool bScreenSpacePixelShaders{ static_cast<bool>(m_pPixelShadersScreenSpace.size() > 0U) };
			if (bScreenSpacePixelShaders && (!m_pScreenSizeTextures[0] || !m_pScreenSizeTextures[1])) {
				const UINT texWidth{ static_cast<UINT>(std::min(static_cast<DWORD>(m_ScreenSize.cx), m_Caps.MaxTextureWidth)) };
				const UINT texHeight{ static_cast<UINT>(std::min(static_cast<DWORD>(m_ScreenSize.cy), m_Caps.MaxTextureHeight)) };

				if ((D3D_OK != m_pDevice9Ex->CreateTexture(
							texWidth, texHeight, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
							D3DPOOL_DEFAULT, &m_pScreenSizeTextures[0], nullptr))
					|| (D3D_OK != m_pDevice9Ex->CreateTexture(
							texWidth, texHeight, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
							D3DPOOL_DEFAULT, &m_pScreenSizeTextures[1], nullptr))) {
					ASSERT(0);
					m_pScreenSizeTextures[0].Release();
					m_pScreenSizeTextures[1].Release();
					bScreenSpacePixelShaders = false; // will do 1 pass then
				}
			}

			CComPtr<IDirect3DSurface9> pRT;

			if (bScreenSpacePixelShaders) {
				hr = m_pScreenSizeTextures[1]->GetSurfaceLevel(0, &pRT);
				if (hr != S_OK) {
					bScreenSpacePixelShaders = false;
				}
				if (bScreenSpacePixelShaders) {
					hr = m_pDevice9Ex->SetRenderTarget(0, pRT);
					if (hr != S_OK) {
						bScreenSpacePixelShaders = false;
					}
					hr = m_pDevice9Ex->Clear(0, nullptr, D3DCLEAR_TARGET, 0, 1.0f, 0);
				}
			}
			if (!pRT) {
				pRT = pBackBuffer;
			}

			// resize
			if (rSrcVid.Size() != rDstVid.Size()) {
				// init resizer
				hr = InitShaderResizer();

				switch (m_ExtraSets.iResizer) {
				case RESIZER_NEAREST:
					m_wsResizer = L"Nearest neighbor";
					hr = TextureCopyRect(pVideoTexture, rSrcVid, rDstVid, D3DTEXF_POINT, m_iRotation, m_bFlip);
					break;
				case RESIZER_BILINEAR:
					m_wsResizer = L"Bilinear";
					hr = TextureCopyRect(pVideoTexture, rSrcVid, rDstVid, D3DTEXF_LINEAR, m_iRotation, m_bFlip);
					break;
				case RESIZER_SHADER_BSPLINE:
					m_wsResizer = L"B-spline";
					hr = ResizeShaderPass(pVideoTexture, pRT, rSrcVid, rDstVid, shader_bspline_x);
					break;
				case RESIZER_SHADER_MITCHELL:
					m_wsResizer = L"Mitchell-Netravali";
					hr = ResizeShaderPass(pVideoTexture, pRT, rSrcVid, rDstVid, shader_mitchell_x);
					break;
				case RESIZER_SHADER_CATMULL:
					m_wsResizer = L"Catmull-Rom";
					hr = ResizeShaderPass(pVideoTexture, pRT, rSrcVid, rDstVid, shader_catmull_x);
					break;
				case RESIZER_SHADER_BICUBIC06:
					m_wsResizer = L"Bicubic A=-0.6";
					hr = ResizeShaderPass(pVideoTexture, pRT, rSrcVid, rDstVid, shader_bicubic06_x);
					break;
				case RESIZER_SHADER_BICUBIC08:
					m_wsResizer = L"Bicubic A=-0.8";
					hr = ResizeShaderPass(pVideoTexture, pRT, rSrcVid, rDstVid, shader_bicubic08_x);
					break;
				case RESIZER_SHADER_BICUBIC10:
					m_wsResizer = L"Bicubic A=-1.0";
					hr = ResizeShaderPass(pVideoTexture, pRT, rSrcVid, rDstVid, shader_bicubic10_x);
					break;
				case RESIZER_SHADER_LANCZOS2:
					m_wsResizer = L"Lanczos2";
					hr = ResizeShaderPass(pVideoTexture, pRT, rSrcVid, rDstVid, shader_lanczos2_x);
					break;
				case RESIZER_SHADER_LANCZOS3:
					m_wsResizer = L"Lanczos3";
					hr = ResizeShaderPass(pVideoTexture, pRT, rSrcVid, rDstVid, shader_lanczos3_x);
					break;
				}
			} else {
				m_wsResizer = L""; // empty string, not nullptr
				hr = TextureCopyRect(pVideoTexture, rSrcVid, rDstVid, D3DTEXF_POINT, m_iRotation, m_bFlip);
			}

			// post-resize pixel shaders
			if (bScreenSpacePixelShaders) {
				static __int64 counter{ 555 };
				static long start{ static_cast<long>(std::clock() + 333) };

				const long stop{ static_cast<long>(std::clock() + 333) };
				const long diff{ static_cast<long>(stop - start) };

				if (diff >= 10*60*CLOCKS_PER_SEC) {
					start = stop;    // reset after 10 min (ps float has its limits in both range and accuracy)
				}

				D3DSURFACE_DESC desc;
				m_pScreenSizeTextures[0]->GetLevelDesc(0, &desc);

				std::array<std::array<float, 4U>, 2U> fConstData{{
					{static_cast<float>(desc.Width), static_cast<float>(desc.Height), static_cast<float>((counter++)), static_cast<float>(diff) / CLOCKS_PER_SEC},
					{1.0f / desc.Width, 1.0f / desc.Height, 0, 0},
				}};
				hr = m_pDevice9Ex->SetPixelShaderConstantF(0, reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(fConstData.data()))), std::size(fConstData));

				int src{ 1 }, dst{ 0 };

				if (m_pPixelShadersScreenSpace.size()) {
					const auto it_last{ --m_pPixelShadersScreenSpace.end() };

					for (auto it{ m_pPixelShadersScreenSpace.begin() }, end{ m_pPixelShadersScreenSpace.end() }; it != end; ++it) {
						if (it == it_last) {
							m_pDevice9Ex->SetRenderTarget(0, pBackBuffer);
						}
						else {
							CComPtr<IDirect3DSurface9> pRT;
							hr = m_pScreenSizeTextures[dst]->GetSurfaceLevel(0, &pRT);
							m_pDevice9Ex->SetRenderTarget(0, pRT);
						}

						auto& Shader{ (*it) };
						if (!Shader.m_pPixelShader) {
							Shader.Compile(m_pPSC.get());
						}
						hr = m_pDevice9Ex->SetPixelShader(Shader.m_pPixelShader);
						TextureCopy(m_pScreenSizeTextures[src]);

						std::swap(src, dst);
					}
				}

				hr = m_pDevice9Ex->SetPixelShader(nullptr);
			}
		} else {
			if (pBackBuffer) {
				ClipToSurface(pBackBuffer, rSrcVid, rDstVid);
				// rSrcVid has to be aligned on mod2 for yuy2->rgb conversion with StretchRect
				rSrcVid.left &= ~1;
				rSrcVid.right &= ~1;
				rSrcVid.top &= ~1;
				rSrcVid.bottom &= ~1;
				hr = m_pDevice9Ex->StretchRect(m_pVideoSurfaces[m_iCurSurface], rSrcVid, pBackBuffer, rDstVid, m_filter);
				if (FAILED(hr)) {
					return false;
				}
			}
		}
	}

	AlphaBltSubPic(rDstPri, rDstVid, GetStereoSubtitlesOffset(m_rtNow));

	if (m_ExtraSets.iDisplayStats) {
		DrawStats();
	}

	if (m_bAlphaBitmapEnable && m_pAlphaBitmapTexture) {
		AlphaBlt(rSrcPri, rDstPri, m_pAlphaBitmapTexture);
	}

	m_pDevice9Ex->EndScene();

	if (m_bIsFullscreen) {
		hr = m_pDevice9Ex->PresentEx(nullptr, nullptr, nullptr, nullptr, 0);
	} else {
		hr = m_pDevice9Ex->PresentEx(rSrcPri, rDstPri, nullptr, nullptr, 0);
	}
	if (FAILED(hr)) {
		DLog(L"CBaseAP::Paint : Device lost or something");
	}

	// Calculate timing statistics
	if (m_pRefClock) {
		m_pRefClock->GetTime(&llCurRefTime);    // To check if we called Present too late to hit the right vsync
	}
	m_llEstVBlankTime = std::max(m_llEstVBlankTime, llCurRefTime); // Sometimes the real value is larger than the estimated value (but never smaller)
	if (m_ExtraSets.iDisplayStats < 3) { // Partial on-screen statistics
		SyncStats(m_llEstVBlankTime);    // Max of estimate and real. Sometimes Present may actually return immediately so we need the estimate as a lower bound
	}
	if (m_ExtraSets.iDisplayStats == 1) { // Full on-screen statistics
		SyncOffsetStats(-llSyncOffset);    // Minus because we want time to flow downward in the graph in DrawStats
	}

	// Adjust sync
	double frameCycle{ static_cast<double>((m_llSampleTime - m_llLastSampleTime) / 10000.0) };
	if (frameCycle < 0) {
		frameCycle = 0.0;    // Happens when searching.
	}

	if (m_ExtraSets.iSynchronizeMode == SYNCHRONIZE_VIDEO) {
		m_pGenlock->ControlClock(dSyncOffset, frameCycle);
	} else {
		m_pGenlock->UpdateStats(dSyncOffset, frameCycle);    // No sync or sync to nearest neighbor
	}

	m_dFrameCycle = m_pGenlock->frameCycleAvg;
	if (m_dFrameCycle > 0.0) {
		m_fps = 1000.0 / m_dFrameCycle;
	}
	m_dCycleDifference = GetCycleDifference();
	if (std::abs(m_dCycleDifference) < 0.05) { // If less than 5% speed difference
		m_bSnapToVSync = true;
	} else {
		m_bSnapToVSync = false;
	}

	// Check how well audio is matching rate (if at all)
	DWORD tmp;
	if (m_pAudioStats != nullptr) {
		m_pAudioStats->GetStatParam(AM_AUDREND_STAT_PARAM_SLAVE_ACCUMERROR, reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(&m_lAudioLag))), &tmp);
		expand_range(static_cast<long>(m_lAudioLag), m_lAudioLagMin, m_lAudioLagMax);
		m_pAudioStats->GetStatParam(AM_AUDREND_STAT_PARAM_SLAVE_MODE, &m_lAudioSlaveMode, &tmp);
	}

	bool bResetDevice{ static_cast<bool>(m_bPendingResetDevice) };
	if (((hr == D3DERR_DEVICELOST) && (m_pDevice9Ex->TestCooperativeLevel() == D3DERR_DEVICENOTRESET)) || (hr == S_PRESENT_MODE_CHANGED)) {
		bResetDevice = true;
	}
	if (m_bNeedResetDevice) {
		m_bNeedResetDevice = false;
		bResetDevice = true;
	}

	BOOL bCompositionEnabled{ false };
	DwmIsCompositionEnabled(&bCompositionEnabled);

	if (bCompositionEnabled != m_bCompositionEnabled) {
		if (m_bIsFullscreen) {
			m_bCompositionEnabled = bCompositionEnabled;
		} else {
			bResetDevice = true;
		}
	}

	if (m_ExtraSets.bResetDevice) {
		const LONGLONG time{ static_cast<LONGLONG>(GetPerfCounter()) };
		if (time > m_LastAdapterCheck + 20000000) { // check every 2 sec.
			m_LastAdapterCheck = time;
#ifdef _DEBUG
			D3DDEVICE_CREATION_PARAMETERS Parameters;
			if (SUCCEEDED(m_pDevice9Ex->GetCreationParameters(&Parameters))) {
				ASSERT(Parameters.AdapterOrdinal == m_CurrentAdapter);
			}
#endif
			if (m_CurrentAdapter != D3D9Helper::GetAdapter(m_pD3D9Ex, m_hWnd)) {
				bResetDevice = true;
			}
#ifdef _DEBUG
			else {
				ASSERT(m_pD3D9Ex->GetAdapterMonitor(m_CurrentAdapter) == m_pD3D9Ex->GetAdapterMonitor(D3D9Helper::GetAdapter(m_pD3D9Ex, m_hWnd)));
			}
#endif
		}
	}

	if (bResetDevice) {
		m_bPendingResetDevice = true;
		SendResetRequest();
	}
	return true;
}

void CBaseAP::SendResetRequest() {
	if (!m_bDeviceResetRequested) {
		m_bDeviceResetRequested = true;
		AfxGetApp()->m_pMainWnd->PostMessage(WM_RESET_DEVICE);
	}
}

STDMETHODIMP_(bool) CBaseAP::ResetDevice()
{
	DeleteSurfaces();
	HRESULT hr;
	CString Error;
	if (FAILED(hr = CreateDXDevice(Error)) || FAILED(hr = AllocSurfaces())) {
		m_bDeviceResetRequested = false;
		return false;
	}
	m_pGenlock->SetMonitor(D3D9Helper::GetAdapter(m_pD3D9Ex, m_hWnd));
	OnResetDevice();
	m_bDeviceResetRequested = false;
	m_bPendingResetDevice = false;
	return true;
}

STDMETHODIMP_(bool) CBaseAP::DisplayChange()
{
	return true;
}

STDMETHODIMP_(void) CBaseAP::ResetStats()
{
	CAutoLock cRenderLock(&m_allocatorLock);

	m_pGenlock->ResetStats();
	m_lAudioLag = 0;
	m_lAudioLagMin = 10000;
	m_lAudioLagMax = -10000;
	m_MinJitter = MAXLONG64;
	m_MaxJitter = MINLONG64;
	m_MinSyncOffset = MAXLONG64;
	m_MaxSyncOffset = MINLONG64;
	m_uSyncGlitches = 0;
	m_pcFramesDropped = 0;
}

STDMETHODIMP_(void) CBaseAP::SetExtraSettings(ExtraRendererSettings* const pExtraSets)
{
	if (pExtraSets) {
		CAutoLock cRenderLock(&m_allocatorLock);

		if (m_pDevice9Ex) {
			if ((pExtraSets->b10BitOutput != m_ExtraSets.b10BitOutput) || (pExtraSets->iSurfaceFormat != m_ExtraSets.iSurfaceFormat)) {
				m_bNeedResetDevice = true;
			}
		}

		m_ExtraSets = *pExtraSets;
		m_nSurfaces = std::clamp(m_ExtraSets.nEVRBuffers, 2, MAX_PICTURE_SLOTS - 2);
	}
}

// ISubRenderOptions

[[nodiscard]] STDMETHODIMP CBaseAP::GetInt(const LPCSTR field, int* const value){
	CheckPointer(value, E_POINTER);
	if (std::strcmp(field, "rotation") == 0) {
		*value = m_iRotation;

		return S_OK;
	}

	if (std::strcmp(field, "supportedLevels") == 0) {
		if (m_ExtraSets.iEVROutputRange == 1) {
			*value = 3; // TV preferred
		} else {
			*value = 2; // PC preferred
		}

		return S_OK;
	}

	return __super::GetInt(field, value);
}

[[nodiscard]] STDMETHODIMP CBaseAP::GetString(const LPCSTR field, LPWSTR* const value, int* const chars){
	CheckPointer(value, E_POINTER);
	CheckPointer(chars, E_POINTER);

	if (!std::strcmp(field, "name")) {
		const CStringW ret{ L"MPC-BE: EVR Sync" };
		const int len{ static_cast<int>(ret.GetLength()) };
		const std::size_t sz{ static_cast<std::size_t>((len + 1) * sizeof(WCHAR)) };
		const LPWSTR buf{ static_cast<LPWSTR>(::LocalAlloc(LPTR, sz)) };

		if (!buf) {
			return E_OUTOFMEMORY;
		}

		::wcscpy_s(buf, len + 1, ret);
		*chars = len;
		*value = buf;

		return S_OK;
	}

	return __super::GetString(field, value, chars);
}

void CBaseAP::DrawStats() {
	const LONGLONG llMaxJitter{ static_cast<LONGLONG>(m_MaxJitter) };
	const LONGLONG llMinJitter{ static_cast<LONGLONG>(m_MinJitter) };

	// pApp->m_iDisplayStats = 1 for full stats, 2 for little less, 3 for basic, 0 for no stats
	{
		CString strText;
		strText.Preallocate(1000);

		strText.Format(L"Frames drawn from stream start: %u | Sample time stamp: %d ms", m_pcFramesDrawn, static_cast<int>((m_llSampleTime / 10000)));

		if (m_ExtraSets.iDisplayStats == 1) {
			strText.AppendFormat(L"\nFrame cycle  : %.3f ms [%.3f ms, %.3f ms]  Actual  %+5.3f ms [%+.3f ms, %+.3f ms]", m_dFrameCycle, m_pGenlock->minFrameCycle, m_pGenlock->maxFrameCycle, m_fJitterMean / 10000.0, (static_cast<double>(llMinJitter)/10000.0), (static_cast<double>(llMaxJitter)/10000.0));

			strText.AppendFormat(L"\nDisplay cycle: Measured closest match %.3f ms   Measured base %.3f ms", m_dOptimumDisplayCycle, m_dEstRefreshCycle);

			strText.AppendFormat(L"\nFrame rate   : %.3f fps   Actual frame rate: %.3f fps", m_fps, 10000000.0 / m_fJitterMean);

			strText.AppendFormat(L"\nDisplay      : %d x %d, %.3f Hz  Cycle %.3f ms", m_ScreenSize.cx, m_ScreenSize.cy, m_dRefreshRate, m_dD3DRefreshCycle);

			if ((m_Caps.Caps & D3DCAPS_READ_SCANLINE) == 0) {
				strText.Append(L"\nScan line err: Graphics device does not support scan line access. No sync is possible");
			}

#ifdef _DEBUG
			if (m_pDevice9Ex) {
				CComPtr<IDirect3DSwapChain9> pSC;
				HRESULT hr{ static_cast<HRESULT>(m_pDevice9Ex->GetSwapChain(0, &pSC)) };
				const CComQIPtr<IDirect3DSwapChain9Ex> pSCEx{pSC};
				if (pSCEx) {
					D3DPRESENTSTATS stats;
					hr = pSCEx->GetPresentStats(&stats);
					if (SUCCEEDED(hr)) {
						strText.Append(L"\nGraphics device present stats:");

						strText.AppendFormat(L"\n    PresentCount %u PresentRefreshCount %u SyncRefreshCount %u",
									   stats.PresentCount, stats.PresentRefreshCount, stats.SyncRefreshCount);

						LARGE_INTEGER Freq;
						::QueryPerformanceFrequency (&Freq);
						Freq.QuadPart /= 1000;
						strText.AppendFormat(L"\n    SyncQPCTime %I64dms SyncGPUTime %I64dms",
									   stats.SyncQPCTime.QuadPart / Freq.QuadPart, stats.SyncGPUTime.QuadPart / Freq.QuadPart);
					} else {
						strText.Append(L"\nGraphics device does not support present stats");
					}
				}
			}
#endif

			strText.AppendFormat(L"\nVideo size   : %d x %d (%d:%d)", m_nativeVideoSize.cx, m_nativeVideoSize.cy, m_aspectRatio.cx, m_aspectRatio.cy);
			const CSize videoSize{ m_videoRect.Size() };
			if (m_nativeVideoSize != videoSize) {
				strText.AppendFormat(L" -> %d x %d %s", videoSize.cx, videoSize.cy, m_wsResizer);
			}

			if (m_ExtraSets.iSynchronizeMode != SYNCHRONIZE_NEAREST) {
				strText.AppendFormat(L"\nSync adjust  : %d | # of adjustments: %u", m_pGenlock->adjDelta, m_pGenlock->clockAdjustmentsMade);
			}
		}

		strText.AppendFormat(L"\nSync offset  : Average %3.1f ms [%.1f ms, %.1f ms]   Target %3.1f ms", m_pGenlock->syncOffsetAvg, m_pGenlock->minSyncOffset, m_pGenlock->maxSyncOffset, m_ExtraSets.dTargetSyncOffset);

		strText.AppendFormat(L"\nSync status  : glitches %u,  display-frame cycle mismatch: %7.3f %%,  dropped frames %u", m_uSyncGlitches, 100 * m_dCycleDifference, m_pcFramesDropped);

		if (m_ExtraSets.iDisplayStats == 1) {
			if (m_pAudioStats && (m_ExtraSets.iSynchronizeMode == SYNCHRONIZE_VIDEO)) {
				strText.AppendFormat(L"\nAudio lag   : %3d ms [%d ms, %d ms] | %s", m_lAudioLag, m_lAudioLagMin, m_lAudioLagMax, (m_lAudioSlaveMode == 4) ? L"Audio renderer is matching rate (for analog sound output)" : L"Audio renderer is not matching rate");
			}

			strText.AppendFormat(L"\nSample time  : waiting %3d ms", m_lNextSampleWait);
			if (m_ExtraSets.iSynchronizeMode == SYNCHRONIZE_NEAREST) {
				strText.AppendFormat(L"  paint time correction: %3d ms  Hysteresis: %d", m_lShiftToNearest, static_cast<int>((m_llHysteresis / 10000)));
			}

			strText.AppendFormat(L"\nBuffering    : Buffered %3d    Free %3u    Current Surface %3u", m_nUsedBuffer, m_nSurfaces - m_nUsedBuffer, m_iCurSurface);

			strText.Append(L"\nSettings     : ");
			if (m_bIsFullscreen) {
				strText += L"D3DFS ";
			}
			if (!m_bCompositionEnabled) {
				strText += L"DisDC ";
			}
			if (m_ExtraSets.iSynchronizeMode == SYNCHRONIZE_VIDEO) {
				strText += L"SyncVideo ";
			} else if (m_ExtraSets.iSynchronizeMode == SYNCHRONIZE_NEAREST) {
				strText += L"SyncNearest ";
			}
			if (m_b10BitOutput) {
				strText += L"10 bit ";
			}
			if (m_ExtraSets.iEVROutputRange == 0) {
				strText += L"0-255 ";
			} else if (m_ExtraSets.iEVROutputRange == 1) {
				strText += L"16-235 ";
			}

			strText.AppendFormat(L"\nDecoder info : %s", DXVAState::GetDescription());

			strText.Append(L"\n");
			strText.Append(m_strMixerOutputFmt);
			if (m_strMsgError.GetLength()) {
				strText.Append(L"\n");
				strText.Append(m_strMsgError);
			}
		}

		if ((m_ExtraSets.iDisplayStats < 3) && !m_pfD3DXCreateLine) {
			strText.Append(L"\nERROR: The file d3dx9_43.dll is not loaded, so the graph will not be drawn.");
		}

		m_Font3D.Draw2DText(22, 22, D3DCOLOR_XRGB(0, 0, 0), strText);
		m_Font3D.Draw2DText(20, 20, D3DCOLOR_XRGB(255, 204, 0), strText);
	}

	if ((m_ExtraSets.iDisplayStats < 3) && m_pLine) {
		std::array<D3DXVECTOR2, NB_JITTER> Points{};
		int nIndex;

		const int DrawWidth{ 625 };
		const int DrawHeight{ 250 };
		const int StartX{ static_cast<int>(m_windowRect.Width() - (DrawWidth + 20)) };
		const int StartY{ static_cast<int>(m_windowRect.Height() - (DrawHeight + 20)) };
		const D3DCOLOR rectColor{ D3DCOLOR_ARGB(80, 0, 0, 0) };

		DrawRect(rectColor, CRect{StartX, StartY, StartX + DrawWidth, StartY + DrawHeight});
		m_pLine->SetWidth(2.5);
		m_pLine->SetAntialias(1);
		m_pLine->Begin();

		for (int i{ 0 }; i <= DrawHeight; i += 5) {
			Points[0].x = static_cast<FLOAT>(StartX);
			Points[0].y = static_cast<FLOAT>((StartY + i));
			Points[1].x = static_cast<FLOAT>((StartX + (((i + 25) % 25) ? 50 : 625)));
			Points[1].y = static_cast<FLOAT>((StartY + i));
			m_pLine->Draw(Points.data(), 2, D3DCOLOR_XRGB(100, 100, 255));
		}

		for (int i{ 0 }; i < DrawWidth; i += 125) { // Every 25:th sample
			Points[0].x = static_cast<FLOAT>((StartX + i));
			Points[0].y = static_cast<FLOAT>((StartY + DrawHeight / 2));
			Points[1].x = static_cast<FLOAT>((StartX + i));
			Points[1].y = static_cast<FLOAT>((StartY + DrawHeight / 2 + 10));
			m_pLine->Draw(Points.data(), 2, D3DCOLOR_XRGB(100, 100, 255));
		}

		for (int i{ 0 }; i < NB_JITTER; ++i) {
			nIndex = (m_nNextJitter + 1 + i) % NB_JITTER;
			if (nIndex < 0) {
				nIndex += NB_JITTER;
			}
			const double Jitter{ static_cast<double>(m_llJitters[nIndex] - m_fJitterMean) };
			Points[i].x  = static_cast<FLOAT>((StartX + (i * 5)));
			Points[i].y  = static_cast<FLOAT>((StartY + (Jitter / 2000.0 + 125.0)));
		}
		m_pLine->Draw(Points.data(), NB_JITTER, D3DCOLOR_XRGB(255, 100, 100));

		if (m_ExtraSets.iDisplayStats == 1) { // Full on-screen statistics
			for (int i{ 0 }; i < NB_JITTER; ++i) {
				nIndex = (m_nNextSyncOffset + 1 + i) % NB_JITTER;
				if (nIndex < 0) {
					nIndex += NB_JITTER;
				}
				Points[i].x  = static_cast<FLOAT>((StartX + (i * 5)));
				Points[i].y  = static_cast<FLOAT>((StartY + ((m_llSyncOffsets[nIndex]) / 2000 + 125)));
			}
			m_pLine->Draw(Points.data(), NB_JITTER, D3DCOLOR_XRGB(100, 200, 100));
		}
		m_pLine->End();
	}
}

[[nodiscard]] double CBaseAP::GetRefreshRate() const {
	return m_dRefreshRate;
}

[[nodiscard]] double CBaseAP::GetDisplayCycle() const {
	return static_cast<double>(m_dD3DRefreshCycle);
}

[[nodiscard]] double CBaseAP::GetCycleDifference() {
	const double dBaseDisplayCycle{ static_cast<double>(GetDisplayCycle()) };
	UINT i;
	double minDiff{ 1.0 };
	if ((dBaseDisplayCycle == 0.0) || (m_dFrameCycle == 0.0)) {
		return 1.0;
	} else {
		for (i = 1; i <= 8; ++i) { // Try a lot of multiples of the display frequency
			const double dDisplayCycle{ static_cast<double>(i * dBaseDisplayCycle) };
			const double diff{ static_cast<double>((dDisplayCycle - m_dFrameCycle) / m_dFrameCycle) };
			if (std::abs(diff) < std::abs(minDiff)) {
				minDiff = diff;
				m_dOptimumDisplayCycle = dDisplayCycle;
			}
		}
	}
	return minDiff;
}

void CBaseAP::EstimateRefreshTimings() {
	if (m_pDevice9Ex) {
		D3DRASTER_STATUS rasterStatus;
		m_pDevice9Ex->GetRasterStatus(0, &rasterStatus);
		while (rasterStatus.ScanLine != 0) {
			m_pDevice9Ex->GetRasterStatus(0, &rasterStatus);
		}
		while (rasterStatus.ScanLine == 0) {
			m_pDevice9Ex->GetRasterStatus(0, &rasterStatus);
		}
		m_pDevice9Ex->GetRasterStatus(0, &rasterStatus);
		LONGLONG startTime{ static_cast<LONGLONG>(GetPerfCounter()) };
		const UINT startLine{ static_cast<UINT>(rasterStatus.ScanLine) };
		LONGLONG endTime{ 0 };
		LONGLONG time{ 0 };
		UINT endLine{ 0U };
		UINT line{ 0U };
		bool done{ false };
		while (!done) { // Estimate time for one scan line
			m_pDevice9Ex->GetRasterStatus(0, &rasterStatus);
			line = rasterStatus.ScanLine;
			time = GetPerfCounter();
			if (line > 0) {
				endLine = line;
				endTime = time;
			} else {
				done = true;
			}
		}
		m_dDetectedScanlineTime = (endTime - startTime) /((endLine - startLine) * 10000.0);

		// Estimate the display refresh rate from the vsyncs
		m_pDevice9Ex->GetRasterStatus(0, &rasterStatus);
		while (rasterStatus.ScanLine != 0) {
			m_pDevice9Ex->GetRasterStatus(0, &rasterStatus);
		}
		// Now we're at the start of a vsync
		startTime = GetPerfCounter();
		UINT i;
		for (i = 1; i <= 50; ++i) {
			m_pDevice9Ex->GetRasterStatus(0, &rasterStatus);
			while (rasterStatus.ScanLine == 0) {
				m_pDevice9Ex->GetRasterStatus(0, &rasterStatus);
			}
			while (rasterStatus.ScanLine != 0) {
				m_pDevice9Ex->GetRasterStatus(0, &rasterStatus);
			}
			// Now we're at the next vsync
		}
		endTime = GetPerfCounter();
		m_dEstRefreshCycle = (endTime - startTime) / ((i - 1) * 10000.0);
	}
}

[[nodiscard]] STDMETHODIMP CBaseAP::GetDIB(BYTE* const lpDib, DWORD* const size){
	CheckPointer(size, E_POINTER);

	HRESULT hr;

	D3DSURFACE_DESC desc;
	std::memset(&desc, 0, sizeof(desc));
	m_pVideoSurfaces[m_iCurSurface]->GetDesc(&desc);

	const DWORD required{ static_cast<DWORD>(sizeof(BITMAPINFOHEADER) + (desc.Width * desc.Height * 4)) };
	if (!lpDib) {
		*size = required;
		return S_OK;
	}
	if (*size < required) {
		return E_OUTOFMEMORY;
	}
	*size = required;

	CComPtr<IDirect3DSurface9> pSurface{ m_pVideoSurfaces[m_iCurSurface] };

	D3DLOCKED_RECT r;
	hr = pSurface->LockRect(&r, nullptr, D3DLOCK_READONLY);
	if (FAILED(hr)) {
		pSurface.Release();
		hr = m_pDevice9Ex->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &pSurface, nullptr);
		if (SUCCEEDED(hr)) {
			hr = m_pDevice9Ex->GetRenderTargetData(m_pVideoSurfaces[m_iCurSurface], pSurface);
			if (SUCCEEDED(hr)) {
				hr = pSurface->LockRect(&r, nullptr, D3DLOCK_READONLY);
			}
		}
		if (FAILED(hr)) {
			return hr;
		}
	}

	BITMAPINFOHEADER* const bih{ reinterpret_cast<BITMAPINFOHEADER*>(const_cast<void*>(static_cast<const void*>(lpDib))) };
	std::memset(bih, 0, sizeof(BITMAPINFOHEADER));
	bih->biSize = sizeof(BITMAPINFOHEADER);
	bih->biWidth = desc.Width;
	bih->biHeight = desc.Height;
	bih->biBitCount = 32;
	bih->biPlanes = 1;
	bih->biSizeImage = DIBSIZE(*bih);

	std::unique_ptr<std::uint32_t[]> tmp_frame;
	if (m_iRotation) {
		tmp_frame.reset(new(std::nothrow) std::uint32_t[bih->biWidth * bih->biHeight]);
	}

	RetrieveBitmapData(desc.Width, desc.Height, 32, tmp_frame ? reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(tmp_frame.get()))) : reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((bih + 1)))), reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(r.pBits))), r.Pitch);

	pSurface->UnlockRect();

	if (tmp_frame) {
		const int w{ static_cast<int>(bih->biWidth) };
		const int h{ static_cast<int>(bih->biHeight) };
		std::uint32_t* const src{ tmp_frame.get() };
		std::uint32_t* out{ reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>((bih + 1)))) };

		switch (m_iRotation) {
		case 90:
			for (int x{ static_cast<int>(w-1) }; x >= 0; --x) {
				for (int y{ 0 }; y < h; ++y) {
					*out++ = src[x + w*y];
				}
			}
			std::swap(bih->biWidth, bih->biHeight);
			break;
		case 180:
			for (int i{ static_cast<int>(w*h - 1) }; i >= 0; --i) {
				*out++ = src[i];
			}
			break;
		case 270:
			for (int x{ 0 }; x < w; ++x) {
				for (int y{ static_cast<int>(h-1) }; y >= 0; --y) {
					*out++ = src[x + w*y];
				}
			}
			std::swap(bih->biWidth, bih->biHeight);
			break;
		}
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CBaseAP::GetDisplayedImage(LPVOID* const dibImage) {
	CheckPointer(m_pDevice9Ex, E_ABORT);

	// use the back buffer, because the display profile is applied to the front buffer
	CComPtr<IDirect3DSurface9> pBackBuffer;
	HRESULT hr{ static_cast<HRESULT>(m_pDevice9Ex->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pBackBuffer)) };
	if (FAILED(hr)) {
		return hr;
	}

	const UINT width{ static_cast<UINT>(m_windowRect.Width()) };
	const UINT height{ static_cast<UINT>(m_windowRect.Height()) };
	CComPtr<IDirect3DSurface9> pDestSurface;
	hr = m_pDevice9Ex->CreateRenderTarget(width, height, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, TRUE, &pDestSurface, nullptr);
	if (FAILED(hr)) {
		return hr;
	}

	hr = m_pDevice9Ex->StretchRect(pBackBuffer, m_windowRect, pDestSurface, nullptr, D3DTEXF_NONE);
	if (FAILED(hr)) {
		return hr;
	}

	const UINT len{ static_cast<UINT>(width * height * 4 + sizeof(BITMAPINFOHEADER)) };
	BYTE* const p{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(::LocalAlloc(LMEM_FIXED, len)))) }; // only this allocator can be used
	if (!p) {
		return E_OUTOFMEMORY;
	}

	BITMAPINFOHEADER* const pBIH{ reinterpret_cast<BITMAPINFOHEADER*>(const_cast<void*>(static_cast<const void*>(p))) };
	std::memset(pBIH, 0, sizeof(BITMAPINFOHEADER));
	pBIH->biSize      = sizeof(BITMAPINFOHEADER);
	pBIH->biWidth     = width;
	pBIH->biHeight    = height;
	pBIH->biBitCount  = 32;
	pBIH->biPlanes    = 1;
	pBIH->biSizeImage = DIBSIZE(*pBIH);

	D3DLOCKED_RECT r;
	hr = pDestSurface->LockRect(&r, nullptr, D3DLOCK_READONLY);
	if (S_OK == hr) {
		RetrieveBitmapData(width, height, 32, reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((pBIH + 1)))), reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(r.pBits))), r.Pitch);
		hr = pDestSurface->UnlockRect();
	}

	if (FAILED(hr)) {
		::LocalFree(p);
		return hr;
	}

	*dibImage = p;

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CBaseAP::ClearPixelShaders(const int target) {
	CAutoLock cRenderLock(&m_allocatorLock);

	if (target == TARGET_FRAME) {
		m_pPixelShaders.clear();
	} else if (target == TARGET_SCREEN) {
		m_pPixelShadersScreenSpace.clear();
	} else {
		return E_INVALIDARG;
	}
	m_pDevice9Ex->SetPixelShader(nullptr);

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CBaseAP::AddPixelShader(const int target, [[maybe_unused]] const LPCWSTR name, const LPCSTR profile, const LPCSTR sourceCode) {
	CAutoLock cRenderLock(&m_allocatorLock);

	std::list<CExternalPixelShader> *pPixelShaders;
	if (target == TARGET_FRAME) {
		pPixelShaders = &m_pPixelShaders;
	} else if (target == TARGET_SCREEN) {
		pPixelShaders = &m_pPixelShadersScreenSpace;
	} else {
		return E_INVALIDARG;
	}

	if (!sourceCode || !profile) {
		return E_INVALIDARG;
	}

	CExternalPixelShader Shader;
	Shader.m_SourceCode = sourceCode;
	Shader.m_Profile = profile;

	CComPtr<IDirect3DPixelShader9> pPixelShader;

	const HRESULT hr{ static_cast<HRESULT>(Shader.Compile(m_pPSC.get())) };
	if (FAILED(hr)) {
		return hr;
	}

	pPixelShaders->push_back(Shader);
	Paint(true);
	return S_OK;
}

// CSyncAP

CSyncAP::CSyncAP(const HWND hWnd, const bool bFullscreen, HRESULT& hr, CString &_Error)
	: CBaseAP{hWnd, bFullscreen, hr, _Error}
{
	DLog(L"CSyncAP::CSyncAP()");

	if (FAILED (hr)) {
		_Error += L"SyncAP failed\n";
		return;
	}

	// Load EVR specifics DLLs
	m_hDxva2Lib = ::LoadLibraryW(L"dxva2.dll");
	if (m_hDxva2Lib) {
		pfDXVA2CreateDirect3DDeviceManager9 = reinterpret_cast<PTR_DXVA2CreateDirect3DDeviceManager9>(::GetProcAddress(m_hDxva2Lib, "DXVA2CreateDirect3DDeviceManager9"));
	}

	// Load EVR functions
	m_hEvrLib = ::LoadLibraryW(L"evr.dll");
	if (m_hEvrLib) {
		pfMFCreateVideoSampleFromSurface = reinterpret_cast<PTR_MFCreateVideoSampleFromSurface>(::GetProcAddress(m_hEvrLib, "MFCreateVideoSampleFromSurface"));
		pfMFCreateVideoMediaType = reinterpret_cast<PTR_MFCreateVideoMediaType>(::GetProcAddress(m_hEvrLib, "MFCreateVideoMediaType"));
	}

	if (!pfDXVA2CreateDirect3DDeviceManager9 || !pfMFCreateVideoSampleFromSurface || !pfMFCreateVideoMediaType) {
		if (!pfDXVA2CreateDirect3DDeviceManager9) {
			_Error += L"Could not find DXVA2CreateDirect3DDeviceManager9 (dxva2.dll)\n";
		}
		if (!pfMFCreateVideoSampleFromSurface) {
			_Error += L"Could not find MFCreateVideoSampleFromSurface (evr.dll)\n";
		}
		if (!pfMFCreateVideoMediaType) {
			_Error += L"Could not find MFCreateVideoMediaType (Mfplat.dll)\n";
		}
		hr = E_FAIL;
		return;
	}

	// Load Vista specific DLLs
	m_hAvrtLib = ::LoadLibraryW(L"avrt.dll");
	if (m_hAvrtLib) {
		pfAvSetMmThreadCharacteristicsW   = reinterpret_cast<PTR_AvSetMmThreadCharacteristicsW>(::GetProcAddress(m_hAvrtLib, "AvSetMmThreadCharacteristicsW"));
		pfAvSetMmThreadPriority           = reinterpret_cast<PTR_AvSetMmThreadPriority>(::GetProcAddress(m_hAvrtLib, "AvSetMmThreadPriority"));
		pfAvRevertMmThreadCharacteristics = reinterpret_cast<PTR_AvRevertMmThreadCharacteristics>(::GetProcAddress(m_hAvrtLib, "AvRevertMmThreadCharacteristics"));
	}
}

CSyncAP::~CSyncAP(void)
{
	DLog(L"CSyncAP::~CSyncAP()");

	StopWorkerThreads();
	m_pMediaType.Release();
	m_pClock.Release();
	m_pD3DManager.Release();

	if (m_hAvrtLib) {
		::FreeLibrary(m_hAvrtLib);
	}
	if (m_hEvrLib) {
		::FreeLibrary(m_hEvrLib);
	}
	if (m_hDxva2Lib) {
		::FreeLibrary(m_hDxva2Lib);
	}
}

[[nodiscard]] HRESULT CSyncAP::CheckShutdown() const   {
	if (m_nRenderState == Shutdown) {
		return MF_E_SHUTDOWN;
	} else {
		return S_OK;
	}
}

void CSyncAP::StartWorkerThreads() {
	DWORD dwThreadId;
	if (m_nRenderState == Shutdown) {
		m_hEvtQuit  = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
		m_hEvtFlush = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
		m_hEvtSkip  = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
		m_hMixerThread = ::CreateThread(nullptr, 0, MixerThreadStatic, reinterpret_cast<LPVOID>(const_cast<void*>(static_cast<const void*>(this))), 0, &dwThreadId);
		::SetThreadPriority(m_hMixerThread, THREAD_PRIORITY_HIGHEST);
		m_hRenderThread = ::CreateThread(nullptr, 0, RenderThreadStatic, reinterpret_cast<LPVOID>(const_cast<void*>(static_cast<const void*>(this))), 0, &dwThreadId);
		::SetThreadPriority(m_hRenderThread, THREAD_PRIORITY_TIME_CRITICAL);
		m_nRenderState = Stopped;
	}
}

void CSyncAP::StopWorkerThreads() {
	if (m_nRenderState != Shutdown) {
		::SetEvent(m_hEvtFlush);
		m_bEvtFlush = true;
		::SetEvent(m_hEvtQuit);
		m_bEvtQuit = true;
		::SetEvent(m_hEvtSkip);
		m_bEvtSkip = true;
		if (m_hRenderThread && (::WaitForSingleObject (m_hRenderThread, 10000) == WAIT_TIMEOUT)) {
			ASSERT (FALSE);
			TerminateThread(m_hRenderThread, 0xDEAD);
		}
		SAFE_CLOSE_HANDLE(m_hRenderThread);

		if (m_hMixerThread && (::WaitForSingleObject (m_hMixerThread, 10000) == WAIT_TIMEOUT)) {
			ASSERT(FALSE);
			TerminateThread(m_hMixerThread, 0xDEAD);
		}

		SAFE_CLOSE_HANDLE(m_hMixerThread);
		SAFE_CLOSE_HANDLE(m_hEvtFlush);
		SAFE_CLOSE_HANDLE(m_hEvtQuit);
		SAFE_CLOSE_HANDLE(m_hEvtSkip);

		m_bEvtFlush = false;
		m_bEvtQuit = false;
		m_bEvtSkip = false;
	}
	m_nRenderState = Shutdown;
}

[[nodiscard]] STDMETHODIMP CSyncAP::CreateRenderer(IUnknown** const ppRenderer){
	ASSERT(m_pD3D9Ex && (m_pDevice9Ex == nullptr) && (m_pD3DManager == nullptr) && (m_pGenlock == nullptr));

	CheckPointer(ppRenderer, E_POINTER);
	*ppRenderer = nullptr;

	HRESULT hr{ static_cast<HRESULT>(E_FAIL) };
	CStringW _Error;

	// Init DXVA manager
	hr = pfDXVA2CreateDirect3DDeviceManager9(&m_nResetToken, &m_pD3DManager);
	if (FAILED(hr)) {
		_Error = L"DXVA2CreateDirect3DDeviceManager9 failed\n";
		DLog(_Error);
		return hr;
	}

	m_pGenlock = DNew CGenlock(
		m_ExtraSets.dTargetSyncOffset, m_ExtraSets.dControlLimit,
		m_ExtraSets.dCycleDelta, 0); // Must be done before CreateDXDevice

	hr = CreateDXDevice(_Error);
	if (FAILED(hr)) {
		DLog(_Error);
		return hr;
	}

	// Define the shader profile.
	DLogIf(m_Caps.PixelShaderVersion < D3DPS_VERSION(3, 0), L"WARNING: Pixel shaders 3.0 not supported!");

	hr = m_pD3DManager->ResetDevice(m_pDevice9Ex, m_nResetToken);
	if (FAILED(hr)) {
		_Error = L"m_pD3DManager->ResetDevice failed\n";
		DLog(_Error);
		return hr;
	}

	do {
		CMacrovisionKicker* const pMK{ DNew CMacrovisionKicker(L"CMacrovisionKicker", nullptr) };
		const CComPtr<IUnknown> pUnk{ reinterpret_cast<IUnknown*>(const_cast<void*>(static_cast<const void*>(reinterpret_cast<INonDelegatingUnknown*>(const_cast<void*>(static_cast<const void*>(pMK)))))) };

		CSyncRenderer *pOuterEVR = DNew CSyncRenderer(L"CSyncRenderer", pUnk, hr, this);
		m_pOuterEVR = pOuterEVR;

		pMK->SetInner(reinterpret_cast<IUnknown*>(const_cast<void*>(static_cast<const void*>(reinterpret_cast<INonDelegatingUnknown*>(const_cast<void*>(static_cast<const void*>(pOuterEVR)))))));
		CComQIPtr<IBaseFilter> pBF{pUnk};

		if (FAILED(hr)) {
			break;
		}

		// Set EVR custom presenter
		CComPtr<IMFVideoPresenter>	pVP;
		CComPtr<IMFVideoRenderer>	pMFVR;
		const CComQIPtr<IMFGetService>	pMFGS{pBF};
		const CComQIPtr<IEVRFilterConfig> pConfig{pBF};

		hr = pMFGS->GetService(MR_VIDEO_RENDER_SERVICE, IID_PPV_ARGS(&pMFVR));
		if (SUCCEEDED(hr)) {
			hr = QueryInterface(IID_PPV_ARGS(&pVP));
		}
		if (SUCCEEDED(hr)) {
			hr = pMFVR->InitializeRenderer(nullptr, pVP);
		}

		if (m_bEnableSubPic) {
			m_bUseInternalTimer = HookNewSegmentAndReceive(GetFirstPin(pBF));
		}

		if (FAILED(hr)) {
			*ppRenderer = nullptr;
		} else {
			*ppRenderer = pBF.Detach();
		}
	} while (0);

	return hr;
}

STDMETHODIMP_(CLSID) CSyncAP::GetAPCLSID()
{
	return CLSID_SyncAllocatorPresenter;
}

STDMETHODIMP_(bool) CSyncAP::Paint(const bool fAll)
{
	return __super::Paint(fAll);
}

[[nodiscard]] STDMETHODIMP CSyncAP::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	HRESULT hr;

	if (riid == __uuidof(IMFClockStateSink)) {
		hr = GetInterface(reinterpret_cast<IMFClockStateSink*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	} else if (riid == __uuidof(IMFVideoPresenter)) {
		hr = GetInterface(reinterpret_cast<IMFVideoPresenter*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	} else if (riid == __uuidof(IMFTopologyServiceLookupClient)) {
		hr = GetInterface(reinterpret_cast<IMFTopologyServiceLookupClient*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	} else if (riid == __uuidof(IMFVideoDeviceID)) {
		hr = GetInterface(reinterpret_cast<IMFVideoDeviceID*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	} else if (riid == __uuidof(IMFGetService)) {
		hr = GetInterface(reinterpret_cast<IMFGetService*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	} else if (riid == __uuidof(IMFAsyncCallback)) {
		hr = GetInterface(reinterpret_cast<IMFAsyncCallback*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	} else if (riid == __uuidof(IMFVideoDisplayControl)) {
		hr = GetInterface(reinterpret_cast<IMFVideoDisplayControl*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	} else if (riid == __uuidof(IMFVideoMixerBitmap)) {
		hr = GetInterface(reinterpret_cast<IMFVideoMixerBitmap*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	} else if (riid == __uuidof(IEVRTrustedVideoPlugin)) {
		hr = GetInterface(reinterpret_cast<IEVRTrustedVideoPlugin*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	} else if (riid == IID_IQualProp) {
		hr = GetInterface(reinterpret_cast<IQualProp*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	} else if (riid == __uuidof(IMFRateSupport)) {
		hr = GetInterface(reinterpret_cast<IMFRateSupport*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	} else if (riid == __uuidof(IDirect3DDeviceManager9)) {
		hr = m_pD3DManager->QueryInterface (__uuidof(IDirect3DDeviceManager9), reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(ppv))));
	} else if (riid == __uuidof(ISyncClockAdviser)) {
		hr = GetInterface(reinterpret_cast<ISyncClockAdviser*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	//} else if (riid == __uuidof(ID3DFullscreenControl)) {
	//	hr = GetInterface((ID3DFullscreenControl*)this, ppv);
	} else if (riid == __uuidof(IPlaybackNotify)) {
		hr = GetInterface(reinterpret_cast<IPlaybackNotify*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	} else if (riid == __uuidof(IMediaSideData)) {
		hr = GetInterface(reinterpret_cast<IMediaSideData*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	} else {
		hr = __super::NonDelegatingQueryInterface(riid, ppv);
	}

	return hr;
}

// IMFClockStateSink
[[nodiscard]] STDMETHODIMP CSyncAP::OnClockStart([[maybe_unused]] const MFTIME hnsSystemTime,  [[maybe_unused]] const LONGLONG llClockStartOffset) {
	m_nRenderState = Started;

	// The upstream filters are not asked in InitializeDevice(): it runs in the render thread
	// while the thread connecting the pins waits for it with the upstream filter locked.
	if (!m_bStereoPropertyGet && m_pOuterEVR) {
		CComPtr<IBaseFilter> pBF;
		m_pOuterEVR->QueryInterface(IID_PPV_ARGS(&pBF));
		m_bStereoPropertyGet = ReadStereoProperties(pBF);
	}
	UpdateSubtitlesStream();

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::OnClockStop([[maybe_unused]] const MFTIME hnsSystemTime) {
	m_nRenderState = Stopped;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::OnClockPause([[maybe_unused]] const MFTIME hnsSystemTime) {
	m_nRenderState = Paused;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::OnClockRestart([[maybe_unused]] const MFTIME hnsSystemTime) {
	m_nRenderState = Started;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::OnClockSetRate([[maybe_unused]] const MFTIME hnsSystemTime, [[maybe_unused]] const float flRate) {
	return E_NOTIMPL;
}

// IBaseFilter delegate
[[nodiscard]] bool CSyncAP::GetState([[maybe_unused]] const DWORD dwMilliSecsTimeout, FILTER_STATE * const State, HRESULT &_ReturnValue) {
	CAutoLock lock(&m_SampleQueueLock);
	switch (m_nRenderState) {
		case Started:
			*State = State_Running;
			break;
		case Paused:
			*State = State_Paused;
			break;
		case Stopped:
			*State = State_Stopped;
			break;
		default:
			*State = State_Stopped;
			_ReturnValue = E_FAIL;
	}
	_ReturnValue = S_OK;
	return true;
}

// IQualProp
[[nodiscard]] STDMETHODIMP CSyncAP::get_FramesDroppedInRenderer(int * const pcFrames) {
	*pcFrames = m_pcFramesDropped;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::get_FramesDrawn(int * const pcFramesDrawn) {
	*pcFramesDrawn = m_pcFramesDrawn;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::get_AvgFrameRate(int * const piAvgFrameRate) {
	*piAvgFrameRate = static_cast<int>((m_fAvrFps * 100));
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::get_Jitter(int * const iJitter) {
	*iJitter = static_cast<int>(((m_fJitterStdDev/10000.0) + 0.5));
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::get_AvgSyncOffset(int * const piAvg) {
	*piAvg = static_cast<int>(((m_fSyncOffsetAvr/10000.0) + 0.5));
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::get_DevSyncOffset(int * const piDev) {
	*piDev = static_cast<int>(((m_fSyncOffsetStdDev/10000.0) + 0.5));
	return S_OK;
}

// IMFRateSupport
[[nodiscard]] STDMETHODIMP CSyncAP::GetSlowestRate([[maybe_unused]] const MFRATE_DIRECTION eDirection, [[maybe_unused]] const BOOL fThin, float * const pflRate) {
	*pflRate = 0;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::GetFastestRate(const MFRATE_DIRECTION eDirection, const BOOL fThin, float * const pflRate){
	HRESULT hr{ static_cast<HRESULT>(S_OK) };
	float   fMaxRate{ 0.0f };

	CAutoLock lock(this);

	CheckPointer(pflRate, E_POINTER);
	CHECK_HR(CheckShutdown());

	// Get the maximum forward rate.
	fMaxRate = GetMaxRate(fThin);

	// For reverse playback, swap the sign.
	if (eDirection == MFRATE_REVERSE) {
		fMaxRate = -fMaxRate;
	}

	*pflRate = fMaxRate;
	return hr;
}

[[nodiscard]] STDMETHODIMP CSyncAP::IsRateSupported(const BOOL fThin, const float flRate, float * const pflNearestSupportedRate){
	// fRate can be negative for reverse playback.
	// pfNearestSupportedRate can be nullptr.
	CAutoLock lock(this);
	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	CheckPointer (pflNearestSupportedRate, E_POINTER);
	CHECK_HR(CheckShutdown());

	// Find the maximum forward rate.
	const float fMaxRate{ static_cast<float>(GetMaxRate(fThin)) };
	float fNearestRate{ static_cast<float>(flRate) }; // Default.

	if (std::fabs(flRate) > fMaxRate) {
		// The (absolute) requested rate exceeds the maximum rate.
		hr = MF_E_UNSUPPORTED_RATE;

		// The nearest supported rate is fMaxRate.
		fNearestRate = fMaxRate;
		if (flRate < 0) {
			// For reverse playback, swap the sign.
			fNearestRate = -fNearestRate;
		}
	}

	// Return the nearest supported rate if the caller requested it.
	*pflNearestSupportedRate = fNearestRate;

	return hr;
}

[[nodiscard]] float CSyncAP::GetMaxRate(const BOOL bThin) const {
	float fMaxRate{ static_cast<float>(FLT_MAX) };  // Default.
	UINT32 fpsNumerator{ 0U }, fpsDenominator{ 0U };
	UINT MonitorRateHz{ 0U };

	if (!bThin && (m_pMediaType != nullptr)) {
		// Non-thinned: Use the frame rate and monitor refresh rate.

		// Frame rate:
		MFGetAttributeRatio(m_pMediaType, MF_MT_FRAME_RATE,
							&fpsNumerator, &fpsDenominator);

		// Monitor refresh rate:
		MonitorRateHz = m_refreshRate; // D3DDISPLAYMODE

		if (fpsDenominator && fpsNumerator && MonitorRateHz) {
			// Max Rate = Refresh Rate / Frame Rate
			fMaxRate = static_cast<float>(::MulDiv(MonitorRateHz, fpsDenominator, fpsNumerator));
		}
	}
	return fMaxRate;
}

void CSyncAP::CompleteFrameStep(const bool bCancel) {
	if (m_nStepCount > 0) {
		if (bCancel || (m_nStepCount == 1)) {
			m_pSink->Notify(EC_STEP_COMPLETE, bCancel ? TRUE : FALSE, 0);
			m_nStepCount = 0;
		} else {
			--m_nStepCount;
		}
	}
}

// IMFVideoPresenter
[[nodiscard]] STDMETHODIMP CSyncAP::ProcessMessage(const MFVP_MESSAGE_TYPE eMessage, const ULONG_PTR ulParam) {
	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	switch (eMessage) {
		case MFVP_MESSAGE_BEGINSTREAMING:
			hr = BeginStreaming();
			m_llHysteresis = 0;
			m_lShiftToNearest = 0;
			m_bStepping = false;
			break;

		case MFVP_MESSAGE_CANCELSTEP:
			m_bStepping = false;
			CompleteFrameStep(true);
			break;

		case MFVP_MESSAGE_ENDOFSTREAM:
			m_bPendingMediaFinished = true;
			break;

		case MFVP_MESSAGE_ENDSTREAMING:
			m_pRefClock.Release();
			break;

		case MFVP_MESSAGE_FLUSH:
			::SetEvent(m_hEvtFlush);
			m_bEvtFlush = true;
			while (::WaitForSingleObject(m_hEvtFlush, 1) == WAIT_OBJECT_0) {
				;
			}
			break;

		case MFVP_MESSAGE_INVALIDATEMEDIATYPE:
			m_bPendingRenegotiate = true;
			while (m_bPendingRenegotiate) {
				::Sleep(1);
			}
			break;

		case MFVP_MESSAGE_PROCESSINPUTNOTIFY:
			break;

		case MFVP_MESSAGE_STEP:
			m_nStepCount = static_cast<int>(ulParam);
			m_bStepping = true;
			break;

		default :
			ASSERT(FALSE);
			break;
	}
	return hr;
}

[[nodiscard]] HRESULT CSyncAP::IsMediaTypeSupported(IMFMediaType* const pMixerType) const {
	HRESULT hr;
	AM_MEDIA_TYPE* pAMMedia;
	UINT nInterlaceMode;

	CHECK_HR(pMixerType->GetRepresentation(FORMAT_VideoInfo2, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pAMMedia)))));
	CHECK_HR(pMixerType->GetUINT32 (MF_MT_INTERLACE_MODE, &nInterlaceMode));

	if ( (pAMMedia->majortype != MEDIATYPE_Video)) {
		hr = MF_E_INVALIDMEDIATYPE;
	}
	pMixerType->FreeRepresentation(FORMAT_VideoInfo2, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(pAMMedia))));
	return hr;
}

[[nodiscard]] HRESULT CSyncAP::CreateProposedOutputType(IMFMediaType* const pMixerType, IMFMediaType** const pType){
	HRESULT        hr;
	AM_MEDIA_TYPE* pAMMedia{ nullptr };
	MFVIDEOFORMAT* VideoFormat;

	CHECK_HR(pMixerType->GetRepresentation(FORMAT_MFVideoFormat, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pAMMedia)))));

	VideoFormat = reinterpret_cast<MFVIDEOFORMAT*>(const_cast<void*>(static_cast<const void*>(pAMMedia->pbFormat)));
	CHECK_HR(pfMFCreateVideoMediaType(VideoFormat, &m_pMediaType));

	m_pMediaType->SetUINT32(MF_MT_PAN_SCAN_ENABLED, 0);

	const int iOutputRange{ static_cast<int>(m_ExtraSets.iEVROutputRange) };
	if (m_inputExtFormat.NominalRange == MFNominalRange_0_255) {
		m_pMediaType->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, iOutputRange == 1 ? MFNominalRange_48_208 : MFNominalRange_16_235); // fix EVR bug
	} else {
		m_pMediaType->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, iOutputRange == 1 ? MFNominalRange_16_235 : MFNominalRange_0_255);
	}
	m_LastSetOutputRange = iOutputRange;

	ULARGE_INTEGER ui64FrameSize;
	m_pMediaType->GetUINT64(MF_MT_FRAME_SIZE, &ui64FrameSize.QuadPart);

	const CSize videoSize{static_cast<LONG>(ui64FrameSize.HighPart), static_cast<LONG>(ui64FrameSize.LowPart)};
	MFVideoArea Area{ GetArea(0, 0, videoSize.cx, videoSize.cy) };
	m_pMediaType->SetBlob(MF_MT_GEOMETRIC_APERTURE, reinterpret_cast<UINT8*>(const_cast<void*>(static_cast<const void*>(&Area))), sizeof(MFVideoArea));

	ULARGE_INTEGER ui64AspectRatio;
	m_pMediaType->GetUINT64(MF_MT_PIXEL_ASPECT_RATIO, &ui64AspectRatio.QuadPart);

	__int64 darx{ static_cast<__int64>(static_cast<__int64>(ui64AspectRatio.HighPart) * videoSize.cx) };
	__int64 dary{ static_cast<__int64>(static_cast<__int64>(ui64AspectRatio.LowPart) * videoSize.cy) };
	ReduceDim(darx, dary);
	const CSize aspectRatio{static_cast<LONG>(darx), static_cast<LONG>(dary)};

	if ((videoSize != m_nativeVideoSize) || (aspectRatio != m_aspectRatio)) {
		m_nativeVideoSize = videoSize;
		m_aspectRatio = aspectRatio;

		// Notify the graph about the change
		if (m_pSink) {
			m_pSink->Notify(EC_VIDEO_SIZE_CHANGED, MAKELPARAM(m_nativeVideoSize.cx, m_nativeVideoSize.cy), 0);
		}
	}

	pMixerType->FreeRepresentation(FORMAT_MFVideoFormat, reinterpret_cast<LPVOID>(const_cast<void*>(static_cast<const void*>(pAMMedia))));
	m_pMediaType->QueryInterface(IID_PPV_ARGS(pType));

	return hr;
}

[[nodiscard]] HRESULT CSyncAP::SetMediaType(IMFMediaType* const pType){
	HRESULT hr;
	AM_MEDIA_TYPE* pAMMedia{ nullptr };

	CheckPointer(pType, E_POINTER);
	CHECK_HR(pType->GetRepresentation(FORMAT_VideoInfo2, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pAMMedia)))));

	hr = InitializeDevice(pAMMedia);

	pType->FreeRepresentation(FORMAT_VideoInfo2, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(pAMMedia))));

	return hr;
}

[[nodiscard]] int CSyncAP::GetOutputMediaTypeMerit(IMFMediaType* const pMediaType) const {
	AM_MEDIA_TYPE *pAMMedia = nullptr;
	MFVIDEOFORMAT *VideoFormat;

	HRESULT hr;
	if (FAILED(hr = pMediaType->GetRepresentation(FORMAT_MFVideoFormat, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pAMMedia)))))) {
		return 0;
	};
	VideoFormat = reinterpret_cast<MFVIDEOFORMAT*>(const_cast<void*>(static_cast<const void*>(pAMMedia->pbFormat)));

	int merit{ 0 };
	switch (VideoFormat->surfaceInfo.Format) {
		case D3DFMT_X8R8G8B8:
			merit = 80;
			break;
		case D3DFMT_A2R10G10B10:
			merit = 70;
			break;
		case D3DFMT_A2B10G10R10: // not tested
			merit = 20;
			break;
		case D3DFMT_A8R8G8B8: // an accepted format, but fails on most surface types
		default: // we do not support YUV formats here.
			merit = 0;
			break;
	}
	pMediaType->FreeRepresentation(FORMAT_MFVideoFormat, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(pAMMedia))));

	return merit;
}

[[nodiscard]] HRESULT CSyncAP::RenegotiateMediaType() {
	if (!m_pMixer) {
		return MF_E_INVALIDREQUEST;
	}

	// Get the mixer's input type
	CComPtr<IMFMediaType> pMixerInputType;
	HRESULT hr{ static_cast<HRESULT>(m_pMixer->GetInputCurrentType(0, &pMixerInputType)) };
	if (SUCCEEDED(hr)) {
		AM_MEDIA_TYPE* pMT;
		hr = pMixerInputType->GetRepresentation(FORMAT_VideoInfo2, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pMT))));
		if (SUCCEEDED(hr)) {
			m_inputMediaType = *pMT;
			pMixerInputType->FreeRepresentation(FORMAT_VideoInfo2, pMT);

			m_inputExtFormat.value = 0;
			if (m_inputMediaType.formattype == FORMAT_VideoInfo2) {
				m_inputExtFormat.value = (reinterpret_cast<VIDEOINFOHEADER2*>(m_inputMediaType.pbFormat))->dwControlFlags;
			}
		}
	}

	std::vector<CComPtr<IMFMediaType>> ValidMixerTypes;

	// Loop through all of the mixer's proposed output types.
	DWORD iTypeIndex{ 0U };
	while ((hr != MF_E_NO_MORE_TYPES)) {
		CComPtr<IMFMediaType> pType;
		CComPtr<IMFMediaType> pMixerType;
		m_pMediaType.Release();

		// Step 1. Get the next media type supported by mixer.
		hr = m_pMixer->GetOutputAvailableType(0, iTypeIndex++, &pMixerType);
		if (FAILED(hr)) {
			break;
		}
		// Step 2. Check if we support this media type.
		if (SUCCEEDED(hr)) {
			hr = IsMediaTypeSupported(pMixerType);
		}
		if (SUCCEEDED(hr)) {
			hr = CreateProposedOutputType(pMixerType, &pType);
		}
		// Step 4. Check if the mixer will accept this media type.
		if (SUCCEEDED(hr)) {
			hr = m_pMixer->SetOutputType(0, pType, MFT_SET_TYPE_TEST_ONLY);
		}
		if (SUCCEEDED(hr)) {
			const int Merit{ static_cast<int>(GetOutputMediaTypeMerit(pType)) };

			auto itInsertPos{ ValidMixerTypes.cbegin() };
			for (auto it{ ValidMixerTypes.cbegin() }; it != ValidMixerTypes.end(); ++it) {
				const int ThisMerit{ static_cast<int>(GetOutputMediaTypeMerit(*it)) };
				if (Merit > ThisMerit) {
					itInsertPos = it;
					break;
				} else {
					itInsertPos = it+1;
				}
			}
			ValidMixerTypes.insert(itInsertPos, pType);
		}
	}

	for (const auto& pType : ValidMixerTypes) {
		hr = SetMediaType(pType);
		if (SUCCEEDED(hr)) {
			hr = m_pMixer->SetOutputType(0, pType, 0);
			// If something went wrong, clear the media type.
			if (FAILED(hr)) {
				SetMediaType(nullptr);
			} else {
				break;
			}
		}
	}

	return hr;
}

[[nodiscard]] bool CSyncAP::GetSampleFromMixer() {
	MFT_OUTPUT_DATA_BUFFER Buffer;
	HRESULT hr{ static_cast<HRESULT>(S_OK) };
	DWORD dwStatus;
	LONGLONG llClockBefore{ 0 };
	LONGLONG llClockAfter{ 0 };
	LONGLONG llMixerLatency;

	UINT32 iSurface;
	bool newSample{ false };

	while (SUCCEEDED(hr)) { // Get as many frames as there are and that we have samples for
		CComPtr<IMFSample> pSample;
		CComPtr<IMFSample> pNewSample;
		if (FAILED(GetFreeSample(&pSample))) { // All samples are taken for the moment. Better luck next time
			break;
		}

		std::memset(&Buffer, 0, sizeof(Buffer));
		Buffer.pSample = pSample;
		pSample->GetUINT32(GUID_SURFACE_INDEX, &iSurface);
		{
			llClockBefore = GetPerfCounter();
			hr = m_pMixer->ProcessOutput(0 , 1, &Buffer, &dwStatus);
			llClockAfter = GetPerfCounter();
		}

		//if (hr == MF_E_TRANSFORM_NEED_MORE_INPUT) { // There are no samples left in the mixer // <-- old code
		if (FAILED(hr)) {
			MoveToFreeList(pSample, false);
			DLogIf(hr != MF_E_TRANSFORM_NEED_MORE_INPUT, L"EVR Sync: GetImageFromMixer failed with error %s", HR2Str(hr));
			break;
		}

		if (m_pSink) {
			llMixerLatency = llClockAfter - llClockBefore;
			m_pSink->Notify (EC_PROCESSING_LATENCY, reinterpret_cast<LONG_PTR>(&llMixerLatency), 0);
		}

		newSample = true;

		if (m_ExtraSets.bTearingTest) {
			RECT rcTearing;

			rcTearing.left = m_nTearingPos;
			rcTearing.top = 0;
			rcTearing.right = rcTearing.left + 4;
			rcTearing.bottom = m_nativeVideoSize.cy;
			m_pDevice9Ex->ColorFill(m_pVideoSurfaces[iSurface], &rcTearing, D3DCOLOR_ARGB (255,255,0,0));

			rcTearing.left = (rcTearing.right + 15) % m_nativeVideoSize.cx;
			rcTearing.right = rcTearing.left + 4;
			m_pDevice9Ex->ColorFill(m_pVideoSurfaces[iSurface], &rcTearing, D3DCOLOR_ARGB (255,255,0,0));
			m_nTearingPos = (m_nTearingPos + 7) % m_nativeVideoSize.cx;
		}
		MoveToScheduledList(pSample, false); // Schedule, then go back to see if there is more where that came from
	}
	return newSample;
}

[[nodiscard]] STDMETHODIMP CSyncAP::GetCurrentMediaType(__deref_out  IMFVideoMediaType **const ppMediaType){
	HRESULT hr{ static_cast<HRESULT>(S_OK) };
	CAutoLock lock(this);
	CheckPointer(ppMediaType, E_POINTER);
	CHECK_HR(CheckShutdown());

	if (m_pMediaType == nullptr) {
		CHECK_HR(MF_E_NOT_INITIALIZED);
	}

	CHECK_HR(m_pMediaType->QueryInterface(__uuidof(IMFVideoMediaType), reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&ppMediaType)))));
	return hr;
}

// IMFTopologyServiceLookupClient
[[nodiscard]] STDMETHODIMP CSyncAP::InitServicePointers(__in IMFTopologyServiceLookup * const pLookup) {
	HRESULT hr;
	DWORD dwObjects{ 1U };
	hr = pLookup->LookupService(MF_SERVICE_LOOKUP_GLOBAL, 0, MR_VIDEO_MIXER_SERVICE, __uuidof (IMFTransform), reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&m_pMixer))), &dwObjects);
	hr = pLookup->LookupService(MF_SERVICE_LOOKUP_GLOBAL, 0, MR_VIDEO_RENDER_SERVICE, __uuidof (IMediaEventSink ), reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&m_pSink))), &dwObjects);
	hr = pLookup->LookupService(MF_SERVICE_LOOKUP_GLOBAL, 0, MR_VIDEO_RENDER_SERVICE, __uuidof (IMFClock ), reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&m_pClock))), &dwObjects);
	StartWorkerThreads();
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::ReleaseServicePointers() {
	StopWorkerThreads();
	m_pMixer.Release();
	m_pSink.Release();
	m_pClock.Release();
	return S_OK;
}

// IMFVideoDeviceID
[[nodiscard]] STDMETHODIMP CSyncAP::GetDeviceID( __out  IID *const pDeviceID){
	CheckPointer(pDeviceID, E_POINTER);
	*pDeviceID = IID_IDirect3DDevice9;
	return S_OK;
}

// IMFGetService
[[nodiscard]] STDMETHODIMP CSyncAP::GetService( const __RPC__in REFGUID guidService, __RPC__in REFIID riid, __RPC__deref_out_opt LPVOID * const ppvObject){
	if (guidService == MR_VIDEO_RENDER_SERVICE) {
		return NonDelegatingQueryInterface (riid, ppvObject);
	} else if (guidService == MR_VIDEO_ACCELERATION_SERVICE) {
		return m_pD3DManager->QueryInterface (__uuidof(IDirect3DDeviceManager9), reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(ppvObject))));
	}

	return E_NOINTERFACE;
}

// IMFAsyncCallback
[[nodiscard]] STDMETHODIMP CSyncAP::GetParameters( [[maybe_unused]] __RPC__out DWORD * const pdwFlags, [[maybe_unused]] __RPC__out DWORD * const pdwQueue) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CSyncAP::Invoke( [[maybe_unused]] __RPC__in_opt IMFAsyncResult * const pAsyncResult) {
	return E_NOTIMPL;
}

// IMFVideoDisplayControl
[[nodiscard]] STDMETHODIMP CSyncAP::GetNativeVideoSize(SIZE * const pszVideo, SIZE * const pszARVideo){
	if (pszVideo) {
		pszVideo->cx = m_nativeVideoSize.cx;
		pszVideo->cy = m_nativeVideoSize.cy;
	}
	if (pszARVideo) {
		pszARVideo->cx = m_nativeVideoSize.cx * m_aspectRatio.cx;
		pszARVideo->cy = m_nativeVideoSize.cy * m_aspectRatio.cy;
	}
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::GetIdealVideoSize(SIZE * const pszMin, SIZE * const pszMax){
	if (pszMin) {
		pszMin->cx = 1;
		pszMin->cy = 1;
	}

	if (pszMax) {
		D3DDISPLAYMODE d3ddm;

		std::memset(&d3ddm, 0, sizeof(d3ddm));
		if (SUCCEEDED(m_pD3D9Ex->GetAdapterDisplayMode(D3D9Helper::GetAdapter(m_pD3D9Ex, m_hWnd), &d3ddm))) {
			pszMax->cx = d3ddm.Width;
			pszMax->cy = d3ddm.Height;
		}
	}
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::SetVideoPosition([[maybe_unused]] const MFVideoNormalizedRect * const pnrcSource, [[maybe_unused]] const LPRECT prcDest) {
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::GetVideoPosition(MFVideoNormalizedRect * const pnrcSource, const LPRECT prcDest){
	if (pnrcSource) {
		pnrcSource->left	= 0.0;
		pnrcSource->top		= 0.0;
		pnrcSource->right	= 1.0;
		pnrcSource->bottom	= 1.0;
	}
	if (prcDest) {
		std::memcpy(prcDest, &m_videoRect, sizeof(m_videoRect));    //GetClientRect (m_hWnd, prcDest);
	}
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::SetAspectRatioMode(const DWORD dwAspectRatioMode) {
	m_dwVideoAspectRatioMode = static_cast<MFVideoAspectRatioMode>(dwAspectRatioMode);
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::GetAspectRatioMode(DWORD * const pdwAspectRatioMode){
	CheckPointer (pdwAspectRatioMode, E_POINTER);
	*pdwAspectRatioMode = m_dwVideoAspectRatioMode;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::SetVideoWindow(const HWND hwndVideo) {
	if (m_hWnd != hwndVideo) {
		CAutoLock lock(this);
		CAutoLock lock2(&m_ImageProcessingLock);
		CAutoLock cRenderLock(&m_allocatorLock);

		m_hWnd = hwndVideo;
		m_bPendingResetDevice = true;
		SendResetRequest();
	}
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::GetVideoWindow(HWND * const phwndVideo){
	CheckPointer(phwndVideo, E_POINTER);
	*phwndVideo = m_hWnd;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::RepaintVideo() {
	Paint(true);
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::GetCurrentImage(BITMAPINFOHEADER * const pBih, BYTE ** const pDib, DWORD * const pcbDib, [[maybe_unused]] LONGLONG * const pTimeStamp){
	if (!pBih || !pDib || !pcbDib) {
		return E_POINTER;
	}
	CheckPointer(m_pDevice9Ex, E_ABORT);

	HRESULT hr{ static_cast<HRESULT>(S_OK) };
	const unsigned width{ static_cast<unsigned>(m_windowRect.Width()) };
	const unsigned height{ static_cast<unsigned>(m_windowRect.Height()) };
	const unsigned len{ static_cast<unsigned>(width * height * 4) };

	std::memset(pBih, 0, sizeof(BITMAPINFOHEADER));
	pBih->biSize      = sizeof(BITMAPINFOHEADER);
	pBih->biWidth     = width;
	pBih->biHeight    = height;
	pBih->biBitCount  = 32;
	pBih->biPlanes    = 1;
	pBih->biSizeImage = DIBSIZE(*pBih);

	BYTE* const p{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(::CoTaskMemAlloc(len)))) }; // only this allocator can be used
	if (!p) {
		return E_OUTOFMEMORY;
	}

	CComPtr<IDirect3DSurface9> pBackBuffer;
	CComPtr<IDirect3DSurface9> pDestSurface;
	D3DLOCKED_RECT r;
	if ((FAILED(hr = m_pDevice9Ex->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pBackBuffer)))
		|| (FAILED(hr = m_pDevice9Ex->CreateRenderTarget(width, height, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, TRUE, &pDestSurface, nullptr)))
		|| (FAILED(hr = m_pDevice9Ex->StretchRect(pBackBuffer, m_windowRect, pDestSurface, nullptr, D3DTEXF_NONE)))
		|| (FAILED(hr = pDestSurface->LockRect(&r, nullptr, D3DLOCK_READONLY)))) {
		DLog(L"CSyncAP::GetCurrentImage filed : %s", GetWindowsErrorMessage(hr, m_hD3D9).GetString());
		::CoTaskMemFree(p);
		return hr;
	}

	RetrieveBitmapData(width, height, 32, p, reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(r.pBits))), r.Pitch);

	pDestSurface->UnlockRect();

	*pDib = p;
	*pcbDib = len;

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::SetBorderColor(const COLORREF Clr) {
	m_BorderColor = Clr;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::GetBorderColor(COLORREF * const pClr){
	CheckPointer (pClr, E_POINTER);
	*pClr = m_BorderColor;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::SetRenderingPrefs(const DWORD dwRenderFlags) {
	m_dwVideoRenderPrefs = static_cast<MFVideoRenderPrefs>(dwRenderFlags);
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::GetRenderingPrefs(DWORD * const pdwRenderFlags){
	CheckPointer(pdwRenderFlags, E_POINTER);
	*pdwRenderFlags = m_dwVideoRenderPrefs;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::SetFullscreen([[maybe_unused]] const BOOL fFullscreen) {
	ASSERT (FALSE);
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CSyncAP::GetFullscreen([[maybe_unused]] BOOL * const pfFullscreen) {
	ASSERT (FALSE);
	return E_NOTIMPL;
}

// IMFVideoMixerBitmap
[[nodiscard]] STDMETHODIMP CSyncAP::ClearAlphaBitmap() {
	CAutoLock cRenderLock(&m_allocatorLock);
	m_bAlphaBitmapEnable = false;

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::GetAlphaBitmapParameters(MFVideoAlphaBitmapParams * const pBmpParms){
	CheckPointer(pBmpParms, E_POINTER);
	CAutoLock cRenderLock(&m_allocatorLock);

	if (m_bAlphaBitmapEnable && m_pAlphaBitmapTexture) {
		*pBmpParms = m_AlphaBitmapParams; // formal implementation, don't believe it
		return S_OK;
	} else {
		return MF_E_NOT_INITIALIZED;
	}
}

[[nodiscard]] STDMETHODIMP CSyncAP::SetAlphaBitmap(const MFVideoAlphaBitmap * const pBmpParms){
	CheckPointer(pBmpParms, E_POINTER);
	CAutoLock cRenderLock(&m_allocatorLock);

	CheckPointer(m_pDevice9Ex, E_ABORT);
	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	if ((pBmpParms->GetBitmapFromDC) && (pBmpParms->bitmap.hdc)) {
		const HBITMAP hBitmap{ reinterpret_cast<HBITMAP>(const_cast<void*>(static_cast<const void*>(GetCurrentObject(pBmpParms->bitmap.hdc, OBJ_BITMAP)))) };
		if (!hBitmap) {
			return E_INVALIDARG;
		}
		DIBSECTION info { 0 };
		if (!::GetObjectW(hBitmap, sizeof(DIBSECTION), &info)) {
			return E_INVALIDARG;
		}
		BITMAP& bm{ info.dsBm };
		if (!bm.bmWidth || !bm.bmHeight || (bm.bmBitsPixel != 32) || !bm.bmBits) {
			return E_INVALIDARG;
		}

		if (m_pAlphaBitmapTexture) {
			D3DSURFACE_DESC desc{};
			m_pAlphaBitmapTexture->GetLevelDesc(0, &desc);
			if ((bm.bmWidth != desc.Width) || (bm.bmHeight != desc.Height)) {
				m_pAlphaBitmapTexture.Release();
			}
		}

		if (!m_pAlphaBitmapTexture) {
			hr = m_pDevice9Ex->CreateTexture(bm.bmWidth, bm.bmHeight, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &m_pAlphaBitmapTexture, nullptr);
		}

		if (SUCCEEDED(hr)) {
			CComPtr<IDirect3DSurface9> pSurface;
			hr = m_pAlphaBitmapTexture->GetSurfaceLevel(0, &pSurface);
			if (SUCCEEDED(hr)) {
				D3DLOCKED_RECT lr;
				hr = pSurface->LockRect(&lr, nullptr, D3DLOCK_DISCARD);
				if (S_OK == hr) {
					if (bm.bmWidthBytes == lr.Pitch) {
						std::memcpy(lr.pBits, bm.bmBits, bm.bmWidthBytes * bm.bmHeight);
					}
					else {
						const LONG linesize{ static_cast<LONG>(std::min(bm.bmWidthBytes, static_cast<LONG>(lr.Pitch))) };
						BYTE* src{ reinterpret_cast<BYTE*>(bm.bmBits) };
						BYTE* dst{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(lr.pBits))) };
						for (LONG y{ 0 }; y < bm.bmHeight; ++y) {
							std::memcpy(dst, src, linesize);
							src += bm.bmWidthBytes;
							dst += lr.Pitch;
						}
					}
					hr = pSurface->UnlockRect();
				}
			}
		}
	} else {
		return E_INVALIDARG;
	}

	m_bAlphaBitmapEnable = SUCCEEDED(hr) && m_pAlphaBitmapTexture;

	if (m_bAlphaBitmapEnable) {
		hr = UpdateAlphaBitmapParameters(&pBmpParms->params);
	}

	return hr;
}

[[nodiscard]] STDMETHODIMP CSyncAP::UpdateAlphaBitmapParameters(const MFVideoAlphaBitmapParams * const pBmpParms){
	CheckPointer(pBmpParms, E_POINTER);
	CAutoLock cRenderLock(&m_allocatorLock);

	m_AlphaBitmapParams = *pBmpParms; // formal implementation, don't believe it

	return S_OK;
}

// IEVRTrustedVideoPlugin
[[nodiscard]] STDMETHODIMP CSyncAP::IsInTrustedVideoMode(BOOL * const pYes){
	CheckPointer(pYes, E_POINTER);
	*pYes = TRUE;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::CanConstrict(BOOL * const pYes){
	CheckPointer(pYes, E_POINTER);
	*pYes = TRUE;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::SetConstriction([[maybe_unused]] const DWORD dwKPix) {
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::DisableImageExport([[maybe_unused]] const BOOL bDisable) {
	return S_OK;
}

// IDirect3DDeviceManager9
[[nodiscard]] STDMETHODIMP CSyncAP::ResetDevice(IDirect3DDevice9 * const pDevice,const UINT resetToken){
	const HRESULT hr{ static_cast<HRESULT>(m_pD3DManager->ResetDevice (pDevice, resetToken)) };
	return hr;
}

[[nodiscard]] STDMETHODIMP CSyncAP::OpenDeviceHandle(HANDLE * const phDevice){
	const HRESULT hr{ static_cast<HRESULT>(m_pD3DManager->OpenDeviceHandle (phDevice)) };
	return hr;
}

[[nodiscard]] STDMETHODIMP CSyncAP::CloseDeviceHandle(const HANDLE hDevice) {
	const HRESULT hr{ static_cast<HRESULT>(m_pD3DManager->CloseDeviceHandle(hDevice)) };
	return hr;
}

[[nodiscard]] STDMETHODIMP CSyncAP::TestDevice(const HANDLE hDevice) {
	const HRESULT hr{ static_cast<HRESULT>(m_pD3DManager->TestDevice(hDevice)) };
	return hr;
}

[[nodiscard]] STDMETHODIMP CSyncAP::LockDevice(const HANDLE hDevice, IDirect3DDevice9 ** const ppDevice, const BOOL fBlock){
	const HRESULT hr{ static_cast<HRESULT>(m_pD3DManager->LockDevice(hDevice, ppDevice, fBlock)) };
	return hr;
}

[[nodiscard]] STDMETHODIMP CSyncAP::UnlockDevice(const HANDLE hDevice, const BOOL fSaveState) {
	const HRESULT hr{ static_cast<HRESULT>(m_pD3DManager->UnlockDevice(hDevice, fSaveState)) };
	return hr;
}

[[nodiscard]] STDMETHODIMP CSyncAP::GetVideoService(const HANDLE hDevice, REFIID riid, void ** const ppService){
	const HRESULT hr{ static_cast<HRESULT>(m_pD3DManager->GetVideoService(hDevice, riid, ppService)) };

	if (riid == __uuidof(IDirectXVideoDecoderService)) {
		UINT nNbDecoder{ 5U };
		GUID* pDecoderGuid;
		IDirectXVideoDecoderService* const pDXVAVideoDecoder{ reinterpret_cast<IDirectXVideoDecoderService*>(const_cast<void*>(static_cast<const void*>(*ppService))) };
		pDXVAVideoDecoder->GetDecoderDeviceGuids (&nNbDecoder, &pDecoderGuid);
	} else if (riid == __uuidof(IDirectXVideoProcessorService)) {
		[[maybe_unused]] IDirectXVideoProcessorService* const pDXVAProcessor{ reinterpret_cast<IDirectXVideoProcessorService*>(const_cast<void*>(static_cast<const void*>(*ppService))) };
	}

	return hr;
}

[[nodiscard]] STDMETHODIMP CSyncAP::InitializeDevice(AM_MEDIA_TYPE* const pMediaType) {
	HRESULT hr;
	CAutoLock lock(this);
	CAutoLock lock2(&m_ImageProcessingLock);
	CAutoLock cRenderLock(&m_allocatorLock);

	RemoveAllSamples();
	DeleteSurfaces();

	VIDEOINFOHEADER2* const vih2{ reinterpret_cast<VIDEOINFOHEADER2*>(const_cast<void*>(static_cast<const void*>(pMediaType->pbFormat))) };
	const int w{ static_cast<int>(vih2->bmiHeader.biWidth) };
	const int h{ static_cast<int>(std::abs(vih2->bmiHeader.biHeight)) };

	m_nativeVideoSize = CSize{w, h};
	if (m_b10BitOutput) {
		hr = AllocSurfaces(D3DFMT_A2R10G10B10);
	} else {
		hr = AllocSurfaces(D3DFMT_X8R8G8B8);
	}

	for (unsigned i{ 0U }; i < m_nSurfaces; ++i) {
		CComPtr<IMFSample> pMFSample;
		hr = pfMFCreateVideoSampleFromSurface(m_pVideoSurfaces[i], &pMFSample);
		if (SUCCEEDED (hr)) {
			pMFSample->SetUINT32(GUID_SURFACE_INDEX, i);
			m_FreeSamples.emplace_back(pMFSample);
		}
		ASSERT (SUCCEEDED (hr));
	}

	return hr;
}

DWORD WINAPI CSyncAP::MixerThreadStatic(const LPVOID lpParam)
{
	CSyncAP *pThis = reinterpret_cast<CSyncAP*>(const_cast<void*>(static_cast<const void*>(lpParam)));
	pThis->MixerThread();
	return 0;
}

void CSyncAP::MixerThread() {
	bool bQuit{ false };
	[[maybe_unused]] const DWORD dwUser{ 0U };

	TIMECAPS tc{};
	timeGetDevCaps(&tc, sizeof(TIMECAPS));
	const UINT wTimerRes{ static_cast<UINT>(std::max(tc.wPeriodMin, 1u)) };
	::timeBeginPeriod(wTimerRes);

	while (!bQuit) {
		const DWORD dwObject{ static_cast<DWORD>(::WaitForSingleObject(m_hEvtQuit, 1)) };
		switch (dwObject) {
			case WAIT_OBJECT_0: // Quit
				bQuit = true;
				break;
			case WAIT_TIMEOUT : {
				bool bNewSample{ false };
				{
					CAutoLock AutoLock(&m_ImageProcessingLock);
					bNewSample = GetSampleFromMixer();
				}
				if (bNewSample && m_bUseInternalTimer && m_pSubPicQueue) {
					m_pSubPicQueue->SetFPS(m_fps);
				}
			}
			break;
		}
	}

	::timeEndPeriod(wTimerRes);
}

DWORD WINAPI CSyncAP::RenderThreadStatic(const LPVOID lpParam)
{
	CSyncAP *pThis = reinterpret_cast<CSyncAP*>(const_cast<void*>(static_cast<const void*>(lpParam)));
	pThis->RenderThread();
	return 0;
}

// Get samples that have been received and queued up by MixerThread() and present them at the correct time by calling Paint().
void CSyncAP::RenderThread() {
	std::array<HANDLE, 3U> hEvts{m_hEvtQuit, m_hEvtFlush, m_hEvtSkip};
	bool bQuit{ false };
	LONGLONG llRefClockTime;
	MFTIME llSystemTime;
	[[maybe_unused]] const DWORD dwUser{ 0U };
	DWORD dwObject;
	int nSamplesLeft;
	CComPtr<IMFSample>pNewSample; // The sample next in line to be presented

	// Tell Vista Multimedia Class Scheduler we are doing threaded playback (increase priority)
	HANDLE hAvrt{ 0 };
	if (pfAvSetMmThreadCharacteristicsW) {
		DWORD dwTaskIndex{ 0U };
		hAvrt = pfAvSetMmThreadCharacteristicsW (L"Playback", &dwTaskIndex);
		if (pfAvSetMmThreadPriority) {
			pfAvSetMmThreadPriority (hAvrt, AVRT_PRIORITY_HIGH);
		}
	}

	// Set timer resolution
	TIMECAPS tc{};
	timeGetDevCaps(&tc, sizeof(TIMECAPS));
	const UINT wTimerRes{ static_cast<UINT>(std::max(tc.wPeriodMin, 1u)) };
	::timeBeginPeriod(wTimerRes);

	auto SubPicSetTime { [&] {
		if (!g_bExternalSubtitleTime) {
			CAllocatorPresenterImpl::SetTime(g_tSegmentStart + m_llSampleTime * (g_bExternalSubtitle ? g_dRate : 1));
		}
	}};

	while (!bQuit) {
		m_lNextSampleWait = 1; // Default value for running this loop
		nSamplesLeft = 0;
		bool stepForward{ false };
		const LONG lDisplayCycle{ static_cast<LONG>((GetDisplayCycle())) };
		const LONG lDisplayCycle2{ static_cast<LONG>((GetDisplayCycle() / 2.0)) }; // These are a couple of empirically determined constants used the control the "snap" function
		const LONG lDisplayCycle4{ static_cast<LONG>((GetDisplayCycle() / 4.0)) };

		if (((m_nRenderState == Started) || !m_bPrerolled) && !pNewSample) { // If either streaming or the pre-roll sample and no sample yet fetched
			if (SUCCEEDED(GetScheduledSample(&pNewSample, nSamplesLeft))) { // Get the next sample
				m_llLastSampleTime = m_llSampleTime;
				if (!m_bPrerolled) {
					m_bPrerolled = true; // m_bPrerolled is a ticket to show one (1) frame immediately
					m_lNextSampleWait = 0; // Present immediately
				} else if (SUCCEEDED(pNewSample->GetSampleTime(&m_llSampleTime))) { // Get zero-based sample due time
					if (m_llLastSampleTime == m_llSampleTime) { // In the rare case there are duplicate frames in the movie. There really shouldn't be but it happens.
						MoveToFreeList(pNewSample, true);
						pNewSample.Release();
						m_lNextSampleWait = 0;
					} else {
						m_pClock->GetCorrelatedTime(0, &llRefClockTime, &llSystemTime); // Get zero-based reference clock time. llSystemTime is not used for anything here
						m_lNextSampleWait = static_cast<LONG>(((m_llSampleTime - llRefClockTime) / 10000)); // Time left until sample is due, in ms
						if (m_bStepping) {
							m_lNextSampleWait = 0;
						} else if (m_ExtraSets.iSynchronizeMode == SYNCHRONIZE_NEAREST) { // Present at the closest "safe" occasion at dTargetSyncOffset ms before vsync to avoid tearing
							if (m_lNextSampleWait < -lDisplayCycle) { // We have to allow slightly negative numbers at this stage. Otherwise we get "choking" when frame rate > refresh rate
								::SetEvent(m_hEvtSkip);
								m_bEvtSkip = true;
							}

							REFERENCE_TIME rtRefClockTimeNow{ m_llEstVBlankTime };
							if (m_pRefClock) {
								m_pRefClock->GetTime(&rtRefClockTimeNow); // Reference clock time now
							}
							LONG lLastVsyncTime{ static_cast<LONG>(((m_llEstVBlankTime - rtRefClockTimeNow) / 10000)) }; // Last vsync time relative to now
							if (std::abs(lLastVsyncTime) > lDisplayCycle) {
								lLastVsyncTime = - lDisplayCycle;    // To even out glitches in the beginning
							}

							LONGLONG llNextSampleWait{ static_cast<LONGLONG>(((lLastVsyncTime + GetDisplayCycle() - m_ExtraSets.dTargetSyncOffset) * 10000)) }; // Time from now util next safe time to Paint()
							while ((llRefClockTime + llNextSampleWait) < (m_llSampleTime + m_llHysteresis)) { // While the proposed time is in the past of sample presentation time
								llNextSampleWait = llNextSampleWait + static_cast<LONGLONG>((GetDisplayCycle() * 10000)); // Try the next possible time, one display cycle ahead
							}
							m_lNextSampleWait = static_cast<LONG>((llNextSampleWait / 10000));
							m_lShiftToNearestPrev = m_lShiftToNearest;
							m_lShiftToNearest = static_cast<LONG>(((llRefClockTime + llNextSampleWait - m_llSampleTime) / 10000)); // The adjustment made to get to the sweet point in time, in ms

							// If m_lShiftToNearest is pushed a whole cycle into the future, then we are getting more frames
							// than we can chew and we need to throw one away. We don't want to wait many cycles and skip many
							// frames.
							if (m_lShiftToNearest > (lDisplayCycle + 1)) {
								::SetEvent(m_hEvtSkip);
								m_bEvtSkip = true;
							}

							// We need to add a hysteresis to the control of the timing adjustment to avoid judder when
							// presentation time is close to vsync and the renderer couldn't otherwise make up its mind
							// whether to present before the vsync or after. That kind of indecisiveness leads to judder.
							if (m_bSnapToVSync) {

								if ((m_lShiftToNearestPrev - m_lShiftToNearest) > lDisplayCycle2) { // If a step down in the m_lShiftToNearest function. Display slower than video.
									m_bVideoSlowerThanDisplay = false;
									m_llHysteresis = -static_cast<LONGLONG>((10000 * lDisplayCycle4));
								} else if ((m_lShiftToNearest - m_lShiftToNearestPrev) > lDisplayCycle2) { // If a step up
									m_bVideoSlowerThanDisplay = true;
									m_llHysteresis = static_cast<LONGLONG>((10000 * lDisplayCycle4));
								} else if ((m_lShiftToNearest < (3 * lDisplayCycle4)) && (m_lShiftToNearest > lDisplayCycle4)) {
									m_llHysteresis = 0;    // Reset when between 1/4 and 3/4 of the way either way
								}

								if ((m_lShiftToNearest < lDisplayCycle2) && (m_llHysteresis > 0)) {
									m_llHysteresis = 0;    // Should never really be in this territory.
								}
								if (m_lShiftToNearest < 0) {
									m_llHysteresis = 0;    // A glitch might get us to a sticky state where both these numbers are negative.
								}
								if ((m_lShiftToNearest > lDisplayCycle2) && (m_llHysteresis < 0)) {
									m_llHysteresis = 0;
								}
							}
						}

						if (m_lNextSampleWait < 0) { // Skip late or duplicate sample.
							::SetEvent(m_hEvtSkip);
							m_bEvtSkip = true;
						}

						if (m_lNextSampleWait > 1000) {
							m_lNextSampleWait = 1000; // So as to avoid full a full stop when sample is far in the future (shouldn't really happen).
						}
					}
				} // if got new sample
			}
		}
		// Wait for the next presentation time (m_lNextSampleWait) or some other event.
		dwObject = ::WaitForMultipleObjects(std::size(hEvts), hEvts.data(), FALSE, static_cast<DWORD>(m_lNextSampleWait));
		switch (dwObject) {
			case WAIT_OBJECT_0: // Quit
				bQuit = true;
				break;

			case WAIT_OBJECT_0 + 1: // Flush
				if (pNewSample) {
					MoveToFreeList(pNewSample, true);
				}
				pNewSample.Release();
				FlushSamples();
				ClearMediaOffsets();
				m_bEvtFlush = false;
				::ResetEvent(m_hEvtFlush);
				m_bPrerolled = false;
				m_lShiftToNearest = 0;
				stepForward = true;
				break;

			case WAIT_OBJECT_0 + 2: // Skip sample
				++m_pcFramesDropped;
				m_llSampleTime = m_llLastSampleTime; // This sample will never be shown
				m_bEvtSkip = false;
				::ResetEvent(m_hEvtSkip);
				stepForward = true;
				break;

			case WAIT_TIMEOUT: // Time to show the sample or something
				if (((m_LastSetOutputRange != -1) && (m_LastSetOutputRange != m_ExtraSets.iEVROutputRange)) || m_bPendingRenegotiate) {
					if (pNewSample) {
						MoveToFreeList(pNewSample, true);
					}
					pNewSample.Release();
					FlushSamples();
					RenegotiateMediaType();
					m_bPendingRenegotiate = false;
				}

				if (m_bPendingResetDevice) {
					if (pNewSample) {
						MoveToFreeList(pNewSample, true);
					}
					pNewSample.Release();
					SendResetRequest();
				} else if (m_nStepCount < 0) {
					m_nStepCount = 0;
					++m_pcFramesDropped;
					stepForward = true;
				} else if (pNewSample && (m_nStepCount > 0)) {
					pNewSample->GetUINT32(GUID_SURFACE_INDEX, &m_iCurSurface);
					SubPicSetTime();
					Paint(true);
					CompleteFrameStep(false);
					++m_pcFramesDrawn;
					stepForward = true;
				} else if (pNewSample && !m_bStepping) { // When a stepped frame is shown, a new one is fetched that we don't want to show here while stepping
					pNewSample->GetUINT32(GUID_SURFACE_INDEX, &m_iCurSurface);
					SubPicSetTime();
					Paint(true);
					++m_pcFramesDrawn;
					stepForward = true;
				}
				break;
		} // switch
		if (pNewSample && stepForward) {
			MoveToFreeList(pNewSample, true);
			pNewSample.Release();
		}
	} // while

	if (pNewSample) {
		MoveToFreeList(pNewSample, true);
		pNewSample.Release();
	}

	::timeEndPeriod(wTimerRes);
	if (pfAvRevertMmThreadCharacteristics) {
		pfAvRevertMmThreadCharacteristics(hAvrt);
	}
}

STDMETHODIMP_(bool) CSyncAP::ResetDevice()
{
	CAutoLock lock(this);
	CAutoLock lock2(&m_ImageProcessingLock);
	CAutoLock cRenderLock(&m_allocatorLock);
	RemoveAllSamples();

	const bool bResult{ static_cast<bool>(__super::ResetDevice()) };

	for (unsigned i{ 0U }; i < m_nSurfaces; ++i) {
		CComPtr<IMFSample> pMFSample;
		const HRESULT hr{ static_cast<HRESULT>(pfMFCreateVideoSampleFromSurface (m_pVideoSurfaces[i], &pMFSample)) };
		if (SUCCEEDED (hr)) {
			pMFSample->SetUINT32(GUID_SURFACE_INDEX, i);
			m_FreeSamples.emplace_back(pMFSample);
		}
		ASSERT(SUCCEEDED (hr));
	}
	return bResult;
}

void CSyncAP::OnResetDevice() {
	DLog(L"--> CSyncAP::OnResetDevice on thread: %u", ::GetCurrentThreadId());
	HRESULT hr;
	hr = m_pD3DManager->ResetDevice(m_pDevice9Ex, m_nResetToken);
	if (m_pSink) {
		m_pSink->Notify(EC_DISPLAY_CHANGED, 0, 0);
	}
	const CSize videoSize{ m_nativeVideoSize };
	if (m_pSink) {
		m_pSink->Notify(EC_VIDEO_SIZE_CHANGED, MAKELPARAM(videoSize.cx, videoSize.cy), 0);
	}
}

void CSyncAP::RemoveAllSamples() {
	CAutoLock AutoLock(&m_ImageProcessingLock);
	FlushSamples();
	m_ScheduledSamples.clear();
	m_FreeSamples.clear();
	m_nUsedBuffer = 0;
}

[[nodiscard]] HRESULT CSyncAP::GetFreeSample(IMFSample** const ppSample) {
	CAutoLock lock(&m_SampleQueueLock);
	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	if (m_FreeSamples.size() > 1U) { // <= Cannot use first free buffer (can be currently displayed)
		::InterlockedIncrement(&m_nUsedBuffer);
		*ppSample = m_FreeSamples.front().Detach();
		m_FreeSamples.pop_front();
	} else {
		hr = MF_E_SAMPLEALLOCATOR_EMPTY;
	}

	return hr;
}

[[nodiscard]] HRESULT CSyncAP::GetScheduledSample(IMFSample** const ppSample, int &_Count) {
	CAutoLock lock(&m_SampleQueueLock);
	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	_Count = static_cast<int>(m_ScheduledSamples.size());
	if (_Count > 0) {
		*ppSample = m_ScheduledSamples.front().Detach();
		m_ScheduledSamples.pop_front();
		--_Count;
	} else {
		hr = MF_E_SAMPLEALLOCATOR_EMPTY;
	}

	return hr;
}

void CSyncAP::MoveToFreeList(IMFSample* const pSample, const bool bTail){
	CAutoLock lock(&m_SampleQueueLock);
	::InterlockedDecrement(&m_nUsedBuffer);
	if (m_bPendingMediaFinished && (m_nUsedBuffer == 0)) {
		m_bPendingMediaFinished = false;
		m_pSink->Notify(EC_COMPLETE, 0, 0);
	}
	if (bTail) {
		m_FreeSamples.emplace_back(pSample);
	} else {
		m_FreeSamples.emplace_front(pSample);
	}
}

void CSyncAP::MoveToScheduledList(IMFSample* const pSample, const bool _bSorted){
	if (_bSorted) {
		CAutoLock lock(&m_SampleQueueLock);
		m_ScheduledSamples.emplace_front(pSample);
	} else {
		CAutoLock lock(&m_SampleQueueLock);
		m_ScheduledSamples.emplace_back(pSample);
	}
}

void CSyncAP::FlushSamples() {
	CAutoLock lock(this);
	CAutoLock lock2(&m_SampleQueueLock);
	FlushSamplesInternal();
}

void CSyncAP::FlushSamplesInternal() {
	m_bPrerolled = false;
	while (m_ScheduledSamples.size() > 0U) {
		CComPtr<IMFSample> pMFSample;
		pMFSample = m_ScheduledSamples.front();
		m_ScheduledSamples.pop_front();
		MoveToFreeList(pMFSample, true);
	}
}

[[nodiscard]] HRESULT CSyncAP::AdviseSyncClock(ISyncClock* const sC){
	return m_pGenlock->AdviseSyncClock(sC);
}

[[nodiscard]] HRESULT CSyncAP::BeginStreaming() {
	m_pcFramesDropped = 0;
	m_pcFramesDrawn = 0;

	CComPtr<IBaseFilter> pEVR;
	FILTER_INFO filterInfo;
	std::memset(&filterInfo, 0, sizeof(filterInfo));
	m_pOuterEVR->QueryInterface (__uuidof(IBaseFilter), reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pEVR))));
	pEVR->QueryFilterInfo(&filterInfo); // This addref's the pGraph member

	BeginEnumFilters(filterInfo.pGraph, pEF, pBF)
	if (CComQIPtr<IAMAudioRendererStats> pAS{ pBF.p }) {
		m_pAudioStats = pAS;
	};
	EndEnumFilters

	pEVR->GetSyncSource(&m_pRefClock);
	if (filterInfo.pGraph) {
		filterInfo.pGraph->Release();
	}
	m_pGenlock->SetMonitor(D3D9Helper::GetAdapter(m_pD3D9Ex, m_hWnd));

	ResetStats();
	EstimateRefreshTimings();
	if (m_dFrameCycle > 0.0) {
		m_dCycleDifference = GetCycleDifference();    // Might have moved to another display
	}
	return S_OK;
}

//
// CSyncRenderer
//

CSyncRenderer::CSyncRenderer(const LPCWSTR pName, const LPUNKNOWN pUnk, HRESULT& hr, CSyncAP * const pAllocatorPresenter): CUnknown{pName, pUnk}
{
	DLog(L"CSyncRenderer::CSyncRenderer()");

	hr = m_pEVR.CoCreateInstance(CLSID_EnhancedVideoRenderer, GetOwner());
	const CComQIPtr<IBaseFilter> pEVRBase{m_pEVR};
	m_pEVRBase = pEVRBase; // Don't keep a second reference on the EVR filter
	m_pAllocatorPresenter = pAllocatorPresenter;
}

CSyncRenderer::~CSyncRenderer()
{
	DLog(L"CSyncRenderer::~CSyncRenderer()");
}

[[nodiscard]] STDMETHODIMP CSyncRenderer::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	HRESULT hr;

	if (riid == __uuidof(IBaseFilter)) {
		return GetInterface(reinterpret_cast<IBaseFilter*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	}
	if (riid == __uuidof(IMediaFilter)) {
		return GetInterface(reinterpret_cast<IMediaFilter*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	}
	if (riid == __uuidof(IPersist)) {
		return GetInterface(reinterpret_cast<IPersist*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	}

	hr = m_pEVR ? m_pEVR->QueryInterface(riid, ppv) : E_NOINTERFACE;
	if (m_pEVR && FAILED(hr)) {
		hr = m_pAllocatorPresenter ? m_pAllocatorPresenter->QueryInterface(riid, ppv) : E_NOINTERFACE;
	}
	return SUCCEEDED(hr) ? hr : __super::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] STDMETHODIMP CSyncRenderer::EnumPins(__out IEnumPins ** const ppEnum){
	if (m_pEVRBase) {
		return m_pEVRBase->EnumPins(ppEnum);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CSyncRenderer::FindPin(const LPCWSTR Id, __out  IPin ** const ppPin){
	if (m_pEVRBase) {
		return m_pEVRBase->FindPin(Id, ppPin);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CSyncRenderer::QueryFilterInfo(__out  FILTER_INFO * const pInfo){
	if (m_pEVRBase) {
		return m_pEVRBase->QueryFilterInfo(pInfo);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CSyncRenderer::JoinFilterGraph(__in_opt  IFilterGraph* const pGraph, const __in_opt  LPCWSTR pName){
	if (m_pEVRBase) {
		return m_pEVRBase->JoinFilterGraph(pGraph, pName);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CSyncRenderer::QueryVendorInfo(__out  LPWSTR * const pVendorInfo){
	if (m_pEVRBase) {
		return m_pEVRBase->QueryVendorInfo(pVendorInfo);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CSyncRenderer::Stop() {
	if (m_pEVRBase) {
		return m_pEVRBase->Stop();
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CSyncRenderer::Pause() {
	if (m_pEVRBase) {
		return m_pEVRBase->Pause();
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CSyncRenderer::Run(const REFERENCE_TIME tStart) {
	if (m_pEVRBase) {
		return m_pEVRBase->Run(tStart);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CSyncRenderer::GetState(const DWORD dwMilliSecsTimeout, __out  FILTER_STATE * const State){
	if (m_pEVRBase) {
		return m_pEVRBase->GetState(dwMilliSecsTimeout, State);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CSyncRenderer::SetSyncSource(__in_opt IReferenceClock * const pClock){
	if (m_pEVRBase) {
		return m_pEVRBase->SetSyncSource(pClock);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CSyncRenderer::GetSyncSource(__deref_out_opt IReferenceClock ** const pClock){
	if (m_pEVRBase) {
		return m_pEVRBase->GetSyncSource(pClock);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CSyncRenderer::GetClassID(__RPC__out CLSID * const pClassID){
	if (m_pEVRBase) {
		return m_pEVRBase->GetClassID(pClassID);
	}
	return E_NOTIMPL;
}

// ID3DFullscreenControl
[[nodiscard]] STDMETHODIMP CSyncAP::SetD3DFullscreen(const bool fEnabled) {
	m_bIsFullscreen = fEnabled;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncAP::GetD3DFullscreen(bool* const pfEnabled){
	CheckPointer(pfEnabled, E_POINTER);
	*pfEnabled = m_bIsFullscreen;
	return S_OK;
}

// IPlaybackNotify
[[nodiscard]] STDMETHODIMP CSyncAP::Stop() {
	for (unsigned i{ 0U }; i < m_nSurfaces + 2; ++i) {
		if (m_pVideoSurfaces[i]) {
			m_pDevice9Ex->ColorFill(m_pVideoSurfaces[i], nullptr, 0);
		}
	}

	return S_OK;
}

// IMediaSideData
[[nodiscard]] STDMETHODIMP CSyncAP::SetSideData(const GUID guidType, const BYTE* const pData, const std::size_t size){
	CheckPointer(pData, E_POINTER);
	if ((guidType == IID_MediaOffset3D) && (size == sizeof(MediaOffset3D))) {
		return AddMediaOffset3D(pData, size);
	}

	return E_FAIL;
}

[[nodiscard]] STDMETHODIMP CSyncAP::GetSideData([[maybe_unused]] const GUID guidType, [[maybe_unused]] const BYTE** const pData, [[maybe_unused]] std::size_t* const pSize) {
	return E_NOTIMPL;
}

//
// CGenlock
//

CGenlock::CGenlock(const double target, const double limit, const double clockD, const UINT mon)
	: targetSyncOffset{target} // Target sync offset, typically around 10 ms
	, controlLimit{limit}      // How much sync offset is allowed to drift from target sync offset before control kicks in
	, lowSyncOffset{target - limit}
	, highSyncOffset{target + limit}
	, cycleDelta{clockD}       // Delta used in clock speed adjustment. In fractions of 1.0. Typically around 0.001
	, monitor{mon}             // The monitor to be adjusted if the display refresh rate is the controlled parameter
{
}

CGenlock::~CGenlock()
{
	syncClock.Release();
};

// Reset reference clock speed to nominal.
[[nodiscard]] HRESULT CGenlock::ResetClock() {
	adjDelta = 0;
	if (syncClock == nullptr) {
		return E_FAIL;
	} else {
		return syncClock->AdjustClock(1.0);
	}
}

[[nodiscard]] HRESULT CGenlock::SetTargetSyncOffset(const double targetD) {
	targetSyncOffset = targetD;
	lowSyncOffset = targetD - controlLimit;
	highSyncOffset = targetD + controlLimit;
	return S_OK;
}

[[nodiscard]] HRESULT CGenlock::GetTargetSyncOffset(double * const targetD) const {
	*targetD = targetSyncOffset;
	return S_OK;
}

[[nodiscard]] HRESULT CGenlock::SetControlLimit(const double cL) {
	controlLimit = cL;
	lowSyncOffset = targetSyncOffset - cL;
	highSyncOffset = targetSyncOffset + cL;
	return S_OK;
}

[[nodiscard]] HRESULT CGenlock::GetControlLimit(double * const cL) const {
	*cL = controlLimit;
	return S_OK;
}

[[nodiscard]] HRESULT CGenlock::SetDisplayResolution(const UINT columns, const UINT lines) {
	visibleColumns = columns;
	visibleLines = lines;
	return S_OK;
}

[[nodiscard]] HRESULT CGenlock::AdviseSyncClock(ISyncClock* const sC) {
	if (!sC) {
		return E_FAIL;
	}
	if (syncClock) {
		syncClock = nullptr;    // Release any outstanding references if this is called repeatedly
	}
	syncClock = sC;
	return S_OK;
}

// Set the monitor to control. This is best done manually as not all monitors can be controlled
// so automatic detection of monitor to control might have unintended effects.
// The PowerStrip API uses zero-based monitor numbers, i.e. the default monitor is 0.
[[nodiscard]] HRESULT CGenlock::SetMonitor(const UINT mon) {
	monitor = mon;
	return S_OK;
}

[[nodiscard]] HRESULT CGenlock::ResetStats() {
	CAutoLock lock(&csGenlockLock);
	minSyncOffset = 1000000.0;
	maxSyncOffset = -1000000.0;
	minFrameCycle = 1000000.0;
	maxFrameCycle = -1000000.0;
	clockAdjustmentsMade = 0;
	return S_OK;
}

// Synchronize by adjusting reference clock rate (and therefore video FPS).
// Todo: check so that we don't have a live source
[[nodiscard]] HRESULT CGenlock::ControlClock(const double syncOffset, const double frameCycle) {
	syncOffsetAvg = syncOffsetFifo.Average(syncOffset);
	expand_range(syncOffset, minSyncOffset, maxSyncOffset);

	frameCycleAvg = frameCycleFifo.Average(frameCycle);
	expand_range(frameCycle, minFrameCycle, maxFrameCycle);

	if (!syncClock) {
		return E_FAIL;
	}
	// Adjust as seldom as possible by checking the current controlState before changing it.
	if ((syncOffsetAvg > highSyncOffset) && (adjDelta != 1))
		// Slow down video stream.
	{
		adjDelta = 1;
		syncClock->AdjustClock(1.0 - cycleDelta); // Makes the clock move slower by providing smaller increments
		++clockAdjustmentsMade;
	} else
		// Speed up video stream.
		if ((syncOffsetAvg < lowSyncOffset) && (adjDelta != -1)) {
			adjDelta = -1;
			syncClock->AdjustClock(1.0 + cycleDelta);
			++clockAdjustmentsMade;
		} else
			// Cruise.
			if ((syncOffsetAvg < targetSyncOffset) && (adjDelta == 1)) {
				adjDelta = 0;
				syncClock->AdjustClock(1.0);
				++clockAdjustmentsMade;
			} else if ((syncOffsetAvg > targetSyncOffset) && (adjDelta == -1)) {
				adjDelta = 0;
				syncClock->AdjustClock(1.0);
				++clockAdjustmentsMade;
			}
	return S_OK;
}

// Don't adjust anything, just update the syncOffset stats
[[nodiscard]] HRESULT CGenlock::UpdateStats(const double syncOffset, const double frameCycle) {
	syncOffsetAvg = syncOffsetFifo.Average(syncOffset);
	expand_range(syncOffset, minSyncOffset, maxSyncOffset);

	frameCycleAvg = frameCycleFifo.Average(frameCycle);
	expand_range(frameCycle, minFrameCycle, maxFrameCycle);

	return S_OK;
}
