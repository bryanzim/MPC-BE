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

#pragma once

#include <array>

#include "DX9RenderingEngine.h"
#include <dx/d3dx9.h>
#include <evr9.h>
#include "CPUUsage.h"
#include "GPUUsage.h"
#include "MemUsage.h"
#include <deque>
#include <mutex>
#include <ID3DFullscreenControl.h>
#include <MediaOffset3D.h>
#include "D3DUtil/D3D9Font.h"

#define NB_JITTER        126

class CFocusThread;

namespace DSObjects
{

	class CDX9AllocatorPresenter
		: public CDX9RenderingEngine
		, public ID3DFullscreenControl
	{
	protected:
		UINT m_CurrentAdapter{ static_cast<UINT>(UINT_MAX) };
		UINT m_AdapterCount{ 0U };

		BOOL	m_bCompositionEnabled;
		int	 m_OrderedPaint{ 0 };
		int	 m_VSyncMode{ 0 };
		bool	m_bIsFullscreen;
		bool m_bNeedCheckSample{ true };
		DWORD m_MainThreadId{ 0U };
		bool m_bResizingDevice{ false };

		HWND m_hWndVR{ nullptr };
		bool m_bNeedCreateWindow{ true };

		bool m_bEnableSubPic{ true };
		bool m_bPreviewMode{ false };

		HMODULE m_hD3D9;
		HRESULT (__stdcall * m_pfDirect3DCreate9Ex)(UINT SDKVersion, IDirect3D9Ex**) = nullptr;

		CCritSec m_RenderLock;

		CComPtr<ID3DXLine> m_pLine;
		CD3D9Font m_Font3D;
		bool m_bFont3DUpdate{ true };

		bool                       m_bAlphaBitmapEnable{ false };
		CComPtr<IDirect3DTexture9> m_pAlphaBitmapTexture;
		MFVideoAlphaBitmapParams m_AlphaBitmapParams{};

		[[nodiscard]] HANDLE LockD3DDevice();
		void UnlockD3DDevice(HANDLE& lockOwner);

		[[nodiscard]] HRESULT CreateDevice(CString &_Error);
		[[nodiscard]] HRESULT AllocSurfaces();
		void DeleteSurfaces();

		[[nodiscard]] HRESULT ResetD3D9Device();
		[[nodiscard]] HRESULT InitializeISR(CString& _Error, const CSize& desktopSize);

		LONGLONG m_LastAdapterCheck;
		[[nodiscard]] UINT GetAdapter(IDirect3D9* const pD3D);
		[[nodiscard]] DWORD GetVertexProcessing() const;

		[[nodiscard]] bool GetVBlank(int &_ScanLine, int &_bInVBlank, const bool _bMeasureTime);
		[[nodiscard]] bool WaitForVBlankRange(int &_RasterStart, const int _RasterEnd, const bool _bWaitIfInside, const bool _bNeedAccurate, const bool _bMeasure, HANDLE& lockOwner);
		[[nodiscard]] bool WaitForVBlank(bool &_Waited, HANDLE& lockOwner);
		[[nodiscard]] int GetVBlackPos() const;
		void CalculateJitter(const LONGLONG PerformanceCounter);
		virtual void OnVBlankFinished([[maybe_unused]] const bool fAll, [[maybe_unused]] const LONGLONG PerformanceCounter) {}

		// Casimir666
		void DrawStats();
		virtual void OnResetDevice() {};
		void SendResetRequest();

		[[nodiscard]] double GetFrameTime() const;
		[[nodiscard]] double GetFrameRate() const;

		long				 m_nTearingPos{ 0 };

		HRESULT (__stdcall *m_pfD3DXCreateLine)(
			_In_  LPDIRECT3DDEVICE9 pDevice,
			_Out_ LPD3DXLINE        *ppLine
		) = nullptr;

		long				 m_nUsedBuffer{ 0 };

		double					m_fAvrFps;						// Estimate the real FPS
		double					m_fJitterStdDev;				// Estimate the Jitter std dev
		int						m_iJitterMean;
		double					m_fSyncOffsetStdDev;
		double					m_fSyncOffsetAvr;
		double				 m_DetectedRefreshRate{ 0.0 };

		CCritSec				m_RefreshRateLock;
		double					m_DetectedRefreshTime;
		double					m_DetectedRefreshTimePrim;
		double					m_DetectedScanlineTime;
		double					m_DetectedScanlineTimePrim;
		double				 m_DetectedScanlinesPerFrame{ 0.0 };

		[[nodiscard]] constexpr double GetRefreshRate() const   noexcept { return m_DetectedRefreshRate ? m_DetectedRefreshRate : m_dRefreshRate; }
		[[nodiscard]] constexpr LONG GetScanLines() const   noexcept { return m_DetectedRefreshRate ? m_DetectedScanlinesPerFrame : m_ScreenSize.cy; }

		std::array<double, 100U> m_ldDetectedRefreshRateList{};
		std::array<double, 100U> m_ldDetectedScanlineRateList{};
		unsigned				m_DetectedRefreshRatePos;
		bool					m_bSyncStatsAvailable;
		std::array<int, NB_JITTER> m_Jitters{};       // Jitter buffer for stats
		std::array<LONGLONG, NB_JITTER> m_llSyncOffsets{}; // Sync offset time stats
		LONGLONG				m_llLastPerf;
		LONGLONG				m_JitterStdDev;
		LONGLONG				m_MaxJitter;
		LONGLONG				m_MinJitter;
		LONGLONG				m_MaxSyncOffset;
		LONGLONG				m_MinSyncOffset;
		unsigned				m_nNextJitter;
		unsigned				m_nNextSyncOffset;
		REFERENCE_TIME		 m_rtTimePerFrame{ 0 };
		double					m_DetectedFrameRate;
		double					m_DetectedFrameTime;
		double					m_DetectedFrameTimeStdDev;
		bool					m_DetectedLock;
		std::array<LONGLONG, 60U> m_DetectedFrameTimeHistory{};
		std::array<double, 500U> m_DetectedFrameTimeHistoryHistory{};
		unsigned				m_DetectedFrameTimePos;

		double				 m_TextScale{ 1.0 };

		int						m_VBlankEndWait;
		int						m_VBlankStartWait;
		LONGLONG				m_VBlankWaitTime;
		LONGLONG				m_VBlankLockTime;
		int						m_VBlankMin;
		int						m_VBlankMinCalc;
		int						m_VBlankMax;
		int						m_VBlankEndPresent;
		LONGLONG				m_VBlankStartMeasureTime;
		int						m_VBlankStartMeasure;

		LONGLONG				m_PresentWaitTime;
		LONGLONG				m_PresentWaitTimeMin;
		LONGLONG				m_PresentWaitTimeMax;

		LONGLONG				m_PaintTime;
		LONGLONG				m_PaintTimeMin;
		LONGLONG				m_PaintTimeMax;

		LONGLONG				m_WaitForGPUTime;

		LONGLONG				m_RasterStatusWaitTime;
		LONGLONG				m_RasterStatusWaitTimeMin;
		LONGLONG				m_RasterStatusWaitTimeMax;
		LONGLONG				m_RasterStatusWaitTimeMaxCalc;

		double					m_ClockDiffCalc;
		double					m_ClockDiffPrim;
		double					m_ClockDiff;

		std::array<double, 100U> m_TimeChangeHistory{};
		std::array<double, 100U> m_ClockChangeHistory{};
		unsigned				m_ClockTimeChangeHistoryPos;
		double					m_ModeratedTimeSpeed;
		double					m_ModeratedTimeSpeedPrim;
		double					m_ModeratedTimeSpeedDiff;

		bool				 m_bCorrectedFrameTime{ false };
		int					 m_FrameTimeCorrection{ 0 };
		LONGLONG			 m_LastFrameDuration{ 0 };
		LONGLONG			 m_LastSampleTime{ 0 };

		CString					m_strInputFmt;
		CString					m_strProcessingFmt;
		CString					m_strBackbufferFmt;

		CString					m_D3D9Device;
		CString					m_D3D9DeviceName;

		CString					m_Decoder;

		void					OnChangeInput(const CComPtr<IPin> pPin);

		CString					m_MonitorName;
		UINT16				 m_nMonitorHorRes{ 0U };
		UINT16				 m_nMonitorVerRes{ 0U };

		CRect					m_rcMonitor;

		D3DPRESENT_PARAMETERS	m_d3dpp;

		CCPUUsage				m_CPUUsage;
		CGPUUsage				m_GPUUsage;
		CMemUsage				m_MemUsage;

		CFocusThread* m_FocusThread{ nullptr };

		bool                       m_bDisplayChanged{ false };

		CDX9AllocatorPresenter(const HWND hWnd, const bool bFullscreen, HRESULT& hr, CString &_Error);
		~CDX9AllocatorPresenter();

		[[nodiscard]] HRESULT RegisterWindowClass();

	public:
		// IAllocatorPresenter
		[[nodiscard]] STDMETHODIMP DisableSubPicInitialization()override;
		[[nodiscard]] STDMETHODIMP EnablePreviewModeInitialization()override;
		STDMETHODIMP_(bool) Paint(const bool fAll) override;
		[[nodiscard]] STDMETHODIMP GetDIB(BYTE* const lpDib, DWORD* const size)override;
		[[nodiscard]] STDMETHODIMP GetDisplayedImage(LPVOID* const dibImage)override;
		STDMETHODIMP_(int) GetPixelShaderMode() override { return 9; }
		[[nodiscard]] STDMETHODIMP ClearPixelShaders(const int target)override;
		[[nodiscard]] STDMETHODIMP AddPixelShader(const int target, const LPCWSTR name, const LPCSTR profile, const LPCSTR sourceCode)override;
		STDMETHODIMP_(bool) ResizeDevice() override;
		STDMETHODIMP_(bool) ResetDevice() override;
		STDMETHODIMP_(bool) DisplayChange() override;
		STDMETHODIMP_(void) ResetStats() override;
		STDMETHODIMP_(void) SetPosition(const RECT w, const RECT v) override;
		STDMETHODIMP_(void) SetExtraSettings(ExtraRendererSettings* const pExtraSets) override;

		// ID3DFullscreenControl
		[[nodiscard]] STDMETHODIMP SetD3DFullscreen(const bool fEnabled);
		[[nodiscard]] STDMETHODIMP GetD3DFullscreen(bool* const pfEnabled);
	};
}
