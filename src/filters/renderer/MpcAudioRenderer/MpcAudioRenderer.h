/*
 * (C) 2009-2026 see Authors.txt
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

#include <cstdint>
#include <cstddef>


#include <ExtLib/BaseClasses/streams.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <FunctionDiscoveryKeys_devpkey.h>
#include "MpcAudioRendererSettingsWnd.h"
#include "AudioTools/Mixer.h"
#include "AudioTools/Filter.h"
#include "AudioTools/DitherInt16.h"
#include "AudioSyncClock.h"
#include "DSUtil/Packet.h"
#include <ExtLib/libbs2b/bs2bclass.h>

#include <optional>

#define MpcAudioRendererName L"MPC Audio Renderer"

// if you get a compilation error on AUDCLNT_E_BUFFER_SIZE_NOT_ALIGNED,
// uncomment the #define below
// #define AUDCLNT_E_BUFFER_SIZE_NOT_ALIGNED	AUDCLNT_ERR(0x019)

class __declspec(uuid("601D2A2B-9CDE-40bd-8650-0485E3522727"))
	CMpcAudioRenderer final
	: public CBaseRenderer
	, public IBasicAudio
	, public IMediaSeeking
	, public IMMNotificationClient
	, public IAMStreamSelect
	, public ISpecifyPropertyPages2
	, public IMpcAudioRendererFilter
{
	CCritSec          m_csResampler;
	CCritSec          m_csRender;
	CCritSec          m_csProps;
	CCritSec          m_csCheck;
	CCritSec          m_csAudioClock;

	CMixer            m_Resampler;

	CPacketQueue      m_WasapiQueue;
	std::unique_ptr<CPacket> m_CurrentPacket;
	UINT32            m_nSampleOffset;

	REFERENCE_TIME    m_rtStartTime;
	REFERENCE_TIME    m_rtNextRenderedSampleTime;
	REFERENCE_TIME    m_rtLastReceivedSampleTimeEnd;
	REFERENCE_TIME    m_rtLastQueuedSampleTimeEnd;
	REFERENCE_TIME    m_rtEstimateSlavingJitter;
	REFERENCE_TIME    m_rtCurrentRenderedTime;

	BOOL              m_bUseDefaultDevice;

	CString           m_strCurrentDeviceId;
	CString           m_strCurrentDeviceName;

	bs2b_base         m_bs2b;
	bool              m_bs2b_active;

	BOOL              m_bDVDPlayback;

public:
	CMpcAudioRenderer(const LPUNKNOWN punk, HRESULT * const phr);
	~CMpcAudioRenderer();

	[[nodiscard]] HRESULT CheckInputType(const CMediaType* const mtIn);

	[[nodiscard]] HRESULT Receive(IMediaSample* const pSample)override;
	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt)override;
	[[nodiscard]] HRESULT SetMediaType(const CMediaType* const pmt)override;
	[[nodiscard]] HRESULT CompleteConnect(IPin* const pReceivePin)override;
	[[nodiscard]] HRESULT DoRenderSample([[maybe_unused]] IMediaSample * const pMediaSample)override   { return E_NOTIMPL; }

	[[nodiscard]] HRESULT EndFlush()override;

	void NewSegment();
	void Flush();

	[[nodiscard]] std::size_t WasapiQueueSize();
	void WaitFinish();

	bool m_bReleased{ false };
	HANDLE m_hReleaseTimerHandle{ nullptr };

	void StartReleaseTimer();
	void EndReleaseTimer();
	void ReleaseDevice();

	DECLARE_IUNKNOWN

	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv)override;

	// === IMediaFilter
	[[nodiscard]] STDMETHODIMP Run(const REFERENCE_TIME rtStart)override;
	[[nodiscard]] STDMETHODIMP Stop()override;
	[[nodiscard]] STDMETHODIMP Pause()override;

	// === IDispatch (pour IBasicAudio)
	[[nodiscard]] STDMETHODIMP GetTypeInfoCount([[maybe_unused]] UINT * const pctinfo)override   { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP GetTypeInfo([[maybe_unused]] const UINT itinfo, [[maybe_unused]] const LCID lcid, [[maybe_unused]] ITypeInfo ** const pptinfo)override   { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP GetIDsOfNames([[maybe_unused]] REFIID riid, [[maybe_unused]] OLECHAR** const rgszNames, [[maybe_unused]] const UINT cNames, [[maybe_unused]] const LCID lcid, [[maybe_unused]] DISPID* const rgdispid)override   { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP Invoke([[maybe_unused]] const DISPID dispidMember, [[maybe_unused]] REFIID riid, [[maybe_unused]] const LCID lcid, [[maybe_unused]] const WORD wFlags, [[maybe_unused]] DISPPARAMS* const pdispparams, [[maybe_unused]] VARIANT* const pvarResult, [[maybe_unused]] EXCEPINFO* const pexcepinfo, [[maybe_unused]] UINT* const puArgErr)override   { return E_NOTIMPL; };

	// === IBasicAudio
	[[nodiscard]] STDMETHODIMP put_Volume(const long lVolume)override;
	[[nodiscard]] STDMETHODIMP get_Volume(long * const plVolume)override;
	[[nodiscard]] STDMETHODIMP put_Balance(const long lBalance)override;
	[[nodiscard]] STDMETHODIMP get_Balance(long * const plBalance)override;

	// === IMediaSeeking
	[[nodiscard]] STDMETHODIMP GetCapabilities(DWORD* const pCapabilities)override;
	[[nodiscard]] STDMETHODIMP CheckCapabilities(DWORD* const pCapabilities)override;
	[[nodiscard]] STDMETHODIMP IsFormatSupported(const GUID* const pFormat)override;
	[[nodiscard]] STDMETHODIMP QueryPreferredFormat(GUID* const pFormat)override;
	[[nodiscard]] STDMETHODIMP GetTimeFormat(GUID* const pFormat)override;
	[[nodiscard]] STDMETHODIMP IsUsingTimeFormat(const GUID* const pFormat)override;
	[[nodiscard]] STDMETHODIMP SetTimeFormat(const GUID* const pFormat)override;
	[[nodiscard]] STDMETHODIMP GetDuration(LONGLONG* const pDuration)override;
	[[nodiscard]] STDMETHODIMP GetStopPosition(LONGLONG* const pStop)override;
	[[nodiscard]] STDMETHODIMP GetCurrentPosition(LONGLONG* const pCurrent)override;
	[[nodiscard]] STDMETHODIMP ConvertTimeFormat(LONGLONG* const pTarget, const GUID* const pTargetFormat, const LONGLONG Source, const GUID* const pSourceFormat)override;
	[[nodiscard]] STDMETHODIMP SetPositions(LONGLONG* const pCurrent, const DWORD dwCurrentFlags, LONGLONG* const pStop, const DWORD dwStopFlags)override;
	[[nodiscard]] STDMETHODIMP GetPositions(LONGLONG* const pCurrent, LONGLONG* const pStop)override;
	[[nodiscard]] STDMETHODIMP GetAvailable(LONGLONG* const pEarliest, LONGLONG* const pLatest)override;
	[[nodiscard]] STDMETHODIMP SetRate(const double dRate)override;
	[[nodiscard]] STDMETHODIMP GetRate(double* const pdRate)override;
	[[nodiscard]] STDMETHODIMP GetPreroll(LONGLONG* const pllPreroll)override;

	// === IMMNotificationClient
	[[nodiscard]] STDMETHODIMP OnDeviceStateChanged(const __in LPCWSTR pwstrDeviceId, const __in DWORD dwNewState)override;
	[[nodiscard]] STDMETHODIMP OnDeviceAdded([[maybe_unused]] const __in LPCWSTR pwstrDeviceId)override   { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP OnDeviceRemoved([[maybe_unused]] const __in LPCWSTR pwstrDeviceId)override   { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP OnDefaultDeviceChanged(const __in EDataFlow flow, const __in ERole role, const __in LPCWSTR pwstrDefaultDeviceId)override;
	[[nodiscard]] STDMETHODIMP OnPropertyValueChanged([[maybe_unused]] const __in LPCWSTR pwstrDeviceId, [[maybe_unused]] const PROPERTYKEY key)override   { return E_NOTIMPL; }

	// === IAMStreamSelect
	[[nodiscard]] STDMETHODIMP Count(DWORD* const pcStreams);
	[[nodiscard]] STDMETHODIMP Info(const long lIndex, AM_MEDIA_TYPE** const ppmt, DWORD* const pdwFlags, LCID* const plcid, DWORD* const pdwGroup, WCHAR** const ppszName, IUnknown** const ppObject, IUnknown** const ppUnk);
	[[nodiscard]] STDMETHODIMP Enable(const long lIndex, const DWORD dwFlags);

	// === ISpecifyPropertyPages2
	[[nodiscard]] STDMETHODIMP GetPages(CAUUID* const pPages)override;
	[[nodiscard]] STDMETHODIMP CreatePage(const GUID& guid, IPropertyPage** const ppPage)override;

	// === IMpcAudioRendererFilter
	[[nodiscard]] STDMETHODIMP SaveSettings()override;
	[[nodiscard]] STDMETHODIMP SetWasapiMode(const INT nValue)override;
	STDMETHODIMP_(INT)            GetWasapiMode() override;
	[[nodiscard]] STDMETHODIMP SetWasapiMethod(const INT nValue)override;
	STDMETHODIMP_(INT)            GetWasapiMethod() override;
	[[nodiscard]] STDMETHODIMP SetDevicePeriod(const INT nValue)override;
	STDMETHODIMP_(INT)            GetDevicePeriod() override;
	[[nodiscard]] STDMETHODIMP SetDeviceId(const CString& deviceId, const CString& deviceName)override;
	[[nodiscard]] STDMETHODIMP GetDeviceId(CString& deviceId, CString& deviceName)override;
	STDMETHODIMP_(UINT)           GetMode() override;
	[[nodiscard]] STDMETHODIMP GetStatus(WAVEFORMATEX** const ppWfxIn, WAVEFORMATEX** const ppWfxOut)override;
	[[nodiscard]] STDMETHODIMP SetBitExactOutput(const BOOL bValue)override;
	STDMETHODIMP_(BOOL)           GetBitExactOutput() override;
	[[nodiscard]] STDMETHODIMP SetSystemLayoutChannels(const BOOL bValue)override;
	STDMETHODIMP_(BOOL)           GetSystemLayoutChannels() override;
	[[nodiscard]] STDMETHODIMP SetAltCheckFormat(const BOOL bValue)override;
	STDMETHODIMP_(BOOL)           GetAltCheckFormat() override;
	[[nodiscard]] STDMETHODIMP SetReleaseDeviceIdle(const BOOL bValue)override;
	STDMETHODIMP_(BOOL)           GetReleaseDeviceIdle() override;
	STDMETHODIMP_(BITSTREAM_MODE) GetBitstreamMode() override;
	STDMETHODIMP_(CString)        GetCurrentDeviceName() override;
	STDMETHODIMP_(CString)        GetCurrentDeviceId() override;
	[[nodiscard]] STDMETHODIMP SetCrossFeed(const BOOL bValue)override;
	STDMETHODIMP_(BOOL)           GetCrossFeed() override;
	[[nodiscard]] STDMETHODIMP SetDummyChannels(const BOOL bValue)override;
	STDMETHODIMP_(BOOL)           GetDummyChannels() override;
	[[nodiscard]] STDMETHODIMP SetPauseKeepActive(const BOOL bValue)override;
	STDMETHODIMP_(BOOL)           GetPauseKeepActive() override;
	STDMETHODIMP_(float)          GetLowLatencyMS() override;

	// CMpcAudioRenderer
private:
	WAVEFORMATEX*    m_pWaveFormatExInput;
	WAVEFORMATEX*    m_pWaveFormatExOutput;
	CAudioSyncClock* m_pSyncClock;

	double m_dRate;
	long   m_lVolume;
	long   m_lBalance;
	double m_dVolumeFactor;
	double m_dBalanceFactor;
	DWORD  m_dwBalanceMask;
	bool   m_bUpdateBalanceMask; // TODO: remove it

	void SetBalanceMask(const DWORD output_layout);
	void ApplyVolumeBalance(BYTE* const pData, const UINT32 size);

	REFERENCE_TIME m_rtNextFilteredSampleTime{ INVALID_TIME };
	REFERENCE_TIME m_rtFilteredSampleTimeOffset{ 0 };
	CAudioFilter m_AudioFilter;
	[[nodiscard]] HRESULT SetupAudioFilter();
	void FlushAudioFilter();

	CDitherInt16 m_DitherInt16;

	// CMpcAudioRenderer WASAPI methods
	[[nodiscard]] HRESULT GetAudioDevice(const BOOL bForceUseDefaultDevice);
	[[nodiscard]] HRESULT InitAudioClient();
	[[nodiscard]] HRESULT CreateAudioClient(const BOOL bForceUseDefaultDevice = FALSE);
	[[nodiscard]] HRESULT CheckAudioClient(const WAVEFORMATEX * const pWaveFormatEx);
	[[nodiscard]] HRESULT CreateRenderClient(WAVEFORMATEX * const pWaveFormatEx, const BOOL bCheckFormat = TRUE);

	[[nodiscard]] HRESULT Transform(IMediaSample* const pMediaSample);
	HRESULT PushToQueue(std::unique_ptr<CPacket>& p);

	[[nodiscard]] bool IsFormatChanged(const WAVEFORMATEX * const pWaveFormatEx, const WAVEFORMATEX * const pNewWaveFormatEx) const;
	[[nodiscard]] bool CopyWaveFormat(const WAVEFORMATEX * const pSrcWaveFormatEx, WAVEFORMATEX ** const ppDestWaveFormatEx);

	[[nodiscard]] bool IsBitstream(const WAVEFORMATEX * const pWaveFormatEx) const;
	[[nodiscard]] bool CreateSupportedFormatList();
	[[nodiscard]] HRESULT SelectFormat(const WAVEFORMATEX* const pwfx, WAVEFORMATEXTENSIBLE& wfex);
	void CreateFormat(WAVEFORMATEXTENSIBLE& wfex,
						 const WORD wBitsPerSample, const WORD nChannels, const DWORD dwChannelMask, const DWORD nSamplesPerSec, const WORD wValidBitsPerSample = 0U) const;

	[[nodiscard]] HRESULT StartAudioClient();

	void SetReinitializeAudioDevice(const BOOL bFullInitialization = FALSE);
	[[nodiscard]] HRESULT ReinitializeAudioDevice(const BOOL bFullInitialization = FALSE);

	[[nodiscard]] HRESULT RenderWasapiBuffer();
	void CheckBufferStatus();
	void WasapiFlush();
	void FillPauseWhiteNoise(BYTE* const pData, const UINT32 nBytes);

	// WASAPI variables
	HMODULE            m_hAvrtLib;
	DEVICE_MODE        m_DeviceMode;
	DEVICE_MODE        m_DeviceModeCurrent;
	WASAPI_METHOD      m_WasapiMethod;
	CString            m_DeviceId;
	CString            m_DeviceName;
	IMMDevice          *m_pMMDevice;
	IAudioClient       *m_pAudioClient;
	IAudioRenderClient *m_pRenderClient;
	IAudioClock        *m_pAudioClock;
	int                m_BufferDuration; // 0 - default, 1 - reserved, 50 ms, 100 ms
	REFERENCE_TIME     m_hnsBufferDuration;
	UINT32             m_nFramesInBuffer;
	std::size_t             m_nMaxWasapiQueueSize;
	bool               m_bIsAudioClientStarted;
	BOOL               m_bIsBitstream;
	BITSTREAM_MODE     m_BitstreamMode;
	BOOL               m_bUseBitExactOutput;
	BOOL               m_bUseSystemLayoutChannels;
	BOOL               m_bAltCheckFormat;
	BOOL               m_bReleaseDeviceIdle;
	BOOL               m_bUseCrossFeed;
	BOOL               m_bDummyChannels;
	BOOL               m_bPauseKeepActive;
	std::uint32_t           m_nWhiteNoiseSeed;
	FILTER_STATE       m_filterState;
	float              m_fLowLatencyMS;

	CComPtr<IMMDeviceEnumerator> m_pMMDeviceEnumerator;

	using PTR_AvSetMmThreadCharacteristicsW = HANDLE (__stdcall *)(LPCWSTR TaskName, LPDWORD TaskIndex);
	using PTR_AvRevertMmThreadCharacteristics = BOOL (__stdcall *)(HANDLE AvrtHandle);
	PTR_AvSetMmThreadCharacteristicsW	pfAvSetMmThreadCharacteristicsW;
	PTR_AvRevertMmThreadCharacteristics	pfAvRevertMmThreadCharacteristics;

	// Rendering thread
	static DWORD WINAPI RenderThreadEntryPoint(const LPVOID lpParameter);
	[[nodiscard]] DWORD RenderThread();
	DWORD               m_nThreadId;
	BOOL                m_bThreadPaused;
	[[nodiscard]] HRESULT StopRendererThread();
	[[nodiscard]] HRESULT StartRendererThread();
	[[nodiscard]] HRESULT PauseRendererThread();

	HANDLE              m_hRenderThread;
	HANDLE              m_hDataEvent;
	HANDLE              m_hPauseEvent;
	HANDLE              m_hResumeEvent;
	HANDLE              m_hWaitPauseEvent;
	HANDLE              m_hWaitResumeEvent;
	HANDLE              m_hStopRenderThreadEvent;

	HANDLE              m_hRendererNeedMoreData;

	CAMEvent            m_FlushEvent;
	BOOL                m_bFlushing;

	BOOL                m_bNeedReinitialize;
	BOOL                m_bNeedReinitializeFull;

	std::vector<WORD>   m_wBitsPerSampleList;
	std::vector<WORD>   m_nChannelsList;
	std::vector<DWORD>  m_dwChannelMaskList;

	std::optional<bool> m_bReal32bitSupport;

	struct AudioParams {
		WORD  wBitsPerSample;
		DWORD nSamplesPerSec;

		AudioParams(const WORD v1, const DWORD v2) {
			wBitsPerSample = v1;
			nSamplesPerSec = v2;
		}

		bool operator == (const struct AudioParams& ap) const {
			return ((this->wBitsPerSample == ap.wBitsPerSample)
					&& (this->nSamplesPerSec == ap.nSamplesPerSec));
		}
	};
	std::vector<AudioParams> m_AudioParamsList;

	struct AudioFormats {
		SampleFormat sf{ SAMPLE_FMT_NONE };
		DWORD layout{ 0U };
		int channels{ 0 };
		int samplerate{ 0 };
	};
	AudioFormats m_input_params, m_output_params;
	CSimpleBuffer<BYTE> m_TempBuffer;

	void WasapiQueueAdd(std::unique_ptr<CPacket>& p);

	[[nodiscard]] bool IsExclusiveMode() const   {
		return (m_DeviceModeCurrent == MODE_WASAPI_EXCLUSIVE) || m_bIsBitstream;
	}

	[[nodiscard]] bool IsExclusive(const WAVEFORMATEX* const pWaveFormatEx) const   {
		return (m_DeviceModeCurrent == MODE_WASAPI_EXCLUSIVE) || IsBitstream(pWaveFormatEx);
	}
};

class CMpcAudioRendererInputPin final
	: public CRendererInputPin
{
	CMpcAudioRenderer* m_pRenderer{ nullptr };
	CCritSec m_csReceive;

public:
	CMpcAudioRendererInputPin(CBaseRenderer* const pRenderer, HRESULT* const phr);

	[[nodiscard]] STDMETHODIMP NewSegment(const REFERENCE_TIME startTime, const REFERENCE_TIME stopTime, const double rate)override;
	[[nodiscard]] STDMETHODIMP Receive(IMediaSample* const pSample)override;

	[[nodiscard]] STDMETHODIMP EndOfStream()override;
	[[nodiscard]] STDMETHODIMP BeginFlush()override;
	[[nodiscard]] STDMETHODIMP EndFlush()override;
};
