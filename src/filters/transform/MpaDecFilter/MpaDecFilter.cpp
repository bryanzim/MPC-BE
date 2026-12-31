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

#include <Ks.h>
#include <KsMedia.h>
#include <sys/timeb.h>
#include <wmcodecdsp.h>
#include <moreuuids.h>

#include "MpaDecFilter.h"
#include "AudioTools/AudioHelper.h"
#include "DSUtil/DSUtil.h"
#include "DSUtil/AudioParser.h"
#include "DSUtil/SysVersion.h"
#include "Version.h"
#include <basestruct.h>
extern "C" {
	#include <ExtLib/ffmpeg/libavcodec/avcodec.h>
}
#include "AudioDecoders.h"

// option names
#define OPT_REGKEY_MpaDec   L"Software\\MPC-BE Filters\\MPC Audio Decoder"
#define OPT_SECTION_MpaDec  L"Filters\\MPC Audio Decoder"
#define OPTION_SFormat_i16  L"SampleFormat_int16"
#define OPTION_SFormat_i24  L"SampleFormat_int24"
#define OPTION_SFormat_i32  L"SampleFormat_int32"
#define OPTION_SFormat_flt  L"SampleFormat_float"
#define OPTION_AVSYNC       L"AVSync"
#define OPTION_DRC          L"DRC"
#define OPTION_SPDIF_ac3    L"SPDIF_ac3"
#define OPTION_SPDIF_eac3   L"HDMI_eac3"
#define OPTION_SPDIF_truehd L"HDMI_truehd"
#define OPTION_SPDIF_dts    L"SPDIF_dts"
#define OPTION_SPDIF_dtshd  L"HDMI_dtshd"
#define OPTION_SPDIF_ac3enc L"SPDIF_ac3enc"

#define BS_HEADER_SIZE          8
#define BS_AC3_SIZE          6144
#define BS_DTS_SIZE          2048
#define BS_EAC3_SIZE        24576                       // 6144 for DD Plus * 4 for IEC 60958 frames
#define BS_MAT_FRAME_SIZE   61424                       // MAT frame size
#define BS_MAT_TRUEHD_SIZE  (BS_MAT_FRAME_SIZE + 8 + 8) // 8 header bytes + 61424 of MAT data + 8 zero byte
#define BS_MAT_TRUEHD_LIMIT (BS_MAT_TRUEHD_SIZE - 24)   // IEC total frame size - MAT end code size
#define BS_MAT_OFFSET        2560
#define BS_DTSHD_SIZE       32768

#define MAX_JITTER  100000i64 // +-10ms jitter is allowed

const AMOVIESETUP_MEDIATYPE sudPinTypesIn[] = {
	// DVD Audio
	{&MEDIATYPE_DVD_ENCRYPTED_PACK,	&MEDIASUBTYPE_DOLBY_AC3},
	{&MEDIATYPE_DVD_ENCRYPTED_PACK,	&MEDIASUBTYPE_MPEG2_AUDIO},
	{&MEDIATYPE_DVD_ENCRYPTED_PACK,	&MEDIASUBTYPE_DVD_LPCM_AUDIO},
	{&MEDIATYPE_DVD_ENCRYPTED_PACK,	&MEDIASUBTYPE_DTS},
	{&MEDIATYPE_MPEG2_PACK,			&MEDIASUBTYPE_DOLBY_AC3},
	{&MEDIATYPE_MPEG2_PACK,			&MEDIASUBTYPE_MPEG2_AUDIO},
	{&MEDIATYPE_MPEG2_PACK,			&MEDIASUBTYPE_DVD_LPCM_AUDIO},
	{&MEDIATYPE_MPEG2_PACK,			&MEDIASUBTYPE_DTS},
	{&MEDIATYPE_MPEG2_PES,			&MEDIASUBTYPE_DOLBY_AC3},
	{&MEDIATYPE_MPEG2_PES,			&MEDIASUBTYPE_MPEG2_AUDIO},
	{&MEDIATYPE_MPEG2_PES,			&MEDIASUBTYPE_DVD_LPCM_AUDIO},
	{&MEDIATYPE_MPEG2_PES,			&MEDIASUBTYPE_DTS},
	// MPEG Audio
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_MP3},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_MPEG1AudioPayload},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_MPEG1Payload},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_MPEG1Packet},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_MPEG2_AUDIO},
	// AC3, E-AC3, TrueHD
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_DOLBY_AC3},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_DOLBY_DDPLUS},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_DOLBY_TRUEHD},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_WAVE_DOLBY_AC3},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_MLP},
	// AC-4
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_DOLBY_AC4},
	// DTS
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_DTS},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_DTS2},
	// LPCM
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_DVD_LPCM_AUDIO},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_HDMV_LPCM_AUDIO},
	// AAC
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_RAW_AAC1},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_LATM_AAC},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_AAC_ADTS},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_MP4A},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_mp4a},
	// AMR
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_AMR},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_SAMR},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_SAWB},
	// PS2Audio
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_PS2_PCM},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_PS2_ADPCM},
	// Vorbis
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_Vorbis2},
	// Flac
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_FLAC_FRAMED},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_FLAC},
	// NellyMoser
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_NELLYMOSER},
	// PCM
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_PCM_NONE},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_PCM_RAW},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_PCM_TWOS},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_PCM_SOWT},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_PCM_IN24},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_PCM_IN32},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_PCM_FL32},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_PCM_FL64},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_IEEE_FLOAT}, // only for 64-bit float PCM
	// ADPCM
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_MS_ADPCM},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_IMA_ADPCM},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_IMA4},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_ADPCM_SWF},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_IMA_AMV},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_ADX_ADPCM},
	// RealAudio
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_14_4},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_28_8},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_ATRC},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_COOK},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_DNET},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_SIPR},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_SIPR_WAVE},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_RAAC},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_RACP},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_RALF},
	// ALAC
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_ALAC},
	// ALS
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_ALS},
	// ATRAC3
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_ATRAC3},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_ATRAC3plus},
	// ATRAC9
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_ATRAC9},
	// QDesign Music
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_QDMC},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_QDM2},
	// WavPack
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_WAVPACK4},
	// MusePack
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_MPC7},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_MPC8},
	// APE
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_APE},
	// TAK
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_TAK},
	// TTA
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_TTA1},
	// Shorten
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_Shorten},
	// DSP Group TrueSpeech
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_TRUESPEECH},
	// Voxware MetaSound
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_VOXWARE_RT29},
	// Windows Media Audio 9 Professional
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_WMAUDIO3},
	// Windows Media Audio Lossless
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_WMAUDIO_LOSSLESS},
	// Windows Media Audio 1, 2
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_MSAUDIO1},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_WMAUDIO2},
	// Windows Media Audio Voice
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_WMSP1},
	// Bink Audio
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_BINKA_DCT},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_BINKA_RDFT},
	// Intel Music Coder
	{ &MEDIATYPE_Audio,				&MEDIASUBTYPE_INTEL_MUSIC},
	// Indeo Audio
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_INDEO_AUDIO},
	// Opus Audio
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_OPUS},
	// Speex Audio
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_SPEEX},
	// DSD
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_DSD},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_DSDL},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_DSDM},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_DSD1},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_DSD8},
	// DST
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_DST},
	// A-law/mu-law
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_ALAW},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_MULAW},
	// AES3
	{ &MEDIATYPE_Audio,				&MEDIASUBTYPE_AES3 },
	// G.726 ADPCM
	{ &MEDIATYPE_Audio,				&MEDIASUBTYPE_G726_ADPCM },
	// other
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_ON2VP7_AUDIO},
	{&MEDIATYPE_Audio,				&MEDIASUBTYPE_ON2VP6_AUDIO},
};

#ifdef REGISTER_FILTER

const AMOVIESETUP_MEDIATYPE sudPinTypesOut[] = {
	{&MEDIATYPE_Audio, &MEDIASUBTYPE_PCM},
	{&MEDIATYPE_Audio, &MEDIASUBTYPE_IEEE_FLOAT},
};

const AMOVIESETUP_PIN sudpPins[] = {
	{const_cast<LPWSTR>(L"Input"), FALSE, FALSE, FALSE, FALSE, &CLSID_NULL, nullptr, std::size(sudPinTypesIn), sudPinTypesIn},
	{const_cast<LPWSTR>(L"Output"), FALSE, TRUE, FALSE, FALSE, &CLSID_NULL, nullptr, std::size(sudPinTypesOut), sudPinTypesOut}
};

const AMOVIESETUP_FILTER sudFilter[] = {
	{&__uuidof(CMpaDecFilter), MPCAudioDecName, MERIT_NORMAL + 1, std::size(sudpPins), sudpPins, CLSID_LegacyAmFilterCategory},
};

CFactoryTemplate g_Templates[] = {
	{sudFilter[0].strName, &__uuidof(CMpaDecFilter), CreateInstance<CMpaDecFilter>, nullptr, &sudFilter[0]},
	{L"CMpaDecPropertyPage", &__uuidof(CMpaDecSettingsWnd), CreateInstance<CInternalPropertyPageTempl<CMpaDecSettingsWnd> >},
};

int g_cTemplates{ static_cast<int>(std::size(g_Templates)) };

STDAPI DllRegisterServer() {
	return AMovieDllRegisterServer2(TRUE);
}

STDAPI DllUnregisterServer() {
	return AMovieDllRegisterServer2(FALSE);
}

//

#include "filters/filters/Filters.h"
#include "filters/ffmpeg_link_fix.h"

CFilterApp theApp;

#else

#include "DSUtil/Profile.h"

#endif

static const std::array<MPCSampleFormat, SAMPLE_FMT_NB> SamplefmtToMPC{
	SF_PCM16, // <-- SAMPLE_FMT_U8
	SF_PCM16, // <-- SAMPLE_FMT_S16
	SF_PCM32, // <-- SAMPLE_FMT_S32
	SF_FLOAT, // <-- SAMPLE_FMT_FLT
	SF_FLOAT, // <-- SAMPLE_FMT_DBL
	SF_PCM16, // <-- SAMPLE_FMT_U8P
	SF_PCM16, // <-- SAMPLE_FMT_S16P
	SF_PCM32, // <-- SAMPLE_FMT_S32P
	SF_FLOAT, // <-- SAMPLE_FMT_FLTP
	SF_FLOAT, // <-- SAMPLE_FMT_DBLP
	SF_PCM32, // <-- SAMPLE_FMT_S64
	SF_PCM32, // <-- SAMPLE_FMT_S64P
	SF_FLOAT, // <-- SAMPLE_FMT_DSD
	SF_PCM24, // <-- SAMPLE_FMT_S24
};

static const std::array<SampleFormat, sfcount> MPCtoSamplefmt{
	SAMPLE_FMT_S16, // <-- SF_PCM16
	SAMPLE_FMT_S24, // <-- SF_PCM24
	SAMPLE_FMT_S32, // <-- SF_PCM32
	SAMPLE_FMT_FLT  // <-- SF_FLOAT
};

CMpaDecFilter::CMpaDecFilter(const LPUNKNOWN lpunk, HRESULT* const phr)
	: CTransformFilter{L"CMpaDecFilter", lpunk, __uuidof(this)}
	, m_CodecId{AV_CODEC_ID_NONE}
	, m_buff{AV_INPUT_BUFFER_PADDING_SIZE, 32}
	, m_buffRA{AV_INPUT_BUFFER_PADDING_SIZE, 32}
	, m_JitterLimit{MAX_JITTER}
	, m_rtStartInput{INVALID_TIME}
	, m_rtStopInput{INVALID_TIME}
	, m_rtStartInputCache{INVALID_TIME}
	, m_rtStopInputCache{INVALID_TIME}
	, m_FFAudioDec{this}
{
	ASSERT(phr);
	*phr = S_OK;

	m_pInput = DNew CDeCSSInputPin(L"CDeCSSInputPin", this, phr, L"In");
	if (!m_pInput) {
		*phr = E_OUTOFMEMORY;
	}
	if (FAILED(*phr)) {
		return;
	}

	m_pOutput = DNew CTransformOutputPin(L"CTransformOutputPin", this, phr, L"Out");
	if (!m_pOutput) {
		*phr = E_OUTOFMEMORY;
	}
	if (FAILED(*phr)) {
		delete m_pInput, m_pInput = nullptr;
		return;
	}

	m_hdmi_bitstream.TrueHDMATState.packerMAT.SetCallback([this](std::uint8_t* data) {
		DeliverBitstream(data + BS_HEADER_SIZE, BS_MAT_FRAME_SIZE, m_rtStartInputCache, IEC61937_TRUEHD, 0, 0);
	});

	// read settings
#ifdef REGISTER_FILTER
	m_bSampleFmt[SF_PCM16] = true;
	m_bSampleFmt[SF_PCM24] = false;
	m_bSampleFmt[SF_PCM32] = false;
	m_bSampleFmt[SF_FLOAT] = false;

	CRegKey key;
	if (ERROR_SUCCESS == key.Open(HKEY_CURRENT_USER, OPT_REGKEY_MpaDec, KEY_READ)) {
		DWORD dw;
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPTION_SFormat_i16, dw)) {
			m_bSampleFmt[SF_PCM16] = !!dw;
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPTION_SFormat_i24, dw)) {
			m_bSampleFmt[SF_PCM24] = !!dw;
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPTION_SFormat_i32, dw)) {
			m_bSampleFmt[SF_PCM32] = !!dw;
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPTION_SFormat_flt, dw)) {
			m_bSampleFmt[SF_FLOAT] = !!dw;
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPTION_AVSYNC, dw)) {
			m_bAVSync = !!dw;
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPTION_DRC, dw)) {
			m_bDRC = !!dw;
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPTION_SPDIF_ac3, dw)) {
			m_bSPDIF[ac3] = !!dw;
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPTION_SPDIF_eac3, dw)) {
			m_bSPDIF[eac3] = !!dw;
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPTION_SPDIF_truehd, dw)) {
			m_bSPDIF[truehd] = !!dw;
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPTION_SPDIF_dts, dw)) {
			m_bSPDIF[dts] = !!dw;
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPTION_SPDIF_dtshd, dw)) {
			m_bSPDIF[dtshd] = !!dw;
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPTION_SPDIF_ac3enc, dw)) {
			m_bSPDIF[ac3enc] = !!dw;
		}
	}

	if (!(m_bSampleFmt[SF_PCM16] || m_bSampleFmt[SF_PCM24] || m_bSampleFmt[SF_PCM32] || m_bSampleFmt[SF_FLOAT])) {
		m_bSampleFmt[SF_PCM16] = true;
	}
#else
	CProfile& profile{ AfxGetProfile() };
	profile.ReadBool(OPT_SECTION_MpaDec, OPTION_AVSYNC, m_bAVSync);
	profile.ReadBool(OPT_SECTION_MpaDec, OPTION_DRC, m_bDRC);
	profile.ReadBool(OPT_SECTION_MpaDec, OPTION_SPDIF_ac3, m_bSPDIF[ac3]);
	profile.ReadBool(OPT_SECTION_MpaDec, OPTION_SPDIF_eac3, m_bSPDIF[eac3]);
	profile.ReadBool(OPT_SECTION_MpaDec, OPTION_SPDIF_truehd, m_bSPDIF[truehd]);
	profile.ReadBool(OPT_SECTION_MpaDec, OPTION_SPDIF_dts, m_bSPDIF[dts]);
	profile.ReadBool(OPT_SECTION_MpaDec, OPTION_SPDIF_dtshd, m_bSPDIF[dtshd]);
	profile.ReadBool(OPT_SECTION_MpaDec, OPTION_SPDIF_ac3enc, m_bSPDIF[ac3enc]);
#endif
}

CMpaDecFilter::~CMpaDecFilter()
{
	m_FFAudioDec.StreamFinish();
}

[[nodiscard]] STDMETHODIMP CMpaDecFilter::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	return
		QI(IMpaDecFilter)
		QI(IExFilterConfig)
		QI(ISpecifyPropertyPages)
		QI(ISpecifyPropertyPages2)
		__super::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] HRESULT CMpaDecFilter::EndOfStream() {
	CAutoLock cAutoLock(&m_csReceive);

	enum AVCodecID nCodecId { m_FFAudioDec.GetCodecId() };
	if (nCodecId != AV_CODEC_ID_NONE) {
		HRESULT hr{ static_cast<HRESULT>(S_OK) };
		if (!ProcessBitstream(nCodecId, hr, TRUE)) {
			ProcessFFmpeg(nCodecId, TRUE);
		}
	}

	return __super::EndOfStream();
}

[[nodiscard]] HRESULT CMpaDecFilter::BeginFlush() {
	m_bFlushing = TRUE;
	return __super::BeginFlush();
}

[[nodiscard]] HRESULT CMpaDecFilter::EndFlush() {
	CAutoLock cAutoLock(&m_csReceive);
	m_buff.Clear();
	m_FFAudioDec.FlushBuffers();
	m_Mixer.FlushBuffers();
	m_encbuff.clear();

	const HRESULT hr{ static_cast<HRESULT>(__super::EndFlush()) };
	m_bFlushing = FALSE;
	return hr;
}

[[nodiscard]] HRESULT CMpaDecFilter::NewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate) {
	CAutoLock cAutoLock(&m_csReceive);
	m_ps2_state.sync = false;
	m_hdmi_bitstream.Clear();

	m_bResync = TRUE;
	m_rtStart = 0; // LOOKATTHIS // reset internal timer?

	m_bNeedSyncPoint = m_FFAudioDec.NeedSyncPoint();

	m_dRate = dRate > 0.0 ? dRate : 1.0;

	m_DTSHDProfile = 0;
	m_bFallBackToPCM = false;

	m_bAtmos = false;

	m_bUpdateTimeCache = TRUE;

	return __super::NewSegment(tStart, tStop, dRate);
}

[[nodiscard]] HRESULT CMpaDecFilter::Receive(IMediaSample* const pIn){
	CAutoLock cAutoLock(&m_csReceive);

	AM_SAMPLE2_PROPERTIES* const pProps = m_pInput->SampleProps();
	if (pProps->dwStreamId != AM_STREAM_MEDIA) {
		return m_pOutput->Deliver(pIn);
	}

	AM_MEDIA_TYPE* pmt;
	if ((SUCCEEDED(pIn->GetMediaType(&pmt))) && pmt) {
		CMediaType mt(*pmt);
		m_pInput->SetMediaType(&mt);
		if (m_Subtype != pmt->subtype) {
			m_Subtype = pmt->subtype;
			m_CodecId = FindCodec(m_Subtype);
			m_bFallBackToPCM = false;
		}
		DeleteMediaType(pmt);
		pmt = nullptr;
	}

	if (m_bNeedBitstreamCheck) {
		m_bNeedBitstreamCheck = FALSE;
		m_bSPDIFForce48K = false;

		const auto wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(m_pInput->CurrentMediaType().Format()))) };

		if ((m_CodecId == AV_CODEC_ID_AC3) || (m_CodecId == AV_CODEC_ID_DTS) || (m_CodecId == AV_CODEC_ID_EAC3) || (m_CodecId == AV_CODEC_ID_TRUEHD) || (wfe->nChannels > 2)) {
			CComPtr<IPin> pPinRenderer;
			CComPtr<IPin> pPin{ m_pOutput };
			for (CComPtr<IBaseFilter> pBF{ this }; pBF = GetDownStreamFilter(pBF, pPin); pPin = GetFirstPin(pBF, PINDIR_OUTPUT)) {
				if (IsAudioWaveRenderer(pBF) && (SUCCEEDED(pPin->ConnectedTo(&pPinRenderer))) && pPinRenderer) {
					break;
				}
			}

			if (pPinRenderer) {
				CMediaType mtRenderer;
				if ((SUCCEEDED(pPinRenderer->ConnectionMediaType(&mtRenderer))) && mtRenderer.pbFormat) {
					CMediaType mtCheck;
					switch (m_CodecId) {
						case AV_CODEC_ID_AC3:
						case AV_CODEC_ID_DTS:
							if (!m_bBitstreamSupported[SPDIF]) {
								mtCheck = CreateMediaTypeSPDIF(wfe->nSamplesPerSec);
								m_bBitstreamSupported[SPDIF] = pPinRenderer->QueryAccept(&mtCheck) == S_OK;
							}

							if ((m_CodecId == AV_CODEC_ID_DTS) && !m_bBitstreamSupported[DTSHD]) {
								mtCheck = CreateMediaTypeHDMI(IEC61937_DTSHD);
								m_bBitstreamSupported[DTSHD] = pPinRenderer->QueryAccept(&mtCheck) == S_OK;
							}
							break;
						case AV_CODEC_ID_EAC3:
							if (!m_bBitstreamSupported[EAC3]) {
								mtCheck = CreateMediaTypeHDMI(IEC61937_EAC3);
								m_bBitstreamSupported[EAC3] = pPinRenderer->QueryAccept(&mtCheck) == S_OK;
							}
							break;
						case AV_CODEC_ID_TRUEHD:
						case AV_CODEC_ID_MLP:
							if (!m_bBitstreamSupported[TRUEHD]) {
								mtCheck = CreateMediaTypeHDMI(IEC61937_TRUEHD);
								m_bBitstreamSupported[TRUEHD] = pPinRenderer->QueryAccept(&mtCheck) == S_OK;
							}
							break;
					}

					if (!m_bBitstreamSupported[SPDIF] && (m_CodecId != AV_CODEC_ID_AC3) && (m_CodecId != AV_CODEC_ID_DTS) && (wfe->nChannels > 2)) {
						mtCheck = CreateMediaTypeSPDIF(wfe->nSamplesPerSec);
						m_bBitstreamSupported[SPDIF] = pPinRenderer->QueryAccept(&mtCheck) == S_OK;
						if (!m_bBitstreamSupported[SPDIF] && (wfe->nSamplesPerSec % 11025 == 0)) {
							mtCheck = CreateMediaTypeSPDIF(48000);
							m_bSPDIFForce48K = m_bBitstreamSupported[SPDIF] = pPinRenderer->QueryAccept(&mtCheck) == S_OK;
						}
					}

					pPinRenderer->QueryAccept(&mtRenderer);
				}
			}
		}
	}

	HRESULT hr{ static_cast<HRESULT>(S_OK) };
	BYTE* pDataIn{ nullptr };
	if (FAILED(hr = pIn->GetPointer(&pDataIn))) {
		return hr;
	}

	long len{ static_cast<long>(pIn->GetActualDataLength()) };
	// skip empty packet (StreamBufferSource can produce empty data)
	if (len == 0) {
		return S_OK;
	}

	(static_cast<CDeCSSInputPin*>(m_pInput))->StripPacket(pDataIn, len);

	REFERENCE_TIME rtStart{ INVALID_TIME }, rtStop{ INVALID_TIME };
	hr = pIn->GetTime(&rtStart, &rtStop);

#if 0
	if (SUCCEEDED(hr)) {
		DLog(L"CMpaDecFilter::Receive(): [%10I64d => %10I64d], %I64d", rtStart, rtStop, rtStop - rtStart);
	} else {
		DLog(L"CMpaDecFilter::Receive(): frame without timestamp");
	}
#endif

	if ((pIn->IsDiscontinuity() == S_OK)
			|| (m_bNeedSyncPoint && (S_OK == pIn->IsSyncPoint()))) {
		DLog(L"CMpaDecFilter::Receive() : Discontinuity, flushing decoder");
		m_buff.Clear();
		m_FFAudioDec.FlushBuffers();
		m_Mixer.FlushBuffers();
		m_encbuff.clear();
		m_bDiscontinuity = TRUE;
		m_bResync = TRUE;
		if (FAILED(hr)) {
			DLog(L"    -> Discontinuity without timestamp");
		}

		if (m_bNeedSyncPoint && (pIn->IsSyncPoint() == S_OK)) {
			DLog(L"    -> Got SyncPoint, resuming decoding");
			m_bNeedSyncPoint = FALSE;
		}
	}

	if (m_bResync && SUCCEEDED(hr)) {
		DLog(L"CMpaDecFilter::Receive() : Resync Request - [%I64d -> %I64d], buffer : %Iu", m_rtStart, rtStart, m_buff.Size());

		if ((m_rtStart != INVALID_TIME) && (rtStart != m_rtStart)) {
			m_bDiscontinuity = TRUE;
		}

		m_rtStart = rtStart;
		m_rtStartInputCache = INVALID_TIME;
		m_dStartOffset = 0.0;
		m_bResync = FALSE;
		m_bResyncTimestamp = TRUE;
	}

	m_rtStartInput = SUCCEEDED(hr) ? rtStart : INVALID_TIME;
	m_rtStopInput = SUCCEEDED(hr) ? rtStop : INVALID_TIME;

	m_buff.Append(pDataIn, len);

	if (m_CodecId != AV_CODEC_ID_NONE) {
		if (ProcessBitstream(m_CodecId, hr)) {
			return hr;
		}
		return ProcessFFmpeg(m_CodecId);
	}

	if (m_Subtype == MEDIASUBTYPE_DVD_LPCM_AUDIO) {
		hr = ProcessDvdLPCM();
	} else if (m_Subtype == MEDIASUBTYPE_HDMV_LPCM_AUDIO) {
		hr = ProcessHdmvLPCM();
	} else if (m_Subtype == MEDIASUBTYPE_PS2_PCM) {
		hr = ProcessPS2PCM();
	} else if (m_Subtype == MEDIASUBTYPE_PS2_ADPCM) {
		hr = ProcessPS2ADPCM();
	} else if ((m_Subtype == MEDIASUBTYPE_PCM_NONE) ||
			   (m_Subtype == MEDIASUBTYPE_PCM_RAW)) {
		hr = ProcessPCMraw();
	} else if ((m_Subtype == MEDIASUBTYPE_PCM_TWOS) ||
			   (m_Subtype == MEDIASUBTYPE_PCM_IN24) ||
			   (m_Subtype == MEDIASUBTYPE_PCM_IN32)) {
		hr = ProcessPCMintBE();
	} else if (m_Subtype == MEDIASUBTYPE_PCM_SOWT) {
		hr = ProcessPCMintLE();
	} else if ((m_Subtype == MEDIASUBTYPE_PCM_FL32) ||
			   (m_Subtype == MEDIASUBTYPE_PCM_FL64)) {
		hr = ProcessPCMfloatBE();
	} else if (m_Subtype == MEDIASUBTYPE_IEEE_FLOAT) {
		hr = ProcessPCMfloatLE();
	}

	return hr;
}

[[nodiscard]] HRESULT CMpaDecFilter::CompleteConnect(const PIN_DIRECTION direction, IPin * const pReceivePin){
	if (direction == PINDIR_OUTPUT) {
		m_bHasVideo = HasMediaType(m_pGraph, MEDIATYPE_Video) || HasMediaType(m_pGraph, MEDIASUBTYPE_MPEG2_VIDEO);
	}
	else if (direction == PINDIR_INPUT) {
		CMediaType mt;
		if (S_OK == pReceivePin->ConnectionMediaType(&mt)) {
			m_Subtype = mt.subtype;
			m_CodecId = FindCodec(m_Subtype);
			m_bNeedBitstreamCheck = TRUE;
		}
	}

	return __super::CompleteConnect(direction, pReceivePin);
}

void CMpaDecFilter::UpdateCacheTimeStamp() {
	m_rtStartInputCache = m_rtStartInput;
	m_rtStopInputCache = m_rtStopInput;
	m_rtStartInput = m_rtStopInput = INVALID_TIME;
	m_bUpdateTimeCache = FALSE;
}

void CMpaDecFilter::ClearCacheTimeStamp() {
	m_rtStartInputCache = INVALID_TIME;
	m_bUpdateTimeCache = TRUE;
}

BOOL CMpaDecFilter::ProcessBitstream(const enum AVCodecID nCodecId, HRESULT& hr, const BOOL bEOF/* = FALSE*/)
{
	if (m_bFallBackToPCM) {
		return FALSE;
	}

	if (m_bBitstreamSupported[SPDIF]) {
		if (GetSPDIF(ac3) && (nCodecId == AV_CODEC_ID_AC3)) {
			hr = bEOF ? S_OK : ProcessAC3_SPDIF();
			return TRUE;
		}
		if (GetSPDIF(dts) && (nCodecId == AV_CODEC_ID_DTS)) {
			hr = ProcessDTS_SPDIF(bEOF);
			return m_bFallBackToPCM ? FALSE : TRUE;
		}
	}

	if (m_bBitstreamSupported[EAC3] && GetSPDIF(eac3) && (nCodecId == AV_CODEC_ID_EAC3)) {
		hr = ProcessEAC3_SPDIF(bEOF);
		return TRUE;
	}

	if (m_bBitstreamSupported[TRUEHD] && GetSPDIF(truehd) && ((nCodecId == AV_CODEC_ID_TRUEHD) || (nCodecId == AV_CODEC_ID_MLP))) {
		hr = bEOF ? S_OK : (nCodecId == AV_CODEC_ID_TRUEHD ? ProcessTrueHD_SPDIF() : ProcessMLP_SPDIF());
		return TRUE;
	}

	return FALSE;
}

[[nodiscard]] HRESULT CMpaDecFilter::ProcessDvdLPCM() {
	WAVEFORMATEX* const wfein{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(m_pInput->CurrentMediaType().Format()))) };
	const unsigned channels{ static_cast<unsigned>(wfein->nChannels) };
	if ((channels < 1) || (channels > 8)) {
		return E_FAIL;
	}

	unsigned src_size{ static_cast<unsigned>(m_buff.Size()) };
	unsigned dst_size{ 0U };
	SampleFormat out_sf{ SAMPLE_FMT_NONE };

	if (wfein->cbSize == 8) {
		DVDALPCMFORMAT* const fmt{ reinterpret_cast<DVDALPCMFORMAT*>(const_cast<void*>(static_cast<const void*>(wfein))) };
		if (fmt->GroupAssignment > 20) {
			return E_FAIL;
		}
		DVDA_INFO a;
		a.groupassign = fmt->GroupAssignment;
		a.channels1   = CountBits(s_scmap_dvda[a.groupassign].layout1);
		a.samplerate1 = fmt->wfe.nSamplesPerSec;
		a.bitdepth1   = fmt->wfe.wBitsPerSample;
		a.channels2   = CountBits(s_scmap_dvda[a.groupassign].layout2);
		a.samplerate2 = fmt->nSamplesPerSec2;
		a.bitdepth2   = fmt->wBitsPerSample2;
		ASSERT(a.channels1 + a.channels2 == channels);
		const DWORD layout{ static_cast<DWORD>(s_scmap_dvda[a.groupassign].layout1 | s_scmap_dvda[a.groupassign].layout2) };

		const auto dst{ DecodeDvdaLPCM(dst_size, out_sf, m_buff.Data(), src_size, a) };
		if (out_sf == SAMPLE_FMT_NONE) {
			return E_FAIL;
		}
		if (!dst) {
			return S_FALSE;
		}

		m_buff.RemoveHead(m_buff.Size() - src_size);
		DLogIf(src_size > 0, L"ProcessDvdLPCM(): %u bytes not processed", src_size);

		return Deliver(dst.get(), dst_size, m_rtStartInput, out_sf, wfein->nSamplesPerSec, channels, layout);
	}
	else {
		const auto dst{ DecodeDvdLPCM(dst_size, out_sf, m_buff.Data(), src_size, channels, wfein->wBitsPerSample) };
		if (out_sf == SAMPLE_FMT_NONE) {
			return E_FAIL;
		}
		if (!dst) {
			return S_FALSE;
		}

		m_buff.RemoveHead(m_buff.Size() - src_size);
		DLogIf(src_size > 0, L"ProcessDvdLPCM(): %u bytes not processed", src_size);

		return Deliver(dst.get(), dst_size, m_rtStartInput, out_sf, wfein->nSamplesPerSec, channels);
	}
}

HRESULT CMpaDecFilter::ProcessHdmvLPCM() // Blu ray LPCM
{
	WAVEFORMATEX_HDMV_LPCM* const wfein{ reinterpret_cast<WAVEFORMATEX_HDMV_LPCM*>(const_cast<void*>(static_cast<const void*>(m_pInput->CurrentMediaType().Format()))) };
	if ((wfein->channel_conf >= std::size(s_scmap_hdmv)) || (!s_scmap_hdmv[wfein->channel_conf].layout)) {
		return E_FAIL;
	}

	unsigned src_size{ static_cast<unsigned>(m_buff.Size()) };
	unsigned dst_size{ 0U };
	SampleFormat out_sf{ SAMPLE_FMT_NONE };
	const auto dst{ DecodeHdmvLPCM(dst_size, out_sf, m_buff.Data(), src_size, wfein->nChannels, wfein->wBitsPerSample, wfein->channel_conf) };
	if (out_sf == SAMPLE_FMT_NONE) {
		return E_FAIL;
	}
	if (!dst) {
		return S_FALSE;
	}

	m_buff.RemoveHead(m_buff.Size() - src_size);
	DLogIf(src_size > 0, L"ProcessHdmvLPCM(): %u bytes not processed", src_size);

	return Deliver(dst.get(), dst_size, m_rtStartInput, out_sf, wfein->nSamplesPerSec, wfein->nChannels, s_scmap_hdmv[wfein->channel_conf].layout);
}

HRESULT CMpaDecFilter::ProcessFFmpeg(const enum AVCodecID nCodecId, const BOOL bEOF/* = FALSE*/)
{
	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	if (m_FFAudioDec.GetCodecId() == AV_CODEC_ID_NONE) {
		if (m_FFAudioDec.Init(nCodecId, &m_pInput->CurrentMediaType())) {
			m_FFAudioDec.SetDRC(GetDynamicRangeControl());
		} else {
			return S_OK;
		}
	} else if (m_FFAudioDec.NeedReinit()) {
		if (!m_FFAudioDec.Init(nCodecId, nullptr)) {
			return S_OK;
		}
	}

	if (bEOF) {
		hr = m_FFAudioDec.SendData(nullptr, 0);
		if (hr == S_OK) {
			SampleFormat samplefmt{ SAMPLE_FMT_NONE };

			REFERENCE_TIME rtStart{ INVALID_TIME };
			std::size_t decodedSize{ 0U };
			while (S_OK == (hr = m_FFAudioDec.ReceiveData(m_FFAudioDecodedBuffer, decodedSize, samplefmt, rtStart))) {
				if (decodedSize) {
					hr = Deliver(m_FFAudioDecodedBuffer.data(), decodedSize, rtStart, samplefmt,
								 m_FFAudioDec.GetSampleRate(), m_FFAudioDec.GetChannels(), m_FFAudioDec.GetChannelMask());
				}
			}
		}

		return S_OK;
	}

	BYTE* const base = m_buff.Data();
	BYTE* end{ base + m_buff.Size() };
	BYTE* p{ base };

	// RealAudio
	bool isRA{ false };
	if ((nCodecId == AV_CODEC_ID_ATRAC3) || (nCodecId == AV_CODEC_ID_COOK) || (nCodecId == AV_CODEC_ID_SIPR)) {
		hr = m_FFAudioDec.RealPrepare(p, static_cast<int>(end - p), m_buffRA);
		if (hr == S_OK) {
			p = m_buffRA.Data();
			end = p + m_buffRA.Size();
			isRA = true;

			m_rtStartInput = m_rtStartInputCache;
			m_rtStartInputCache = AV_NOPTS_VALUE;
		} else if (hr == E_FAIL) {
			if (m_rtStartInputCache == INVALID_TIME) {
				m_rtStartInputCache = m_rtStartInput;
			}
			return S_OK;
		} else {
			// trying continue decoding without any pre-processing ...
		}
	}

	while (p < end) {
		int out_size{ 0 };

		hr = m_FFAudioDec.SendData(p, static_cast<int>(end - p), &out_size);
		if (S_OK == hr) {
			SampleFormat samplefmt{ SAMPLE_FMT_NONE };

			REFERENCE_TIME rtStart{ INVALID_TIME };
			std::size_t decodedSize{ 0U };
			while (S_OK == (hr = m_FFAudioDec.ReceiveData(m_FFAudioDecodedBuffer, decodedSize, samplefmt, rtStart))) {
				if (decodedSize) {
					hr = Deliver(m_FFAudioDecodedBuffer.data(), decodedSize, rtStart, samplefmt,
								 m_FFAudioDec.GetSampleRate(), m_FFAudioDec.GetChannels(), m_FFAudioDec.GetChannelMask());
				}
			}
		} else {
			m_bResync = TRUE;
			if (!out_size && (hr == E_FAIL)) {
				m_buff.Clear();
				return S_OK;
			}
		}

		p += out_size;
	}

	if (isRA) { // RealAudio
		p = base + m_buffRA.Size();
		end = base + m_buff.Size();
	}

	m_buff.RemoveHead(p - base);

	return S_OK;
}

[[nodiscard]] HRESULT CMpaDecFilter::ProcessAC3_SPDIF() {
	HRESULT hr;

	BYTE* const base = m_buff.Data();
	BYTE* const end{ base + m_buff.Size() };
	BYTE* p{ base };

	while (p + 8 <= end) { // 8 =  AC3 header size + 1
		audioframe_t aframe;
		const int size{ static_cast<int>(ParseAC3Header(p, &aframe)) };

		if (size == 0) {
			++p;
			continue;
		}

		if (m_bUpdateTimeCache) {
			UpdateCacheTimeStamp();
		}

		if (p + size > end) {
			break;
		}

		if (FAILED(hr = DeliverBitstream(p, size, m_rtStartInputCache, IEC61937_AC3, aframe.samplerate, 1536))) {
			return hr;
		}

		p += size;
	}

	m_buff.RemoveHead(p - base);

	return S_OK;
}

HRESULT CMpaDecFilter::ProcessEAC3_SPDIF(const BOOL bEOF/* = FALSE*/)
{
	HRESULT hr{ static_cast<HRESULT>(S_OK) };
	m_hdmi_bitstream.buf.resize(61440); // the first time the memory is allocated, then the size is only checked

	auto DeliverPacket { [&] {
		hr = DeliverBitstream(m_hdmi_bitstream.buf.data(), m_hdmi_bitstream.size, m_rtStartInputCache, IEC61937_EAC3, m_hdmi_bitstream.EAC3State.samplerate, m_hdmi_bitstream.EAC3State.samples * m_hdmi_bitstream.EAC3State.repeat);
		m_hdmi_bitstream.size = 0;

		m_hdmi_bitstream.EAC3State.count      = 0;
		m_hdmi_bitstream.EAC3State.repeat     = 0;
		m_hdmi_bitstream.EAC3State.samples    = 0;
		m_hdmi_bitstream.EAC3State.samplerate = 0;
	}};

	if (bEOF) {
		if (m_hdmi_bitstream.EAC3State.Ready()) {
			DeliverPacket();
		}
		return hr;
	}

	BYTE* const base = m_buff.Data();
	BYTE* const end{ base + m_buff.Size() };
	BYTE* p{ base };

	while (p + 8 <= end) {
		audioframe_t aframe;
		int size{ static_cast<int>(ParseEAC3Header(p, &aframe, !m_hdmi_bitstream.EAC3State.sync ? end - p : 0)) };
		if (size && !m_hdmi_bitstream.EAC3State.sync) {
			m_hdmi_bitstream.EAC3State.sync = true;
			m_bAtmos = aframe.param2 == 1;
		}

		bool bAC3Frame{ false };
		if (size == 0) {
			size = ParseAC3Header(p, &aframe);
			if (size == 0) {
				++p;
				continue;
			}

			bAC3Frame = true;
			aframe.param1 = EAC3_FRAME_TYPE_INDEPENDENT;
		}

		if ((aframe.param1 == EAC3_FRAME_TYPE_INDEPENDENT) && m_hdmi_bitstream.EAC3State.Ready()) {
			DeliverPacket();
			if (FAILED(hr)) {
				return hr;
			}
		}

		if ((m_hdmi_bitstream.EAC3State.count == 0) && (aframe.param1 == EAC3_FRAME_TYPE_DEPENDENT)) {
			DLog(L"CMpaDecFilter::ProcessEAC3_SPDIF() : Ignoring dependent frame without independent frame.");
			p += size;
			continue;
		}

		if (m_bUpdateTimeCache) {
			UpdateCacheTimeStamp();
		}

		if (p + size > end) {
			break;
		}

		static const std::array<std::uint8_t, 4U> eac3_repeat{6, 3, 2, 1};
		int repeat{ 1 };
		if (!bAC3Frame && ((p[4] & 0xc0) != 0xc0)) { /* fscod */
			repeat = eac3_repeat[(p[4] & 0x30) >> 4]; /* numblkscod */
		}

		if (aframe.param1 == EAC3_FRAME_TYPE_INDEPENDENT) {
			++m_hdmi_bitstream.EAC3State.count;
			if (!m_hdmi_bitstream.EAC3State.repeat) {
				m_hdmi_bitstream.EAC3State.repeat = repeat;
				m_hdmi_bitstream.EAC3State.samples = aframe.samples;
				m_hdmi_bitstream.EAC3State.samplerate = aframe.samplerate;
			}
		}

		if (m_hdmi_bitstream.size + size <= BS_EAC3_SIZE - BS_HEADER_SIZE) {
			std::memcpy(m_hdmi_bitstream.buf.data() + m_hdmi_bitstream.size, p, size);
			m_hdmi_bitstream.size += size;
		} else {
			ASSERT(0);
		}
		p += size;
	}

	m_buff.RemoveHead(p - base);

	return S_OK;
}

static const std::array<BYTE, 20U> mat_start_code{ 0x07, 0x9E, 0x00, 0x03, 0x84, 0x01, 0x01, 0x01, 0x80, 0x00, 0x56, 0xA5, 0x3B, 0xF4, 0x81, 0x83, 0x49, 0x80, 0x77, 0xE0 };
static const std::array<BYTE, 12U> mat_middle_code{ 0xC3, 0xC1, 0x42, 0x49, 0x3B, 0xFA, 0x82, 0x83, 0x49, 0x80, 0x77, 0xE0 };
static const std::array<BYTE, 24U> mat_end_code{ 0xC3, 0xC2, 0xC0, 0xC4, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x97, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };

[[nodiscard]] HRESULT CMpaDecFilter::MATDeliverPacket() {
	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	if (m_hdmi_bitstream.size > 0) {
		ASSERT(m_hdmi_bitstream.size == BS_MAT_TRUEHD_SIZE);

		// Deliver MAT packet
		hr = DeliverBitstream(m_hdmi_bitstream.buf.data() + BS_HEADER_SIZE, BS_MAT_FRAME_SIZE, m_rtStartInputCache, IEC61937_TRUEHD, 0, 0);
		m_hdmi_bitstream.size = 0;
	}

	return hr;
}

[[nodiscard]] HRESULT CMpaDecFilter::ProcessTrueHD_SPDIF() {
	m_hdmi_bitstream.buf.resize(61440); // the first time the memory is allocated, then the size is only checked

	BYTE* const base = m_buff.Data();
	BYTE* const end{ base + m_buff.Size() };
	BYTE* p{ base };

	while (p + 16 <= end) {
		bool syncFrame{ false };
		audioframe_t aframe;
		int size{ static_cast<int>(ParseMLPHeader(p, &aframe)) };
		if (size > 0) {
			// sync frame
			m_bAtmos = aframe.param3 == 1;
			m_hdmi_bitstream.TrueHDMATState.sync = syncFrame = true;
		} else {
			int ac3size{ static_cast<int>(ParseAC3Header(p)) };
			if (ac3size == 0) {
				ac3size = ParseEAC3Header(p);
			}
			if (ac3size > 0) {
				if (p + ac3size > end) {
					break;
				}
				p += ac3size;
				continue; // skip ac3 frames
			}
		}

		if ((size == 0) && m_hdmi_bitstream.TrueHDMATState.sync) {
			// get not sync frame size
			size = ((p[0] << 8 | p[1]) & 0xfff) * 2;
		}

		if (size < BS_HEADER_SIZE) {
			++p;
			continue;
		}

		if (m_bUpdateTimeCache) {
			UpdateCacheTimeStamp();
		}

		if (p + size > end) {
			break;
		}

		m_hdmi_bitstream.TrueHDMATState.packerMAT.PackTrueHD(p, size, syncFrame);

		p += size;
	}

	m_buff.RemoveHead(p - base);

	return S_OK;
}

[[nodiscard]] HRESULT CMpaDecFilter::ProcessMLP_SPDIF() {
	m_hdmi_bitstream.buf.resize(61440); // the first time the memory is allocated, then the size is only checked

	BYTE* const base = m_buff.Data();
	BYTE* const end{ base + m_buff.Size() };
	BYTE* p{ base };

	while (p + 16 <= end) {
		audioframe_t aframe;
		int size{ static_cast<int>(ParseMLPHeader(p, &aframe)) };
		if (size > 0) {
			// sync frame
			m_hdmi_bitstream.TrueHDMATState.sync = true;
		}

		if ((size == 0) && m_hdmi_bitstream.TrueHDMATState.sync) {
			// get not sync frame size
			size = ((p[0] << 8 | p[1]) & 0xfff) * 2;
		}

		if (size < BS_HEADER_SIZE) {
			++p;
			continue;
		}

		if (m_bUpdateTimeCache) {
			UpdateCacheTimeStamp();
		}

		if (p + size > end) {
			break;
		}

		++m_hdmi_bitstream.count;
		if (m_hdmi_bitstream.count == 1) {
			// skip 8 header bytes and write MAT start code
			std::memcpy(m_hdmi_bitstream.buf.data() + BS_HEADER_SIZE, mat_start_code.data(), sizeof(mat_start_code));
			m_hdmi_bitstream.size = BS_HEADER_SIZE + sizeof(mat_start_code);
		} else if (m_hdmi_bitstream.count == 13) {
			// write the MAT middle code
			std::memcpy(m_hdmi_bitstream.buf.data() + (BS_HEADER_SIZE + BS_MAT_FRAME_SIZE) / 2, mat_middle_code.data(), sizeof(mat_middle_code));
			m_hdmi_bitstream.size = (BS_HEADER_SIZE + BS_MAT_FRAME_SIZE) / 2 + sizeof(mat_middle_code);
		}

		if (m_hdmi_bitstream.size + size <= m_hdmi_bitstream.count * BS_MAT_OFFSET) {
			std::memcpy(m_hdmi_bitstream.buf.data() + m_hdmi_bitstream.size, p, size);
			m_hdmi_bitstream.size += size;
			std::memset(m_hdmi_bitstream.buf.data() + m_hdmi_bitstream.size, 0, m_hdmi_bitstream.count * BS_MAT_OFFSET - m_hdmi_bitstream.size);
			m_hdmi_bitstream.size = m_hdmi_bitstream.count * BS_MAT_OFFSET;
		} else {
			ASSERT(0);
		}
		p += size;

		if (m_hdmi_bitstream.count < 24) {
			continue;
		}

		// write the MAT end code
		std::memcpy(m_hdmi_bitstream.buf.data() + BS_MAT_TRUEHD_LIMIT, mat_end_code.data(), sizeof(mat_end_code));

		const HRESULT hr{ static_cast<HRESULT>(MATDeliverPacket()) };
		m_hdmi_bitstream.count = 0;
		if (FAILED(hr)) {
			return hr;
		}
	}

	m_buff.RemoveHead(p - base);

	return S_OK;
}

HRESULT CMpaDecFilter::ProcessDTS_SPDIF(const BOOL bEOF/* = FALSE*/)
{
	HRESULT hr;

	BYTE* const base = m_buff.Data();
	BYTE* const end{ base + m_buff.Size() };
	BYTE* p{ base };

	const BOOL bUseDTSHDBitstream{ static_cast<BOOL>(GetSPDIF(dtshd) && m_bBitstreamSupported[DTSHD]) };

	while (p + 16 <= end) {
		audioframe_t aframe;
		const int size{ static_cast<int>(ParseDTSHeader(p, &aframe)) };
		if (size == 0) {
			if (!m_DTSHDProfile) {
				const auto sizehd{ ParseDTSHDHeader(p) };
				if (sizehd) {
					if (p + sizehd <= end) {
						audioframe_t dtshdaframe;
						ParseDTSHDHeader(p, sizehd, &dtshdaframe);
						m_DTSHDProfile = dtshdaframe.param2;
						if (m_DTSHDProfile == DCA_PROFILE_EXPRESS) {
							DLog(L"CMpaDecFilter::ProcessDTS_SPDIF() : DTS Express is not supported, fallback to PCM decoding");
							m_bFallBackToPCM = true;
							return S_OK;
						}
					} else {
						break;
					}
				}
			}

			++p;
			continue;
		}

		if (m_bUpdateTimeCache) {
			UpdateCacheTimeStamp();
		}

		int sizehd{ 0 };
		if (p + size + 16 <= end) {
			sizehd = ParseDTSHDHeader(p + size);
			if (sizehd
					&& !m_DTSHDProfile
					&& (p + size + sizehd <= end)) {
				audioframe_t dtshdaframe;
				ParseDTSHDHeader(p + size, sizehd, &dtshdaframe);
				m_DTSHDProfile = dtshdaframe.param2;
			}
		} else if (!bEOF){
			break; // need more data for check DTS-HD syncword
		}

		if (p + size + sizehd > end) {
			if (bEOF && !bUseDTSHDBitstream && (p + size <= end)) {
				sizehd = 0;
			} else {
				break;
			}
		}

		const bool usehdmi{ static_cast<bool>(sizehd && bUseDTSHDBitstream) };
		if (usehdmi) {
			if (FAILED(hr = DeliverBitstream(p, size + sizehd, m_rtStartInputCache, IEC61937_DTSHD, aframe.samplerate, aframe.samples))) {
				return hr;
			}
		} else {
			if (size > BS_DTS_SIZE) {
				DLog(L"CMpaDecFilter::ProcessDTS_SPDIF() : DTS bitrate is too high, fallback to PCM decoding");
				m_bFallBackToPCM = true;
				return S_OK;
			}

			BYTE type;
			switch (aframe.samples) {
				case  512:
					type = IEC61937_DTS1;
					break;
				case 1024:
					type = IEC61937_DTS2;
					break;
				case 2048:
					type = IEC61937_DTS3;
					break;
				default:
					DLog(L"CMpaDecFilter:ProcessDTS_SPDIF() - framelength is not supported");
					return E_FAIL;
			}
			if (FAILED(hr = DeliverBitstream(p, size, m_rtStartInputCache, type, aframe.samplerate >> aframe.param2, aframe.samples))) {
				return hr;
			}
		}

		p += (size + sizehd);
	}

	m_buff.RemoveHead(p - base);

	return S_OK;
}

HRESULT CMpaDecFilter::ProcessPCMraw() //'raw '
{
	WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(m_pInput->CurrentMediaType().Format()))) };
	const std::size_t size{ static_cast<std::size_t>(m_buff.Size()) };
	const std::size_t nSamples{ static_cast<std::size_t>(size * 8 / wfe->wBitsPerSample) };

	SampleFormat out_sf{ SAMPLE_FMT_NONE };
	const auto outBuff{ std::make_unique<std::uint8_t[]>(size) };

	switch (wfe->wBitsPerSample) {
		case 8: // unsigned 8-bit
			out_sf = SAMPLE_FMT_U8;
			std::memcpy(outBuff.get(), m_buff.Data(), size);
		break;
		case 16: { // signed big-endian 16-bit
			out_sf = SAMPLE_FMT_S16;
			std::uint16_t* const pIn{ reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(m_buff.Data()))) };
			std::uint16_t* const pOut{ reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(outBuff.get()))) };

			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				pOut[i] = _byteswap_ushort(pIn[i]);
			}
		}
		break;
	}

	HRESULT hr;
	if (S_OK != (hr = Deliver(outBuff.get(), size, m_rtStartInput, out_sf, wfe->nSamplesPerSec, wfe->nChannels))) {
		return hr;
	}

	m_buff.Clear();
	return S_OK;
}

HRESULT CMpaDecFilter::ProcessPCMintBE() // 'twos', big-endian 'in24' and 'in32'
{
	WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(m_pInput->CurrentMediaType().Format()))) };
	const std::size_t nSamples{ static_cast<std::size_t>(m_buff.Size() * 8 / wfe->wBitsPerSample) };

	SampleFormat out_sf{ SAMPLE_FMT_NONE };
	const std::size_t outSize{ static_cast<std::size_t>(nSamples * (wfe->wBitsPerSample <= 16 ? 2 : 4)) }; // convert to 16 and 32-bit
	const auto outBuff{ std::make_unique<std::uint8_t[]>(outSize) };

	switch (wfe->wBitsPerSample) {
		case 8: { //signed 8-bit
			out_sf = SAMPLE_FMT_S16;
			std::int8_t* const pIn{ reinterpret_cast<std::int8_t*>(const_cast<void*>(static_cast<const void*>(m_buff.Data()))) };
			std::int16_t* const pOut{ reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>(outBuff.get()))) };

			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				pOut[i] = static_cast<std::int16_t>(pIn[i]) << 8;
			}
		}
		break;
		case 16: { // signed big-endian 16-bit
			out_sf = SAMPLE_FMT_S16;
			std::uint16_t* const pIn{ reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(m_buff.Data()))) }; // signed take as an unsigned to shift operations.
			std::uint16_t* const pOut{ reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(outBuff.get()))) };

			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				pOut[i] = _byteswap_ushort(pIn[i]);
			}
		}
		break;
		case 24: { // signed big-endian 24-bit
			out_sf = SAMPLE_FMT_S32;
			std::uint8_t* const pIn{ reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(m_buff.Data()))) };
			std::uint32_t* const pOut{ reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(outBuff.get()))) };

			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				pOut[i] = static_cast<std::uint32_t>(pIn[3 * i])     << 24 |
						  static_cast<std::uint32_t>(pIn[3 * i + 1]) << 16 |
						  static_cast<std::uint32_t>(pIn[3 * i + 2]) << 8;
			}
		}
		break;
		case 32: { // signed big-endian 32-bit
			out_sf = SAMPLE_FMT_S32;
			std::uint32_t* const pIn{ reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(m_buff.Data()))) }; // signed take as an unsigned to shift operations.
			std::uint32_t* const pOut{ reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(outBuff.get()))) };

			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				pOut[i] = _byteswap_ulong(pIn[i]);
			}
		}
		break;
	}

	HRESULT hr;
	if (S_OK != (hr = Deliver(outBuff.get(), outSize, m_rtStartInput, out_sf, wfe->nSamplesPerSec, wfe->nChannels))) {
		return hr;
	}

	m_buff.Clear();
	return S_OK;
}

HRESULT CMpaDecFilter::ProcessPCMintLE() // 'sowt', little-endian 'in24' and 'in32'
{
	WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(m_pInput->CurrentMediaType().Format()))) };
	const std::size_t nSamples{ static_cast<std::size_t>(m_buff.Size() * 8 / wfe->wBitsPerSample) };

	SampleFormat out_sf{ SAMPLE_FMT_NONE };
	const std::size_t outSize{ static_cast<std::size_t>(nSamples * (wfe->wBitsPerSample <= 16 ? 2 : 4)) }; // convert to 16 and 32-bit
	const auto outBuff{ std::make_unique<std::uint8_t[]>(outSize) };

	switch (wfe->wBitsPerSample) {
		case 8: { //signed 8-bit
			out_sf = SAMPLE_FMT_S16;
			std::int8_t* const pIn{ reinterpret_cast<std::int8_t*>(const_cast<void*>(static_cast<const void*>(m_buff.Data()))) };
			std::int16_t* const pOut{ reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>(outBuff.get()))) };

			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				pOut[i] = static_cast<std::int16_t>(pIn[i]) << 8;
			}
		}
		break;
		case 16: // signed little-endian 16-bit
			out_sf = SAMPLE_FMT_S16;
			std::memcpy(outBuff.get(), m_buff.Data(), outSize);
			break;
		case 24: // signed little-endian 24-bit
			out_sf = SAMPLE_FMT_S32;
			convert_int24_to_int32(reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>(outBuff.get()))), reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(m_buff.Data()))), nSamples);
			break;
		case 32: // signed little-endian 32-bit
			out_sf = SAMPLE_FMT_S32;
			std::memcpy(outBuff.get(), m_buff.Data(), outSize);
			break;
	}

	HRESULT hr;
	if (S_OK != (hr = Deliver(outBuff.get(), outSize, m_rtStartInput, out_sf, wfe->nSamplesPerSec, wfe->nChannels))) {
		return hr;
	}

	m_buff.Clear();
	return S_OK;
}

HRESULT CMpaDecFilter::ProcessPCMfloatBE() // big-endian 'fl32' and 'fl64'
{
	WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(m_pInput->CurrentMediaType().Format()))) };
	const std::size_t size{ static_cast<std::size_t>(m_buff.Size()) };
	const std::size_t nSamples{ static_cast<std::size_t>(size * 8 / wfe->wBitsPerSample) };

	SampleFormat out_sf{ SAMPLE_FMT_NONE };
	const auto outBuff{ std::make_unique<std::uint8_t[]>(size) };

	switch (wfe->wBitsPerSample) {
		case 32: {
			out_sf = SAMPLE_FMT_FLT;
			std::uint32_t* const pIn{ reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(m_buff.Data()))) };
			std::uint32_t* const pOut{ reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(outBuff.get()))) };
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				pOut[i] = _byteswap_ulong(pIn[i]);
			}
		}
		break;
		case 64: {
			out_sf = SAMPLE_FMT_DBL;
			std::uint64_t* const pIn{ reinterpret_cast<std::uint64_t*>(const_cast<void*>(static_cast<const void*>(m_buff.Data()))) };
			std::uint64_t* const pOut{ reinterpret_cast<std::uint64_t*>(const_cast<void*>(static_cast<const void*>(outBuff.get()))) };
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				pOut[i] = _byteswap_uint64(pIn[i]);
			}
		}
		break;
	}

	HRESULT hr;
	if (S_OK != (hr = Deliver(outBuff.get(), size, m_rtStartInput, out_sf, wfe->nSamplesPerSec, wfe->nChannels))) {
		return hr;
	}

	m_buff.Clear();
	return S_OK;
}

HRESULT CMpaDecFilter::ProcessPCMfloatLE() // little-endian 'fl32' and 'fl64'
{
	WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(m_pInput->CurrentMediaType().Format()))) };
	const std::size_t size{ static_cast<std::size_t>(m_buff.Size()) };

	SampleFormat out_sf{ SAMPLE_FMT_NONE };
	const auto outBuff{ std::make_unique<std::uint8_t[]>(size) };

	switch (wfe->wBitsPerSample) {
		case 32:
			out_sf = SAMPLE_FMT_FLT;
			break;
		case 64:
			out_sf = SAMPLE_FMT_DBL;
			break;
	}
	std::memcpy(outBuff.get(), m_buff.Data(), size);

	HRESULT hr;
	if (S_OK != (hr = Deliver(outBuff.get(), size, m_rtStartInput, out_sf, wfe->nSamplesPerSec, wfe->nChannels))) {
		return hr;
	}

	m_buff.Clear();
	return S_OK;
}

[[nodiscard]] HRESULT CMpaDecFilter::ProcessPS2PCM() {
	BYTE* const base = m_buff.Data();
	BYTE* const end{ base + m_buff.Size() };
	BYTE* p{ base };

	WAVEFORMATEXPS2* const wfe{ reinterpret_cast<WAVEFORMATEXPS2*>(const_cast<void*>(static_cast<const void*>(m_pInput->CurrentMediaType().Format()))) };
	const std::size_t size{ static_cast<std::size_t>(wfe->dwInterleave * wfe->nChannels) };

	SampleFormat out_sf{ SAMPLE_FMT_S16P };
	const auto outBuff{ std::make_unique<std::uint8_t[]>(size) };

	while (p + size <= end) {
		DWORD* const dw{ reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(p))) };

		if (dw[0] == FCC('SShd')) {
			p += dw[1] + 8;
		} else if (dw[0] == FCC('SSbd')) {
			p += 8;
			m_ps2_state.sync = true;
		} else {
			if (m_ps2_state.sync) {
				std::memcpy(outBuff.get(), p, size);
			} else {
				std::memset(outBuff.get(), 0, size);
			}

			HRESULT hr;
			if (S_OK != (hr = Deliver(outBuff.get(), size, m_rtStartInput, out_sf, wfe->nSamplesPerSec, wfe->nChannels))) {
				return hr;
			}
			m_rtStartInput = INVALID_TIME;

			p += size;
		}
	}

	m_buff.RemoveHead(p - base);

	return S_OK;
}

static void decodeps2adpcm(ps2_state_t& s, const int channel, BYTE* const pin, std::int16_t* const pout){
	std::int16_t* poutPtr{ pout };
	const int tbl_index{ static_cast<int>(pin[0]>>4) };
	const int shift{ static_cast<int>(pin[0]&0xf) };
	[[maybe_unused]] const int unk{ static_cast<int>(pin[1]) }; // ?

	if (tbl_index >= 10) {
		ASSERT(0);
		return;
	}
	// if (unk == 7) {ASSERT(0); return;} // ???

	static std::array<int, 20U> s_tbl{
		0, 0,  60, 0,  115, -52,  98, -55,  122, -60,
		0, 0, -60, 0, -115,  52, -98,  55, -122,  60
	};

	int* const tbl{ &s_tbl[tbl_index*2] };
	int& a{ s.a[channel] };
	int& b{ s.b[channel] };

	for (int i{ 0 }; i < 28; ++i) {
		const short input{ static_cast<short>(static_cast<short>((((pin[2+i/2] >> ((i&1) << 2)) & 0xf) << 12))>> shift) };
		const int output{ static_cast<int>((a * tbl[1] + b * tbl[0]) / 64 + input) };

		a = b;
		b = output;

		*poutPtr++ = static_cast<std::int16_t>(std::clamp(output, INT16_MIN, static_cast<int>(INT16_MAX)));
	}
}

[[nodiscard]] HRESULT CMpaDecFilter::ProcessPS2ADPCM() {
	BYTE* const base = m_buff.Data();
	BYTE* const end{ base + m_buff.Size() };
	BYTE* p{ base };

	WAVEFORMATEXPS2* const wfe{ reinterpret_cast<WAVEFORMATEXPS2*>(const_cast<void*>(static_cast<const void*>(m_pInput->CurrentMediaType().Format()))) };
	const std::size_t size{ static_cast<std::size_t>(wfe->dwInterleave * wfe->nChannels) };
	const int samples{ static_cast<int>(wfe->dwInterleave * 14 / 16 * 2) };
	const int channels{ static_cast<int>(wfe->nChannels) };

	SampleFormat out_sf{ SAMPLE_FMT_S16P };
	const std::size_t outSize{ static_cast<std::size_t>(samples * channels * sizeof(std::int16_t)) };
	const auto outBuff{ std::make_unique<std::uint8_t[]>(outSize) };
	std::int16_t* const pOut{ reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>(outBuff.get()))) };

	while (p + size <= end) {
		DWORD* const dw{ reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(p))) };

		if (dw[0] == 'dhSS') {
			p += dw[1] + 8;
		} else if (dw[0] == 'dbSS') {
			p += 8;
			m_ps2_state.sync = true;
		} else {
			if (m_ps2_state.sync) {
				for (int ch{ 0 }, j{ 0 }, k{ 0 }; ch < channels; ++ch, j += wfe->dwInterleave) {
					for (DWORD i{ 0U }; i < wfe->dwInterleave; i += 16, k += 28) {
						decodeps2adpcm(m_ps2_state, ch, p + i + j, pOut + k);
					}
				}
			} else {
				std::memset(outBuff.get(), 0, outSize);
			}

			HRESULT hr;
			if (S_OK != (hr = Deliver(outBuff.get(), outSize, m_rtStartInput, out_sf, wfe->nSamplesPerSec, wfe->nChannels))) {
				return hr;
			}
			m_rtStartInput = INVALID_TIME;

			p += size;
		}
	}

	m_buff.RemoveHead(p - base);

	return S_OK;
}

[[nodiscard]] HRESULT CMpaDecFilter::GetDeliveryBuffer(IMediaSample** const pSample, BYTE** const pData){
	HRESULT hr;
	*pData = nullptr;

	if ((FAILED(hr = m_pOutput->GetDeliveryBuffer(pSample, nullptr, nullptr, 0)))
			|| (FAILED(hr = (*pSample)->GetPointer(pData)))) {
		return hr;
	}

	AM_MEDIA_TYPE* pmt{ nullptr };
	if ((SUCCEEDED((*pSample)->GetMediaType(&pmt))) && pmt) {
		CMediaType mt{ *pmt };
		m_pOutput->SetMediaType(&mt);
		DeleteMediaType(pmt);
		pmt = nullptr;
	}

	return S_OK;
}

HRESULT CMpaDecFilter::Deliver(const BYTE* const pBuff, const std::size_t size, const REFERENCE_TIME rtStartInput, const SampleFormat sfmt, const DWORD nSamplesPerSec, const WORD nChannels, const DWORD dwChannelMask/* = 0*/)
{
	if (m_bFlushing) {
		return S_FALSE;
	}

	DWORD channelMask{ dwChannelMask };
	if (channelMask == 0) {
		channelMask = GetDefChannelMask(nChannels);
	}
	ASSERT(nChannels == av_popcount(channelMask));

	m_InternalSampleFormat = sfmt;

	if (m_bBitstreamSupported[SPDIF] && GetSPDIF(ac3enc) && (nChannels > 2)) { // do not encode mono and stereo
		return AC3Encode(pBuff, size, rtStartInput, sfmt, nSamplesPerSec, nChannels, channelMask);
	}

	const int nSamples{ static_cast<int>(size / (nChannels * get_bytes_per_sample(sfmt))) };

	if (m_bResyncTimestamp && (rtStartInput != INVALID_TIME)) {
		m_rtStart = rtStartInput;
		m_bResyncTimestamp = FALSE;
	}

	if (rtStartInput != INVALID_TIME) {
		const REFERENCE_TIME rtJitter{ m_rtStart - rtStartInput };
		m_faJitter.Sample(rtJitter);
		const REFERENCE_TIME rtJitterMin{ m_faJitter.AbsMinimum() };
		if (m_bAVSync && m_bHasVideo && (std::abs(rtJitterMin)> m_JitterLimit)) {
			DLog(L"CMpaDecFilter::Deliver() : corrected A/V sync by %I64d", rtJitterMin);
			m_rtStart -= rtJitterMin;
			m_faJitter.OffsetValues(-rtJitterMin);
		}
	}

	REFERENCE_TIME rtStart, rtStop;
	CalculateDuration(nSamples, nSamplesPerSec, rtStart, rtStop);

	if (rtStart < 0) {
		return S_OK;
	}

	MPCSampleFormat out_mpcsf{ SelectOutputFormat(SamplefmtToMPC[sfmt]) };
	[[maybe_unused]] const SampleFormat out_sf{ MPCtoSamplefmt[out_mpcsf] };

	CMediaType mt{ CreateMediaType(out_mpcsf, nSamplesPerSec, nChannels, channelMask) };
	WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(mt.Format()))) };

	HRESULT hr;
	if (FAILED(hr = ReconnectOutput(nSamples, mt))) {
		return hr;
	}

	CComPtr<IMediaSample> pOut;
	BYTE* pDataOut{ nullptr };
	if (FAILED(GetDeliveryBuffer(&pOut, &pDataOut))) {
		return E_FAIL;
	}

	if (hr == S_OK) {
		m_pOutput->SetMediaType(&mt);
		pOut->SetMediaType(&mt);
	}

	pOut->SetTime(&rtStart, &rtStop);
	pOut->SetMediaTime(nullptr, nullptr);

	pOut->SetPreroll(FALSE);
	pOut->SetDiscontinuity(m_bDiscontinuity);
	m_bDiscontinuity = FALSE;
	pOut->SetSyncPoint(TRUE);

	pOut->SetActualDataLength(nSamples * nChannels * wfe->wBitsPerSample / 8);

	[[maybe_unused]] WAVEFORMATEX* const wfeout{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(m_pOutput->CurrentMediaType().Format()))) };
	ASSERT(wfeout->nChannels == wfe->nChannels);
	ASSERT(wfeout->nSamplesPerSec == wfe->nSamplesPerSec);

	switch (out_mpcsf) {
		case SF_PCM16:
			convert_to_int16(sfmt, nChannels, nSamples, pBuff, reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>(pDataOut))));
			break;
		case SF_PCM24:
			convert_to_int24(sfmt, nChannels, nSamples, pBuff, pDataOut);
			break;
		case SF_PCM32:
			convert_to_int32(sfmt, nChannels, nSamples, pBuff, reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>(pDataOut))));
			break;
		case SF_FLOAT:
			convert_to_float(sfmt, nChannels, nSamples, pBuff, reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(pDataOut))));
			break;
	}

	return m_pOutput->Deliver(pOut);
}

[[nodiscard]] HRESULT CMpaDecFilter::DeliverBitstream(BYTE* const pBuff, const int size, const REFERENCE_TIME rtStartInput, const WORD type, const int sample_rate, const int samples){
	ClearCacheTimeStamp();

	HRESULT hr;
	WORD subtype{ 0U };
	bool isDTSWAV{ false };
	bool isDTSFull{ false };
	bool isHDMI{ false };
	int  length{ 0 };

	switch (type) {
		case IEC61937_AC3:
			length = BS_AC3_SIZE;
			break;
		case IEC61937_DTS1:
		case IEC61937_DTS2:
		case IEC61937_DTS3:
			if ((sample_rate == 44100) && (size == samples * 4)) { // DTSWAV
				length = size;
				isDTSWAV = true;
			} else {
				length = BS_DTS_SIZE;
				isDTSFull = (length == size);
			}
			break;
		case IEC61937_DTSHD:
			{
				const bool bIsDTSHDHRA{ static_cast<bool>((m_DTSHDProfile == DCA_PROFILE_HD_HRA) || (m_DTSHDProfile == DCA_PROFILE_HD_HRA_X) || (m_DTSHDProfile == DCA_PROFILE_HD_HRA_X_IMAX)) };
				length = bIsDTSHDHRA ? BS_DTSHD_SIZE / 4 : BS_DTSHD_SIZE;
				subtype = bIsDTSHDHRA ? 2 : 4;
				isHDMI = true;
			}
			break;
		case IEC61937_EAC3:
			length = BS_EAC3_SIZE;
			isHDMI = true;
			break;
		case IEC61937_TRUEHD:
			length = BS_MAT_TRUEHD_SIZE;
			isHDMI = true;
			break;
		default:
			DLog(L"CMpaDecFilter::DeliverBitstream() - type is not supported");
			return E_INVALIDARG;
	}

	CMediaType mt;
	if (isHDMI) {
		mt = CreateMediaTypeHDMI(type);
	} else {
		mt = CreateMediaTypeSPDIF(sample_rate);
	}

	if (FAILED(hr = ReconnectOutput(length, mt))) {
		return hr;
	}

	CComPtr<IMediaSample> pOut;
	BYTE* pDataOut{ nullptr };
	if (FAILED(GetDeliveryBuffer(&pOut, &pDataOut))) {
		return E_FAIL;
	}

	if (isDTSWAV) {
		std::memcpy(pDataOut, pBuff, size);
	} else if (isDTSFull) {
		_swab(reinterpret_cast<char*>(const_cast<void*>(static_cast<const void*>(pBuff))), reinterpret_cast<char*>(const_cast<void*>(static_cast<const void*>(pDataOut))), size);
	} else {
		std::memset(pDataOut + BS_HEADER_SIZE + size, 0, length - (BS_HEADER_SIZE + size)); // Fill after the input buffer with zeros if any extra bytes

		int index{ 0 };
		// Fill the 8 bytes (4 words) of IEC header
		WORD* pDataOutW{ reinterpret_cast<WORD*>(const_cast<void*>(static_cast<const void*>(pDataOut))) };
		pDataOutW[index++] = 0xf872;
		pDataOutW[index++] = 0x4e1f;
		pDataOutW[index++] = type | subtype << 8;
		if (type == IEC61937_DTSHD) {
			pDataOutW[index++] = (size & ~0xf) + 0x18; // (size without 12 extra bytes) & 0xf + 0x18
			// begin dts-hd start code
			pDataOutW[index++] = 0x0100;
			pDataOutW[index++] = 0;
			pDataOutW[index++] = 0;
			pDataOutW[index++] = 0;
			pDataOutW[index++] = 0xfefe;
			// end dts-hd start code
			pDataOutW[index++] = size;
		} else if ((type == IEC61937_EAC3) || (type == IEC61937_TRUEHD)) {
			pDataOutW[index++] = size;
		} else {
			pDataOutW[index++] = size * 8;
		}
		_swab(reinterpret_cast<char*>(const_cast<void*>(static_cast<const void*>(pBuff))), reinterpret_cast<char*>(const_cast<void*>(static_cast<const void*>(&pDataOutW[index]))), size & ~1);
		if (size & 1) { // _swab doesn't like odd number.
			pDataOut[index * 2 + size - 1] = 0;
			pDataOut[index * 2 + size] = pBuff[size - 1];
		}
	}

	if (m_bResyncTimestamp && (rtStartInput != INVALID_TIME)) {
		m_rtStart = rtStartInput;
		m_bResyncTimestamp = FALSE;
	}

	if (rtStartInput != INVALID_TIME) {
		const REFERENCE_TIME rtJitter{ m_rtStart - rtStartInput };
		m_faJitter.Sample(rtJitter);
		const REFERENCE_TIME rtJitterMin{ m_faJitter.AbsMinimum() };
		if (m_bAVSync && m_bHasVideo && (std::abs(rtJitterMin)> m_JitterLimit)) {
			DLog(L"CMpaDecFilter::DeliverBitstream() : corrected A/V sync by %I64d", rtJitterMin);
			m_rtStart -= rtJitterMin;
			m_faJitter.OffsetValues(-rtJitterMin);
		}
	}

	REFERENCE_TIME rtStart, rtStop;
	CalculateDuration(samples, sample_rate, rtStart, rtStop, type == IEC61937_TRUEHD);

	if (rtStart < 0) {
		return S_OK;
	}

	if (hr == S_OK) {
		m_pOutput->SetMediaType(&mt);
		pOut->SetMediaType(&mt);
	}

	pOut->SetTime(&rtStart, &rtStop);
	pOut->SetMediaTime(nullptr, nullptr);

	pOut->SetPreroll(FALSE);
	pOut->SetDiscontinuity(m_bDiscontinuity);
	m_bDiscontinuity = FALSE;
	pOut->SetSyncPoint(TRUE);

	pOut->SetActualDataLength(length);

	return m_pOutput->Deliver(pOut);
}

[[nodiscard]] HRESULT CMpaDecFilter::AC3Encode(const BYTE* const pBuff, const std::size_t size, const REFERENCE_TIME rtStartInput, const SampleFormat sfmt, const DWORD nSamplesPerSec, const WORD nChannels, const DWORD dwChannelMask){
	REFERENCE_TIME startTime{ rtStartInput };
	const DWORD new_layout{ static_cast<DWORD>(m_AC3Enc.SelectLayout(dwChannelMask)) };
	const WORD new_channels{ static_cast<WORD>(av_popcount(new_layout)) };
	const DWORD new_samplerate{ static_cast<DWORD>(m_bSPDIFForce48K ? 48000 : m_AC3Enc.SelectSamplerate(nSamplesPerSec)) };

	if (!m_AC3Enc.OK()) {
		m_AC3Enc.Init(new_samplerate, new_layout);
		m_encbuff.clear();
	}

	const int nSamples{ static_cast<int>(size / (nChannels * get_bytes_per_sample(sfmt))) };

	const std::size_t remain{ static_cast<std::size_t>(m_encbuff.size()) };
	float* p;

	if ((new_layout == dwChannelMask) && (new_samplerate == nSamplesPerSec)) {
		const int added{ static_cast<int>(size / get_bytes_per_sample(sfmt)) };
		m_encbuff.resize(remain + added);
		p = m_encbuff.data() + remain;

		convert_to_float(sfmt, nChannels, nSamples, pBuff, p);
	} else {
		m_Mixer.UpdateInput(sfmt, dwChannelMask, nSamplesPerSec);
		m_Mixer.UpdateOutput(SAMPLE_FMT_FLT, new_layout, new_samplerate);
		int added{ static_cast<int>(m_Mixer.CalcOutSamples(nSamples) * new_channels) };
		if (added <= 0) {
			return E_FAIL;
		}
		m_encbuff.resize(remain + added);
		p = m_encbuff.data() + remain;

		added = m_Mixer.Mixing(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(p))), added, pBuff, nSamples) * new_channels;
		if (!added) {
			m_encbuff.resize(remain);
			return S_OK;
		}
		m_encbuff.resize(remain + added);
	}

	std::vector<BYTE> output;

	while (m_AC3Enc.Encode(m_encbuff, output) == S_OK) {
		DeliverBitstream(output.data(), output.size(), startTime, IEC61937_AC3, new_samplerate, 1536);
		startTime = INVALID_TIME;
	}

	return S_OK;
}

[[nodiscard]] HRESULT CMpaDecFilter::ReconnectOutput(const int nSamples, CMediaType& mt) {
	HRESULT hr;

	const CComQIPtr<IMemInputPin> pPin{ m_pOutput->GetConnected() };
	if (!pPin) {
		return E_NOINTERFACE;
	}

	CComPtr<IMemAllocator> pAllocator;
	if ((FAILED(hr = pPin->GetAllocator(&pAllocator))) || !pAllocator) {
		return hr;
	}

	ALLOCATOR_PROPERTIES props, actual;
	if (FAILED(hr = pAllocator->GetProperties(&props))) {
		return hr;
	}

	WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(mt.Format()))) };
	const long cbBuffer{ static_cast<long>(nSamples * wfe->nBlockAlign) };

	if ((mt != m_pOutput->CurrentMediaType()) || (cbBuffer > props.cbBuffer)) {
		if (cbBuffer > props.cbBuffer) {
			props.cBuffers = 4;
			props.cbBuffer = cbBuffer*3/2;

			if ((FAILED(hr = m_pOutput->DeliverBeginFlush()))
					|| (FAILED(hr = m_pOutput->DeliverEndFlush()))
					|| (FAILED(hr = pAllocator->Decommit()))
					|| (FAILED(hr = pAllocator->SetProperties(&props, &actual)))
					|| (FAILED(hr = pAllocator->Commit()))) {
				return hr;
			}

			if ((props.cBuffers > actual.cBuffers) || (props.cbBuffer > actual.cbBuffer)) {
				NotifyEvent(EC_ERRORABORT, hr, 0);
				return E_FAIL;
			}
		}

		return S_OK;
	}

	return S_FALSE;
}

[[nodiscard]] CMediaType CMpaDecFilter::CreateMediaType(const MPCSampleFormat mpcsf, const DWORD nSamplesPerSec, const WORD nChannels, const DWORD dwChannelMask) const {
	DWORD channelMask{ dwChannelMask };
	CMediaType mt;

	mt.majortype  = MEDIATYPE_Audio;
	mt.subtype    = mpcsf == SF_FLOAT ? MEDIASUBTYPE_IEEE_FLOAT : MEDIASUBTYPE_PCM;
	mt.formattype = FORMAT_WaveFormatEx;

	WAVEFORMATEXTENSIBLE wfex;
	//memset(&wfex, 0, sizeof(wfex));

	WAVEFORMATEX& wfe{ wfex.Format };
	wfe.nChannels      = nChannels;
	wfe.nSamplesPerSec = nSamplesPerSec;
	switch (mpcsf) {
		default:
		case SF_PCM16:
			wfe.wBitsPerSample = 16;
			break;
		case SF_PCM24:
			wfe.wBitsPerSample = 24;
			break;
		case SF_PCM32:
		case SF_FLOAT:
			wfe.wBitsPerSample = 32;
			break;
	}
	wfe.nBlockAlign     = nChannels * wfe.wBitsPerSample / 8;
	wfe.nAvgBytesPerSec = nSamplesPerSec * wfe.nBlockAlign;

	if ((nChannels <= 2) && (channelMask <= 0x4) && ((mpcsf == SF_PCM16) || (mpcsf == SF_FLOAT))) {
		// WAVEFORMATEX
		wfe.wFormatTag = (mpcsf == SF_FLOAT) ? WAVE_FORMAT_IEEE_FLOAT : WAVE_FORMAT_PCM;
		wfe.cbSize = 0;

		mt.SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&wfe))), sizeof(wfe));
	} else {
		// WAVEFORMATEXTENSIBLE
		wfex.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
		wfex.Format.cbSize = sizeof(wfex) - sizeof(wfex.Format); // 22
		wfex.Samples.wValidBitsPerSample = wfex.Format.wBitsPerSample;
		if (channelMask == 0) {
			channelMask = GetDefChannelMask(nChannels);
		}
		wfex.dwChannelMask = channelMask;
		wfex.SubFormat = mt.subtype;

		mt.SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&wfex))), sizeof(wfex));
	}
	mt.SetSampleSize(wfex.Format.nBlockAlign);

	return mt;
}

[[nodiscard]] CMediaType CMpaDecFilter::CreateMediaTypeSPDIF(const DWORD nSamplesPerSec) const {
	DWORD sampleRate{ nSamplesPerSec };
	if (sampleRate % 11025 == 0) {
		sampleRate = 44100;
	} else {
		sampleRate = 48000;
	}
	CMediaType mt{ CreateMediaType(SF_PCM16, sampleRate, 2, SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT) };
	(reinterpret_cast<WAVEFORMATEX*>(mt.pbFormat))->wFormatTag = WAVE_FORMAT_DOLBY_AC3_SPDIF;
	return mt;
}

[[nodiscard]] CMediaType CMpaDecFilter::CreateMediaTypeHDMI(const WORD type) const {
	// some info here - http://msdn.microsoft.com/en-us/library/windows/desktop/dd316761%28v=vs.85%29.aspx
	// but we use WAVEFORMATEXTENSIBLE structure
	CMediaType mt;
	mt.majortype  = MEDIATYPE_Audio;
	mt.subtype    = MEDIASUBTYPE_PCM;
	mt.formattype = FORMAT_WaveFormatEx;

	WAVEFORMATEXTENSIBLE wfex;
	std::memset(&wfex, 0, sizeof(wfex));

	GUID subtype{ GUID_NULL };

	switch(type) {
	case IEC61937_DTSHD:
		{
			const bool bIsDTSHDHRA{ static_cast<bool>((m_DTSHDProfile == DCA_PROFILE_HD_HRA) || (m_DTSHDProfile == DCA_PROFILE_HD_HRA_X) || (m_DTSHDProfile == DCA_PROFILE_HD_HRA_X_IMAX)) };
			wfex.Format.nChannels = bIsDTSHDHRA ? 2 : 8;
			wfex.dwChannelMask = bIsDTSHDHRA ? KSAUDIO_SPEAKER_STEREO : KSAUDIO_SPEAKER_7POINT1_SURROUND;
			subtype = KSDATAFORMAT_SUBTYPE_IEC61937_DTS_HD;
		}
		break;
	case IEC61937_EAC3:
		wfex.Format.nChannels = 2;
		wfex.dwChannelMask    = KSAUDIO_SPEAKER_STEREO;
		subtype = KSDATAFORMAT_SUBTYPE_IEC61937_DOLBY_DIGITAL_PLUS;
		break;
	case IEC61937_TRUEHD:
		wfex.Format.nChannels = 8;
		wfex.dwChannelMask    = KSAUDIO_SPEAKER_7POINT1_SURROUND;
		subtype = KSDATAFORMAT_SUBTYPE_IEC61937_DOLBY_MLP;
		break;
	default:
		ASSERT(0);
		break;
	}

	if (subtype != GUID_NULL) {
		wfex.Format.wFormatTag           = WAVE_FORMAT_EXTENSIBLE;
		wfex.Format.nSamplesPerSec       = 192000;
		wfex.Format.wBitsPerSample       = 16;
		wfex.Format.nBlockAlign          = wfex.Format.nChannels * wfex.Format.wBitsPerSample / 8;
		wfex.Format.nAvgBytesPerSec      = wfex.Format.nSamplesPerSec * wfex.Format.nBlockAlign;
		wfex.Format.cbSize               = sizeof(wfex) - sizeof(wfex.Format);
		wfex.Samples.wValidBitsPerSample = wfex.Format.wBitsPerSample;
		wfex.SubFormat = subtype;
	}

	mt.SetSampleSize(1);
	mt.SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&wfex))), sizeof(wfex.Format) + wfex.Format.cbSize);

	return mt;
}

void CMpaDecFilter::CalculateDuration(const int samples, const int sample_rate, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop, const BOOL bIsTrueHDBitstream/* = FALSE*/)
{
	if (bIsTrueHDBitstream) {
		// Delivery Timestamps
		// TrueHD frame size, 24 * 0.83333ms
		const REFERENCE_TIME duration{ 200000i64 };
		rtStart = m_rtStart, rtStop = m_rtStart + duration;
		m_rtStart += static_cast<REFERENCE_TIME>((duration / m_dRate));
	} else {
		// Length of the sample
		const double dDuration{ static_cast<double>(static_cast<double>(samples) / sample_rate * 10000000.0) };
		m_dStartOffset += std::fmod(dDuration, 1.0);

		// Delivery Timestamps
		rtStart = m_rtStart, rtStop = m_rtStart + static_cast<REFERENCE_TIME>((dDuration + 0.5));

		// Compute next start time
		m_rtStart += static_cast<REFERENCE_TIME>((dDuration / m_dRate));
		// If the offset reaches one (100ns), add it to the next frame
		if (m_dStartOffset > 0.5) {
			++m_rtStart;
			m_dStartOffset -= 1.0;
		}
	}
}

#ifdef REGISTER_FILTER

const std::array<std::array<MPCSampleFormat, sfcount>, sfcount> SFmtPrority{{
	{{ SF_PCM16, SF_PCM32, SF_PCM24, SF_FLOAT }}, // int16
	{{ SF_PCM24, SF_PCM32, SF_FLOAT, SF_PCM16 }}, // int24
	{{ SF_PCM32, SF_PCM24, SF_FLOAT, SF_PCM16 }}, // int32
	{{ SF_FLOAT, SF_PCM32, SF_PCM24, SF_PCM16 }}, // float
}};

[[nodiscard]] MPCSampleFormat CMpaDecFilter::SelectOutputFormat(const MPCSampleFormat mpcsf) {
	CAutoLock cAutoLock(&m_csProps);

	if ((mpcsf >= 0) && (mpcsf < sfcount)) {
		for (int i{ 0 }; i < sfcount; ++i) {
			if (m_bSampleFmt[SFmtPrority[mpcsf][i]]) {
				return SFmtPrority[mpcsf][i];
			}
		}
	}

	return SF_PCM16;
}

#else

[[nodiscard]] MPCSampleFormat CMpaDecFilter::SelectOutputFormat(const MPCSampleFormat mpcsf) {
	if ((mpcsf >= 0) && (mpcsf < sfcount)) {
		return mpcsf;
	}

	return SF_PCM16;
}

#endif

[[nodiscard]] HRESULT CMpaDecFilter::CheckInputType(const CMediaType* const mtIn) {
	if (mtIn->subtype == MEDIASUBTYPE_DVD_LPCM_AUDIO) {
		if (mtIn->FormatLength() >= sizeof(WAVEFORMATEX)) {
			WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(mtIn->Format()))) };
			if ((wfe->nChannels < 1) || (wfe->nChannels > 8)
				|| ((wfe->wBitsPerSample != 16) && (wfe->wBitsPerSample != 20) && (wfe->wBitsPerSample != 24))) {
				return VFW_E_TYPE_NOT_ACCEPTED;
			}
			if (mtIn->FormatLength() == sizeof(DVDALPCMFORMAT)) {
				const auto fmt{ reinterpret_cast<DVDALPCMFORMAT*>(const_cast<void*>(static_cast<const void*>(mtIn->Format()))) };
				if (fmt->GroupAssignment > 20) {
					return VFW_E_TYPE_NOT_ACCEPTED;
				}
			}
		}
	}
	else {
		DWORD fourcc{ 0U };
		if ((GetMediaSubtypeFourcc(mtIn->subtype, fourcc)) && (mtIn->FormatLength() >= sizeof(WAVEFORMATEX))) {
			WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(mtIn->Format()))) };

			switch (fourcc) {
			case WAVE_FORMAT_PS2_ADPCM:
				if ((mtIn->FormatLength() < sizeof(WAVEFORMATEXPS2))
					|| ((reinterpret_cast<WAVEFORMATEXPS2*>(const_cast<void*>(static_cast<const void*>(wfe))))->dwInterleave & 0xf)) // has to be a multiple of the block size (16 bytes)
				{
					return VFW_E_TYPE_NOT_ACCEPTED;
				}
				break;
			case FCC('NONE'):
				if (wfe->wBitsPerSample != 8) {
					return VFW_E_TYPE_NOT_ACCEPTED;
				}
				break;
			case MAKEFOURCC('r','a','w',0x20):
			case FCC('twos'):
			case FCC('sowt'):
				if ((wfe->wBitsPerSample != 16) && (wfe->wBitsPerSample != 8)) {
					return VFW_E_TYPE_NOT_ACCEPTED;
				}
				break;
			case FCC('in24'):
				if (wfe->wBitsPerSample != 24) {
					return VFW_E_TYPE_NOT_ACCEPTED;
				}
				break;
			case FCC('in32'):
			case FCC('fl32'):
				if (wfe->wBitsPerSample != 32) {
					return VFW_E_TYPE_NOT_ACCEPTED;
				}
				break;
			case WAVE_FORMAT_IEEE_FLOAT: // only for 64-bit float WAVE PCM, not needed any decoders for 32-bit float
			case FCC('fl64'):
				if (wfe->wBitsPerSample != 64) {
					return VFW_E_TYPE_NOT_ACCEPTED;
				}
				break;
			}
		}
	}

	for (unsigned i{ 0U }; i < std::size(sudPinTypesIn); ++i) {
		if ((*sudPinTypesIn[i].clsMajorType == mtIn->majortype)
				&& (*sudPinTypesIn[i].clsMinorType == mtIn->subtype)) {
			return S_OK;
		}
	}

	return VFW_E_TYPE_NOT_ACCEPTED;
}

[[nodiscard]] HRESULT CMpaDecFilter::CheckTransform(const CMediaType* const mtIn, const CMediaType* const mtOut){
	return (SUCCEEDED(CheckInputType(mtIn))
		   && (mtOut->majortype == MEDIATYPE_Audio) && (mtOut->subtype == MEDIASUBTYPE_PCM))
		   || ((mtOut->majortype == MEDIATYPE_Audio) && (mtOut->subtype == MEDIASUBTYPE_IEEE_FLOAT))
		   ? S_OK
		   : VFW_E_TYPE_NOT_ACCEPTED;
}

[[nodiscard]] HRESULT CMpaDecFilter::DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties){
	if (m_pInput->IsConnected() == FALSE) {
		return E_UNEXPECTED;
	}

	/*
	CMediaType& mt    = m_pInput->CurrentMediaType();
	WAVEFORMATEX* wfe = (WAVEFORMATEX*)mt.Format();
	UNREFERENCED_PARAMETER(wfe);
	*/

	pProperties->cBuffers = 4;
	pProperties->cbBuffer = 192000 * 8 * (32/8) / 10; // 192KHz 8ch 32bps 100ms
	pProperties->cbAlign  = 1;
	pProperties->cbPrefix = 0;

	HRESULT hr;
	ALLOCATOR_PROPERTIES Actual;
	if (FAILED(hr = pAllocator->SetProperties(pProperties, &Actual))) {
		return hr;
	}

	return (pProperties->cBuffers > Actual.cBuffers) || (pProperties->cbBuffer > Actual.cbBuffer)
		   ? E_FAIL
		   : NOERROR;
}

[[nodiscard]] HRESULT CMpaDecFilter::GetMediaType(const int iPosition, CMediaType* const pmt) {
	if (m_pInput->IsConnected() == FALSE) {
		return E_UNEXPECTED;
	}

	if (iPosition < 0) {
		return E_INVALIDARG;
	}
	if (iPosition > 1) {
		return VFW_S_NO_MORE_ITEMS;
	}

	CMediaType mt{ m_pInput->CurrentMediaType() };
	WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(mt.Format()))) };
	if (wfe == nullptr) {
		return E_INVALIDARG;
	}

	if (iPosition == 0) {
		const GUID& subtype{ mt.subtype };
		if ((GetSPDIF(ac3) && ((subtype == MEDIASUBTYPE_DOLBY_AC3) || (subtype == MEDIASUBTYPE_WAVE_DOLBY_AC3)))
				|| (GetSPDIF(dts) && ((subtype == MEDIASUBTYPE_DTS) || (subtype == MEDIASUBTYPE_DTS2)))
				|| (GetSPDIF(ac3enc) && (wfe->nChannels > 2))) { // do not encode mono and stereo
			*pmt = CreateMediaTypeSPDIF(wfe->nSamplesPerSec);
			return S_OK;
		}
		if (GetSPDIF(eac3) && (subtype == MEDIASUBTYPE_DOLBY_DDPLUS)) {
			*pmt = CreateMediaTypeHDMI(IEC61937_EAC3);
			return S_OK;
		}
		if (GetSPDIF(truehd) && ((subtype == MEDIASUBTYPE_DOLBY_TRUEHD) || (subtype == MEDIASUBTYPE_MLP))) {
			*pmt = CreateMediaTypeHDMI(IEC61937_TRUEHD);
			return S_OK;
		}
	}

	MPCSampleFormat out_mpcsf;
	DWORD out_samplerate;
	WORD  out_channels;
	DWORD out_layout{ 0U };

	const AVCodecID codecID{ m_FFAudioDec.GetCodecId() };
	if (codecID != AV_CODEC_ID_NONE) {
		out_mpcsf      = SelectOutputFormat(SamplefmtToMPC[m_FFAudioDec.GetSampleFmt()]);
		out_samplerate = m_FFAudioDec.GetSampleRate();
		out_channels   = m_FFAudioDec.GetChannels();
		out_layout     = m_FFAudioDec.GetChannelMask();
	} else {
		if ((wfe->wFormatTag == WAVE_FORMAT_PCM) && (wfe->wBitsPerSample > 16)) {
			out_mpcsf = SF_PCM32;
		} else if (wfe->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) {
			out_mpcsf = SF_FLOAT;
		} else {
			out_mpcsf = SF_PCM16;
		}
		out_mpcsf      = SelectOutputFormat(out_mpcsf);

		out_samplerate = wfe->nSamplesPerSec;
		out_channels   = wfe->nChannels;

		if ((mt.subtype == MEDIASUBTYPE_DVD_LPCM_AUDIO) && (wfe->cbSize == 8)) {
			DVDALPCMFORMAT* const fmt{ reinterpret_cast<DVDALPCMFORMAT*>(const_cast<void*>(static_cast<const void*>(wfe))) };
			if (fmt->GroupAssignment > 20) {
				return E_FAIL;
			}
			out_layout = s_scmap_dvda[fmt->GroupAssignment].layout1 | s_scmap_dvda[fmt->GroupAssignment].layout2;
			out_channels = CountBits(out_layout);
		}
		else if (mt.subtype == MEDIASUBTYPE_HDMV_LPCM_AUDIO) {
			WAVEFORMATEX_HDMV_LPCM* const wfelpcm{ reinterpret_cast<WAVEFORMATEX_HDMV_LPCM*>(const_cast<void*>(static_cast<const void*>(mt.Format()))) };
			out_layout = s_scmap_hdmv[wfelpcm->channel_conf].layout;
		}

		if (!out_layout) {
			out_layout = GetDefChannelMask(out_channels);
		}
	}

	*pmt = CreateMediaType(out_mpcsf, out_samplerate, out_channels, out_layout);

	return S_OK;
}

[[nodiscard]] HRESULT CMpaDecFilter::SetMediaType(const PIN_DIRECTION dir, const CMediaType * const pmt){
	if (dir == PINDIR_INPUT) {
		if (m_FFAudioDec.GetCodecId() != AV_CODEC_ID_NONE) {
			m_FFAudioDec.StreamFinish();
		}
		if (m_AC3Enc.OK()) {
			m_AC3Enc.StreamFinish();
		}

		enum AVCodecID nCodecId { FindCodec(pmt->subtype) };
		if (nCodecId != AV_CODEC_ID_NONE) {
			if (m_FFAudioDec.Init(nCodecId, &m_pInput->CurrentMediaType())) {
				m_FFAudioDec.SetDRC(GetDynamicRangeControl());
			} else {
				return VFW_E_TYPE_NOT_ACCEPTED;
			}

			if ((nCodecId == AV_CODEC_ID_DTS) || (nCodecId == AV_CODEC_ID_TRUEHD) || (nCodecId == AV_CODEC_ID_MLP)) {
				m_faJitter.SetNumSamples(200);
				m_JitterLimit = MAX_JITTER * 10;
			} else {
				m_faJitter.SetNumSamples(50);
				m_JitterLimit = MAX_JITTER;
			}

			if (nCodecId != m_CodecId) {
				m_bNeedBitstreamCheck = TRUE;
			}
		} else {
			m_faJitter.SetNumSamples(50);
			m_JitterLimit = MAX_JITTER;
		}
	}

	return __super::SetMediaType(dir, pmt);
}

[[nodiscard]] HRESULT CMpaDecFilter::BreakConnect(const PIN_DIRECTION dir) {
	DLog(L"CMpaDecFilter::BreakConnect()");

	if (dir == PINDIR_INPUT) {
		m_FFAudioDec.StreamFinish();
		m_bNeedBitstreamCheck = TRUE;
	}

	return __super::BreakConnect(dir);
}

// IMpaDecFilter

#ifdef REGISTER_FILTER

[[nodiscard]] STDMETHODIMP CMpaDecFilter::SetOutputFormat(const MPCSampleFormat mpcsf, const bool bEnable) {
	CAutoLock cAutoLock(&m_csProps);
	if ((mpcsf >= 0) && (mpcsf < sfcount)) {
		m_bSampleFmt[mpcsf] = bEnable;
	} else {
		return E_INVALIDARG;
	}

	return S_OK;
}

STDMETHODIMP_(bool) CMpaDecFilter::GetOutputFormat(const MPCSampleFormat mpcsf)
{
	CAutoLock cAutoLock(&m_csProps);
	if ((mpcsf >= 0) && (mpcsf < sfcount)) {
		return m_bSampleFmt[mpcsf];
	}
	return false;
}

#else

[[nodiscard]] STDMETHODIMP CMpaDecFilter::SetOutputFormat([[maybe_unused]] const MPCSampleFormat mpcsf, [[maybe_unused]] const bool bEnable) {
	return E_NOTIMPL;
}

STDMETHODIMP_(bool) CMpaDecFilter::GetOutputFormat([[maybe_unused]] const MPCSampleFormat mpcsf)
{
	return true;
}

#endif

[[nodiscard]] STDMETHODIMP CMpaDecFilter::SetAVSyncCorrection(const bool bAVSync) {
	CAutoLock cAutoLock(&m_csProps);
	m_bAVSync = bAVSync;

	return S_OK;
}

STDMETHODIMP_(bool) CMpaDecFilter::GetAVSyncCorrection()
{
	CAutoLock cAutoLock(&m_csProps);

	return m_bAVSync;
}

[[nodiscard]] STDMETHODIMP CMpaDecFilter::SetDynamicRangeControl(const bool bDRC) {
	CAutoLock cAutoLock(&m_csProps);
	m_bDRC = bDRC;

	m_FFAudioDec.SetDRC(bDRC);

	return S_OK;
}

STDMETHODIMP_(bool) CMpaDecFilter::GetDynamicRangeControl()
{
	CAutoLock cAutoLock(&m_csProps);

	return m_bDRC;
}

STDMETHODIMP CMpaDecFilter::SetSPDIF(const enctype et, const bool bSPDIF)
{
	CAutoLock cAutoLock(&m_csProps);
	if ((et < 0) || (et >= etcount)) {
		return E_INVALIDARG;
	}

	m_bSPDIF[et] = bSPDIF;
	return S_OK;
}

STDMETHODIMP_(bool) CMpaDecFilter::GetSPDIF(const enctype et)
{
	CAutoLock cAutoLock(&m_csProps);
	if ((et < 0) || (et >= etcount)) {
		return false;
	}
	if ((et == dtshd) && !m_bSPDIF[dts]) {
		return false;
	}

	return m_bSPDIF[et];
}

[[nodiscard]] STDMETHODIMP CMpaDecFilter::SaveSettings() {
	CAutoLock cAutoLock(&m_csProps);

#ifdef REGISTER_FILTER
	CRegKey key;
	if (ERROR_SUCCESS == key.Create(HKEY_CURRENT_USER, OPT_REGKEY_MpaDec)) {
		key.SetDWORDValue(OPTION_SFormat_i16, m_bSampleFmt[SF_PCM16]);
		key.SetDWORDValue(OPTION_SFormat_i24, m_bSampleFmt[SF_PCM24]);
		key.SetDWORDValue(OPTION_SFormat_i32, m_bSampleFmt[SF_PCM32]);
		key.SetDWORDValue(OPTION_SFormat_flt, m_bSampleFmt[SF_FLOAT]);
		key.SetDWORDValue(OPTION_AVSYNC, m_bAVSync);
		key.SetDWORDValue(OPTION_DRC, m_bDRC);
		key.SetDWORDValue(OPTION_SPDIF_ac3, m_bSPDIF[ac3]);
		key.SetDWORDValue(OPTION_SPDIF_eac3, m_bSPDIF[eac3]);
		key.SetDWORDValue(OPTION_SPDIF_truehd, m_bSPDIF[truehd]);
		key.SetDWORDValue(OPTION_SPDIF_dts, m_bSPDIF[dts]);
		key.SetDWORDValue(OPTION_SPDIF_dtshd, m_bSPDIF[dtshd]);
		key.SetDWORDValue(OPTION_SPDIF_ac3enc, m_bSPDIF[ac3enc]);
	}
#else
	CProfile& profile{ AfxGetProfile() };
	profile.WriteBool(OPT_SECTION_MpaDec, OPTION_AVSYNC, m_bAVSync);
	profile.WriteBool(OPT_SECTION_MpaDec, OPTION_DRC, m_bDRC);
	profile.WriteBool(OPT_SECTION_MpaDec, OPTION_SPDIF_ac3, m_bSPDIF[ac3]);
	profile.WriteBool(OPT_SECTION_MpaDec, OPTION_SPDIF_eac3, m_bSPDIF[eac3]);
	profile.WriteBool(OPT_SECTION_MpaDec, OPTION_SPDIF_truehd, m_bSPDIF[truehd]);
	profile.WriteBool(OPT_SECTION_MpaDec, OPTION_SPDIF_dts, m_bSPDIF[dts]);
	profile.WriteBool(OPT_SECTION_MpaDec, OPTION_SPDIF_dtshd, m_bSPDIF[dtshd]);
	profile.WriteBool(OPT_SECTION_MpaDec, OPTION_SPDIF_ac3enc, m_bSPDIF[ac3enc]);
#endif

	return S_OK;
}

[[nodiscard]] static const char* SampleFormatToStringA(const SampleFormat sf) {
	switch (sf) {
		case SAMPLE_FMT_U8:
		case SAMPLE_FMT_U8P:
			return "8-bit";
		case SAMPLE_FMT_S16:
		case SAMPLE_FMT_S16P:
			return "16-bit";
		case SAMPLE_FMT_S24:
			return "24-bit";
		case SAMPLE_FMT_S32:
		case SAMPLE_FMT_S32P:
			return "32-bit";
		case SAMPLE_FMT_FLT:
		case SAMPLE_FMT_FLTP:
			return "32-bit float";
		case SAMPLE_FMT_DBL:
		case SAMPLE_FMT_DBLP:
			return "64-bit float";
	}

	return nullptr;
}

STDMETHODIMP_(CString) CMpaDecFilter::GetInformation(const MPCAInfo index)
{
	CAutoLock cAutoLock(&m_csProps);
	CString infostr;

	if (index == AINFO_MPCVersion) {
		infostr.SetString(MPC_VERSION_WSTR);

		return infostr;
	}

	if (index == AINFO_DecoderInfo) {
		// Input
		DWORD samplerate{ 0U };
		WORD channels{ 0U };
		DWORD layout{ 0U };

		const AVCodecID codecId{ m_FFAudioDec.GetCodecId() };

		if (codecId != AV_CODEC_ID_NONE) {
			LPCSTR codecName{ m_FFAudioDec.GetCodecName() };

			if (codecId == AV_CODEC_ID_DTS) {
				if (m_DTSHDProfile != 0) {
					switch (m_DTSHDProfile) {
						case DCA_PROFILE_HD_HRA:
							codecName = "dts-hd hra";
							break;
						case DCA_PROFILE_HD_MA:
							codecName = "dts-hd ma";
							break;
						case DCA_PROFILE_EXPRESS:
							codecName = "dts express";
							break;
						case DCA_PROFILE_HD_MA_X:
							codecName = "dts-hd ma + dts:x";
							break;
						case DCA_PROFILE_HD_MA_X_IMAX:
							codecName = "dts-hd ma + dts:x imax";
							break;
						case DCA_PROFILE_HD_HRA_X:
							codecName = "dts-hd hra + dts:x";
							break;
						case DCA_PROFILE_HD_HRA_X_IMAX:
							codecName = "dts-hd hra + dts:x imax";
							break;
					}
				}
			} else if (codecId == AV_CODEC_ID_TRUEHD) {
				if (m_bAtmos) {
					codecName = "truehd + atmos";
				}
			} else if (codecId == AV_CODEC_ID_EAC3) {
				if (m_bAtmos) {
					codecName = "eac3 + atmos";
				}
			}

			infostr.Format(L"Codec: %hs", codecName);
			const WORD bitdeph{ static_cast<WORD>(m_FFAudioDec.GetCoddedBitdepth()) };
			if (bitdeph) {
				infostr.AppendFormat(L", %u-bit", bitdeph);
			}
			infostr += L"\r\n";
			samplerate = m_FFAudioDec.GetSampleRate();
			channels = m_FFAudioDec.GetChannels();
			layout = m_FFAudioDec.GetChannelMask();
		}
		else if (m_pInput->CurrentMediaType().IsValid()) {
			const GUID& subtype{ m_pInput->CurrentMediaType().subtype };
			infostr = L"Input: ";
			bool enable_bitdeph{ true };
			if (subtype == MEDIASUBTYPE_DVD_LPCM_AUDIO) {
				infostr += L"DVD LPCM";
			}
			else if (subtype == MEDIASUBTYPE_HDMV_LPCM_AUDIO) {
				infostr += L"HDMV LPCM";
			}
			else if (subtype == MEDIASUBTYPE_PS2_PCM) {
				infostr += L"PS2 PCM";
			}
			else if (subtype == MEDIASUBTYPE_PS2_ADPCM) {
				infostr += L"PS2 ADPCM";
			}
			else if ((subtype == MEDIASUBTYPE_PCM_NONE)
					|| (subtype == MEDIASUBTYPE_PCM_RAW)
					|| (subtype == MEDIASUBTYPE_PCM_TWOS)
					|| (subtype == MEDIASUBTYPE_PCM_SOWT)
					|| (subtype == MEDIASUBTYPE_PCM_IN24)
					|| (subtype == MEDIASUBTYPE_PCM_IN32)
					|| (subtype == MEDIASUBTYPE_PCM_FL32)
					|| (subtype == MEDIASUBTYPE_PCM_FL64)
					|| (subtype == MEDIASUBTYPE_IEEE_FLOAT)) {
				infostr += L"PCM";
			}
			else {
				// bitstream ac3, eac3, dts, truehd, mlp
				enable_bitdeph = false;
				infostr += GetCodecDescriptorName(FindCodec(subtype));
			}

			if (WAVEFORMATEX* wfein{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(m_pInput->CurrentMediaType().Format()))) }) {
				if (enable_bitdeph) {
					infostr.AppendFormat(L", %u-bit", wfein->wBitsPerSample);
					if ((subtype == MEDIASUBTYPE_PCM_FL32)
						|| (subtype == MEDIASUBTYPE_PCM_FL64)
						|| (subtype == MEDIASUBTYPE_IEEE_FLOAT)) {
						infostr += L" float";
					}
				}
				samplerate = wfein->nSamplesPerSec;
				channels = wfein->nChannels;
			}
			infostr += L"\r\n";
		}
		else {
			return ResStr(IDS_MPADEC_NOTACTIVE);
		}

		if (samplerate) {
			infostr.AppendFormat(L"Sample rate: %u Hz\r\n", samplerate);
		}
		if (channels) {
			if ((channels > 2) && layout) {
				const std::array<const char*, 12U> spks{ "L", "R", "C", "LFE", "BL", "BR", "FLC", "FRC", "BC", "SL", "SR", "TC" };
				CStringA str;
				for (unsigned i{ 0U }; i < std::size(spks); ++i) {
					if (layout & (1 << i)) {
						if (str.GetLength()) {
							str.Append(",");
						}
						str.Append(spks[i]);
					}
				}
				BYTE lfe{ 0U };
				if (layout & SPEAKER_LOW_FREQUENCY) {
					--channels;
					lfe = 1;
				}
				infostr.AppendFormat(L"Channels: %u.%u  [%hs]\r\n", channels, lfe, str);
			}
			else {
				infostr.AppendFormat(L"Channels: %u\r\n", channels);
			}
		}

		// Output
		infostr += L"Output:";
		if (m_InternalSampleFormat != SAMPLE_FMT_NONE) {
			infostr.AppendFormat(L" %hs", SampleFormatToStringA(m_InternalSampleFormat));
		}

		if (WAVEFORMATEX* wfeout{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(m_pOutput->CurrentMediaType().Format()))) }) {
			const GUID& subtype{ m_pOutput->CurrentMediaType().subtype };
			bool outPCM{ false };

			if (subtype == MEDIASUBTYPE_PCM) {
				switch (wfeout->wFormatTag) {
				case WAVE_FORMAT_DOLBY_AC3_SPDIF:
					{
						enum AVCodecID nCodecId { m_FFAudioDec.GetCodecId() };
						CString codec{ L"AC3" };
						if (nCodecId == AV_CODEC_ID_DTS) {
							codec = L"DTS";
						}
						infostr.AppendFormat(L" -> %s SPDIF, %u Hz", codec, wfeout->nSamplesPerSec);
						// wfeout channels and bit depth is not actual
					}
					break;
				case WAVE_FORMAT_EXTENSIBLE: {
					WAVEFORMATEXTENSIBLE* const wfexout{ reinterpret_cast<WAVEFORMATEXTENSIBLE*>(const_cast<void*>(static_cast<const void*>(wfeout))) };

					if (wfexout->SubFormat == KSDATAFORMAT_SUBTYPE_PCM) {
						outPCM = true;
					}
					else if (wfexout->SubFormat == KSDATAFORMAT_SUBTYPE_IEC61937_DTS_HD) {
						infostr += L" -> HDMI DTS-HD";
						// wfeout samplerate, channels and bit depth is not actual
					}
					else if (wfexout->SubFormat == KSDATAFORMAT_SUBTYPE_IEC61937_DOLBY_DIGITAL_PLUS) {
						infostr += L" -> HDMI E-AC-3";
						// wfeout samplerate, channels and bit depth is not actual
					}
					else if (wfexout->SubFormat == KSDATAFORMAT_SUBTYPE_IEC61937_DOLBY_MLP) {
						infostr += L" -> HDMI TrueHD";
						// wfeout samplerate, channels and bit depth is not actual
					}
					break;
				}
				case WAVE_FORMAT_PCM:
					outPCM = true;
					break;
				}
			}
			else if (subtype == MEDIASUBTYPE_IEEE_FLOAT) {
				outPCM = true;
			}

			if (outPCM) {
				const char* const outsf{ SampleFormatToStringA(GetSampleFormat(wfeout)) };
				if (outsf != SampleFormatToStringA(m_InternalSampleFormat)) {
					infostr.AppendFormat(L" -> %hs", outsf);
				}
			}

		}

		return infostr;
	}

	return nullptr;
}

// ISpecifyPropertyPages2

[[nodiscard]] STDMETHODIMP CMpaDecFilter::GetPages(CAUUID* const pPages){
	CheckPointer(pPages, E_POINTER);

	const HRESULT hr{ static_cast<HRESULT>(S_OK) };

	pPages->cElems = 1;
	pPages->pElems = reinterpret_cast<GUID*>(const_cast<void*>(static_cast<const void*>(::CoTaskMemAlloc(sizeof(GUID) * pPages->cElems))));
	CheckPointer(pPages->pElems, E_OUTOFMEMORY);
	pPages->pElems[0] = __uuidof(CMpaDecSettingsWnd);

	return hr;
}

[[nodiscard]] STDMETHODIMP CMpaDecFilter::CreatePage(const GUID& guid, IPropertyPage** const ppPage){
	CheckPointer(ppPage, E_POINTER);

	if (*ppPage != nullptr) {
		return E_INVALIDARG;
	}

	HRESULT hr;

	if (guid == __uuidof(CMpaDecSettingsWnd)) {
		(*ppPage = DNew CInternalPropertyPageTempl<CMpaDecSettingsWnd>(nullptr, &hr))->AddRef();
	}

	return *ppPage ? S_OK : E_FAIL;
}

// IExFilterConfig

[[nodiscard]] STDMETHODIMP CMpaDecFilter::Flt_GetInt64(const LPCSTR field, __int64 * const value){
	CheckPointer(value, E_POINTER);

	if (!std::strcmp(field, "version")) {
		*value  = (static_cast<std::uint64_t>(MPC_VERSION_MAJOR) << 48)
			| (static_cast<std::uint64_t>(MPC_VERSION_MINOR) << 32)
			| (static_cast<std::uint64_t>(MPC_VERSION_PATCH) << 16)
			| (static_cast<std::uint64_t>(MPC_VERSION_REV));
		return S_OK;
	}

	return E_INVALIDARG;
}

[[nodiscard]] STDMETHODIMP CMpaDecFilter::Flt_SetBool(const LPCSTR field, const bool value) {
	if (std::strcmp(field, "stereodownmix") == 0) {
		m_FFAudioDec.SetStereoDownmix(value);
		return S_OK;
	}

	if (std::strcmp(field, "check_bitstream") == 0) {
		if (value) {
			CAutoLock cAutoLock(&m_csReceive);

			m_bNeedBitstreamCheck = TRUE;
			m_bBitstreamSupported.fill(false);
		}

		return S_OK;
	}

	return E_INVALIDARG;
}
