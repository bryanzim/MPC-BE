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
#include <cmath>
#include <cstdint>

#include <MMReg.h>
#include <Ks.h>
#include <KsMedia.h>
#include <clsids.h>
//#include <moreuuids.h>
#include "DSUtil/DSUtil.h"
#include "DSUtil/AudioTools.h"
#include "DSUtil/AudioParser.h"
#include "DSUtil/SysVersion.h"
#include "AudioTools/AudioHelper.h"
extern "C" {
	#include "ExtLib/ffmpeg/libavutil/channel_layout.h"
}
#include "AudioSwitcher.h"

// {0000FFFE-0000-0010-8000-00AA00389B71}
// Invalid media subtype from "AVI/WAV File Source" for AVI files
// that have audio track parameters written in WAVEFORMATEXTENSIBLE structure.
DEFINE_MEDIATYPE_GUID(MEDIASUBTYPE_WAVEFORMATEXTENSIBLE, WAVE_FORMAT_EXTENSIBLE);

#ifdef REGISTER_FILTER

const AMOVIESETUP_MEDIATYPE sudPinTypesIn[] = {
	{&MEDIATYPE_Audio, &MEDIASUBTYPE_NULL}
};

const AMOVIESETUP_MEDIATYPE sudPinTypesOut[] = {
	{&MEDIATYPE_Audio, &MEDIASUBTYPE_NULL}
};

const AMOVIESETUP_PIN sudpPins[] = {
	{const_cast<LPWSTR>(L"Input"), FALSE, FALSE, FALSE, FALSE, &CLSID_NULL, nullptr, std::size(sudPinTypesIn), sudPinTypesIn},
	{const_cast<LPWSTR>(L"Output"), FALSE, TRUE, FALSE, FALSE, &CLSID_NULL, nullptr, std::size(sudPinTypesOut), sudPinTypesOut}
};

const AMOVIESETUP_FILTER sudFilter[] = {
	{&__uuidof(CAudioSwitcherFilter), AudioSwitcherName, MERIT_DO_NOT_USE, std::size(sudpPins), sudpPins, CLSID_LegacyAmFilterCategory}
};

CFactoryTemplate g_Templates[] = {
	{sudFilter[0].strName, sudFilter[0].clsID, CreateInstance<CAudioSwitcherFilter>, nullptr, &sudFilter[0]}
};

int g_cTemplates{ static_cast<int>(std::size(g_Templates)) };

STDAPI DllRegisterServer() {
	return AMovieDllRegisterServer2(TRUE);
}

STDAPI DllUnregisterServer() {
	return AMovieDllRegisterServer2(FALSE);
}

#include "filters/filters/Filters.h"
#include "filters/ffmpeg_link_fix.h"

CFilterApp theApp;

#endif

#define AUDIO_LEVEL_MAX   10.0
#define AUDIO_LEVEL_MIN  -10.0
#define AUDIO_GAIN_MAX    10.0
#define AUDIO_GAIN_MIN    -3.0

static struct channel_mode_t {
	const WORD channels;
	const DWORD ch_layout;
	//const LPCWSTR op_value;
};

static std::array<channel_mode_t, 6U> channel_mode{{
	//n  libavcodec                               ID          Name
	{1, AV_CH_LAYOUT_MONO   , /*L"1.0"*/ }, // SPK_MONO   "Mono"
	{2, AV_CH_LAYOUT_STEREO , /*L"2.0"*/ }, // SPK_STEREO "Stereo"
	{4, AV_CH_LAYOUT_QUAD   , /*L"4.0"*/ }, // SPK_4_0    "4.0"
	{5, AV_CH_LAYOUT_5POINT0, /*L"5.0"*/ }, // SPK_5_0    "5.0"
	{6, AV_CH_LAYOUT_5POINT1, /*L"5.1"*/ }, // SPK_5_1    "5.1"
	{8, AV_CH_LAYOUT_7POINT1, /*L"7.1"*/ }, // SPK_7_1    "7.1"
}};

[[nodiscard]] static DWORD GetChannelLayout(const WAVEFORMATEX* const wfe){
	DWORD channel_layout{ 0U };

	if (wfe->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
		channel_layout = (reinterpret_cast<WAVEFORMATEXTENSIBLE*>(const_cast<void*>(static_cast<const void*>(wfe))))->dwChannelMask;
	}

	if (channel_layout == 0) {
		channel_layout = GetDefChannelMask(wfe->nChannels);
	}

	return channel_layout;
}

[[nodiscard]] inline double decibel2factor(const double dB) {
	return std::pow(10.0, dB / 20.0);
}

//
// CAudioSwitcherFilter
//

CAudioSwitcherFilter::CAudioSwitcherFilter(const LPUNKNOWN lpunk, HRESULT* const phr)
	: CStreamSwitcherFilter{lpunk, phr, __uuidof(this)}
	, m_bMixer{false}
	, m_nMixerLayout{SPK_STEREO}
	, m_bBassRedirect{false}
	, m_dCenterLevel{1.0}
	, m_dSurroundLevel{1.0}
	, m_dGainFactor{1.0}
	, m_bAutoVolumeControl{false}
	, m_bNormBoost{true}
	, m_iNormLevel{75}
	, m_iNormRealeaseTime{8}
	, m_bInt16{true}
	, m_bInt24{true}
	, m_bInt32{true}
	, m_bFloat{true}
	, m_rtAudioTimeShift{0}
	, m_rtNextStart{0}
{
	m_AudioNormalizer.SetParam(m_iNormLevel, true, m_iNormRealeaseTime);

	if (phr) {
		if (FAILED(*phr)) {
			return;
		} else {
			*phr = S_OK;
		}
	}
}

CAudioSwitcherFilter::~CAudioSwitcherFilter()
{
}

[[nodiscard]] HRESULT CAudioSwitcherFilter::CheckMediaType(const CMediaType* const pmt) {
	if ((pmt->majortype == MEDIATYPE_Audio) && (pmt->formattype == FORMAT_WaveFormatEx)) {
		const WORD wFormatTag{ static_cast<WORD>((reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))))->wFormatTag) };
		const WORD bps{ static_cast<WORD>((reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))))->wBitsPerSample) };

		if (pmt->subtype == MEDIASUBTYPE_PCM) {
			switch (wFormatTag) {
				case WAVE_FORMAT_PCM:
				case WAVE_FORMAT_DOLBY_AC3_SPDIF:
					return S_OK;
				case WAVE_FORMAT_EXTENSIBLE:
					GUID& SubFormat{ (reinterpret_cast<WAVEFORMATEXTENSIBLE*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))))->SubFormat };
					if ((SubFormat == KSDATAFORMAT_SUBTYPE_PCM)
							|| (SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT)
							|| (SubFormat == KSDATAFORMAT_SUBTYPE_IEC61937_DTS_HD)
							|| (SubFormat == KSDATAFORMAT_SUBTYPE_IEC61937_DOLBY_DIGITAL_PLUS)
							|| (SubFormat == KSDATAFORMAT_SUBTYPE_IEC61937_DOLBY_MLP)) {
						return S_OK;
					}
			}
		}
		else if (pmt->subtype == MEDIASUBTYPE_IEEE_FLOAT) {
			if (((bps == 32) || (bps == 64)) && ((wFormatTag == WAVE_FORMAT_IEEE_FLOAT) || (wFormatTag == WAVE_FORMAT_EXTENSIBLE))) {
				return S_OK;
			}
		}
		else if ((pmt->subtype == MEDIASUBTYPE_WAVEFORMATEXTENSIBLE) && (wFormatTag == WAVE_FORMAT_EXTENSIBLE)) {
			GUID& SubFormat{ (reinterpret_cast<WAVEFORMATEXTENSIBLE*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))))->SubFormat };
			if ((SubFormat == KSDATAFORMAT_SUBTYPE_PCM) || (SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT)) {
				return S_OK;
			}
		}
	}

	return VFW_E_TYPE_NOT_ACCEPTED;
}

[[nodiscard]] int get_channel_pos(const DWORD layout, const DWORD channel) {
	DWORD remaining{ layout };
	ASSERT(remaining & channel);
	ASSERT(CountBits(channel) == 1);

	int num{ 0 };
	remaining &= channel - 1;
	for (; remaining; remaining >>= 1) {
		num += remaining & 1;
	}
	return num;
}

[[nodiscard]] HRESULT CAudioSwitcherFilter::Transform(IMediaSample* const pIn, IMediaSample* const pOut){
	CAutoLock cAutoLock(&m_csTransform);

	HRESULT hr;

	// check input an output buffers
	BYTE* pDataIn{ nullptr };
	BYTE* pDataOut{ nullptr };
	if ((FAILED(hr = pIn->GetPointer(&pDataIn))) || (FAILED(hr = pOut->GetPointer(&pDataOut)))) {
		return hr;
	}
	if (!pDataIn || !pDataOut) {
		return E_POINTER;
	}

	// check input an output pins
	CStreamSwitcherInputPin* const pInPin{ GetInputPin() };
	CStreamSwitcherOutputPin* const pOutPin{ GetOutputPin() };
	if (!pInPin || !pOutPin) {
		return __super::Transform(pIn, pOut); // hmm
	}

	const WAVEFORMATEX* const in_wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(pInPin->CurrentMediaType().pbFormat))) };
	SampleFormat audio_sampleformat{ GetSampleFormat(in_wfe) };

	REFERENCE_TIME rtStart, rtStop ;
	const bool inputTimeValid{ static_cast<bool>(SUCCEEDED(pIn->GetTime(&rtStart, &rtStop))) };

	if (!inputTimeValid) {
		rtStart = m_rtNextStart;
		rtStop  = m_rtNextStart + 1;
	}

	// bitsreaming
	if (audio_sampleformat == SAMPLE_FMT_NONE) {
		if (inputTimeValid) {
			rtStart += m_rtAudioTimeShift / m_dRate;
			rtStop  += m_rtAudioTimeShift / m_dRate;
			pOut->SetTime(&rtStart, &rtStop);
 		}
		return __super::Transform(pIn, pOut);
	}

	const DWORD input_layout{ static_cast<DWORD>(GetChannelLayout(in_wfe)) }; // need for BassRedirect

	unsigned audio_samplerate{ static_cast<unsigned>(in_wfe->nSamplesPerSec) };
	unsigned audio_channels{ static_cast<unsigned>(in_wfe->nChannels) };
	DWORD audio_layout{ static_cast<DWORD>(input_layout) };
	BYTE* audio_data{ pDataIn };
	int audio_samples{ static_cast<int>(pIn->GetActualDataLength() / (audio_channels * get_bytes_per_sample(audio_sampleformat))) };
	unsigned audio_allsamples{ static_cast<unsigned>(audio_samples * audio_channels) };

	// input samples = 0 doesn't mean it's failed, return S_OK otherwise might screw the sound
	if (audio_samples == 0) {
		pOut->SetActualDataLength(0);
		return S_OK;
	}
	else if (audio_samples < 0) {
		return E_FAIL;
	}

	bool bAFilters;
	if ((audio_channels <= 2) && m_bAudioFiltersDisableForStereo) {
		bAFilters = false;
	} else {
		bAFilters = (m_afilters.size() > 0U);
	}

	const WAVEFORMATEX* const output_wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(pOutPin->CurrentMediaType().pbFormat))) };
	auto        &output_samplerate    = output_wfe->nSamplesPerSec;
	auto        &output_channels      = output_wfe->nChannels;
	const DWORD output_layout{ static_cast<DWORD>(GetChannelLayout(output_wfe)) };
	SampleFormat output_sampleformat{ GetSampleFormat(output_wfe) };
	const int output_samplesize{ static_cast<int>(pOut->GetSize() / (output_channels * get_bytes_per_sample(output_sampleformat))) };

	const bool levels { ((audio_layout&SPEAKER_FRONT_CENTER) && (m_dCenterLevel != 1.0))
				|| ((audio_layout&(SPEAKER_BACK_LEFT|SPEAKER_BACK_RIGHT|SPEAKER_BACK_CENTER|SPEAKER_SIDE_LEFT|SPEAKER_SIDE_RIGHT)) && (m_dSurroundLevel != 1.0))};

	// Mixer
	if ((audio_layout != output_layout) || (audio_samplerate != output_samplerate) || levels) {
		m_Mixer.UpdateInput(audio_sampleformat, audio_layout, audio_samplerate);
		m_Mixer.UpdateOutput(SAMPLE_FMT_FLT, output_layout, output_samplerate);

		int mix_samples{ static_cast<int>(m_Mixer.CalcOutSamples(audio_samples)) };
		if (mix_samples <= 0) {
			return E_FAIL;
		}

		BYTE* mix_data;
		if (output_sampleformat == SAMPLE_FMT_FLT) {
			if (mix_samples > output_samplesize) {
				return E_FAIL;
			}
			mix_data = pDataOut;
		} else {
			m_buffer.ExtendSize(mix_samples * output_channels);
			mix_data = reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(m_buffer.Data())));
		}

		const REFERENCE_TIME delay{ m_Mixer.GetDelay() };
		rtStart -= delay;

		mix_samples = m_Mixer.Mixing(mix_data, mix_samples, audio_data, audio_samples);

		if (!mix_samples) {
			pOut->SetActualDataLength(0);
			return S_OK;
		}
		audio_data         = mix_data;
		audio_samplerate   = output_samplerate;
		audio_channels     = output_channels;
		audio_layout       = output_layout;
		audio_samples      = mix_samples;
		audio_allsamples   = mix_samples * output_channels;
		audio_sampleformat = SAMPLE_FMT_FLT;
	}

	// Bass redirect (works in place)
	if ((m_bBassRedirect || (input_layout == KSAUDIO_SPEAKER_STEREO)) && CHL_CONTAINS_ALL(output_layout, SPEAKER_FRONT_LEFT|SPEAKER_FRONT_RIGHT|SPEAKER_LOW_FREQUENCY)) {
		m_BassRedirect.UpdateInput(audio_sampleformat, audio_layout, audio_samplerate);
		m_BassRedirect.Process(audio_data, audio_samples);
	}

	// Auto volume control (works in place, requires float)
	if (m_bAutoVolumeControl) {
		if (audio_sampleformat != SAMPLE_FMT_FLT) {
			m_buffer.ExtendSize(audio_allsamples);
			convert_to_float(audio_sampleformat, audio_channels, audio_samples, audio_data, m_buffer.Data());

			audio_data = reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(m_buffer.Data())));
			audio_sampleformat = SAMPLE_FMT_FLT;
		}
		audio_samples    = m_AudioNormalizer.Process(reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(audio_data))), audio_samples, audio_channels);
		audio_allsamples = audio_samples * audio_channels;
	}
	// Gain (works in place)
	else if (m_dGainFactor != 1.0) {
		switch (audio_sampleformat) {
		case SAMPLE_FMT_U8:
			gain_uint8(m_dGainFactor, audio_allsamples, reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(audio_data))));
			break;
		case SAMPLE_FMT_S16:
			gain_int16(m_dGainFactor, audio_allsamples, reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>(audio_data))));
			break;
		case SAMPLE_FMT_S24:
			gain_int24(m_dGainFactor, audio_allsamples, audio_data);
			break;
		case SAMPLE_FMT_S32:
			gain_int32(m_dGainFactor, audio_allsamples, reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>(audio_data))));
			break;
		case SAMPLE_FMT_FLT:
			gain_float(m_dGainFactor, audio_allsamples, reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(audio_data))));
			break;
		}
	}

	if (bAFilters) {
		hr = S_FALSE;
		if (!m_AudioFilter.IsInitialized()) {
			hr = m_AudioFilter.Initialize(
				SAMPLE_FMT_FLT, audio_layout, audio_samplerate,
				SAMPLE_FMT_FLT, audio_layout, audio_samplerate,
				true, m_afilters
			);
		}
		if (SUCCEEDED(hr)) {
			if (audio_sampleformat != SAMPLE_FMT_FLT) {
				m_buffer.ExtendSize(audio_allsamples);
				convert_to_float(audio_sampleformat, audio_channels, audio_samples, audio_data, m_buffer.Data());

				audio_data = reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(m_buffer.Data())));
				audio_sampleformat = SAMPLE_FMT_FLT;
			}

			hr = m_AudioFilter.Push(rtStart, audio_data, audio_allsamples * 4);
			if (SUCCEEDED(hr)) {
				hr = m_AudioFilter.Pull(rtStart, m_buffer, audio_allsamples);
				if (hr == E_PENDING) {
					pOut->SetActualDataLength(0);
					return S_OK;
				}
				audio_data = reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(m_buffer.Data())));
				audio_samples = audio_allsamples / audio_channels;
			}
		}
	}

	// Copy or convert to output
	if ((audio_data != pDataOut) && (audio_samples > output_samplesize)) {
		return E_FAIL;
	}
	if (audio_data != pDataOut) {
		switch (output_sampleformat) {
		case SAMPLE_FMT_S16:
			m_DitherInt16.UpdateInput(audio_sampleformat, audio_channels);
			m_DitherInt16.Process(reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>(pDataOut))), audio_data, audio_samples);
			break;
		case SAMPLE_FMT_S24:
			hr = convert_to_int24(audio_sampleformat, audio_channels, audio_samples, audio_data, pDataOut);
			break;
		case SAMPLE_FMT_S32:
			hr = convert_to_int32(audio_sampleformat, audio_channels, audio_samples, audio_data, reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>(pDataOut))));
			break;
		case SAMPLE_FMT_FLT:
			hr = convert_to_float(audio_sampleformat, audio_channels, audio_samples, audio_data, reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(pDataOut))));
			break;
		}
		audio_sampleformat = output_sampleformat;
	}

	pOut->SetActualDataLength(audio_allsamples * get_bytes_per_sample(audio_sampleformat));

	const REFERENCE_TIME rtDur{ 10000000i64 * audio_samples / audio_samplerate };
	rtStop = rtStart + rtDur;
	m_rtNextStart = rtStop;

	rtStart += m_rtAudioTimeShift / m_dRate;
	rtStop  += m_rtAudioTimeShift / m_dRate;
	pOut->SetTime(&rtStart, &rtStop);

	return S_OK;
}

void CAudioSwitcherFilter::TransformMediaType(CMediaType& mt, const bool bForce16Bit/* = false*/)
{
	if ((mt.majortype == MEDIATYPE_Audio)
			&& (mt.formattype == FORMAT_WaveFormatEx)
			&& ((mt.subtype == MEDIASUBTYPE_PCM) || (mt.subtype == MEDIASUBTYPE_IEEE_FLOAT) || (mt.subtype == MEDIASUBTYPE_WAVEFORMATEXTENSIBLE))) {

		WAVEFORMATEX* wfe{ reinterpret_cast<WAVEFORMATEX*>(mt.pbFormat) };
		WAVEFORMATEXTENSIBLE* wfex{ reinterpret_cast<WAVEFORMATEXTENSIBLE*>(const_cast<void*>(static_cast<const void*>(wfe))) };

		SampleFormat sampleformat{ GetSampleFormat(wfe) };
		if (sampleformat == SAMPLE_FMT_NONE) {
			return; // skip spdif/bitstream formats
		}

		const auto input_channels{ wfe->nChannels };
		const auto input_layout{ ((wfe->wFormatTag == WAVE_FORMAT_EXTENSIBLE) && (wfe->nChannels == CountBits(wfex->dwChannelMask))) ? wfex->dwChannelMask : GetDefChannelMask(wfe->nChannels) };

		if (m_bAutoVolumeControl || (m_afilters.size() && ((input_channels > 2) || !m_bAudioFiltersDisableForStereo))) {
			sampleformat = SAMPLE_FMT_FLT; // this transformations change the sample format to float
		}

		WORD  channels;
		DWORD layout;
		if (m_bMixer) {
			channels = channel_mode[m_nMixerLayout].channels;
			layout = channel_mode[m_nMixerLayout].ch_layout;
			if ((channels != input_channels) || (layout != input_layout)) {
				sampleformat = SAMPLE_FMT_FLT; // this transformations change the sample format to float
			}
		} else {
			channels = input_channels;
			layout = input_layout;
		}

		if (bForce16Bit ) {
			sampleformat = SAMPLE_FMT_S16;
		}

		switch (sampleformat) {
		case SAMPLE_FMT_U8:
		case SAMPLE_FMT_S16:
			sampleformat = (m_bInt16 || bForce16Bit) ? SAMPLE_FMT_S16
			             : m_bInt32 && m_bInt32Support ? SAMPLE_FMT_S32 // more successful in conversions than Int24
			             : m_bInt24 && m_bInt24Support ? SAMPLE_FMT_S24
			             : m_bFloat && m_bFloatSupport ? SAMPLE_FMT_FLT
			             : SAMPLE_FMT_NONE;
			break;
		case SAMPLE_FMT_S24:
			sampleformat = m_bInt24 && m_bInt24Support ? SAMPLE_FMT_S24
			             : m_bInt32 && m_bInt32Support ? SAMPLE_FMT_S32
			             : m_bFloat && m_bFloatSupport ? SAMPLE_FMT_FLT
			             : m_bInt16 ? SAMPLE_FMT_S16
			             : SAMPLE_FMT_NONE;
			break;
		case SAMPLE_FMT_S32:
		case SAMPLE_FMT_S64:
			sampleformat = m_bInt32 && m_bInt32Support ? SAMPLE_FMT_S32
			             : m_bFloat && m_bFloatSupport ? SAMPLE_FMT_FLT
			             : m_bInt24 && m_bInt24Support ? SAMPLE_FMT_S24
			             : m_bInt16 ? SAMPLE_FMT_S16
			             : SAMPLE_FMT_NONE;
			break;
		case SAMPLE_FMT_FLT:
		case SAMPLE_FMT_DBL:
			sampleformat = m_bFloat && m_bFloatSupport ? SAMPLE_FMT_FLT
			             : m_bInt32 && m_bInt32Support ? SAMPLE_FMT_S32
			             : m_bInt24 && m_bInt24Support ? SAMPLE_FMT_S24
			             : m_bInt16 ? SAMPLE_FMT_S16
			             : SAMPLE_FMT_NONE;
			break;
		}

		if (sampleformat == SAMPLE_FMT_NONE) {
			sampleformat = SAMPLE_FMT_S16;
		}

		const WORD bitdeph{ static_cast<WORD>(get_bits_per_sample(sampleformat)) };

		DWORD samplerate{ static_cast<DWORD>(wfe->nSamplesPerSec) };
		if (samplerate > 192000) { // 192 kHz is limit for DirectSound
			CLSID clsid{ GUID_NULL };
			CComPtr<IPin> pPinTo;
			if ((SUCCEEDED(GetOutputPin()->ConnectedTo(&pPinTo))) && pPinTo) {
				clsid = GetCLSID(pPinTo);
			};

			if ((clsid != CLSID_MpcAudioRenderer) && (clsid != CLSID_SanearAudioRenderer)) {
				while (samplerate > 96000) { // 96 kHz is optimal maximum for transformations
					samplerate >>= 1; // usually it obtained 96 or 88.2 kHz
				}
			}
		}

		// write new mt.pbFormat
		if ((channels <= 2) && ((sampleformat == SAMPLE_FMT_U8) || (sampleformat == SAMPLE_FMT_S16) || (sampleformat == SAMPLE_FMT_FLT))) {
			if (mt.cbFormat != sizeof(WAVEFORMATEX)) {
				wfe = reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(mt.ReallocFormatBuffer(sizeof(WAVEFORMATEX)))));
			}

			wfe->wFormatTag      = (sampleformat == SAMPLE_FMT_FLT) ? WAVE_FORMAT_IEEE_FLOAT : WAVE_FORMAT_PCM;
			wfe->nChannels       = channels;
			wfe->nSamplesPerSec  = samplerate;
			wfe->nBlockAlign     = channels * bitdeph / 8;
			wfe->nAvgBytesPerSec = wfe->nBlockAlign * samplerate;
			wfe->wBitsPerSample  = bitdeph;
			wfe->cbSize          = 0;
		}
		else {
			if (mt.cbFormat != sizeof(WAVEFORMATEXTENSIBLE)) {
				wfex = reinterpret_cast<WAVEFORMATEXTENSIBLE*>(const_cast<void*>(static_cast<const void*>(mt.ReallocFormatBuffer(sizeof(WAVEFORMATEXTENSIBLE)))));
			}

			wfex->Format.wFormatTag           = WAVE_FORMAT_EXTENSIBLE;
			wfex->Format.nChannels            = channels;
			wfex->Format.nSamplesPerSec       = samplerate;
			wfex->Format.nBlockAlign          = channels * bitdeph / 8;
			wfex->Format.nAvgBytesPerSec      = wfex->Format.nBlockAlign * samplerate;
			wfex->Format.wBitsPerSample       = bitdeph;
			wfex->Format.cbSize               = 22;
			wfex->Samples.wValidBitsPerSample = bitdeph;
			wfex->dwChannelMask               = layout;
			wfex->SubFormat                   = (sampleformat == SAMPLE_FMT_FLT) ? KSDATAFORMAT_SUBTYPE_IEEE_FLOAT : KSDATAFORMAT_SUBTYPE_PCM;
		}

		// write new mt.subtype
		mt.subtype = (sampleformat == SAMPLE_FMT_FLT) ? KSDATAFORMAT_SUBTYPE_IEEE_FLOAT : KSDATAFORMAT_SUBTYPE_PCM;
	}
}

[[nodiscard]] HRESULT CAudioSwitcherFilter::DeliverNewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate) {
	CAutoLock cAutoLock(&m_csTransform);

	m_AudioFilter.Flush();

	return __super::DeliverNewSegment(tStart, tStop, dRate);
}

void CAudioSwitcherFilter::CheckSupportedOutputMediaType() {
	m_bInt24Support = m_bInt32Support = m_bFloatSupport = true;
	m_bOutputFormatChanged = true;

	CComPtr<IPin> pPinTo;
	if ((SUCCEEDED(GetOutputPin()->ConnectedTo(&pPinTo))) && pPinTo) {
		CMediaType mtOutput;
		if ((SUCCEEDED(pPinTo->ConnectionMediaType(&mtOutput))) && mtOutput.pbFormat) {
			auto ModifyMediaType { [](CMediaType& mt, SampleFormat sampleformat) {
				mt.subtype = sampleformat == SAMPLE_FMT_FLT ? MEDIASUBTYPE_IEEE_FLOAT : MEDIASUBTYPE_PCM;
				const auto wfe{ reinterpret_cast<WAVEFORMATEX*>(mt.Format()) };

				switch (sampleformat) {
					default:
					case SAMPLE_FMT_S16:
						wfe->wBitsPerSample = 16;
						break;
					case SAMPLE_FMT_S24:
						wfe->wBitsPerSample = 24;
						break;
					case SAMPLE_FMT_S32:
					case SAMPLE_FMT_FLT:
						wfe->wBitsPerSample = 32;
						break;
				}
				wfe->nBlockAlign = wfe->nChannels * wfe->wBitsPerSample / 8;
				wfe->nAvgBytesPerSec = wfe->nSamplesPerSec * wfe->nBlockAlign;

				if (IsWaveFormatExtensible(wfe)) {
					const auto wfex{ reinterpret_cast<WAVEFORMATEXTENSIBLE*>(wfe) };
					wfex->Samples.wValidBitsPerSample = wfex->Format.wBitsPerSample;
					wfex->SubFormat = mt.subtype;
				} else {
					wfe->wFormatTag = (sampleformat == SAMPLE_FMT_FLT) ? WAVE_FORMAT_IEEE_FLOAT : WAVE_FORMAT_PCM;
				}
			}};

			CMediaType mtCheck(mtOutput);

			ModifyMediaType(mtCheck, SAMPLE_FMT_S24);
			m_bInt24Support = pPinTo->QueryAccept(&mtCheck) == S_OK;

			ModifyMediaType(mtCheck, SAMPLE_FMT_S32);
			m_bInt32Support = pPinTo->QueryAccept(&mtCheck) == S_OK;

			ModifyMediaType(mtCheck, SAMPLE_FMT_FLT);
			m_bFloatSupport = pPinTo->QueryAccept(&mtCheck) == S_OK;

			pPinTo->QueryAccept(&mtOutput);

			DLog(L"CAudioSwitcherFilter::CheckSupportedOutputMediaType() : 24bit - %d, 32bit - %d, float - %d", m_bInt24Support, m_bInt32Support, m_bFloatSupport);
		}
	}
}

[[nodiscard]] STDMETHODIMP CAudioSwitcherFilter::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	return
		QI(IAudioSwitcherFilter)
		__super::NonDelegatingQueryInterface(riid, ppv);
}

// IAudioSwitcherFilter

[[nodiscard]] STDMETHODIMP CAudioSwitcherFilter::SetChannelMixer(const bool bMixer, const int nLayout) {
	CAutoLock cAutoLock(&m_csTransform);

	if ((bMixer != m_bMixer) || (bMixer && (nLayout != m_nMixerLayout))) {
		m_bOutputFormatChanged = true;
	}

	m_bMixer = bMixer;
	if ((nLayout >= SPK_MONO) && (nLayout <= SPK_7_1)) {
		m_nMixerLayout = nLayout;
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CAudioSwitcherFilter::SetBassRedirect(const bool bBassRedirect) {
	m_bBassRedirect = bBassRedirect;

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CAudioSwitcherFilter::SetLevels(const double dCenterLevel_dB, const double dSurroundLevel_dB) {
	const double centerLevel_dB{ std::clamp(dCenterLevel_dB, AUDIO_LEVEL_MIN, AUDIO_LEVEL_MAX) };
	m_dCenterLevel = decibel2factor(centerLevel_dB);

	const double surroundLevel_dB{ std::clamp(dSurroundLevel_dB, AUDIO_LEVEL_MIN, AUDIO_LEVEL_MAX) };
	m_dSurroundLevel = decibel2factor(surroundLevel_dB);

	m_Mixer.SetOptions(m_dCenterLevel, m_dSurroundLevel, false, false);

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CAudioSwitcherFilter::SetAudioGain(const double dGain_dB) {
	const double gain_dB{ std::clamp(dGain_dB, AUDIO_GAIN_MIN, AUDIO_GAIN_MAX) };
	m_dGainFactor = decibel2factor(gain_dB);

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CAudioSwitcherFilter::SetAutoVolumeControl(const bool bAutoVolumeControl, const bool bNormBoost, const int iNormLevel, const int iNormRealeaseTime) {
	m_bAutoVolumeControl	= bAutoVolumeControl;
	m_bNormBoost			= bNormBoost;
	m_iNormLevel			= std::clamp(iNormLevel, 0, 100);
	m_iNormRealeaseTime		= std::clamp(iNormRealeaseTime, 5, 10);

	m_AudioNormalizer.SetParam(m_iNormLevel, bNormBoost, m_iNormRealeaseTime);

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CAudioSwitcherFilter::SetOutputFormats(const int iSampleFormats) {
	CAutoLock cAutoLock(&m_csTransform);

	if (iSampleFormats & SFMT_MASK) { // at least one format must be enabled
		const bool bInt16{ static_cast<bool>(!!(iSampleFormats & SFMT_INT16)) };
		const bool bInt24{ static_cast<bool>(!!(iSampleFormats & SFMT_INT24)) };
		const bool bInt32{ static_cast<bool>(!!(iSampleFormats & SFMT_INT32)) };
		const bool bFloat{ static_cast<bool>(!!(iSampleFormats & SFMT_FLOAT)) };

		if ((bInt16 != m_bInt16)
				|| (bInt24 != m_bInt24)
				|| (bInt32 != m_bInt32)
				|| (bFloat != m_bFloat)) {
			m_bOutputFormatChanged = true;
		}

		m_bInt16 = bInt16;
		m_bInt24 = bInt24;
		m_bInt32 = bInt32;
		m_bFloat = bFloat;

		return S_OK;
	}

	return E_INVALIDARG;
}

STDMETHODIMP_(REFERENCE_TIME) CAudioSwitcherFilter::GetAudioTimeShift()
{
	return m_rtAudioTimeShift;
}

[[nodiscard]] STDMETHODIMP CAudioSwitcherFilter::SetAudioTimeShift(const REFERENCE_TIME rtAudioTimeShift) {
	m_rtAudioTimeShift = rtAudioTimeShift;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CAudioSwitcherFilter::SetAudioFilter1(const char* const str_filter){
	CAutoLock cAutoLock(&m_csTransform);

	m_AudioFilter.Flush();
	m_afilters.clear();

	if (!str_filter || (str_filter[0] == 0)) {
		return S_FALSE;
	}

	std::pair<CStringA, CStringA> filter;

	CStringA str{str_filter};
	str.Trim();

	const int k{ static_cast<int>(str.Find("=")) };
	if (k < 0) {
		filter.first = str;
	}
	else {
		filter.first = str.Left(k);
		filter.second = str.Mid(k + 1);
	}

	if (filter.first == "compand") {
		m_afilters.emplace_back(filter);
		return S_OK;
	}

	return E_INVALIDARG;
}

STDMETHODIMP_(int) CAudioSwitcherFilter::GetAudioFilterState()
{
	if (m_AudioFilter.IsInitialized()) {
		return m_afilters.size();
	} else {
		return m_afilters.size() ? -2 : -1;
	}
}

[[nodiscard]] STDMETHODIMP CAudioSwitcherFilter::SetAudioFiltersNotForStereo(const bool bDisableForStereo) {
	m_bAudioFiltersDisableForStereo = bDisableForStereo;
	return S_OK;
}

// IAMStreamSelect

[[nodiscard]] STDMETHODIMP CAudioSwitcherFilter::Enable(const long lIndex, const DWORD dwFlags) {
	const HRESULT hr{ static_cast<HRESULT>(__super::Enable(lIndex, dwFlags)) };

	return hr;
}
