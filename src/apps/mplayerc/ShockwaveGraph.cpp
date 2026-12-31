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

#include "DSUtil/SysVersion.h"
#include "DSUtil/GolombBuffer.h"
#include <ExtLib/zlib/zlib.h>
#include <Audiopolicy.h>
#include <Mmdeviceapi.h>
#include "ShockwaveGraph.h"

using namespace DSObjects;


CShockwaveGraph::CShockwaveGraph(const HWND hParent, HRESULT& hr)
	: m_fs{State_Stopped}
{
	hr = S_OK;

	if (!m_wndWindowFrame.Create(nullptr, nullptr, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
								 RECT{0,0,0,0}, CWnd::FromHandle(hParent), 0, nullptr)) {
		hr = E_FAIL;
		return;
	}

	if (!m_wndDestFrame.Create(nullptr, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
							   RECT{0,0,0,0}, &m_wndWindowFrame, 0)) {
		hr = E_FAIL;
		return;
	}

	CComPtr<IMMDeviceEnumerator> pDeviceEnumerator;
	if (SUCCEEDED(pDeviceEnumerator.CoCreateInstance(__uuidof(MMDeviceEnumerator)))) {
		CComPtr<IMMDevice> pDevice;
		if (SUCCEEDED(pDeviceEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, &pDevice))) {
			CComPtr<IAudioSessionManager> pSessionManager;
			if (SUCCEEDED(pDevice->Activate(__uuidof(IAudioSessionManager), CLSCTX_ALL, nullptr,
											reinterpret_cast<void**>(&pSessionManager)))) {
				if (SUCCEEDED(pSessionManager->GetSimpleAudioVolume(nullptr, FALSE, &m_pSimpleVolume))) {
					VERIFY(SUCCEEDED(m_pSimpleVolume->GetMasterVolume(&m_fInitialVolume)));
				}
			}
		}
	}
	ASSERT(m_pSimpleVolume);
}

CShockwaveGraph::~CShockwaveGraph()
{
	m_wndDestFrame.DestroyWindow();
	m_wndWindowFrame.DestroyWindow();
	if (m_pSimpleVolume) {
		VERIFY(SUCCEEDED(m_pSimpleVolume->SetMasterVolume(m_fInitialVolume, nullptr)));
	}
}

[[nodiscard]] static DWORD ReadBuffer(const HANDLE hFile, BYTE* const pBuff, const DWORD nLen){
	DWORD dwRead;
	::ReadFile(hFile, pBuff, nLen, &dwRead, nullptr);

	return dwRead;
}

// IGraphBuilder
[[nodiscard]] STDMETHODIMP CShockwaveGraph::RenderFile(const LPCWSTR lpcwstrFile, [[maybe_unused]] const LPCWSTR lpcwstrPlayList) {
	try {
		m_wndDestFrame.LoadMovie(0, CString(lpcwstrFile));
	} catch (CException* e) {
		e->Delete();
		return E_FAIL;
	}

	if (!::PathIsURLW(lpcwstrFile)) {
		// handle only local files
		const HANDLE hFile { ::CreateFileW(lpcwstrFile, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
												 OPEN_EXISTING, FILE_ATTRIBUTE_READONLY | FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};

		if (hFile != INVALID_HANDLE_VALUE) {
			std::array<BYTE, 128U> Buff{};
			ReadBuffer(hFile, Buff.data(), 3); // Signature
			if ((std::memcmp(Buff.data(), "CWS", 3) == 0) || (std::memcmp(Buff.data(), "FWS", 3) == 0)) {
				CGolombBuffer gb(nullptr, 0);

				LARGE_INTEGER fileSize {0};
				::GetFileSizeEx(hFile, &fileSize);

				BYTE ver{ 0U };
				ReadBuffer(hFile, &ver, 1);
				DWORD flen{ 0U };
				ReadBuffer(hFile, reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((&flen)))), sizeof(flen));
				flen -= 8;

				std::vector<BYTE> DecompData;

				if (std::memcmp(Buff.data(), "CWS", 3) == 0) {
					if (fileSize.QuadPart < 5 * MEGABYTE) {

						DecompData.resize(fileSize.QuadPart - 8);
						const DWORD dwRead{ static_cast<DWORD>(ReadBuffer(hFile, DecompData.data(), DecompData.size())) };

						if (dwRead == DecompData.size()) {
							// decompress
							for (;;) {
								int res;
								z_stream d_stream;

								d_stream.zalloc = static_cast<alloc_func>(nullptr);
								d_stream.zfree  = static_cast<free_func>(nullptr);
								d_stream.opaque = static_cast<voidpf>(nullptr);

								if (Z_OK != (res = inflateInit(&d_stream))) {
									DecompData.clear();
									break;
								}

								d_stream.next_in  = DecompData.data();
								d_stream.avail_in = static_cast<uInt>(DecompData.size());

								BYTE* dst{ nullptr };
								int n{ 0 };
								do {
									dst = reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(std::realloc(dst, ++n * 1000))));
									d_stream.next_out  = &dst[(n - 1) * 1000];
									d_stream.avail_out = 1000;
									if ((Z_OK != (res = inflate(&d_stream, Z_NO_FLUSH))) && (Z_STREAM_END != res)) {
										DecompData.clear();
										std::free(dst);
										dst = nullptr;
										break;
									}
								} while ((0 == d_stream.avail_out) && (0 != d_stream.avail_in) && (Z_STREAM_END != res));

								inflateEnd(&d_stream);

								if (dst) {
									DecompData.assign(dst, dst + d_stream.total_out);
									std::free(dst);
								}

								break;
							}
						}

						if (flen == DecompData.size()) {
							gb.Reset(DecompData.data(), std::min(std::size(Buff), DecompData.size()));
						}
					}

				} else if (std::memcmp(Buff.data(), "FWS", 3) == 0) {
					const DWORD dwRead{ static_cast<DWORD>(ReadBuffer(hFile, Buff.data(), std::min(static_cast<LONGLONG>(std::size(Buff)), fileSize.QuadPart))) };
					if (dwRead) {
						gb.Reset(Buff.data(), dwRead);
					}
				}

				if (gb.GetSize() > 1U) {
					const int Nbits{ static_cast<int>(gb.BitRead(5)) };
					const UINT64 Xmin{ static_cast<UINT64>(gb.BitRead(Nbits)) };
					const UINT64 Xmax{ static_cast<UINT64>(gb.BitRead(Nbits)) };
					const UINT64 Ymin{ static_cast<UINT64>(gb.BitRead(Nbits)) };
					const UINT64 Ymax{ static_cast<UINT64>(gb.BitRead(Nbits)) };

					vsize = CSize{static_cast<int>((Xmax-Xmin)/20), static_cast<int>((Ymax-Ymin)/20)};
				}
			}

			::CloseHandle(hFile);
		}
	}

	// do not trust this value :)
	if ((vsize.cx == 0) || (vsize.cy == 0)) {
		try {
			vsize.cx = m_wndDestFrame.TGetPropertyAsNumber(L"/", 8);
			vsize.cy = m_wndDestFrame.TGetPropertyAsNumber(L"/", 9);
		} catch (CException* e) {
			e->Delete();
			vsize.cx = vsize.cy = 0;
		}
	}

	// default value ...
	if ((vsize.cx == 0) || (vsize.cy == 0)) {
		vsize.cx = 640;
		vsize.cy = 480;
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CShockwaveGraph::ShouldOperationContinue() {
	return S_OK;
}

// IMediaControl
[[nodiscard]] STDMETHODIMP CShockwaveGraph::Run() {
	try {
		if (m_fs != State_Running) {
			m_wndDestFrame.Play();
		}
	} catch (CException* e) {
		e->Delete();
		return E_FAIL;
	}
	m_fs = State_Running;
	m_wndWindowFrame.EnableWindow();
	// m_wndDestFrame.EnableWindow();

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CShockwaveGraph::Pause() {
	try {
		if (m_fs == State_Running) {
			m_wndDestFrame.Stop();
		}
	} catch (CException* e) {
		e->Delete();
		return E_FAIL;
	}

	m_fs = State_Paused;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CShockwaveGraph::Stop() {
	try {
		m_wndDestFrame.Stop();
	} catch (CException* e) {
		e->Delete();
		return E_FAIL;
	}

	m_fs = State_Stopped;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CShockwaveGraph::GetState([[maybe_unused]] const LONG msTimeout, OAFilterState* const pfs) {
	OAFilterState fs{ m_fs };

	try {
		if (m_wndDestFrame.IsPlaying() && (m_fs == State_Stopped)) {
			m_fs = State_Running;
		} else if (!m_wndDestFrame.IsPlaying() && (m_fs == State_Running)) {
			m_fs = State_Stopped;
		}
		fs = m_fs;
	} catch (CException* e) {
		e->Delete();
		return E_FAIL;
	}

	return pfs ? *pfs = fs, S_OK : E_POINTER;
}

// IMediaSeeking
[[nodiscard]] STDMETHODIMP CShockwaveGraph::IsFormatSupported(const GUID* const pFormat) {
	return !pFormat ? E_POINTER : *pFormat == TIME_FORMAT_FRAME ? S_OK : S_FALSE;
}

[[nodiscard]] STDMETHODIMP CShockwaveGraph::GetTimeFormat(GUID* const pFormat) {
	return pFormat ? *pFormat = TIME_FORMAT_FRAME, S_OK : E_POINTER;
}

[[nodiscard]] STDMETHODIMP CShockwaveGraph::GetDuration(LONGLONG* const pDuration){
	CheckPointer(pDuration, E_POINTER);

	*pDuration = 0;
	try {
		if (m_wndDestFrame.get_ReadyState() >= READYSTATE_COMPLETE) {
			*pDuration = m_wndDestFrame.get_TotalFrames();
		}
	} catch (CException* e) {
		e->Delete();
		return E_FAIL;
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CShockwaveGraph::GetCurrentPosition(LONGLONG* const pCurrent){
	CheckPointer(pCurrent, E_POINTER);

	*pCurrent = 0;
	try {
		if (m_wndDestFrame.get_ReadyState() >= READYSTATE_COMPLETE) {
			*pCurrent = m_wndDestFrame.get_FrameNum();
		}
	} catch (CException* e) {
		e->Delete();
		return E_FAIL;
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CShockwaveGraph::SetPositions(LONGLONG* const pCurrent, const DWORD dwCurrentFlags, [[maybe_unused]] LONGLONG* const pStop, [[maybe_unused]] const DWORD dwStopFlags) {
	if (dwCurrentFlags&AM_SEEKING_AbsolutePositioning) {
		m_wndDestFrame.put_FrameNum(*pCurrent);

		if ((m_fs == State_Running) && !m_wndDestFrame.IsPlaying()) {
			m_wndDestFrame.Play();
		} else if (((m_fs == State_Paused) || (m_fs == State_Stopped)) && m_wndDestFrame.IsPlaying()) {
			m_wndDestFrame.Stop();
		}

		m_wndDestFrame.put_Quality(1); // 0=Low, 1=High, 2=AutoLow, 3=AutoHigh

		return S_OK;
	}

	return E_INVALIDARG;
}

// IVideoWindow
[[nodiscard]] STDMETHODIMP CShockwaveGraph::put_Visible(const long Visible) {
	if (IsWindow(m_wndDestFrame.m_hWnd)) {
		m_wndDestFrame.ShowWindow(Visible == OATRUE ? SW_SHOWNORMAL : SW_HIDE);
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CShockwaveGraph::get_Visible(long* const pVisible) {
	return pVisible ? *pVisible = (m_wndDestFrame.IsWindowVisible() ? OATRUE : OAFALSE), S_OK : E_POINTER;
}

[[nodiscard]] STDMETHODIMP CShockwaveGraph::SetWindowPosition(const long Left, const long Top, const long Width, const long Height) {
	if (IsWindow(m_wndWindowFrame.m_hWnd)) {
		m_wndWindowFrame.MoveWindow(Left, Top, Width, Height);
	}

	return S_OK;
}

// IBasicVideo
STDMETHODIMP CShockwaveGraph::SetDestinationPosition(const long Left, const long Top, const long Width, const long Height)// {return E_NOTIMPL;}
{
	if (IsWindow(m_wndDestFrame.m_hWnd)) {
		m_wndDestFrame.MoveWindow(Left, Top, Width, Height);
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CShockwaveGraph::GetVideoSize(long* const pWidth, long* const pHeight){
	CheckPointer(pWidth, E_POINTER);
	CheckPointer(pHeight, E_POINTER);

	*pWidth		= vsize.cx;
	*pHeight	= vsize.cy;

	CRect r;
	m_wndWindowFrame.GetWindowRect(r);
	if (r.IsRectEmpty()) {
		NotifyEvent(EC_BG_AUDIO_CHANGED, 2, 0);
	}

	return S_OK;
}

// IBasicAudio
[[nodiscard]] STDMETHODIMP CShockwaveGraph::put_Volume(long lVolume) {
	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	if (m_pSimpleVolume) {
		const float fVolume{ static_cast<float>((lVolume <= -10000) ? 0 : (lVolume >= 0) ? 1 : std::pow(10.f, lVolume / 4000.f)) };
		hr = m_pSimpleVolume->SetMasterVolume(fVolume, nullptr);
	} else {
		lVolume = (lVolume <= -10000) ? 0 : static_cast<long>((std::pow(10.0, lVolume / 4000.0) * 100));
		lVolume = lVolume * 0x10000 / 100;
		lVolume = std::clamp(lVolume, 0L, 0xffffL);
		waveOutSetVolume(0, (lVolume << 16) | lVolume);
	}

	return hr;
}

[[nodiscard]] STDMETHODIMP CShockwaveGraph::get_Volume(long* const plVolume){
	CheckPointer(plVolume, E_POINTER);
	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	if (m_pSimpleVolume) {
		float fVolume;
		hr = m_pSimpleVolume->GetMasterVolume(&fVolume);
		if (SUCCEEDED(hr)) {
			*plVolume = (fVolume == 0) ? -10000 : static_cast<long>(4000 * std::log10(fVolume));
		}
	} else {
		waveOutGetVolume(0, reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(plVolume))));
		*plVolume = (*plVolume & 0xffff + ((*plVolume >> 16) & 0xffff)) / 2 * 100 / 0x10000;
		if (*plVolume > 0) {
			*plVolume = std::min(static_cast<long>((4000 * std::log10(*plVolume / 100.0f))), 0L);
		}
		else {
			*plVolume = -10000;
		}
	}

	return hr;
}

// IAMOpenProgress
[[nodiscard]] STDMETHODIMP CShockwaveGraph::QueryProgress(LONGLONG* const pllTotal, LONGLONG* const pllCurrent){
	CheckPointer(pllTotal, E_POINTER);
	CheckPointer(pllCurrent, E_POINTER);

	*pllTotal = 100;
	*pllCurrent = m_wndDestFrame.PercentLoaded();

	return S_OK;
}
