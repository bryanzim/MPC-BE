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

#include <array>
#include <cstddef>


#include "DX9AllocatorPresenter.h"
#include <mfapi.h> // API Media Foundation
#include <evr9.h>

namespace DSObjects
{
	// dxva.dll
	using PTR_DXVA2CreateDirect3DDeviceManager9 = HRESULT (__stdcall *)(UINT* pResetToken, IDirect3DDeviceManager9** ppDeviceManager);

	// evr.dll
	using PTR_MFCreateVideoSampleFromSurface = HRESULT (__stdcall *)(IUnknown* pUnkSurface, IMFSample** ppSample);
	using PTR_MFCreateVideoMediaType = HRESULT (__stdcall *)(const MFVIDEOFORMAT* pVideoFormat, IMFVideoMediaType** ppIVideoMediaType);

	// AVRT.dll
	using PTR_AvSetMmThreadCharacteristicsW = HANDLE (__stdcall *)(LPCWSTR TaskName, LPDWORD TaskIndex);
	using PTR_AvSetMmThreadPriority = BOOL (__stdcall *)(HANDLE AvrtHandle, AVRT_PRIORITY Priority);
	using PTR_AvRevertMmThreadCharacteristics = BOOL (__stdcall *)(HANDLE AvrtHandle);

	class COuterEVR;

	class CEVRAllocatorPresenter :
		public CDX9AllocatorPresenter,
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
		public IMediaSideData,
		public IPlaybackNotify
		//public IMFVideoPositionMapper, // Non mandatory EVR Presenter Interfaces (see later...)
	{
	private:
		HMODULE m_hEvrLib{ nullptr };
		HMODULE m_hAvrtLib{ nullptr };

		CCritSec							m_csExternalMixerLock;

		enum RENDER_STATE {
			Stopped		= State_Stopped,
			Paused		= State_Paused,
			Started		= State_Running,
			Shutdown	= State_Running + 1
		};
		RENDER_STATE					 m_nRenderState{ Shutdown };

		HANDLE							 m_hRenderThread{ nullptr };
		HANDLE							 m_hGetMixerThread{ nullptr };
		HANDLE							 m_hVSyncThread{ nullptr };

		HANDLE							 m_hEvtQuit{ nullptr }; // Stop rendering thread event
		bool							 m_bEvtQuit{ false };
		HANDLE							 m_hEvtFlush{ nullptr }; // Discard all buffers
		bool							 m_bEvtFlush{ false };
		HANDLE							 m_hEvtRenegotiate{ nullptr };

		COuterEVR* m_pOuterEVR{ nullptr };
		CComPtr<IMFClock>					m_pClock;
		CComPtr<IDirect3DDeviceManager9>	m_pD3DManager;
		CComPtr<IMFTransform>				m_pMixer;
		CComPtr<IMediaEventSink>			m_pSink;
		CComPtr<IMFVideoMediaType>			m_pMediaType;
		MFVideoAspectRatioMode			 m_dwVideoAspectRatioMode{ MFVideoARMode_PreservePicture };
		MFVideoRenderPrefs m_dwVideoRenderPrefs{ static_cast<MFVideoRenderPrefs>(0) };
		COLORREF m_BorderColor{ static_cast<COLORREF>(RGB(0, 0, 0)) };

		bool							 m_fUseInternalTimer{ false };
		int m_LastSetOutputRange{ -1 };
		bool							 m_bPendingMediaFinished{ false };

		CCritSec							m_SampleQueueLock;
		CCritSec							m_ImageProcessingLock;

		std::deque<CComPtr<IMFSample>>		m_FreeSamples;
		std::deque<CComPtr<IMFSample>>		m_ScheduledSamples;

		LONGLONG m_CurrentSampleTime{ static_cast<LONGLONG>(INVALID_TIME) };
		LONGLONG m_CurrentSampleDuration{ static_cast<LONGLONG>(INVALID_TIME) };

		bool							 m_bWaitingSample{ false };
		bool							 m_bLastSampleOffsetValid{ false };
		LONGLONG m_LastScheduledSampleTime{ -1 };
		double m_LastScheduledSampleTimeFP{ -1 };
		LONGLONG m_LastScheduledUncorrectedSampleTime{ -1 };
		LONGLONG						 m_MaxSampleDuration{ 0 };
		LONGLONG						 m_LastSampleOffset{ 0 };
		std::array<LONGLONG, 5U> m_VSyncOffsetHistory{};
		LONGLONG						 m_LastPredictedSync{ 0 };
		unsigned						 m_VSyncOffsetHistoryPos{ 0U };

		UINT							 m_nResetToken{ 0U };
		int								 m_nStepCount{ 0 };

		bool							 m_bSignaledStarvation{ false };
		LONGLONG						 m_StarvationClock{ 0 };

		// Stats variable for IQualProp
		UINT									m_pcFrames;
		UINT									m_nDroppedUpdate;
		UINT									m_pcFramesDrawn;	// Retrieves the number of frames drawn since streaming started
		UINT									m_piAvg;
		UINT									m_piDev;

		BOOL								 m_bStreamChanged{ static_cast<BOOL>(TRUE) };

		bool								 m_bChangeMT{ false };

		double		 m_ModeratedTime{ 0.0 };
		LONGLONG m_ModeratedTimeLast{ -1 };
		LONGLONG m_ModeratedClockLast{ -1 };
		LONGLONG	 m_ModeratedTimer{ 0 };
		MFCLOCK_STATE m_LastClockState{ MFCLOCK_STATE_INVALID };

	public:
		CEVRAllocatorPresenter(const HWND hWnd, const bool bFullscreen, HRESULT& hr, CString &_Error);
		~CEVRAllocatorPresenter(void);

		DECLARE_IUNKNOWN;
		[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

		// IAllocatorPresenter
		[[nodiscard]] STDMETHODIMP CreateRenderer(IUnknown** const ppRenderer)override;
		STDMETHODIMP_(CLSID) GetAPCLSID() override;
		STDMETHODIMP_(bool) ResizeDevice() override;
		STDMETHODIMP_(bool) ResetDevice() override;
		STDMETHODIMP_(bool) DisplayChange() override;
		STDMETHODIMP_(bool) IsRendering() override { return (m_nRenderState == Started); }

		// IMFClockStateSink
		[[nodiscard]] STDMETHODIMP OnClockStart(const /* [in] */ MFTIME hnsSystemTime, const /* [in] */ LONGLONG llClockStartOffset);
		[[nodiscard]] STDMETHODIMP OnClockStop(const /* [in] */ MFTIME hnsSystemTime);
		[[nodiscard]] STDMETHODIMP OnClockPause(const /* [in] */ MFTIME hnsSystemTime);
		[[nodiscard]] STDMETHODIMP OnClockRestart(const /* [in] */ MFTIME hnsSystemTime);
		STDMETHODIMP OnClockSetRate(/* [in] */ const MFTIME hnsSystemTime, /* [in] */ const float flRate);

		// IBaseFilter delegate
		[[nodiscard]] bool GetState( const DWORD dwMilliSecsTimeout, FILTER_STATE * const State, HRESULT &_ReturnValue);

		// IQualProp (EVR statistics window)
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
		[[nodiscard]] STDMETHODIMP InitServicePointers(/* [in] */ __in  IMFTopologyServiceLookup* const pLookup);
		[[nodiscard]] STDMETHODIMP ReleaseServicePointers();

		// IMFVideoDeviceID
		[[nodiscard]] STDMETHODIMP GetDeviceID(/* [out] */ __out  IID* const pDeviceID);

		// IMFGetService
		[[nodiscard]] STDMETHODIMP GetService(/* [in] */ __RPC__in REFGUID guidService,
								/* [in] */ __RPC__in REFIID riid,
								/* [iid_is][out] */ __RPC__deref_out_opt LPVOID * const ppvObject);

		// IMFAsyncCallback
		[[nodiscard]] STDMETHODIMP GetParameters(/* [out] */ __RPC__out DWORD * const pdwFlags, /* [out] */ __RPC__out DWORD * const pdwQueue);
		[[nodiscard]] STDMETHODIMP Invoke(/* [in] */ __RPC__in_opt IMFAsyncResult* const pAsyncResult);

		// IMFVideoDisplayControl
		[[nodiscard]] STDMETHODIMP GetNativeVideoSize(SIZE * const pszVideo, SIZE * const pszARVideo);
		[[nodiscard]] STDMETHODIMP GetIdealVideoSize(SIZE * const pszMin, SIZE * const pszMax);
		[[nodiscard]] STDMETHODIMP SetVideoPosition(const MFVideoNormalizedRect * const pnrcSource, const LPRECT prcDest);
		[[nodiscard]] STDMETHODIMP GetVideoPosition(MFVideoNormalizedRect * const pnrcSource, const LPRECT prcDest);
		[[nodiscard]] STDMETHODIMP SetAspectRatioMode(const DWORD dwAspectRatioMode);
		[[nodiscard]] STDMETHODIMP GetAspectRatioMode(DWORD * const pdwAspectRatioMode);
		[[nodiscard]] STDMETHODIMP SetVideoWindow(const HWND hwndVideo);
		[[nodiscard]] STDMETHODIMP GetVideoWindow(HWND * const phwndVideo);
		[[nodiscard]] STDMETHODIMP RepaintVideo( void);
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

		// IMediaSideData
		[[nodiscard]] STDMETHODIMP SetSideData(const GUID guidType, const BYTE * const pData, const std::size_t size);
		[[nodiscard]] STDMETHODIMP GetSideData(const GUID guidType, const BYTE ** const pData, std::size_t * const pSize);

		// IPlaybackNotify
		[[nodiscard]] STDMETHODIMP Stop();

	private:
		[[nodiscard]] STDMETHODIMP InitializeDevice(IMFMediaType* const pMediaType);
		void OnResetDevice();

		virtual void OnVBlankFinished(const bool fAll, const LONGLONG PerformanceCounter);
		[[nodiscard]] LONGLONG GetClockTime(const LONGLONG PerformanceCounter);

		void GetMixerThread();
		static DWORD WINAPI	GetMixerThreadStatic(const LPVOID lpParam);

		[[nodiscard]] bool GetImageFromMixer();
		void RenderThread();
		static DWORD WINAPI	PresentThread(const LPVOID lpParam);
		void ResetQualProps();
		void StartWorkerThreads();
		void StopWorkerThreads();
		[[nodiscard]] HRESULT CheckShutdown() const;
		void CompleteFrameStep(const bool bCancel);
		void CheckWaitingSampleFromMixer();
		static DWORD WINAPI	VSyncThreadStatic(const LPVOID lpParam);
		void VSyncThread();

		void RemoveAllSamples();
		[[nodiscard]] HRESULT GetFreeSample(IMFSample** const ppSample);
		[[nodiscard]] HRESULT GetScheduledSample(IMFSample** const ppSample, int &_Count);
		void MoveToFreeList(IMFSample* const pSample, const bool bBack);
		void MoveToScheduledList(IMFSample* const pSample, const bool bSorted);
		void FlushSamples();
		void FlushSamplesInternal();

		// === Media type negotiation functions
		[[nodiscard]] HRESULT RenegotiateMediaType();
		[[nodiscard]] HRESULT IsMediaTypeSupported(IMFMediaType* const pMixerType) const;
		[[nodiscard]] HRESULT CreateProposedOutputType(IMFMediaType* const pMixerType, IMFMediaType* const pMixerInputType, IMFMediaType** const pType);
		[[nodiscard]] HRESULT SetMediaType(IMFMediaType* const pType);
		[[nodiscard]] HRESULT GetMediaTypeD3DFormat(IMFMediaType* const pType, D3DFORMAT& d3dformat) const;
		[[nodiscard]] HRESULT GetMixerMediaTypeMerit(IMFMediaType* const pType, int& merit) const;
		[[nodiscard]] LPCWSTR GetMediaTypeFormatDesc(IMFMediaType* const pMediaType) const;

		// === Functions pointers
		PTR_DXVA2CreateDirect3DDeviceManager9 pfDXVA2CreateDirect3DDeviceManager9{ nullptr };
		PTR_MFCreateVideoSampleFromSurface    pfMFCreateVideoSampleFromSurface{ nullptr };
		PTR_MFCreateVideoMediaType            pfMFCreateVideoMediaType{ nullptr };

		PTR_AvSetMmThreadCharacteristicsW     pfAvSetMmThreadCharacteristicsW{ nullptr };
		PTR_AvSetMmThreadPriority             pfAvSetMmThreadPriority{ nullptr };
		PTR_AvRevertMmThreadCharacteristics   pfAvRevertMmThreadCharacteristics{ nullptr };
	};
}
