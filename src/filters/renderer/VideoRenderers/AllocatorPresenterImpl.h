/*
 * (C) 2022-2023 see Authors.txt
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


#include "IAllocatorPresenter.h"
#include <SubRenderIntf.h>
#include <MediaOffset3D.h>
#include <deque>
#include <mutex>
#include <vector>

class CAllocatorPresenterImpl
	: public CUnknown
	, public CCritSec
	, public IAllocatorPresenter
	, public ISubRenderConsumer2
{
private:
	CCritSec m_csSubPicProvider;

protected:
	HWND m_hWnd;
	REFERENCE_TIME m_rtSubtitleDelay{ 0 };

	CSize m_maxSubtitleTextureSize;
	CSize m_nativeVideoSize;
	CSize m_aspectRatio;
	CRect m_videoRect;
	CRect m_windowRect;
	bool  m_bOtherTransform{ false };

	REFERENCE_TIME m_rtNow{ 0 };
	double m_fps{ 25.0 };
	UINT   m_refreshRate{ 0U };
	double m_dRefreshRate{ 0.0 };

	SubpicSettings m_SubpicSets;
	Stereo3DSettings m_Stereo3DSets;

	CMediaType m_inputMediaType;

	CComPtr<ISubPicProvider>  m_pSubPicProvider;
	CComPtr<ISubPicAllocator> m_pSubPicAllocator;
	CComPtr<ISubPicQueue>     m_pSubPicQueue;

	bool                       m_bMVC_Base_View_R_flag{ false };
	int                        m_nStereoOffsetInPixels{ 4 };
	CComQIPtr<IAMStreamSelect> m_pSS;
	int                        m_nCurrentSubtitlesStream{ 0 };
	std::vector<int>           m_stereo_subtitle_offset_ids;
	std::deque<MediaOffset3D>  m_mediaOffsetQueue;
	std::mutex                 m_mutexOffsetQueue;
	bool                       m_bStereoPropertyGet{ false };

	[[nodiscard]] bool ReadStereoProperties(IBaseFilter* const pRenderer);
	void UpdateSubtitlesStream();
	void UpdateStereoProperties(IBaseFilter* const pRenderer);
	[[nodiscard]] HRESULT AddMediaOffset3D(const BYTE* const pData, const std::size_t size);
	void ClearMediaOffsets();
	[[nodiscard]] int GetStereoSubtitlesOffset(const REFERENCE_TIME rtNow);

	void InitMaxSubtitleTextureSize(const int maxWidth, const CSize& desktopSize);
	[[nodiscard]] HRESULT AlphaBltSubPic(const CRect& windowRect, const CRect& videoRect, const int xOffsetInPixels = 0);
	[[nodiscard]] HRESULT AlphaBlt(const CRect& windowRect, const CRect& videoRect, ISubPic* const pSubPic, SubPicDesc* const pTarget = nullptr, const int xOffsetInPixels = 0, const BOOL bUseSpecialCase = TRUE);

public:
	CAllocatorPresenterImpl(const HWND hWnd, HRESULT& hr, CString * const _pError);
	virtual ~CAllocatorPresenterImpl();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// IAllocatorPresenter
	[[nodiscard]] STDMETHODIMP DisableSubPicInitialization() { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP EnablePreviewModeInitialization() { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP CreateRenderer([[maybe_unused]] IUnknown** const ppRenderer) { return E_NOTIMPL; }
	STDMETHODIMP_(CLSID) GetAPCLSID() { return GUID_NULL; }
	STDMETHODIMP_(SIZE) GetVideoSize();
	STDMETHODIMP_(SIZE) GetVideoSizeAR();
	STDMETHODIMP_(void) SetPosition(const RECT w, const RECT v);
	[[nodiscard]] STDMETHODIMP SetRotation([[maybe_unused]] const int rotation) { return E_NOTIMPL; }
	STDMETHODIMP_(int) GetRotation() { return 0; }
	[[nodiscard]] STDMETHODIMP SetFlip([[maybe_unused]] const bool flip) { return E_NOTIMPL; }
	STDMETHODIMP_(bool) GetFlip() { return false; }
	STDMETHODIMP_(bool) Paint([[maybe_unused]] const bool fAll) { return false; }
	STDMETHODIMP_(void) SetTime(const REFERENCE_TIME rtNow);
	STDMETHODIMP_(void) SetSubtitleDelay(const int delay_ms);
	STDMETHODIMP_(int) GetSubtitleDelay();
	STDMETHODIMP_(double) GetFPS();
	STDMETHODIMP_(void) SetSubPicProvider(ISubPicProvider* const pSubPicProvider);
	STDMETHODIMP_(void) Invalidate(const REFERENCE_TIME rtInvalidate = -1);
	[[nodiscard]] STDMETHODIMP GetDIB([[maybe_unused]] BYTE* const lpDib, [[maybe_unused]] DWORD* const size) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP GetVideoFrame([[maybe_unused]] BYTE* const lpDib, [[maybe_unused]] DWORD* const size) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP GetDisplayedImage([[maybe_unused]] LPVOID* const dibImage) { return E_NOTIMPL; }
	STDMETHODIMP_(int) GetPixelShaderMode() { return 0; }
	[[nodiscard]] STDMETHODIMP ClearPixelShaders([[maybe_unused]] const int target) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP AddPixelShader([[maybe_unused]] const int target, [[maybe_unused]] const LPCWSTR name, [[maybe_unused]] const LPCSTR profile, [[maybe_unused]] const LPCSTR sourceCode) { return E_NOTIMPL; }
	STDMETHODIMP_(bool) ResizeDevice() { return false; }
	STDMETHODIMP_(bool) ResetDevice() { return false; }
	STDMETHODIMP_(bool) DisplayChange() { return false; }
	STDMETHODIMP_(bool) IsRendering() { return true; }
	STDMETHODIMP_(void) ResetStats() {}
	STDMETHODIMP_(void) SetSubpicSettings(SubpicSettings* const pSubpicSets) override;
	STDMETHODIMP_(void) SetStereo3DSettings(Stereo3DSettings* const pStereo3DSets) override;
	STDMETHODIMP_(void) SetExtraSettings([[maybe_unused]] ExtraRendererSettings* const pExtraSets) override {}

	// ISubRenderOptions
	[[nodiscard]] STDMETHODIMP GetBool(const LPCSTR field, bool* const value);
	[[nodiscard]] STDMETHODIMP GetInt(const LPCSTR field, int* const value);
	[[nodiscard]] STDMETHODIMP GetSize(const LPCSTR field, SIZE* const value);
	[[nodiscard]] STDMETHODIMP GetRect(const LPCSTR field, RECT* const value);
	[[nodiscard]] STDMETHODIMP GetUlonglong(const LPCSTR field, ULONGLONG* const value);
	[[nodiscard]] STDMETHODIMP GetDouble(const LPCSTR field, double* const value);
	[[nodiscard]] STDMETHODIMP GetString(const LPCSTR field, LPWSTR* const value, int* const chars);
	[[nodiscard]] STDMETHODIMP GetBin(const LPCSTR field, LPVOID* const value, int* const size);
	[[nodiscard]] STDMETHODIMP SetBool(const LPCSTR field, const bool value);
	[[nodiscard]] STDMETHODIMP SetInt(const LPCSTR field, const int value);
	[[nodiscard]] STDMETHODIMP SetSize(const LPCSTR field, const SIZE value);
	[[nodiscard]] STDMETHODIMP SetRect(const LPCSTR field, const RECT value);
	[[nodiscard]] STDMETHODIMP SetUlonglong(const LPCSTR field, const ULONGLONG value);
	[[nodiscard]] STDMETHODIMP SetDouble(const LPCSTR field, const double value);
	[[nodiscard]] STDMETHODIMP SetString(const LPCSTR field, const LPWSTR value, const int chars);
	[[nodiscard]] STDMETHODIMP SetBin(const LPCSTR field, const LPVOID value, const int size);

	// ISubRenderConsumer
	[[nodiscard]] STDMETHODIMP GetMerit(ULONG* const plMerit);
	[[nodiscard]] STDMETHODIMP Connect(ISubRenderProvider* const subtitleRenderer);
	[[nodiscard]] STDMETHODIMP Disconnect();
	[[nodiscard]] STDMETHODIMP DeliverFrame(const REFERENCE_TIME start, const REFERENCE_TIME stop, const LPVOID context, ISubRenderFrame* const subtitleFrame);

	// ISubRenderConsumer2
	[[nodiscard]] STDMETHODIMP Clear(const REFERENCE_TIME clearNewerThan = 0);
};
