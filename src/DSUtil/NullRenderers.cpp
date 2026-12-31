/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2023 see Authors.txt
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

#include "NullRenderers.h"
#include <wmcodecdsp.h>
#include <moreuuids.h>
#include "MediaTypeEx.h"
#include "D3D9Helper.h"
#include "Log.h"
#include "FileHandle.h"

#define USE_DXVA

#ifdef USE_DXVA

#include <d3d9.h>
#include <dxva2api.h>		// DXVA2
#include <evr.h>
#include <mfapi.h>	// API Media Foundation
#include <Mferror.h>

// dxva.dll
using PTR_DXVA2CreateDirect3DDeviceManager9 = HRESULT (__stdcall *)(UINT* pResetToken, IDirect3DDeviceManager9** ppDeviceManager);
using PTR_DXVA2CreateVideoService = HRESULT (__stdcall *)(IDirect3DDevice9* pDD, REFIID riid, void** ppService);

class CNullVideoRendererInputPin : public CRendererInputPin,
	public IMFGetService,
	public IDirectXVideoMemoryConfiguration,
	public IMFVideoDisplayControl
{
public :
	CNullVideoRendererInputPin(CBaseRenderer * const pRenderer, HRESULT * const phr, const LPCWSTR Name);
	~CNullVideoRendererInputPin() {
		if (m_pD3DDeviceManager) {
			if (m_hDevice != INVALID_HANDLE_VALUE) {
				m_pD3DDeviceManager->CloseDeviceHandle(m_hDevice);
				m_hDevice = INVALID_HANDLE_VALUE;
			}
			m_pD3DDeviceManager.Release();
		}
		if (m_pD3DDev) {
			m_pD3DDev.Release();
		}
		if (m_hDXVA2Lib) {
			::FreeLibrary(m_hDXVA2Lib);
		}
	}

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] STDMETHODIMP GetAllocator([[maybe_unused]] IMemAllocator ** const ppAllocator) {
		// Renderer shouldn't manage allocator for DXVA
		return E_NOTIMPL;
	}

	[[nodiscard]] STDMETHODIMP GetAllocatorRequirements(ALLOCATOR_PROPERTIES* const pProps){
		// 1 buffer required
		std::memset(pProps, 0, sizeof(ALLOCATOR_PROPERTIES));
		pProps->cbBuffer = 1;
		return S_OK;
	}

	// IMFGetService
	[[nodiscard]] STDMETHODIMP GetService(REFGUID guidService, REFIID riid, LPVOID * const ppvObject);

	// IDirectXVideoMemoryConfiguration
	[[nodiscard]] STDMETHODIMP GetAvailableSurfaceTypeByIndex(const DWORD dwTypeIndex, DXVA2_SurfaceType * const pdwType);
	[[nodiscard]] STDMETHODIMP SetSurfaceType(const DXVA2_SurfaceType dwType);

	// IMFVideoDisplayControl
	[[nodiscard]] STDMETHODIMP GetNativeVideoSize([[maybe_unused]] SIZE * const pszVideo, [[maybe_unused]] SIZE * const pszARVideo) {
		return E_NOTIMPL;
	};
	[[nodiscard]] STDMETHODIMP GetIdealVideoSize([[maybe_unused]] SIZE * const pszMin, [[maybe_unused]] SIZE * const pszMax) {
		return E_NOTIMPL;
	};
	[[nodiscard]] STDMETHODIMP SetVideoPosition([[maybe_unused]] const MFVideoNormalizedRect * const pnrcSource, [[maybe_unused]] const LPRECT prcDest) {
		return E_NOTIMPL;
	};
	[[nodiscard]] STDMETHODIMP GetVideoPosition([[maybe_unused]] MFVideoNormalizedRect * const pnrcSource, [[maybe_unused]] const LPRECT prcDest) {
		return E_NOTIMPL;
	};
	[[nodiscard]] STDMETHODIMP SetAspectRatioMode([[maybe_unused]] const DWORD dwAspectRatioMode) {
		return E_NOTIMPL;
	};
	[[nodiscard]] STDMETHODIMP GetAspectRatioMode([[maybe_unused]] DWORD * const pdwAspectRatioMode) {
		return E_NOTIMPL;
	};
	[[nodiscard]] STDMETHODIMP SetVideoWindow([[maybe_unused]] const HWND hwndVideo) {
		return E_NOTIMPL;
	};
	[[nodiscard]] STDMETHODIMP GetVideoWindow(HWND * const phwndVideo);
	[[nodiscard]] STDMETHODIMP RepaintVideo( void) {
		return E_NOTIMPL;
	};
	[[nodiscard]] STDMETHODIMP GetCurrentImage([[maybe_unused]] BITMAPINFOHEADER * const pBih, [[maybe_unused]] BYTE ** const pDib, [[maybe_unused]] DWORD * const pcbDib, [[maybe_unused]] LONGLONG * const pTimeStamp) {
		return E_NOTIMPL;
	};
	[[nodiscard]] STDMETHODIMP SetBorderColor([[maybe_unused]] const COLORREF Clr) {
		return E_NOTIMPL;
	};
	[[nodiscard]] STDMETHODIMP GetBorderColor([[maybe_unused]] COLORREF * const pClr) {
		return E_NOTIMPL;
	};
	[[nodiscard]] STDMETHODIMP SetRenderingPrefs([[maybe_unused]] const DWORD dwRenderFlags) {
		return E_NOTIMPL;
	};
	[[nodiscard]] STDMETHODIMP GetRenderingPrefs([[maybe_unused]] DWORD * const pdwRenderFlags) {
		return E_NOTIMPL;
	};
	[[nodiscard]] STDMETHODIMP SetFullscreen([[maybe_unused]] const BOOL fFullscreen) {
		return E_NOTIMPL;
	};
	[[nodiscard]] STDMETHODIMP GetFullscreen([[maybe_unused]] BOOL * const pfFullscreen) {
		return E_NOTIMPL;
	};

private :
	HMODULE									m_hDXVA2Lib;
	PTR_DXVA2CreateDirect3DDeviceManager9	pfDXVA2CreateDirect3DDeviceManager9;
	PTR_DXVA2CreateVideoService				pfDXVA2CreateVideoService;

	CComPtr<IDirect3D9>						m_pD3D;
	CComPtr<IDirect3DDevice9>				m_pD3DDev;
	CComPtr<IDirect3DDeviceManager9>		m_pD3DDeviceManager;
	UINT									m_nResetTocken;
	HANDLE									m_hDevice;
	HWND									m_hWnd;

	void CreateSurface();
};

CNullVideoRendererInputPin::CNullVideoRendererInputPin(CBaseRenderer * const pRenderer, HRESULT * const phr, const LPCWSTR Name)
	: CRendererInputPin{pRenderer, phr, Name}
	, m_hDXVA2Lib{nullptr}
	, m_pD3DDev{nullptr}
	, m_pD3DDeviceManager{nullptr}
	, m_hDevice{INVALID_HANDLE_VALUE}
{
	CreateSurface();

	m_hDXVA2Lib = ::LoadLibraryW(L"dxva2.dll");
	if (m_hDXVA2Lib) {
		pfDXVA2CreateDirect3DDeviceManager9 = reinterpret_cast<PTR_DXVA2CreateDirect3DDeviceManager9>(::GetProcAddress(m_hDXVA2Lib, "DXVA2CreateDirect3DDeviceManager9"));
		pfDXVA2CreateVideoService = reinterpret_cast<PTR_DXVA2CreateVideoService>(::GetProcAddress(m_hDXVA2Lib, "DXVA2CreateVideoService"));
		pfDXVA2CreateDirect3DDeviceManager9(&m_nResetTocken, &m_pD3DDeviceManager);
	}

	// Initialize Device Manager with DX surface
	if (m_pD3DDev) {
		HRESULT hr;
		hr = m_pD3DDeviceManager->ResetDevice (m_pD3DDev, m_nResetTocken);
		hr = m_pD3DDeviceManager->OpenDeviceHandle(&m_hDevice);
	}
}

void CNullVideoRendererInputPin::CreateSurface() {
	m_pD3D.Attach(D3D9Helper::Direct3DCreate9());

	m_hWnd = nullptr;	// TODO : put true window

	D3DDISPLAYMODE d3ddm;
	std::memset(&d3ddm, 0, sizeof(d3ddm));
	m_pD3D->GetAdapterDisplayMode(D3DADAPTER_DEFAULT, &d3ddm);

	D3DPRESENT_PARAMETERS pp;
	std::memset(&pp, 0, sizeof(pp));

	pp.Windowed = TRUE;
	pp.hDeviceWindow = m_hWnd;
	pp.SwapEffect = D3DSWAPEFFECT_COPY;
	pp.Flags = D3DPRESENTFLAG_VIDEO;
	pp.BackBufferCount = 1;
	pp.BackBufferWidth = d3ddm.Width;
	pp.BackBufferHeight = d3ddm.Height;
	pp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;

	[[maybe_unused]] const HRESULT hr { m_pD3D->CreateDevice(
					D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, m_hWnd,
					D3DCREATE_SOFTWARE_VERTEXPROCESSING|D3DCREATE_MULTITHREADED, //D3DCREATE_MANAGED
					&pp, &m_pD3DDev)};

}

[[nodiscard]] STDMETHODIMP CNullVideoRendererInputPin::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	CheckPointer(ppv, E_POINTER);

	return
		(riid == __uuidof(IMFGetService)) ? GetInterface(reinterpret_cast<IMFGetService*>(const_cast<void*>(static_cast<const void*>(this))), ppv) :
		__super::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] STDMETHODIMP CNullVideoRendererInputPin::GetService(REFGUID guidService, REFIID riid, LPVOID * const ppvObject){
	if ((m_pD3DDeviceManager != nullptr) && (guidService == MR_VIDEO_ACCELERATION_SERVICE)) {
		if (riid == __uuidof(IDirect3DDeviceManager9)) {
			return m_pD3DDeviceManager->QueryInterface (riid, ppvObject);
		} else if ((riid == __uuidof(IDirectXVideoDecoderService)) || (riid == __uuidof(IDirectXVideoProcessorService)) ) {
			return m_pD3DDeviceManager->GetVideoService (m_hDevice, riid, ppvObject);
		} else if (riid == __uuidof(IDirectXVideoAccelerationService)) {
			// TODO : to be tested....
			return pfDXVA2CreateVideoService(m_pD3DDev, riid, ppvObject);
		} else if (riid == __uuidof(IDirectXVideoMemoryConfiguration)) {
			GetInterface (reinterpret_cast<IDirectXVideoMemoryConfiguration*>(const_cast<void*>(static_cast<const void*>(this))), ppvObject);
			return S_OK;
		}
	} else if (guidService == MR_VIDEO_RENDER_SERVICE) {
		if (riid == __uuidof(IMFVideoDisplayControl)) {
			GetInterface (reinterpret_cast<IMFVideoDisplayControl*>(const_cast<void*>(static_cast<const void*>(this))), ppvObject);
			return S_OK;
		}
	}
	//else if (guidService == MR_VIDEO_MIXER_SERVICE)
	//{
	//	if (riid == __uuidof(IMFVideoMixerBitmap))
	//	{
	//		GetInterface ((IMFVideoMixerBitmap*)this, ppvObject);
	//		return S_OK;
	//	}
	//}
	return E_NOINTERFACE;
}

[[nodiscard]] STDMETHODIMP CNullVideoRendererInputPin::GetAvailableSurfaceTypeByIndex(const DWORD dwTypeIndex, DXVA2_SurfaceType * const pdwType) {
	if (dwTypeIndex == 0) {
		*pdwType = DXVA2_SurfaceType_DecoderRenderTarget;
		return S_OK;
	} else {
		return MF_E_NO_MORE_TYPES;
	}
}

[[nodiscard]] STDMETHODIMP CNullVideoRendererInputPin::SetSurfaceType([[maybe_unused]] const DXVA2_SurfaceType dwType) {
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CNullVideoRendererInputPin::GetVideoWindow(HWND * const phwndVideo){
	CheckPointer(phwndVideo, E_POINTER);
	*phwndVideo = m_hWnd;	// Important to implement this method (used by mpc)
	return S_OK;
}

#endif

//
// CNullRenderer
//

CNullRenderer::CNullRenderer(REFCLSID clsid, const LPCWSTR pName, const LPUNKNOWN pUnk, HRESULT* const phr)
	: CBaseRenderer{clsid, pName, pUnk, phr}
{
}

//
// CNullVideoRenderer
//

CNullVideoRenderer::CNullVideoRenderer(const LPUNKNOWN pUnk, HRESULT* const phr)
	: CNullRenderer{__uuidof(this), L"Null Video Renderer", pUnk, phr}
{
}

[[nodiscard]] HRESULT CNullVideoRenderer::CheckMediaType(const CMediaType* const pmt) {
	return (pmt->majortype == MEDIATYPE_Video)
		   || (pmt->subtype == MEDIASUBTYPE_MPEG2_VIDEO)
		   ? S_OK
		   : E_FAIL;
}

[[nodiscard]] HRESULT CNullVideoRenderer::DoRenderSample(IMediaSample* const pSample) {
#if _DEBUG && 0
	static int nNb{ 1 };
	if (nNb < 100) {
		const long lSize{ static_cast<long>(pSample->GetActualDataLength()) };
		BYTE* pMediaBuffer{ nullptr };
		const HRESULT hr{ static_cast<HRESULT>(pSample->GetPointer(&pMediaBuffer)) };

		std::array<WCHAR, MAX_PATH> strFile{};
		::swprintf_s(strFile.data(), strFile.size(), L"C:\\TEMP\\VideoData%03d.bin", nNb++);

		FILE* hFile;
		if (::_wfopen_s(&hFile, strFile.data(), L"wb") == 0) {
			std::fwrite(pMediaBuffer,
				   1,
				   lSize,
				   hFile);
			std::fclose(hFile);
		}
	}
#endif

	return S_OK;
}

//
// CNullUVideoRenderer
//

CNullUVideoRenderer::CNullUVideoRenderer(const LPUNKNOWN pUnk, HRESULT* const phr)
	: CNullRenderer{__uuidof(this), L"Null Video Renderer (Uncompressed)", pUnk, phr}
{
#ifdef USE_DXVA
	m_pInputPin = DNew CNullVideoRendererInputPin(this,phr,L"In");
#endif
}

[[nodiscard]] HRESULT CNullUVideoRenderer::SetMediaType(const CMediaType * const pmt){
	const HRESULT hr{ static_cast<HRESULT>(__super::SetMediaType(pmt)) };

	if (S_OK == hr) {
		m_mt = *pmt;

		if (m_mt.formattype == FORMAT_VideoInfo2) {
			[[maybe_unused]] BITMAPINFOHEADER& bih{ (reinterpret_cast<VIDEOINFOHEADER2*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))))->bmiHeader };
			DLog(L"CNullUVideoRenderer::SetMediaType : %s, %dx%d", GetGUIDString(m_mt.subtype), bih.biWidth, bih.biHeight);
		}
		else {
			DLog(L"CNullUVideoRenderer::SetMediaType : %s", GetGUIDString(m_mt.subtype));
		}
	}

	return hr;
}

[[nodiscard]] HRESULT CNullUVideoRenderer::CheckMediaType(const CMediaType* const pmt) {
	return (pmt->majortype == MEDIATYPE_Video)
		   && ((pmt->subtype == MEDIASUBTYPE_YV12)
			   || (pmt->subtype == MEDIASUBTYPE_NV12)
			   || (pmt->subtype == MEDIASUBTYPE_I420)
			   || (pmt->subtype == MEDIASUBTYPE_YUYV)
			   || (pmt->subtype == MEDIASUBTYPE_IYUV)
			   || (pmt->subtype == MEDIASUBTYPE_YVU9)
			   || (pmt->subtype == MEDIASUBTYPE_Y411)
			   || (pmt->subtype == MEDIASUBTYPE_Y41P)
			   || (pmt->subtype == MEDIASUBTYPE_YUY2)
			   || (pmt->subtype == MEDIASUBTYPE_YVYU)
			   || (pmt->subtype == MEDIASUBTYPE_UYVY)
			   || (pmt->subtype == MEDIASUBTYPE_Y211)
			   || (pmt->subtype == MEDIASUBTYPE_AYUV)
			   || (pmt->subtype == MEDIASUBTYPE_YV16)
			   || (pmt->subtype == MEDIASUBTYPE_YV24)
			   || (pmt->subtype == MEDIASUBTYPE_P010)
			   || (pmt->subtype == MEDIASUBTYPE_P016)
			   || (pmt->subtype == MEDIASUBTYPE_P210)
			   || (pmt->subtype == MEDIASUBTYPE_P216)
			   || (pmt->subtype == MEDIASUBTYPE_RGB1)
			   || (pmt->subtype == MEDIASUBTYPE_RGB4)
			   || (pmt->subtype == MEDIASUBTYPE_RGB8)
			   || (pmt->subtype == MEDIASUBTYPE_RGB565)
			   || (pmt->subtype == MEDIASUBTYPE_RGB555)
			   || (pmt->subtype == MEDIASUBTYPE_RGB24)
			   || (pmt->subtype == MEDIASUBTYPE_RGB32)
			   || (pmt->subtype == MEDIASUBTYPE_ARGB1555)
			   || (pmt->subtype == MEDIASUBTYPE_ARGB4444)
			   || (pmt->subtype == MEDIASUBTYPE_ARGB32)
			   || (pmt->subtype == MEDIASUBTYPE_A2R10G10B10)
			   || (pmt->subtype == MEDIASUBTYPE_A2B10G10R10))
		   ? S_OK
		   : E_FAIL;
}

#include "filters/renderer/VideoRenderers/Utils.h"
[[nodiscard]] HRESULT CNullUVideoRenderer::DoRenderSample(IMediaSample* const pSample) {
#if _DEBUG && 0
	static int cnt{ 0 };

	if (cnt >= 20) {
		if (0) {
			cnt = 0; // loop
		} else {
			return S_OK; // no dump after 20 frames
		}
	}

	std::array<wchar_t, MAX_PATH> strFile{};
	::swprintf_s(strFile.data(), strFile.size(), L"%sVideoDump%03d.bmp", GetProgramDir(), cnt++);

	if (CComQIPtr<IMFGetService> pService{ pSample }) {
		CComPtr<IDirect3DSurface9> pSurface;
		if (SUCCEEDED(pService->GetService(MR_BUFFER_SERVICE, IID_PPV_ARGS(&pSurface)))) {
			D3DSURFACE_DESC desc{};
			D3DLOCKED_RECT r{};

			if ((S_OK == pSurface->GetDesc(&desc)) && (S_OK == pSurface->LockRect(&r, nullptr, D3DLOCK_READONLY))) {
				SaveRAWVideoAsBMP(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(r.pBits))), desc.Format, r.Pitch, desc.Width, desc.Height, strFile.data());
				pSurface->UnlockRect();
			};
		}
	}
	else if (m_mt.formattype == FORMAT_VideoInfo2) {
		BYTE* data{ nullptr };
		const long size{ static_cast<long>(pSample->GetActualDataLength()) };
		if ((size > 0) && (S_OK == pSample->GetPointer(&data))) {
			BITMAPINFOHEADER& bih{ (reinterpret_cast<VIDEOINFOHEADER2*>(m_mt.pbFormat))->bmiHeader };

			DWORD format{ static_cast<DWORD>(bih.biCompression) };
			if (format == BI_RGB) {
				if (m_mt.subtype == MEDIASUBTYPE_RGB32) {
					format = D3DFMT_X8R8G8B8;
				} else if (m_mt.subtype == MEDIASUBTYPE_ARGB32) {
					format = D3DFMT_A8R8G8B8;
				}
			}

			SaveRAWVideoAsBMP(data, format, 0, bih.biWidth, bih.biHeight, strFile.data());
		}
	}
#endif

	return S_OK;
}

//
// CNullAudioRenderer
//

CNullAudioRenderer::CNullAudioRenderer(const LPUNKNOWN pUnk, HRESULT* const phr)
	: CNullRenderer{__uuidof(this), L"Null Audio Renderer", pUnk, phr}
{
}

[[nodiscard]] HRESULT CNullAudioRenderer::CheckMediaType(const CMediaType* const pmt) {
	return (pmt->majortype == MEDIATYPE_Audio)
		   || (pmt->majortype == MEDIATYPE_Midi)
		   || (pmt->subtype == MEDIASUBTYPE_MPEG2_AUDIO)
		   || (pmt->subtype == MEDIASUBTYPE_DOLBY_AC3)
		   || (pmt->subtype == MEDIASUBTYPE_DVD_LPCM_AUDIO)
		   || (pmt->subtype == MEDIASUBTYPE_DTS)
		   || (pmt->subtype == MEDIASUBTYPE_SDDS)
		   || (pmt->subtype == MEDIASUBTYPE_MPEG1AudioPayload)
		   || (pmt->subtype == MEDIASUBTYPE_MPEG1Audio)
		   ? S_OK
		   : E_FAIL;
}

//
// CNullUAudioRenderer
//

CNullUAudioRenderer::CNullUAudioRenderer(const LPUNKNOWN pUnk, HRESULT* const phr)
	: CNullRenderer{__uuidof(this), L"Null Audio Renderer (Uncompressed)", pUnk, phr}
{
}

[[nodiscard]] HRESULT CNullUAudioRenderer::CheckMediaType(const CMediaType* const pmt) {
	return (pmt->majortype == MEDIATYPE_Audio)
		   && ((pmt->subtype == MEDIASUBTYPE_PCM)
			   || (pmt->subtype == MEDIASUBTYPE_IEEE_FLOAT)
			   || (pmt->subtype == MEDIASUBTYPE_DRM_Audio)
			   || (pmt->subtype == MEDIASUBTYPE_DOLBY_AC3_SPDIF)
			   || (pmt->subtype == MEDIASUBTYPE_RAW_SPORT)
			   || (pmt->subtype == MEDIASUBTYPE_SPDIF_TAG_241h))
		   ? S_OK
		   : E_FAIL;
}

[[nodiscard]] HRESULT CNullUAudioRenderer::DoRenderSample(IMediaSample* const pSample) {
#if _DEBUG && 0
	static int nNb{ 1 };
	if (nNb < 100) {
		const long lSize{ static_cast<long>(pSample->GetActualDataLength()) };
		BYTE* pMediaBuffer{ nullptr };
		const HRESULT hr{ static_cast<HRESULT>(pSample->GetPointer(&pMediaBuffer)) };

		std::array<WCHAR, MAX_PATH> strFile{};
		::swprintf_s(strFile.data(), strFile.size(), L"C:\\TEMP\\AudioData%03d.bin", nNb++);

		FILE* hFile;
		if (::_wfopen_s(&hFile, strFile.data(), L"wb") == 0) {
			std::fwrite(pMediaBuffer,
				   1,
				   lSize,
				   hFile);
			std::fclose(hFile);
		}
	}
#endif

#if _DEBUG && 0
	static CStringW fname;
	if (fname.IsEmpty()) {
		AM_MEDIA_TYPE* pmt{ nullptr };
		if ((S_OK == pSample->GetMediaType(&pmt)) && pmt && (pmt->formattype == FORMAT_WaveFormatEx)) {
			WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))) };
			WAVEFORMATEXTENSIBLE* const wfex{ reinterpret_cast<WAVEFORMATEXTENSIBLE*>(const_cast<void*>(static_cast<const void*>(wfe))) };

			fname = L"C:\\TEMP\\AudioData";
			fname.AppendFormat(L".%uHz", wfe->nSamplesPerSec);
			fname.AppendFormat(L".%uch", wfe->nChannels);

			const WORD tag{ static_cast<WORD>(wfe->wFormatTag) };
			if ((tag == WAVE_FORMAT_PCM) || ((tag == WAVE_FORMAT_EXTENSIBLE) && (wfex->SubFormat == KSDATAFORMAT_SUBTYPE_PCM))) {
				if (wfe->wBitsPerSample == 8) {
					fname.AppendFormat(L".u%u", wfe->wBitsPerSample);
				} else {
					fname.AppendFormat(L".i%u", wfe->wBitsPerSample);
				}
			} else if ((tag == WAVE_FORMAT_IEEE_FLOAT) || ((tag == WAVE_FORMAT_EXTENSIBLE) && (wfex->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT))) {
				fname.AppendFormat(L".f%u", wfe->wBitsPerSample);
			}

			fname.Append(L".bin");
		}
		DeleteMediaType(pmt);
	}
	else {
		const long lSize{ static_cast<long>(pSample->GetActualDataLength()) };
		BYTE* pMediaBuffer{ nullptr };
		const HRESULT hr{ static_cast<HRESULT>(pSample->GetPointer(&pMediaBuffer)) };

		FILE* hFile;
		if (::_wfopen_s(&hFile, fname, L"ab") == 0) {
			std::fwrite(pMediaBuffer,
				1,
				lSize,
				hFile);
			std::fclose(hFile);
		}
	}
#endif

	return S_OK;
}

//
// CNullTextRenderer
//

HRESULT CNullTextRenderer::CTextInputPin::CheckMediaType(const CMediaType* const pmt)
{
	return CMediaTypeEx(*pmt).ValidateSubtitle() ? S_OK : E_FAIL;
}

CNullTextRenderer::CNullTextRenderer(const LPUNKNOWN pUnk, HRESULT* const phr)
	: CBaseFilter{L"CNullTextRenderer", pUnk, this, __uuidof(this), phr}
{
	m_pInput.reset(DNew CTextInputPin(this, this, phr));
}
