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


#include <stdint.h>
#include "filters/filters/FilterInterfacesImpl.h"
#include "AudioTools/SampleFormat.h"
#include "../DeCSSFilter/DeCSSFilter.h"
#include "IMpaDecFilter.h"
#include "MpaDecFilterSettingsWnd.h"
#include "AudioTools/Mixer.h"
#include "PaddedBuffer.h"
#include "FFAudioDecoder.h"
#include "AC3Encoder.h"
#include "FloatingAverage.h"

#include "PackerMAT.h"

#define MPCAudioDecName L"MPC Audio Decoder"

struct ps2_state_t {
	bool sync;
	std::array<int, 2U> a{};
	std::array<int, 2U> b{};
	explicit ps2_state_t() {
		reset();
	}
	void reset() {
		sync = false;
		a[0] = a[1] = b[0] = b[1] = 0;
	}
};

class __declspec(uuid("3D446B6F-71DE-4437-BE15-8CE47174340F"))
	CMpaDecFilter
	: public CTransformFilter
	, public IMpaDecFilter
	, public CExFilterConfigImpl
	, public ISpecifyPropertyPages2
{
	GUID            m_Subtype{ GUID_NULL };
	AVCodecID       m_CodecId;
	SampleFormat    m_InternalSampleFormat{ SAMPLE_FMT_NONE };

	// settings
	CCritSec        m_csProps;
#ifdef REGISTER_FILTER
	std::array<bool, sfcount> m_bSampleFmt{};
#endif
	bool            m_bAVSync{ true };
	bool            m_bDRC{ false };

	std::array<bool, etcount> m_bSPDIF{};

	CPaddedBuffer   m_buff;
	CPaddedBuffer   m_buffRA;

	REFERENCE_TIME  m_rtStart{ 0 };
	double          m_dStartOffset{ 0.0 };

	BOOL            m_bDiscontinuity{ static_cast<BOOL>(FALSE) };
	BOOL            m_bResync{ static_cast<BOOL>(FALSE) };
	BOOL            m_bResyncTimestamp{ static_cast<BOOL>(FALSE) };

	ps2_state_t     m_ps2_state;

	struct hdmi_bitstream_t {
		explicit hdmi_bitstream_t() = default;
		std::vector<BYTE> buf;
		int  size;
		int  count;

		// E-AC3 Bitstreaming
		struct {
			bool sync;

			int count;
			int repeat;
			int samples;
			int samplerate;

			[[nodiscard]] bool Ready() const   {
				return (repeat > 0) && (repeat == count);
			}
		} EAC3State;

		// TrueHD/MLP Bitstreaming
		struct {
			bool sync;
			CPackerMAT packerMAT;
		} TrueHDMATState;

		void Clear() {
			size = 0;
			count = 0;
			EAC3State = std::remove_reference_t<decltype(EAC3State)>{};

			TrueHDMATState.sync = false;
			TrueHDMATState.packerMAT.Clear();
		}
	} m_hdmi_bitstream{};

	CFFAudioDecoder   m_FFAudioDec;
	std::vector<BYTE> m_FFAudioDecodedBuffer;

	BOOL            m_bNeedBitstreamCheck{ static_cast<BOOL>(TRUE) };
	BOOL            m_bHasVideo{ static_cast<BOOL>(FALSE) };

	double          m_dRate{ 1.0 };

	BOOL            m_bFlushing{ static_cast<BOOL>(FALSE) };
	BOOL            m_bNeedSyncPoint{ static_cast<BOOL>(FALSE) };

	BYTE            m_DTSHDProfile{ 0U };

	bool            m_bAtmos{ false };

	REFERENCE_TIME  m_rtStartInput;
	REFERENCE_TIME  m_rtStopInput;
	REFERENCE_TIME  m_rtStartInputCache;
	REFERENCE_TIME  m_rtStopInputCache;
	BOOL            m_bUpdateTimeCache{ static_cast<BOOL>(TRUE) };

	FloatingAverage<REFERENCE_TIME> m_faJitter{50};
	REFERENCE_TIME m_JitterLimit;

	enum BitstreamType {
		SPDIF,
		EAC3,
		TRUEHD,
		DTSHD,
		BTCOUNT
	};
	std::array<bool, BTCOUNT> m_bBitstreamSupported{};
	bool m_bSPDIFForce48K{ false };
	bool m_bFallBackToPCM{ false };

	void UpdateCacheTimeStamp();
	void ClearCacheTimeStamp();

	CMixer m_Mixer;
	std::vector<float> m_encbuff;
	CAC3Encoder m_AC3Enc;
	[[nodiscard]] HRESULT AC3Encode(const BYTE* const pBuff, const std::size_t size, const REFERENCE_TIME rtStartInput, const SampleFormat sfmt, const DWORD nSamplesPerSec, const WORD nChannels, const DWORD dwChannelMask);

	[[nodiscard]] BOOL ProcessBitstream(const enum AVCodecID nCodecId, HRESULT& hr, const BOOL bEOF = FALSE);

	[[nodiscard]] HRESULT ProcessFFmpeg(const enum AVCodecID nCodecId, const BOOL bEOF = FALSE);

	[[nodiscard]] HRESULT ProcessDvdLPCM();
	[[nodiscard]] HRESULT ProcessHdmvLPCM();
	[[nodiscard]] HRESULT ProcessAC3_SPDIF();
	[[nodiscard]] HRESULT ProcessEAC3_SPDIF(const BOOL bEOF = FALSE);

	[[nodiscard]] HRESULT MATDeliverPacket();
	[[nodiscard]] HRESULT ProcessTrueHD_SPDIF();
	[[nodiscard]] HRESULT ProcessMLP_SPDIF();

	[[nodiscard]] HRESULT ProcessDTS_SPDIF(const BOOL bEOF = FALSE);
	[[nodiscard]] HRESULT ProcessPS2PCM();
	[[nodiscard]] HRESULT ProcessPS2ADPCM();
	[[nodiscard]] HRESULT ProcessPCMraw();
	[[nodiscard]] HRESULT ProcessPCMintBE();
	[[nodiscard]] HRESULT ProcessPCMintLE();
	[[nodiscard]] HRESULT ProcessPCMfloatBE();
	[[nodiscard]] HRESULT ProcessPCMfloatLE();

	[[nodiscard]] HRESULT GetDeliveryBuffer(IMediaSample** const pSample, BYTE** const pData);
	[[nodiscard]] HRESULT Deliver(const BYTE* const pBuff, const std::size_t size, const REFERENCE_TIME rtStartInput, const SampleFormat sfmt, const DWORD nSamplesPerSec, const WORD nChannels, const DWORD dwChannelMask = 0U);
	[[nodiscard]] HRESULT DeliverBitstream(BYTE* const pBuff, const int size, const REFERENCE_TIME rtStartInput, const WORD type, const int sample_rate, const int samples);
	[[nodiscard]] HRESULT ReconnectOutput(const int nSamples, CMediaType& mt);
	[[nodiscard]] CMediaType CreateMediaType(const MPCSampleFormat sf, const DWORD nSamplesPerSec, const WORD nChannels, const DWORD dwChannelMask = 0U) const;
	[[nodiscard]] CMediaType CreateMediaTypeSPDIF(const DWORD nSamplesPerSec = 48000U) const;
	[[nodiscard]] CMediaType CreateMediaTypeHDMI(const WORD type) const;

	void CalculateDuration(const int samples, const int sample_rate, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop, const BOOL bIsTrueHDBitstream = FALSE);
	[[nodiscard]] MPCSampleFormat SelectOutputFormat(const MPCSampleFormat sf);

	friend class CFFAudioDecoder;

public:
	CMpaDecFilter(const LPUNKNOWN lpunk, HRESULT* const phr);
	virtual ~CMpaDecFilter();

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] HRESULT EndOfStream();
	[[nodiscard]] HRESULT BeginFlush();
	[[nodiscard]] HRESULT EndFlush();
	[[nodiscard]] HRESULT NewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);
	[[nodiscard]] HRESULT Receive(IMediaSample* const pIn);
	[[nodiscard]] HRESULT CompleteConnect(const PIN_DIRECTION direction, IPin* const pReceivePin);

	[[nodiscard]] HRESULT CheckInputType(const CMediaType* const mtIn);
	[[nodiscard]] HRESULT CheckTransform(const CMediaType* const mtIn, const CMediaType* const mtOut);
	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pMediaType);

	[[nodiscard]] HRESULT SetMediaType(const PIN_DIRECTION dir, const CMediaType * const pmt);

	[[nodiscard]] HRESULT BreakConnect(const PIN_DIRECTION dir);

	// ISpecifyPropertyPages2
	[[nodiscard]] STDMETHODIMP GetPages(CAUUID* const pPages);
	[[nodiscard]] STDMETHODIMP CreatePage(const GUID& guid, IPropertyPage** const ppPage);

	// IMpaDecFilter
	[[nodiscard]] STDMETHODIMP SetOutputFormat(const MPCSampleFormat sf, const bool bEnable);
	STDMETHODIMP_(bool) GetOutputFormat(const MPCSampleFormat sf);
	[[nodiscard]] STDMETHODIMP SetAVSyncCorrection(const bool bAVSync);
	STDMETHODIMP_(bool) GetAVSyncCorrection();
	[[nodiscard]] STDMETHODIMP SetDynamicRangeControl(const bool bDRC);
	STDMETHODIMP_(bool) GetDynamicRangeControl();
	STDMETHODIMP SetSPDIF(const enctype et, const bool bSPDIF);
	STDMETHODIMP_(bool) GetSPDIF(const enctype et);
	[[nodiscard]] STDMETHODIMP SaveSettings();
	STDMETHODIMP_(CString) GetInformation(const MPCAInfo index);

	// IExFilterConfig
	[[nodiscard]] STDMETHODIMP Flt_GetInt64(const LPCSTR field, __int64 * const value)override;
	[[nodiscard]] STDMETHODIMP Flt_SetBool(const LPCSTR field, const bool value)override;
};
