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

#pragma once

#include <array>
#include <cstddef>

#include <ID3DFullscreenControl.h>
#include "SubPic/ISubPic.h"
#include "AllocatorPresenterImpl.h"
#include "AllocatorCommon.h"
#include <dxva2api.h>
#include "D3DUtil/D3D9Font.h"
#include "../SyncClock/ISyncClock.h"

#define NB_JITTER 126
#define MAX_FIFO_SIZE 1024

#undef DrawText // disable conflicting define

enum {
	shader_bspline_x,
	shader_bspline_y,
	shader_mitchell_x,
	shader_mitchell_y,
	shader_catmull_x,
	shader_catmull_y,
	shader_bicubic06_x,
	shader_bicubic06_y,
	shader_bicubic08_x,
	shader_bicubic08_y,
	shader_bicubic10_x,
	shader_bicubic10_y,
	shader_lanczos2_x,
	shader_lanczos2_y,
	shader_lanczos3_x,
	shader_lanczos3_y,
	shader_downscaling_x,
	shader_downscaling_y,
	shader_count
};

class CFocusThread;


namespace GothSync
{
#pragma pack(push, 1)

	template<unsigned texcoords>
	struct MYD3DVERTEX {
		float x, y, z, rhw;
		struct {
			float u, v;
		} t[texcoords];
	};

	template<>
	struct MYD3DVERTEX<0> {
		float x, y, z, rhw;
		DWORD Diffuse;
	};

#pragma pack(pop)

	class CGenlock;
	class CSyncRenderer;

	// Base allocator-presenter

	class CBaseAP:
		public CAllocatorPresenterImpl
	{
	protected:
		static const int MAX_PICTURE_SLOTS { RS_EVRBUFFERS_MAX + 2 }; // Last 2 for pixels shader!

		HMODULE m_hD3D9{ nullptr };
		HRESULT (__stdcall * m_pfDirect3DCreate9Ex)(UINT SDKVersion, IDirect3D9Ex**) = nullptr;

		CCritSec m_allocatorLock;
		CComPtr<IDirect3D9Ex>		m_pD3D9Ex;
		CComPtr<IDirect3DDevice9Ex>	m_pDevice9Ex;

		bool m_bEnableSubPic{ true };

		ExtraRendererSettings m_ExtraSets;

		bool m_bDeviceResetRequested{ false };
		bool m_bPendingResetDevice{ false };
		bool m_bNeedResetDevice{ false };

		UINT					 m_CurrentAdapter{ 0U };
		D3DCAPS9					m_Caps;
		D3DFORMAT					m_SurfaceFmt;
		D3DFORMAT					m_BackbufferFmt;
		D3DFORMAT					m_DisplayFmt;
		D3DTEXTUREFILTERTYPE		m_filter;
		D3DPRESENT_PARAMETERS		m_pp;

		std::array<CComPtr<IDirect3DTexture9>, MAX_PICTURE_SLOTS> m_pVideoTextures;
		std::array<CComPtr<IDirect3DSurface9>, MAX_PICTURE_SLOTS> m_pVideoSurfaces;
		std::array<CComPtr<IDirect3DTexture9>, 2U> m_pScreenSizeTextures;
		CComPtr<IDirect3DTexture9>	m_pResizeTexture;
		CComPtr<ID3DXLine>			m_pLine;

		CD3D9Font m_Font3D;

		// Shaders
		std::unique_ptr<CPixelShaderCompiler> m_pPSC;
		std::list<CExternalPixelShader>	m_pPixelShaders;
		std::list<CExternalPixelShader>	m_pPixelShadersScreenSpace;
		std::array<CComPtr<IDirect3DPixelShader9>, shader_count> m_pResizerPixelShaders;
		CComPtr<IDirect3DPixelShader9>	m_pPSCorrectionYCgCo;

		void SendResetRequest();
		[[nodiscard]] virtual HRESULT CreateDXDevice(CString &_Error);
		[[nodiscard]] virtual HRESULT AllocSurfaces(const D3DFORMAT Format = D3DFMT_A8R8G8B8);
		virtual void DeleteSurfaces();

		LONGLONG m_LastAdapterCheck;

		[[nodiscard]] HRESULT InitShaderResizer();

		// Functions to trace timing performance
		void SyncStats(const LONGLONG syncTime);
		void SyncOffsetStats(const LONGLONG syncOffset);
		void DrawStats();

		template<unsigned texcoords>
		HRESULT TextureBlt(IDirect3DDevice9* const pD3DDev, MYD3DVERTEX<texcoords> v[4], const D3DTEXTUREFILTERTYPE filter = D3DTEXF_LINEAR);
		[[nodiscard]] MFOffset GetOffset(const float v) const;
		[[nodiscard]] MFVideoArea GetArea(const float x, const float y, const DWORD width, const DWORD height) const;
		[[nodiscard]] bool ClipToSurface(IDirect3DSurface9* const pSurface, CRect& s, CRect& d);

		HRESULT DrawRectBase(IDirect3DDevice9* const pD3DDev, MYD3DVERTEX<0> v[4]);
		[[nodiscard]] HRESULT DrawRect(const D3DCOLOR _Color, const CRect &_Rect);

		[[nodiscard]] HRESULT TextureCopy(IDirect3DTexture9* const pTexture);
		[[nodiscard]] HRESULT TextureCopyRect(
			IDirect3DTexture9* const pTexture,
			const CRect& srcRect, const CRect& dstRect,
			const D3DTEXTUREFILTERTYPE filter,
			const int iRotation, const bool bFlip);

		[[nodiscard]] HRESULT TextureResizeShader(
			IDirect3DTexture9* const pTexture,
			const CRect& srcRect, const CRect& dstRect,
			IDirect3DPixelShader9* const pShader,
			const int iRotation, const bool bFlip);

		[[nodiscard]] HRESULT ResizeShaderPass(
			IDirect3DTexture9* const pTexture, IDirect3DSurface9* const pRenderTarget,
			const CRect& srcRect, const CRect& dstRect,
			const int iShaderX);

		[[nodiscard]] HRESULT AlphaBlt(RECT* const pSrc, RECT* const pDst, IDirect3DTexture9* const pTexture);

		virtual void OnResetDevice() {};

		HRESULT (__stdcall *m_pfD3DXCreateLine)(
			_In_  LPDIRECT3DDEVICE9 pDevice,
			_Out_ LPD3DXLINE        *ppLine
		) = nullptr;

		long m_nTearingPos{ 0 };

		bool                       m_bAlphaBitmapEnable{ false };
		CComPtr<IDirect3DTexture9> m_pAlphaBitmapTexture;
		MFVideoAlphaBitmapParams m_AlphaBitmapParams{};

		unsigned m_nSurfaces{ 4U }; // Total number of DX Surfaces
		UINT32 m_iCurSurface{ 0U }; // Surface currently displayed
		long m_nUsedBuffer{ 0 };

		CSize m_ScreenSize;
		int m_iRotation{ 0 }; // total rotation angle clockwise of frame (0, 90, 180 or 270 deg.)
		bool m_bFlip{ false }; // horizontal flip. for vertical flip use together with a rotation of 180 deg.
		DXVA2_ExtendedFormat m_inputExtFormat{};
		const wchar_t* m_wsResizer{ L"" }; // empty string, not nullptr

		long m_lNextSampleWait; // Waiting time for next sample in EVR
		bool m_bSnapToVSync{ false }; // True if framerate is low enough so that snap to vsync makes sense

		UINT m_uScanLineEnteringPaint; // The active scan line when entering Paint()
		REFERENCE_TIME m_llEstVBlankTime{ 0 }; // Next vblank start time in reference clock "coordinates"

		double m_fAvrFps{ 0.0 }; // Estimate the true FPS as given by the distance between vsyncs when a frame has been presented
		double m_fJitterStdDev{ 0.0 }; // VSync estimate std dev
		double m_fJitterMean; // Mean time between two syncpulses when a frame has been presented (i.e. when Paint() has been called

		double m_fSyncOffsetAvr{ 0.0 }; // Mean time between the call of Paint() and vsync. To avoid tearing this should be several ms at least
		double m_fSyncOffsetStdDev{ 0.0 }; // The std dev of the above

		bool m_b10BitOutput{ false };
		bool m_bIsFullscreen;
		BOOL m_bCompositionEnabled; // DWM composition before creating a D3D9 device

		// Display and frame rates and cycles
		double m_dDetectedScanlineTime{ 0.0 }; // Time for one (horizontal) scan line. Extracted at stream start and used to calculate vsync time
		double m_dD3DRefreshCycle{ 0.0 }; // Display refresh cycle ms
		double m_dEstRefreshCycle{ 0.0 }; // As estimated from scan lines
		double m_dFrameCycle{ 0.0 }; // Average sample time, extracted from the samples themselves
		// double m_fps is defined in ISubPic.h
		double m_dOptimumDisplayCycle{ 0.0 }; // The display cycle that is closest to the frame rate. A multiple of the actual display cycle
		double m_dCycleDifference{ 0.0 }; // Difference in video and display cycle time relative to the video cycle time

		unsigned m_pcFramesDropped;
		unsigned m_pcFramesDrawn;

		std::array<LONGLONG, NB_JITTER> m_llJitters{};     // Vertical sync time stats
		std::array<LONGLONG, NB_JITTER> m_llSyncOffsets{}; // Sync offset time stats
		int m_nNextJitter{ 0 };
		int m_nNextSyncOffset{ 0 };

		LONGLONG m_llLastSyncTime{ 0 };

		LONGLONG m_MaxJitter;
		LONGLONG m_MinJitter;
		LONGLONG m_MaxSyncOffset;
		LONGLONG m_MinSyncOffset;
		unsigned m_uSyncGlitches{ 0U };

		LONGLONG m_llSampleTime, m_llLastSampleTime; // Present time for the current sample
		LONGLONG m_llHysteresis{ 0 };
		long m_lShiftToNearest{ -1 }; // Illegal value to start with
		long m_lShiftToNearestPrev;
		bool m_bVideoSlowerThanDisplay;

		double m_TextScale{ 1.0 };
		CString m_strMixerOutputFmt;
		CString m_strMsgError;

		CGenlock *m_pGenlock = nullptr; // The video - display synchronizer class
		CComPtr<IReferenceClock> m_pRefClock; // The reference clock. Used in Paint()
		CComPtr<IAMAudioRendererStats> m_pAudioStats; // Audio statistics from audio renderer. To check so that audio is in sync
		long m_lAudioLag{ 0 }; // Time difference between audio and video when the audio renderer is matching rate to the external reference clock
		long m_lAudioLagMin{ 10000 }, m_lAudioLagMax{ -10000 }; // The accumulated difference between the audio renderer and the master clock
		DWORD m_lAudioSlaveMode; // To check whether the audio renderer matches rate with SyncClock (returns the value 4 if it does)

		[[nodiscard]] double GetRefreshRate() const; // Get the best estimate of the display refresh rate in Hz
		[[nodiscard]] double GetDisplayCycle() const; // Get the best estimate of the display cycle time in milliseconds
		[[nodiscard]] double GetCycleDifference(); // Get the difference in video and display cycle times.
		void EstimateRefreshTimings(); // Estimate the times for one scan line and one frame respectively from the actual refresh data

		CFocusThread* m_FocusThread{ nullptr };
	public:
		CBaseAP(const HWND hWnd, const bool bFullscreen, HRESULT& hr, CString &_Error);
		~CBaseAP();

		// IAllocatorPresenter
		[[nodiscard]] STDMETHODIMP DisableSubPicInitialization()override;
		STDMETHODIMP_(SIZE) GetVideoSize();
		STDMETHODIMP_(SIZE) GetVideoSizeAR();
		[[nodiscard]] STDMETHODIMP SetRotation(const int rotation)override;
		STDMETHODIMP_(int) GetRotation() override;
		[[nodiscard]] STDMETHODIMP SetFlip(const bool flip)override;
		STDMETHODIMP_(bool) GetFlip() override;
		STDMETHODIMP_(bool) Paint(const bool fAll);
		[[nodiscard]] STDMETHODIMP GetDIB(BYTE* const lpDib, DWORD* const size);
		[[nodiscard]] STDMETHODIMP GetDisplayedImage(LPVOID* const dibImage)override;
		STDMETHODIMP_(int) GetPixelShaderMode() override { return 9; }
		[[nodiscard]] STDMETHODIMP ClearPixelShaders(const int target);
		[[nodiscard]] STDMETHODIMP AddPixelShader(const int target, const LPCWSTR name, const LPCSTR profile, const LPCSTR sourceCode);
		STDMETHODIMP_(bool) ResetDevice();
		STDMETHODIMP_(bool) DisplayChange();
		STDMETHODIMP_(void) ResetStats() override;
		STDMETHODIMP_(void) SetExtraSettings(ExtraRendererSettings* const pExtraSets) override;

		// ISubRenderOptions
		[[nodiscard]] STDMETHODIMP GetInt(const LPCSTR field, int* const value);
		[[nodiscard]] STDMETHODIMP GetString(const LPCSTR field, LPWSTR* const value, int* const chars);
	};

	// Sync allocator-presenter

	class CSyncAP:
		public CBaseAP,
		public IMFGetService,
		public IMFTopologyServiceLookupClient,
		public IMFVideoDeviceID,
		public IMFVideoPresenter,
		public IDirect3DDeviceManager9,
		public IMFAsyncCallback,
		public IQualProp,
		public IMFRateSupport,
		public IMFVideoDisplayControl,
		public IMFVideoMixerBitmap,
		public IEVRTrustedVideoPlugin,
		public ISyncClockAdviser,
		public ID3DFullscreenControl,
		public IPlaybackNotify,
		public IMediaSideData
	{
	private:
		HMODULE m_hDxva2Lib{ nullptr };
		HMODULE m_hEvrLib{ nullptr };
		HMODULE m_hAvrtLib{ nullptr };

	public:
		CSyncAP(const HWND hWnd, const bool bFullscreen, HRESULT& hr, CString &_Error);
		~CSyncAP();

		DECLARE_IUNKNOWN;
		[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

		STDMETHODIMP_(bool) Paint(const bool fAll);
		[[nodiscard]] STDMETHODIMP InitializeDevice(AM_MEDIA_TYPE* const pMediaType);

		// IAllocatorPresenter
		[[nodiscard]] STDMETHODIMP CreateRenderer(IUnknown** const ppRenderer)override;
		STDMETHODIMP_(CLSID) GetAPCLSID() override;
		STDMETHODIMP_(bool) ResetDevice() override;
		STDMETHODIMP_(bool) IsRendering() override { return (m_nRenderState == Started); }

		// IMFClockStateSink
		[[nodiscard]] STDMETHODIMP OnClockStart(const MFTIME hnsSystemTime, const LONGLONG llClockStartOffset);
		[[nodiscard]] STDMETHODIMP OnClockStop(const MFTIME hnsSystemTime);
		[[nodiscard]] STDMETHODIMP OnClockPause(const MFTIME hnsSystemTime);
		[[nodiscard]] STDMETHODIMP OnClockRestart(const MFTIME hnsSystemTime);
		[[nodiscard]] STDMETHODIMP OnClockSetRate(const MFTIME hnsSystemTime, const float flRate);

		// IBaseFilter delegate
		[[nodiscard]] bool GetState( const DWORD dwMilliSecsTimeout, FILTER_STATE * const State, HRESULT &_ReturnValue);

		// IQualProp (EVR statistics window). These are incompletely implemented currently
		[[nodiscard]] STDMETHODIMP get_FramesDroppedInRenderer(int * const pcFrames);
		[[nodiscard]] STDMETHODIMP get_FramesDrawn(int * const pcFramesDrawn);
		[[nodiscard]] STDMETHODIMP get_AvgFrameRate(int * const piAvgFrameRate);
		[[nodiscard]] STDMETHODIMP get_Jitter(int * const iJitter);
		[[nodiscard]] STDMETHODIMP get_AvgSyncOffset(int * const piAvg);
		[[nodiscard]] STDMETHODIMP get_DevSyncOffset(int * const piDev);

		// IMFRateSupport
		[[nodiscard]] STDMETHODIMP GetSlowestRate(const MFRATE_DIRECTION eDirection, const BOOL fThin, float * const pflRate);
		[[nodiscard]] STDMETHODIMP GetFastestRate(const MFRATE_DIRECTION eDirection, const BOOL fThin, float * const pflRate);
		[[nodiscard]] STDMETHODIMP IsRateSupported(const BOOL fThin, const float flRate, float * const pflNearestSupportedRate);
		[[nodiscard]] float GetMaxRate(const BOOL bThin) const;

		// IMFVideoPresenter
		[[nodiscard]] STDMETHODIMP ProcessMessage(const MFVP_MESSAGE_TYPE eMessage, const ULONG_PTR ulParam);
		[[nodiscard]] STDMETHODIMP GetCurrentMediaType(__deref_out  IMFVideoMediaType ** const ppMediaType);

		// IMFTopologyServiceLookupClient
		[[nodiscard]] STDMETHODIMP InitServicePointers(__in IMFTopologyServiceLookup * const pLookup);
		[[nodiscard]] STDMETHODIMP ReleaseServicePointers();

		// IMFVideoDeviceID
		[[nodiscard]] STDMETHODIMP GetDeviceID(__out  IID * const pDeviceID);

		// IMFGetService
		[[nodiscard]] STDMETHODIMP GetService(const __RPC__in REFGUID guidService, __RPC__in REFIID riid, __RPC__deref_out_opt LPVOID * const ppvObject);

		// IMFAsyncCallback
		[[nodiscard]] STDMETHODIMP GetParameters(__RPC__out DWORD *const pdwFlags, /* [out] */ __RPC__out DWORD * const pdwQueue);
		[[nodiscard]] STDMETHODIMP Invoke(__RPC__in_opt IMFAsyncResult * const pAsyncResult);

		// IMFVideoDisplayControl
		[[nodiscard]] STDMETHODIMP GetNativeVideoSize(SIZE * const pszVideo, SIZE * const pszARVideo);
		[[nodiscard]] STDMETHODIMP GetIdealVideoSize(SIZE * const pszMin, SIZE * const pszMax);
		[[nodiscard]] STDMETHODIMP SetVideoPosition(const MFVideoNormalizedRect * const pnrcSource, const LPRECT prcDest);
		[[nodiscard]] STDMETHODIMP GetVideoPosition(MFVideoNormalizedRect * const pnrcSource, const LPRECT prcDest);
		[[nodiscard]] STDMETHODIMP SetAspectRatioMode(const DWORD dwAspectRatioMode);
		[[nodiscard]] STDMETHODIMP GetAspectRatioMode(DWORD * const pdwAspectRatioMode);
		[[nodiscard]] STDMETHODIMP SetVideoWindow(const HWND hwndVideo);
		[[nodiscard]] STDMETHODIMP GetVideoWindow(HWND * const phwndVideo);
		[[nodiscard]] STDMETHODIMP RepaintVideo();
		[[nodiscard]] STDMETHODIMP GetCurrentImage(BITMAPINFOHEADER * const pBih, BYTE ** const pDib, DWORD * const pcbDib, LONGLONG * const pTimeStamp);
		[[nodiscard]] STDMETHODIMP SetBorderColor(const COLORREF Clr);
		[[nodiscard]] STDMETHODIMP GetBorderColor(COLORREF * const pClr);
		[[nodiscard]] STDMETHODIMP SetRenderingPrefs(const DWORD dwRenderFlags);
		[[nodiscard]] STDMETHODIMP GetRenderingPrefs(DWORD * const pdwRenderFlags);
		[[nodiscard]] STDMETHODIMP SetFullscreen(const BOOL fFullscreen);
		[[nodiscard]] STDMETHODIMP GetFullscreen(BOOL * const pfFullscreen);

		// IMFVideoMixerBitmap
		[[nodiscard]] STDMETHODIMP ClearAlphaBitmap();
		[[nodiscard]] STDMETHODIMP GetAlphaBitmapParameters(MFVideoAlphaBitmapParams * const pBmpParms);
		[[nodiscard]] STDMETHODIMP SetAlphaBitmap(const MFVideoAlphaBitmap * const pBmpParms);
		[[nodiscard]] STDMETHODIMP UpdateAlphaBitmapParameters(const MFVideoAlphaBitmapParams * const pBmpParms);

		// IEVRTrustedVideoPlugin
		[[nodiscard]] STDMETHODIMP IsInTrustedVideoMode(BOOL * const pYes);
		[[nodiscard]] STDMETHODIMP CanConstrict(BOOL * const pYes);
		[[nodiscard]] STDMETHODIMP SetConstriction(const DWORD dwKPix);
		[[nodiscard]] STDMETHODIMP DisableImageExport(const BOOL bDisable);

		// IDirect3DDeviceManager9
		[[nodiscard]] STDMETHODIMP ResetDevice(IDirect3DDevice9 * const pDevice,const UINT resetToken);
		[[nodiscard]] STDMETHODIMP OpenDeviceHandle(HANDLE * const phDevice);
		[[nodiscard]] STDMETHODIMP CloseDeviceHandle(const HANDLE hDevice);
		[[nodiscard]] STDMETHODIMP TestDevice(const HANDLE hDevice);
		[[nodiscard]] STDMETHODIMP LockDevice(const HANDLE hDevice, IDirect3DDevice9 ** const ppDevice, const BOOL fBlock);
		[[nodiscard]] STDMETHODIMP UnlockDevice(const HANDLE hDevice, const BOOL fSaveState);
		[[nodiscard]] STDMETHODIMP GetVideoService(const HANDLE hDevice, REFIID riid, void ** const ppService);

		// ID3DFullscreenControl
		[[nodiscard]] STDMETHODIMP SetD3DFullscreen(const bool fEnabled);
		[[nodiscard]] STDMETHODIMP GetD3DFullscreen(bool* const pfEnabled);

		// IPlaybackNotify
		[[nodiscard]] STDMETHODIMP Stop();

		// IMediaSideData
		[[nodiscard]] STDMETHODIMP SetSideData(const GUID guidType, const BYTE * const pData, const std::size_t size);
		[[nodiscard]] STDMETHODIMP GetSideData(const GUID guidType, const BYTE ** const pData, std::size_t * const pSize);

	protected:
		void OnResetDevice();

	private:
		// dxva.dll
		using PTR_DXVA2CreateDirect3DDeviceManager9 = HRESULT (__stdcall *)(UINT* pResetToken, IDirect3DDeviceManager9** ppDeviceManager);
		// evr.dll
		using PTR_MFCreateVideoSampleFromSurface = HRESULT (__stdcall *)(IUnknown* pUnkSurface, IMFSample** ppSample);
		using PTR_MFCreateVideoMediaType = HRESULT (__stdcall *)(const MFVIDEOFORMAT* pVideoFormat, IMFVideoMediaType** ppIVideoMediaType);
		// avrt.dll
		using PTR_AvSetMmThreadCharacteristicsW = HANDLE (__stdcall *)(LPCWSTR TaskName, LPDWORD TaskIndex);
		using PTR_AvSetMmThreadPriority = BOOL (__stdcall *)(HANDLE AvrtHandle, AVRT_PRIORITY Priority);
		using PTR_AvRevertMmThreadCharacteristics = BOOL (__stdcall *)(HANDLE AvrtHandle);

		enum RENDER_STATE {
			Stopped  = State_Stopped,
			Paused   = State_Paused,
			Started  = State_Running,
			Shutdown = State_Running + 1
		} ;

		CSyncRenderer* m_pOuterEVR{ nullptr };

		CComPtr<IMFClock> m_pClock;
		CComPtr<IDirect3DDeviceManager9> m_pD3DManager;
		CComPtr<IMFTransform> m_pMixer;
		CComPtr<IMediaEventSink> m_pSink;
		CComPtr<IMFVideoMediaType> m_pMediaType;
		MFVideoAspectRatioMode m_dwVideoAspectRatioMode{ MFVideoARMode_PreservePicture };
		MFVideoRenderPrefs m_dwVideoRenderPrefs{ static_cast<MFVideoRenderPrefs>(0) };
		COLORREF m_BorderColor{ static_cast<COLORREF>(RGB(0, 0, 0)) };

		HANDLE m_hEvtQuit{ nullptr }; // Stop rendering thread event
		bool   m_bEvtQuit{ false };
		HANDLE m_hEvtFlush{ nullptr }; // Discard all buffers
		bool   m_bEvtFlush{ false };
		HANDLE m_hEvtSkip{ nullptr }; // Skip frame
		bool   m_bEvtSkip{ false };

		bool m_bUseInternalTimer{ false };
		int m_LastSetOutputRange{ -1 };
		std::atomic_bool m_bPendingRenegotiate{ false };
		bool m_bPendingMediaFinished{ false };
		bool m_bPrerolled{ false }; // true if first sample has been displayed.

		HANDLE m_hRenderThread{ nullptr };
		HANDLE m_hMixerThread{ nullptr };
		RENDER_STATE m_nRenderState{ Shutdown };
		bool m_bStepping{ false };

		CCritSec m_SampleQueueLock;
		CCritSec m_ImageProcessingLock;

		std::list<CComQIPtr<IMFSample, &IID_IMFSample>> m_FreeSamples;
		std::list<CComQIPtr<IMFSample, &IID_IMFSample>> m_ScheduledSamples;
		UINT m_nResetToken{ 0U };
		int  m_nStepCount{ 0 };

		[[nodiscard]] bool GetSampleFromMixer();
		void MixerThread();
		static DWORD WINAPI MixerThreadStatic(const LPVOID lpParam);
		void RenderThread();
		static DWORD WINAPI RenderThreadStatic(const LPVOID lpParam);

		void StartWorkerThreads();
		void StopWorkerThreads();
		[[nodiscard]] HRESULT CheckShutdown() const;
		void CompleteFrameStep(const bool bCancel);

		void RemoveAllSamples();
		[[nodiscard]] STDMETHODIMP AdviseSyncClock(ISyncClock* const sC);
		[[nodiscard]] HRESULT BeginStreaming();
		[[nodiscard]] HRESULT GetFreeSample(IMFSample** const ppSample);
		[[nodiscard]] HRESULT GetScheduledSample(IMFSample** const ppSample, int &_Count);
		void MoveToFreeList(IMFSample* const pSample, const bool bTail);
		void MoveToScheduledList(IMFSample* const pSample, const bool _bSorted);
		void FlushSamples();
		void FlushSamplesInternal();

		[[nodiscard]] int GetOutputMediaTypeMerit(IMFMediaType* const pMediaType) const;
		[[nodiscard]] HRESULT RenegotiateMediaType();
		[[nodiscard]] HRESULT IsMediaTypeSupported(IMFMediaType* const pMixerType) const;
		[[nodiscard]] HRESULT CreateProposedOutputType(IMFMediaType* const pMixerType, IMFMediaType** const pType);
		[[nodiscard]] HRESULT SetMediaType(IMFMediaType* const pType);

		// Functions pointers for Vista/.NET3 specific library
		PTR_DXVA2CreateDirect3DDeviceManager9 pfDXVA2CreateDirect3DDeviceManager9{ nullptr };
		PTR_MFCreateVideoSampleFromSurface pfMFCreateVideoSampleFromSurface{ nullptr };
		PTR_MFCreateVideoMediaType pfMFCreateVideoMediaType{ nullptr };

		PTR_AvSetMmThreadCharacteristicsW pfAvSetMmThreadCharacteristicsW{ nullptr };
		PTR_AvSetMmThreadPriority pfAvSetMmThreadPriority{ nullptr };
		PTR_AvRevertMmThreadCharacteristics pfAvRevertMmThreadCharacteristics{ nullptr };
	};

	// Sync renderer

	class CSyncRenderer:
		public CUnknown,
		public IBaseFilter
	{
		CComPtr<IUnknown> m_pEVR;
		IBaseFilter* m_pEVRBase;
		CSyncAP *m_pAllocatorPresenter;

	public:
		CSyncRenderer(const LPCWSTR pName, const LPUNKNOWN pUnk, HRESULT& hr, CSyncAP * const pAllocatorPresenter);
		~CSyncRenderer();

		DECLARE_IUNKNOWN;
		[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppvObject);

		// IBaseFilter
		[[nodiscard]] STDMETHODIMP EnumPins(__out IEnumPins ** const ppEnum);
		[[nodiscard]] STDMETHODIMP FindPin(const LPCWSTR Id, __out  IPin ** const ppPin);
		[[nodiscard]] STDMETHODIMP QueryFilterInfo(__out  FILTER_INFO * const pInfo);
		[[nodiscard]] STDMETHODIMP JoinFilterGraph(__in_opt  IFilterGraph * const pGraph, const __in_opt LPCWSTR pName);
		[[nodiscard]] STDMETHODIMP QueryVendorInfo(__out  LPWSTR * const pVendorInfo);
		[[nodiscard]] STDMETHODIMP Stop();
		[[nodiscard]] STDMETHODIMP Pause();
		[[nodiscard]] STDMETHODIMP Run(const REFERENCE_TIME tStart);
		[[nodiscard]] STDMETHODIMP GetState(const DWORD dwMilliSecsTimeout, __out  FILTER_STATE * const State);
		[[nodiscard]] STDMETHODIMP SetSyncSource(__in_opt IReferenceClock * const pClock);
		[[nodiscard]] STDMETHODIMP GetSyncSource(__deref_out_opt IReferenceClock ** const pClock);
		[[nodiscard]] STDMETHODIMP GetClassID(__RPC__out CLSID * const pClassID);
	};

	// CGenlock

	class CGenlock
	{
		class MovingAverage
		{
		private:
			std::vector<double> fifo;
			unsigned oldestSample{ 0U };
			double   sum{ 0 };

		public:
			explicit MovingAverage(const int size)
			{
				int fifoSize{ size };
				fifoSize = std::clamp(fifoSize, 1, MAX_FIFO_SIZE);
				fifo.resize(fifoSize);
			}

			[[nodiscard]] double Average(const double sample) {
				sum = sum + sample - fifo[oldestSample];
				fifo[oldestSample] = sample;
				++oldestSample;
				if (oldestSample == fifo.size()) {
					oldestSample = 0;
				}
				return sum / fifo.size();
			}
		};

	public:
		CGenlock(const double target, const double limit, const double clockD, const UINT mon);
		~CGenlock();

		[[nodiscard]] HRESULT ResetClock(); // Reset reference clock speed to nominal
		[[nodiscard]] HRESULT SetTargetSyncOffset(const double targetD);
		[[nodiscard]] HRESULT GetTargetSyncOffset(double * const targetD) const;
		[[nodiscard]] HRESULT SetControlLimit(const double cL);
		[[nodiscard]] HRESULT GetControlLimit(double * const cL) const;
		[[nodiscard]] HRESULT SetDisplayResolution(const UINT columns, const UINT lines);
		[[nodiscard]] HRESULT AdviseSyncClock(ISyncClock* const sC);
		[[nodiscard]] HRESULT SetMonitor(const UINT mon); // Set the number of the monitor to synchronize
		[[nodiscard]] HRESULT ResetStats(); // Reset timing statistics

		[[nodiscard]] HRESULT ControlClock(const double syncOffset, const double frameCycle); // Adjust the frequency of the clock if needed
		[[nodiscard]] HRESULT UpdateStats(const double syncOffset, const double frameCycle); // Don't adjust anything, just update the syncOffset stats

	public:
		int    adjDelta{ 0 }; // -1 for display slower in relation to video, 0 for keep, 1 for faster
		UINT   clockAdjustmentsMade{ 0U }; // The number of adjustments made to clock frequency
		double minSyncOffset{ 0.0 };
		double maxSyncOffset{ 0.0 };
		double syncOffsetAvg{ 0.0 }; // Average of the above
		double minFrameCycle{ 0.0 };
		double maxFrameCycle{ 0.0 };
		double frameCycleAvg{ 0.0 };

	private:
		BOOL liveSource{ static_cast<BOOL>(FALSE) }; // TRUE if live source -> display sync is the only option
		double cycleDelta; // Adjustment factor for cycle time as fraction of nominal value

		UINT visibleLines{ 0U }, visibleColumns{ 0U }; // The nominal resolution
		MovingAverage syncOffsetFifo{ 64 };
		MovingAverage frameCycleFifo{ 4 };

		double controlLimit; // How much the sync offset is allowed to drift from target sync offset
		UINT monitor; // The monitor to be controlled. 0-based.
		CComPtr<ISyncClock> syncClock; // Interface to an adjustable reference clock

		double lowSyncOffset; // The closest we want to let the scheduled render time to get to the next vsync. In % of the frame time
		double targetSyncOffset; // Where we want the scheduled render time to be in relation to the next vsync
		double highSyncOffset; // The furthers we want to let the scheduled render time to get to the next vsync
		CCritSec csGenlockLock;
	};
}
