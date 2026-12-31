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

#include <ks.h>
#include <ksmedia.h>
#include "libmpeg2.h"
#include "MpcDvdVideoDecoder.h"

#include <xmmintrin.h>
#include <emmintrin.h>

#include "DSUtil/DSUtil.h"
#include "DSUtil/GolombBuffer.h"
#include "DSUtil/PixelUtils.h"
#include <clsids.h>
#include <moreuuids.h>
#include <mvrInterfaces.h>
#include <IFilterVersion.h>

// option names
#define OPT_REGKEY_MPEGDec  L"Software\\MPC-BE Filters\\DVD Video Decoder"
#define OPT_SECTION_MPEGDec L"Filters\\DVD Video Decoder"
#define OPT_DeintMethod     L"DeinterlaceMethod"
#define OPT_Brightness      L"ProcAmpBrightness"
#define OPT_Contrast        L"ProcAmpContrast"
#define OPT_Hue             L"ProcAmpHue"
#define OPT_Saturation      L"ProcAmpSaturation"
#define OPT_ForcedSubs      L"ForcedSubtitles"
#define OPT_Interlaced      L"Interlaced"

#define EPSILON 1e-4

#ifdef REGISTER_FILTER

const AMOVIESETUP_MEDIATYPE sudPinTypesIn[] = {
	// Base video type of DVD Navigator filter
	{&MEDIATYPE_DVD_ENCRYPTED_PACK, &MEDIASUBTYPE_MPEG2_VIDEO},  // used for MPEG-2 and MPEG-1
	// Extended video types of DVD Navigator filter
	{&MEDIATYPE_Video,              &MEDIASUBTYPE_MPEG2_VIDEO},
	{&MEDIATYPE_MPEG2_PES,          &MEDIASUBTYPE_MPEG2_VIDEO},
};

const AMOVIESETUP_MEDIATYPE sudPinTypesOut[] = {
	{&MEDIATYPE_Video, &MEDIASUBTYPE_NV12},
	{&MEDIATYPE_Video, &MEDIASUBTYPE_YV12},
	{&MEDIATYPE_Video, &MEDIASUBTYPE_YUY2},
};

const AMOVIESETUP_PIN sudpPins[] = {
	{const_cast<LPWSTR>(L"Input"), FALSE, FALSE, FALSE, FALSE, &CLSID_NULL, nullptr, std::size(sudPinTypesIn), sudPinTypesIn},
	{const_cast<LPWSTR>(L"Output"), FALSE, TRUE, FALSE, FALSE, &CLSID_NULL, nullptr, std::size(sudPinTypesOut), sudPinTypesOut}
};

const AMOVIESETUP_FILTER sudFilter[] = {
	{&__uuidof(CMpeg2DecFilter), DvdVideoDecoderName, 0x00600001, std::size(sudpPins), sudpPins, CLSID_LegacyAmFilterCategory},
};

CFactoryTemplate g_Templates[] = {
	{sudFilter[0].strName, sudFilter[0].clsID, CreateInstance<CMpeg2DecFilter>, nullptr, &sudFilter[0]},
	{L"CMpeg2DecPropertyPage", &__uuidof(CMpeg2DecSettingsWnd), CreateInstance<CInternalPropertyPageTempl<CMpeg2DecSettingsWnd> >},
};

int g_cTemplates{ static_cast<int>(std::size(g_Templates)) };

STDAPI DllRegisterServer() {
	return AMovieDllRegisterServer2(TRUE);
}

STDAPI DllUnregisterServer() {
	return AMovieDllRegisterServer2(FALSE);
}

//

#include <ExtLib/Detours/src/detours.h>

BOOL (__stdcall * Real_IsDebuggerPresent)(void)
	= IsDebuggerPresent;

LONG (__stdcall * Real_ChangeDisplaySettingsExA)(LPCSTR a0,
		LPDEVMODEA a1,
		HWND a2,
		DWORD a3,
		LPVOID a4)
	= ChangeDisplaySettingsExA;

LONG (__stdcall * Real_ChangeDisplaySettingsExW)(LPCWSTR a0,
		LPDEVMODEW a1,
		HWND a2,
		DWORD a3,
		LPVOID a4)
	= ChangeDisplaySettingsExW;


BOOL WINAPI Mine_IsDebuggerPresent()
{
#ifdef _DEBUG
	static int count{ 0 };
	DLogIf((count++) == 0, L"Someone calls IsDebuggerPresent!");
#endif
	return FALSE;
}

LONG WINAPI Mine_ChangeDisplaySettingsEx(const LONG ret, const DWORD dwFlags, const LPVOID lParam)
{
	if (dwFlags & CDS_VIDEOPARAMETERS) {
		VIDEOPARAMETERS* const vp{ reinterpret_cast<VIDEOPARAMETERS*>(lParam) };

		if ((vp->Guid == GUIDFromCString(L"{02C62061-1097-11d1-920F-00A024DF156E}"))
				&& (vp->dwFlags & VP_FLAGS_COPYPROTECT)) {
			if (vp->dwCommand == VP_COMMAND_GET) {
				if ((vp->dwTVStandard & VP_TV_STANDARD_WIN_VGA) && (vp->dwTVStandard != VP_TV_STANDARD_WIN_VGA)) {
					DLog(L"Ooops, tv-out enabled? macrovision checks suck...");
					vp->dwTVStandard = VP_TV_STANDARD_WIN_VGA;
				}
			} else if (vp->dwCommand == VP_COMMAND_SET) {
				DLog(L"Ooops, as I already told ya, no need for any macrovision bs here");
				return 0;
			}
		}
	}

	return ret;
}
LONG WINAPI Mine_ChangeDisplaySettingsExA(const LPCSTR lpszDeviceName, const LPDEVMODEA lpDevMode, const HWND hwnd, const DWORD dwFlags, const LPVOID lParam)
{
	return Mine_ChangeDisplaySettingsEx(Real_ChangeDisplaySettingsExA(lpszDeviceName, lpDevMode, hwnd, dwFlags, lParam), dwFlags, lParam);
}
LONG WINAPI Mine_ChangeDisplaySettingsExW(const LPCWSTR lpszDeviceName, const LPDEVMODEW lpDevMode, const HWND hwnd, const DWORD dwFlags, const LPVOID lParam)
{
	return Mine_ChangeDisplaySettingsEx(Real_ChangeDisplaySettingsExW(lpszDeviceName, lpDevMode, hwnd, dwFlags, lParam), dwFlags, lParam);
}

//

#include "filters/filters/Filters.h"

class CMpeg2DecFilterApp : public CFilterApp
{
public:
	[[nodiscard]] BOOL InitInstance() {
		long lError;

		if (!__super::InitInstance()) {
			return FALSE;
		}

		DetourRestoreAfterWith();
		DetourTransactionBegin();
		DetourUpdateThread(::GetCurrentThread());

		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_IsDebuggerPresent)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_IsDebuggerPresent))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_ChangeDisplaySettingsExA)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_ChangeDisplaySettingsExA))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_ChangeDisplaySettingsExW)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_ChangeDisplaySettingsExW))));

		lError = DetourTransactionCommit();
		ASSERT(lError == NOERROR);

		return TRUE;
	}
};

CMpeg2DecFilterApp theApp;

#else

#include "DSUtil/Profile.h"

#endif

static void CalcBrCont(BYTE* const YTbl, const int bright, const int cont) {
	const int Cont{ static_cast<int>(cont * 512 / 100) };
	const int Bright{ static_cast<int>(bright) };

	for (int i{ 0 }; i < 256; ++i) {
		const int y{ static_cast<int>(((Cont * (i - 16)) >> 9) + Bright + 16) };
		YTbl[i] = std::clamp(y, 0, 255);
		//YTbl[i] = std::clamp(y, 16, 235);
	}
}

static void CalcHueSat(BYTE* const UTbl, BYTE* const VTbl, const int hue, const float sat) {
	const int Sat{ static_cast<int>(sat * 512 / 100) };
	const double Hue{ static_cast<double>(hue * 3.1415926 / 180.0) };
	const int Sin{ static_cast<int>((std::sin(Hue) * 4096)) };
	const int Cos{ static_cast<int>((std::cos(Hue) * 4096)) };

	for (int y{ 0 }; y < 256; ++y) {
		for (int x{ 0 }; x < 256; ++x) {
			int u{ static_cast<int>(x - 128) };
			int v{ static_cast<int>(y - 128) };
			const int ux{ static_cast<int>((u * Cos + v * Sin) >> 12) };
			v = (v * Cos - u * Sin) >> 12;
			u = ((ux * Sat) >> 9) + 128;
			v = ((v * Sat) >> 9) + 128;
			u = std::clamp(u, 16, 235);
			v = std::clamp(v, 16, 235);
			UTbl[(y << 8) | x] = u;
			VTbl[(y << 8) | x] = v;
		}
	}
}

class CMpeg2DecControlThread : public CAMThread
{
public:
	explicit CMpeg2DecControlThread(CMpeg2DecFilter * const pMpeg2DecFilter)
		: CAMThread{}
		, m_pMpeg2DecFilter{pMpeg2DecFilter}
	{
		Create();
	}

	~CMpeg2DecControlThread() {
		CallWorker(CMpeg2DecFilter::CNTRL_EXIT);
		Close();
	}

protected:
	[[nodiscard]] DWORD ThreadProc() {
		SetThreadName(static_cast<DWORD>(-1), "CMpeg2DecFilter Control Thread");
		while (TRUE) {
			const DWORD cmd{ static_cast<DWORD>(GetRequest()) };
			switch (cmd) {
			case CMpeg2DecFilter::CNTRL_EXIT:
				Reply(S_OK);
				return 0;
			case CMpeg2DecFilter::CNTRL_REDRAW:
				Reply(S_OK);
				if ((m_pMpeg2DecFilter->IsGraphRunning()) && (m_pMpeg2DecFilter->IsNeedDeliverToRenderer())) {
					m_pMpeg2DecFilter->DeliverToRenderer();
					if (m_pMpeg2DecFilter->IsInterlaced()) {
						m_pMpeg2DecFilter->DeliverToRenderer(); // TODO ???
					}
				}
				break;
			}
		}

		return 1;
	}

private:
	CMpeg2DecFilter *m_pMpeg2DecFilter;
};

//
// CMpeg2DecFilter
//

CMpeg2DecFilter::CMpeg2DecFilter(const LPUNKNOWN lpunk, HRESULT* const phr)
	: CBaseVideoFilter{L"CMpeg2DecFilter", lpunk, phr, __uuidof(this), 1}
{
	if (FAILED(*phr)) {
		return;
	}

	m_pInput = DNew CMpeg2DecInputPin(this, phr, L"Video");
	if (!m_pInput) {
		*phr = E_OUTOFMEMORY;
	}
	if (FAILED(*phr)) {
		return;
	}

	m_pSubpicInput = DNew CSubpicInputPin(this, phr);
	if (!m_pSubpicInput) {
		*phr = E_OUTOFMEMORY;
	}
	if (FAILED(*phr)) {
		return;
	}

	m_pOutput = DNew CBaseVideoOutputPin(L"CBaseVideoOutputPin", this, phr, L"Output");
	if (!m_pOutput) {
		*phr = E_OUTOFMEMORY;
	}
	if (FAILED(*phr)) {
		return;
	}

	m_pClosedCaptionOutput = DNew CClosedCaptionOutputPin(this, m_pLock, phr);
	if (!m_pClosedCaptionOutput) {
		*phr = E_OUTOFMEMORY;
	}
	if (FAILED(*phr)) {
		return;
	}

	m_ControlThread = DNew CMpeg2DecControlThread(this);
	if (!m_ControlThread) {
		*phr = E_OUTOFMEMORY;
	}
	if (FAILED(*phr)) {
		return;
	}

#ifdef REGISTER_FILTER
	CRegKey key;
	if (ERROR_SUCCESS == key.Open(HKEY_CURRENT_USER, OPT_REGKEY_MPEGDec, KEY_READ)) {
		DWORD dw;
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPT_DeintMethod, dw)) {
			m_ditype = discard(static_cast<ditype>(dw), DIAuto, DIAuto, DIBob);
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPT_Brightness, dw)) {
			m_bright = discard(static_cast<int>(dw), 0, -128, 128);
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPT_Contrast, dw)) {
			m_cont = discard(static_cast<int>(dw), 100, 0, 200);
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPT_Hue, dw)) {
			m_hue = discard(static_cast<int>(dw), 0, -180, 180);
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPT_Saturation, dw)) {
			m_sat = discard(static_cast<int>(dw), 0, 0, 200);
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPT_ForcedSubs, dw)) {
			m_fForcedSubs = !!dw;
		}
		if (ERROR_SUCCESS == key.QueryDWORDValue(OPT_Interlaced, dw)) {
			m_fInterlaced = !!dw;
		}
	}
#else
	CProfile& profile{ AfxGetProfile() };
	profile.ReadInt(OPT_SECTION_MPEGDec, OPT_DeintMethod, *reinterpret_cast<int*>(const_cast<void*>(static_cast<const void*>(&m_ditype))), DIAuto, DIBob);
	profile.ReadInt(OPT_SECTION_MPEGDec, OPT_Brightness, m_bright, -128, 128);
	profile.ReadInt(OPT_SECTION_MPEGDec, OPT_Contrast, m_cont, 0, 200);
	profile.ReadInt(OPT_SECTION_MPEGDec, OPT_Hue, m_hue, -180, 180);
	profile.ReadInt(OPT_SECTION_MPEGDec, OPT_Saturation, m_sat, 0, 200);
	profile.ReadBool(OPT_SECTION_MPEGDec, OPT_ForcedSubs, m_fForcedSubs);
	profile.ReadBool(OPT_SECTION_MPEGDec, OPT_Interlaced, m_fInterlaced);
#endif

	CalcBrCont(m_YTbl.data(), m_bright, m_cont);
	CalcHueSat(m_UTbl.data(), m_VTbl.data(), m_hue, m_sat);
}

CMpeg2DecFilter::~CMpeg2DecFilter()
{
	SAFE_DELETE(m_ControlThread);
	SAFE_DELETE(m_pSubpicInput);
	SAFE_DELETE(m_pClosedCaptionOutput);
}

[[nodiscard]] STDMETHODIMP CMpeg2DecFilter::Apply() {
#ifdef REGISTER_FILTER
	CRegKey key;
	if (ERROR_SUCCESS == key.Create(HKEY_CURRENT_USER, OPT_REGKEY_MPEGDec)) {
		key.SetDWORDValue(OPT_DeintMethod, m_ditype);
		key.SetDWORDValue(OPT_Brightness, m_bright);
		key.SetDWORDValue(OPT_Contrast, m_cont);
		key.SetDWORDValue(OPT_Hue, m_hue);
		key.SetDWORDValue(OPT_Saturation, m_sat);
		key.SetDWORDValue(OPT_ForcedSubs, m_fForcedSubs);
		key.SetDWORDValue(OPT_Interlaced, m_fInterlaced);
	}
#else
	CProfile& profile{ AfxGetProfile() };
	profile.WriteInt(OPT_SECTION_MPEGDec, OPT_DeintMethod, m_ditype);
	profile.WriteInt(OPT_SECTION_MPEGDec, OPT_Brightness, m_bright);
	profile.WriteInt(OPT_SECTION_MPEGDec, OPT_Contrast, m_cont);
	profile.WriteInt(OPT_SECTION_MPEGDec, OPT_Hue, m_hue);
	profile.WriteInt(OPT_SECTION_MPEGDec, OPT_Saturation, m_sat);
	profile.WriteBool(OPT_SECTION_MPEGDec, OPT_ForcedSubs, m_fForcedSubs);
	profile.WriteBool(OPT_SECTION_MPEGDec, OPT_Interlaced, m_fInterlaced);
#endif

	return S_OK;
}

void CMpeg2DecFilter::GetOutputSize(int& w, int& h, [[maybe_unused]] int& arx, [[maybe_unused]] int& ary) const {
	if (m_dec && (m_dec->m_info.m_sequence)) {
		w = m_dec->m_info.m_sequence->picture_width;
		h = m_dec->m_info.m_sequence->picture_height;
	}
}

[[nodiscard]] STDMETHODIMP CMpeg2DecFilter::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	return
		QI(IMpcDvdVideoDec)
		QI(ISpecifyPropertyPages)
		QI(ISpecifyPropertyPages2)
		__super::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] int CMpeg2DecFilter::GetPinCount() {
	return 4;
}

[[nodiscard]] CBasePin* CMpeg2DecFilter::GetPin(const int n) {
	switch (n) {
		case 0:
			return m_pInput;
		case 1:
			return m_pOutput;
		case 2:
			return m_pSubpicInput;
		case 3:
			return m_pClosedCaptionOutput;
	}
	return nullptr;
}

[[nodiscard]] HRESULT CMpeg2DecFilter::EndOfStream() {
	CAutoLock cAutoLock(&m_csReceive);
	m_pClosedCaptionOutput->EndOfStream();
	return __super::EndOfStream();
}

[[nodiscard]] HRESULT CMpeg2DecFilter::BeginFlush() {
	m_pClosedCaptionOutput->DeliverBeginFlush();
	return __super::BeginFlush();
}

[[nodiscard]] HRESULT CMpeg2DecFilter::EndFlush() {
	m_pClosedCaptionOutput->DeliverEndFlush();
	return __super::EndFlush();
}

[[nodiscard]] HRESULT CMpeg2DecFilter::NewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate) {
	CAutoLock cAutoLock(&m_csReceive);
	m_pClosedCaptionOutput->DeliverNewSegment(tStart, tStop, dRate);
	m_fDropFrames = false;
	return __super::NewSegment(tStart, tStop, dRate);
}

static std::array<VFormatDesc, 3U> DefaultFormats{
	VFormat_NV12,
	VFormat_YV12,
	VFormat_YUY2,
};

void CMpeg2DecFilter::GetOutputFormats(int& nNumber, VFormatDesc** const ppFormats) {
	nNumber    = std::size(DefaultFormats);
	*ppFormats = DefaultFormats.data();
}

void CMpeg2DecFilter::InputTypeChanged() {
	CAutoLock cAutoLock(&m_csReceive);

	DLog(L"ResetMpeg2Decoder()");

	for (unsigned i{ 0U }; i < std::size(m_dec->m_pictures); ++i) {
		m_dec->m_pictures[i].rtStart = m_dec->m_pictures[i].rtStop = INVALID_TIME+1;
		m_dec->m_pictures[i].fDelivered = false;
		m_dec->m_pictures[i].flags &= ~PIC_MASK_CODING_TYPE;
	}

	const CMediaType& mt{ m_pInput->CurrentMediaType() };

	BYTE* pSequenceHeader{ nullptr };
	DWORD cbSequenceHeader{ 0U };

	if (mt.formattype == FORMAT_MPEGVideo) {
		pSequenceHeader = (reinterpret_cast<MPEG1VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(mt.Format()))))->bSequenceHeader;
		cbSequenceHeader = (reinterpret_cast<MPEG1VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(mt.Format()))))->cbSequenceHeader;
	} else if (mt.formattype == FORMAT_MPEG2_VIDEO) {
		MPEG2VIDEOINFO* const m2vi{ reinterpret_cast<MPEG2VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(mt.Format()))) };
		pSequenceHeader = reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(m2vi->dwSequenceHeader)));
		cbSequenceHeader = m2vi->cbSequenceHeader;
		m_dxvaExtFormat.value = m2vi->hdr.dwControlFlags;
	}

	m_dec->mpeg2_close();
	m_dec->mpeg2_init();

	m_dec->mpeg2_buffer(pSequenceHeader, pSequenceHeader + cbSequenceHeader);

	m_fWaitForKeyFrame = true;

	m_fFilm = false;
	m_fb.flags = 0;
}

void CMpeg2DecFilter::SetDeinterlaceMethod() {
	ASSERT(m_dec->m_info.m_sequence);
	ASSERT(m_dec->m_info.m_display_picture);

	const std::uint32_t seqflags{ static_cast<std::uint32_t>(m_dec->m_info.m_sequence->flags) };
	const std::uint32_t oldflags{ static_cast<std::uint32_t>(m_fb.flags) };
	const std::uint32_t newflags{ static_cast<std::uint32_t>(m_dec->m_info.m_display_picture->flags) };

	if (!(seqflags & SEQ_FLAG_PROGRESSIVE_SEQUENCE)
			&& !(oldflags & PIC_FLAG_REPEAT_FIRST_FIELD)
			&& (newflags & PIC_FLAG_PROGRESSIVE_FRAME)) {
		if (!m_fFilm && (newflags & PIC_FLAG_REPEAT_FIRST_FIELD)) {
			m_fFilm = true;
		} else if (m_fFilm && !(newflags & PIC_FLAG_REPEAT_FIRST_FIELD)) {
			m_fFilm = false;
		}
	}

	if (m_fInterlaced) {
		m_fb.di = DIWeave;
	} else {
		m_fb.di = GetDeinterlaceMethod();

		if (m_fb.di == DIAuto) {
			if (seqflags & SEQ_FLAG_PROGRESSIVE_SEQUENCE) {
				m_fb.di = DIWeave;    // hurray!
			} else if (m_fFilm) {
				m_fb.di = DIWeave;    // we are lucky
			} else if (!(m_fb.flags & PIC_FLAG_PROGRESSIVE_FRAME)) {
				m_fb.di = DIBlend;    // ok, clear thing
			} else
				// big trouble here, the progressive_frame bit is not reliable :'(
				// frames without temporal field diffs can be only detected when ntsc
				// uses the repeat field flag (signaled with m_fFilm), if it's not set
				// or we have pal then we might end up blending the fields unnecessarily...
			{
				m_fb.di = DIBlend;
			}
		}
	}

	m_fb.flags = newflags;
}

void CMpeg2DecFilter::SetTypeSpecificFlags(IMediaSample* const pMS) {
	if (CComQIPtr<IMediaSample2> pMS2{ pMS }) {
		AM_SAMPLE2_PROPERTIES props;
		if (SUCCEEDED(pMS2->GetProperties(sizeof(props), reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&props)))))) {
			props.dwTypeSpecificFlags &= ~0x7f;

			if (m_fInterlaced) {
				if ((m_dec->m_info.m_sequence->flags & SEQ_FLAG_PROGRESSIVE_SEQUENCE) || m_fFilm || m_fb.flags & PIC_FLAG_PROGRESSIVE_FRAME) {
					props.dwTypeSpecificFlags |= AM_VIDEO_FLAG_WEAVE;
				}
			} else {
				props.dwTypeSpecificFlags |= AM_VIDEO_FLAG_WEAVE; // must be progressive after software deinterlacing.
			}

			if (m_fb.flags & PIC_FLAG_TOP_FIELD_FIRST) {
				props.dwTypeSpecificFlags |= AM_VIDEO_FLAG_FIELD1FIRST;
			}
			if (m_fb.flags & PIC_FLAG_REPEAT_FIRST_FIELD) {
				props.dwTypeSpecificFlags |= AM_VIDEO_FLAG_REPEAT_FIELD;
			}

			if ((m_fb.flags & PIC_MASK_CODING_TYPE) == PIC_FLAG_CODING_TYPE_I) {
				props.dwTypeSpecificFlags |= AM_VIDEO_FLAG_I_SAMPLE;
			}
			if ((m_fb.flags & PIC_MASK_CODING_TYPE) == PIC_FLAG_CODING_TYPE_P) {
				props.dwTypeSpecificFlags |= AM_VIDEO_FLAG_P_SAMPLE;
			}
			if ((m_fb.flags & PIC_MASK_CODING_TYPE) == PIC_FLAG_CODING_TYPE_B) {
				props.dwTypeSpecificFlags |= AM_VIDEO_FLAG_B_SAMPLE;
			}

			pMS2->SetProperties(sizeof(props), reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&props))));
		}
	}
}

[[nodiscard]] HRESULT CMpeg2DecFilter::Transform(IMediaSample* const pIn) {
	BYTE* pDataIn{ nullptr };
	HRESULT hr{ static_cast<HRESULT>(pIn->GetPointer(&pDataIn)) };
	if (FAILED(hr)) {
		return hr;
	}

	long len{ static_cast<long>(pIn->GetActualDataLength()) };

	(static_cast<CDeCSSInputPin*>(m_pInput))->StripPacket(pDataIn, len);

	if (pIn->IsDiscontinuity() == S_OK) {
		InputTypeChanged();
	}

	REFERENCE_TIME rtStart{ INVALID_TIME }, rtStop{ INVALID_TIME };
	hr = pIn->GetTime(&rtStart, &rtStop);
	if (FAILED(hr)) {
		rtStart = rtStop = INVALID_TIME;
	}

	int nInvalidBufferCount{ 0 };
	while (len >= 0) {
		mpeg2_state_t state{ m_dec->mpeg2_parse() };

		if ((state == STATE_BUFFER) || (state == STATE_INVALID)) {
			++nInvalidBufferCount;
		} else {
			nInvalidBufferCount = 0;
		}

		if ((nInvalidBufferCount == 3) && (m_dec->m_decoder.m_mpeg1)) {
			DLog(L"CMpeg2DecFilter::Transform() : flush decoder");
			InputTypeChanged();
			return S_OK;
		}

		switch (state) {
			case STATE_BUFFER:
				if (len > 0) {
					m_dec->mpeg2_buffer(pDataIn, pDataIn + len);
					len = 0;
				} else {
					len = -1;
				}
				break;
			case STATE_INVALID:
				DLog(L"CMpeg2DecFilter::Transform : *** STATE_INVALID");
				break;
			case STATE_GOP:
				m_pClosedCaptionOutput->Deliver(m_dec->m_info.m_user_data, m_dec->m_info.m_user_data_len);
				break;
			case STATE_SEQUENCE:
				m_AvgTimePerFrame = m_dec->m_info.m_sequence->frame_period
									? 10i64 * m_dec->m_info.m_sequence->frame_period / 27
									: (reinterpret_cast<VIDEOINFOHEADER*>(const_cast<void*>(static_cast<const void*>(m_pInput->CurrentMediaType().Format()))))->AvgTimePerFrame;
				break;
			case STATE_PICTURE:
				m_dec->m_picture->rtStart = rtStart;
				rtStart = INVALID_TIME;
				m_dec->m_picture->fDelivered = false;
				m_dec->mpeg2_skip(m_fDropFrames && ((m_dec->m_picture->flags & PIC_MASK_CODING_TYPE) == PIC_FLAG_CODING_TYPE_B));
				break;
			case STATE_SLICE:
			case STATE_END: {
					mpeg2_picture_t* const picture{ m_dec->m_info.m_display_picture };
					mpeg2_fbuf_t* const fbuf{ m_dec->m_info.m_display_fbuf };

					if (picture && (!(picture->flags & PIC_FLAG_SKIP)) && fbuf) {
						ASSERT(!picture->fDelivered);

						picture->fDelivered = true;

						// frame buffer

						const int w{ static_cast<int>(m_dec->m_info.m_sequence->picture_width) };
						const int h{ static_cast<int>(m_dec->m_info.m_sequence->picture_height) };
						const int pitch{ static_cast<int>((m_dec->m_info.m_sequence->width + 31) & ~31) };

						if ((m_fb.w != w) || (m_fb.h != h) || (m_fb.pitch != pitch)) {
							m_fb.Alloc(w, h, pitch);
						}

						// start - end

						m_fb.rtStart = picture->rtStart;
						if (m_fb.rtStart == INVALID_TIME) {
							m_fb.rtStart = m_fb.rtStop;
						}
						m_fb.rtStop = m_fb.rtStart + m_AvgTimePerFrame * picture->nb_fields / (m_dec->m_info.m_display_picture_2nd ? 1 : 2);

						SetDeinterlaceMethod();

						hr = Deliver();
						if (hr != S_OK) {
							return hr;
						}
					}
				}
				break;
			default:
				break;
		}
	}

	return S_OK;
}

[[nodiscard]] HRESULT CMpeg2DecFilter::Deliver() {
	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	mpeg2_fbuf_t* const fbuf{ m_dec->m_info.m_display_fbuf };
	if (!fbuf) {
		return S_FALSE;
	}

	const int w{ static_cast<int>(m_fb.w) };
	const int h{ static_cast<int>(m_fb.h) };
	const int spitch{ static_cast<int>(m_dec->m_info.m_sequence->width) }; // TODO (..+7)&~7; ?
	const int dpitch{ static_cast<int>(m_fb.pitch) };

	const REFERENCE_TIME rtStart{ m_fb.rtStart };
	const REFERENCE_TIME rtStop{ m_fb.rtStop };

	const bool tff{ static_cast<bool>(!!(m_fb.flags & PIC_FLAG_TOP_FIELD_FIRST)) };

	// deinterlace
	if (m_fb.di == DIWeave) {
		CopyPlane(h,   m_fb.buf[0], dpitch,   fbuf->buf[0], spitch);
		CopyPlane(h/2, m_fb.buf[1], dpitch/2, fbuf->buf[1], spitch/2);
		CopyPlane(h/2, m_fb.buf[2], dpitch/2, fbuf->buf[2], spitch/2);
	}
	else if (m_fb.di == DIBlend) {
		BlendPlane(m_fb.buf[0], fbuf->buf[0], w, h, dpitch, spitch);
		BlendPlane(m_fb.buf[1], fbuf->buf[1], w/2, h/2, dpitch/2, spitch/2);
		BlendPlane(m_fb.buf[2], fbuf->buf[2], w/2, h/2, dpitch/2, spitch/2);
	}
	else if (m_fb.di == DIBob) {
		BobPlane(m_fb.buf[0], fbuf->buf[0], w, h, dpitch, spitch, tff);
		BobPlane(m_fb.buf[1], fbuf->buf[1], w/2, h/2, dpitch/2, spitch/2, tff);
		BobPlane(m_fb.buf[2], fbuf->buf[2], w/2, h/2, dpitch/2, spitch/2, tff);

		m_fb.rtStart = rtStart;
		m_fb.rtStop = (rtStart + rtStop) / 2;
	}

	// postproc
	ApplyBrContHueSat(m_fb.buf[0], m_fb.buf[1], m_fb.buf[2], w, h, dpitch);

	// deliver
	if (FAILED(hr = DeliverToRenderer())) {
		return hr;
	}

	if (m_fb.di == DIBob) {
		BobPlane(m_fb.buf[0], fbuf->buf[0], w, h, dpitch, spitch, !tff);
		BobPlane(m_fb.buf[1], fbuf->buf[1], w/2, h/2, dpitch/2, spitch/2, !tff);
		BobPlane(m_fb.buf[2], fbuf->buf[2], w/2, h/2, dpitch/2, spitch/2, !tff);

		m_fb.rtStart = (rtStart + rtStop) / 2;
		m_fb.rtStop = rtStop;

		// postproc
		ApplyBrContHueSat(m_fb.buf[0], m_fb.buf[1], m_fb.buf[2], w, h, dpitch);

		// deliver
		if (FAILED(hr = DeliverToRenderer())) {
			return hr;
		}
	}

	m_llLastDecodeTime = GetPerfCounter();

	return S_OK;
}

[[nodiscard]] HRESULT CMpeg2DecFilter::DeliverToRenderer() {
	if ((m_fb.flags & PIC_MASK_CODING_TYPE) == PIC_FLAG_CODING_TYPE_I) {
		m_fWaitForKeyFrame = false;
	}

	if ((m_fb.rtStart < 0) || m_fWaitForKeyFrame) {
		return S_OK;
	}

	CComPtr<IMediaSample> pOut;
	BYTE* pDataOut{ nullptr };
	HRESULT hr{ static_cast<HRESULT>(GetDeliveryBuffer(m_fb.w, m_fb.h, &pOut, m_AvgTimePerFrame, &m_dxvaExtFormat)) };
	if (FAILED(hr) || (FAILED(hr = pOut->GetPointer(&pDataOut)))) {
		return hr;
	}

	if (m_fb.h == 1088) {
		std::memset(m_fb.buf[0] + m_fb.w*(m_fb.h-8),   0xff, m_fb.pitch*8);
		std::memset(m_fb.buf[1] + m_fb.w*(m_fb.h-8)/4, 0x80, m_fb.pitch*8/4);
		std::memset(m_fb.buf[2] + m_fb.w*(m_fb.h-8)/4, 0x80, m_fb.pitch*8/4);
	}

	BYTE** buf{ m_fb.buf.data() };

	if (m_pSubpicInput->HasAnythingToRender(m_fb.rtStart)) {
		CopyPlane(m_fb.h,   m_fb.buf2[0], m_fb.pitch,   m_fb.buf[0], m_fb.pitch);
		CopyPlane(m_fb.h/2, m_fb.buf2[1], m_fb.pitch/2, m_fb.buf[1], m_fb.pitch/2);
		CopyPlane(m_fb.h/2, m_fb.buf2[2], m_fb.pitch/2, m_fb.buf[2], m_fb.pitch/2);

		buf = m_fb.buf2.data();

		m_pSubpicInput->RenderSubpics(m_fb.rtStart, buf, m_fb.pitch, m_fb.h);
	}

	const auto pBihOut{ GetBitmapInfoHeader(&m_pOutput->CurrentMediaType()) };

	switch (pBihOut->biCompression) {
	case FCC('NV12'):
		CopyYUV420PtoNV12(m_fb.w, m_fb.h, pDataOut, pBihOut->biWidth, buf, m_fb.pitch);
		break;
	case FCC('YV12'):
		CopyYUV420PSwapUV(m_fb.h, pDataOut, pBihOut->biWidth, buf, m_fb.pitch);
		break;
	case FCC('YUY2'):
		const bool interlaced{ static_cast<bool>(!(m_fb.flags & PIC_FLAG_PROGRESSIVE_FRAME)) };
		ConvertYUV420PtoYUY2(m_fb.h, pDataOut, pBihOut->biWidth * 2, buf, m_fb.pitch, interlaced);
		break;
	}

	if (CMpeg2DecInputPin* pPin{ dynamic_cast<CMpeg2DecInputPin*>(m_pInput) }) {
		CAutoLock cAutoLock(&pPin->m_csRateLock);

		if (m_rate.Rate != pPin->m_ratechange.Rate) {
			m_rate.Rate = pPin->m_ratechange.Rate;
			m_rate.StartTime = m_fb.rtStart;
		}
	}

	REFERENCE_TIME rtStart{ m_fb.rtStart };
	REFERENCE_TIME rtStop{ m_fb.rtStop };

	rtStart = m_rate.StartTime + (rtStart - m_rate.StartTime) * m_rate.Rate / 10000;
	rtStop = m_rate.StartTime + (rtStop - m_rate.StartTime) * m_rate.Rate / 10000;

	pOut->SetTime(&rtStart, &rtStop);
	pOut->SetMediaTime(nullptr, nullptr);

	SetTypeSpecificFlags(pOut);

	hr = m_pOutput->Deliver(pOut);

	return hr;
}

[[nodiscard]] HRESULT CMpeg2DecFilter::CheckConnect(const PIN_DIRECTION dir, IPin* const pPin){
	if (dir == PINDIR_OUTPUT) {
		if (GetCLSID(m_pInput->GetConnected()) == CLSID_DVDNavigator) {
			// one of these needed for dynamic format changes

			const CLSID clsid{ GetCLSID(pPin) };

			DWORD ver{ 0U };
			if (CComQIPtr<IFilterVersion> pFV{ GetFilterFromPin(pPin) }) {
				ver = pFV->GetFilterVersion();
			}

			if (((clsid != CLSID_OverlayMixer))
					/*&& clsid != CLSID_OverlayMixer2*/
					&& (clsid != CLSID_VideoMixingRenderer)
					&& (clsid != CLSID_VideoMixingRenderer9)
					&& (clsid != CLSID_EnhancedVideoRenderer)
					&& ((clsid != GUIDFromCString(L"{04FE9017-F873-410E-871E-AB91661A4EF7}"))) // ffdshow Video Decoder
					&& (clsid != CLSID_ffdshowRawVideoFilter)
					&& ((((clsid != CLSID_VSFilter) || (ver < 0x0234)))) // dvobsub
					&& ((((clsid != CLSID_VSFilter_autoloading) || (ver < 0x0234)))) // dvobsub auto
					&& (clsid != CLSID_madVR)
					&& ((clsid != CLSID_DXR)) // Haali's video renderer
					&& (clsid != CLSID_MPCVR)
					&& (clsid != CLSID_FrankyRenderer)) {
				return E_FAIL;
			}
		}
	}

	return __super::CheckConnect(dir, pPin);
}

[[nodiscard]] HRESULT CMpeg2DecFilter::CheckInputType(const CMediaType* const mtIn) {
	if ((mtIn->formattype == FORMAT_MPEG2_VIDEO) && (mtIn->pbFormat)) {
		MPEG2VIDEOINFO* const vih{ reinterpret_cast<MPEG2VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(mtIn->pbFormat))) };
		if ((vih->cbSequenceHeader > 0) && ((vih->dwSequenceHeader[0] & 0x00ffffff) != 0x00010000)) {
			return VFW_E_TYPE_NOT_ACCEPTED;
		}
		BYTE* const pSequenceHeader{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(vih->dwSequenceHeader))) };
		const DWORD cbSequenceHeader{ static_cast<DWORD>(vih->cbSequenceHeader) };

		BYTE id{ 0U };
		CGolombBuffer gb(pSequenceHeader, cbSequenceHeader);
		while (!gb.IsEOF() && (id != 0xb5)) {
			if (!gb.NextMpegStartCode(id)) {
				break;
			}
		}
		if (id == 0xb5) {
			gb.BitRead(4); // startcodeid
			gb.BitRead(1); // profile_levelescape
			gb.BitRead(3); // profile
			gb.BitRead(4); // level
			gb.BitRead(1); // interlaced
			const BYTE chroma{ static_cast<BYTE>(gb.BitRead(2)) };
			if (chroma >= 2) { // current support only 4:2:0 profile
				return VFW_E_TYPE_NOT_ACCEPTED;
			}
		}
	}

	return (((// Base video type of DVD Navigator filter
			mtIn->majortype == MEDIATYPE_DVD_ENCRYPTED_PACK) && (mtIn->subtype == MEDIASUBTYPE_MPEG2_VIDEO)) // used for MPEG-2 and MPEG-1
			// Extended video types of DVD Navigator filter
			|| ((mtIn->majortype == MEDIATYPE_Video) && (mtIn->subtype == MEDIASUBTYPE_MPEG2_VIDEO))
			|| ((mtIn->majortype == MEDIATYPE_MPEG2_PES) && (mtIn->subtype == MEDIASUBTYPE_MPEG2_VIDEO))
			// Video CD?
			//|| mtIn->majortype == MEDIATYPE_Video && mtIn->subtype == MEDIASUBTYPE_MPEG1Packet
			//|| mtIn->majortype == MEDIATYPE_Video && mtIn->subtype == MEDIASUBTYPE_MPEG1Payload)
		)
			? S_OK
			: VFW_E_TYPE_NOT_ACCEPTED;
}

[[nodiscard]] HRESULT CMpeg2DecFilter::CheckTransform(const CMediaType* const mtIn, const CMediaType* const mtOut){
	return SUCCEEDED(__super::CheckTransform(mtIn, mtOut))
		   ? S_OK
		   : VFW_E_TYPE_NOT_ACCEPTED;
}

DWORD g_clock;

[[nodiscard]] HRESULT CMpeg2DecFilter::StartStreaming() {
	const HRESULT hr{ static_cast<HRESULT>(__super::StartStreaming()) };
	if (FAILED(hr)) {
		return hr;
	}

	m_dec.reset(DNew CMpeg2Dec());
	if (!m_dec) {
		return E_OUTOFMEMORY;
	}

	InputTypeChanged();

	//	g_clock = clock();

	return S_OK;
}

[[nodiscard]] HRESULT CMpeg2DecFilter::StopStreaming() {
	m_dec.reset();

	return __super::StopStreaming();
}

[[nodiscard]] HRESULT CMpeg2DecFilter::AlterQuality(const Quality q) {
	if (q.Late > 100*10000i64) {
		m_fDropFrames = true;
	} else if (q.Late <= 0) {
		m_fDropFrames = false;
	}

	//DLog(L"CMpeg2DecFilter::AlterQuality: Type=%d, Proportion=%d, Late=%I64d, TimeStamp=%I64d"), q.Type, q.Proportion, q.Late, q.TimeStamp);
	return S_OK;
}

[[nodiscard]] bool CMpeg2DecFilter::IsGraphRunning() const   {
	if (CComQIPtr<IMediaControl> pMC{ m_pGraph }) {
		OAFilterState fs{ State_Stopped };
		pMC->GetState(0, &fs);
		return (fs == State_Running);
	}

	return false;
}

[[nodiscard]] bool CMpeg2DecFilter::IsNeedDeliverToRenderer() const   {
	const LONGLONG llCurTime{ static_cast<LONGLONG>(GetPerfCounter()) };
	return (llCurTime - m_llLastDecodeTime > m_AvgTimePerFrame);
}

[[nodiscard]] bool CMpeg2DecFilter::IsInterlaced() const   {
	if (m_dec && m_fInterlaced
			&& (!((m_dec->m_info.m_sequence && m_dec->m_info.m_sequence->flags & SEQ_FLAG_PROGRESSIVE_SEQUENCE) || m_fFilm))) {
		return true;
	}

	return false;
}

// ISpecifyPropertyPages2

[[nodiscard]] STDMETHODIMP CMpeg2DecFilter::GetPages(CAUUID* const pPages){
	CheckPointer(pPages, E_POINTER);

	pPages->cElems = 1;
	pPages->pElems = reinterpret_cast<GUID*>(const_cast<void*>(static_cast<const void*>(::CoTaskMemAlloc(sizeof(GUID) * pPages->cElems))));
	pPages->pElems[0] = __uuidof(CMpeg2DecSettingsWnd);

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CMpeg2DecFilter::CreatePage(const GUID& guid, IPropertyPage** const ppPage){
	CheckPointer(ppPage, E_POINTER);

	if (*ppPage != nullptr) {
		return E_INVALIDARG;
	}

	if (guid == __uuidof(CMpeg2DecSettingsWnd)) {
		HRESULT hr;
		(*ppPage = DNew CInternalPropertyPageTempl<CMpeg2DecSettingsWnd>(nullptr, &hr))->AddRef();
	}

	return *ppPage ? S_OK : E_FAIL;
}

// IMpcDvdVideoDec

STDMETHODIMP CMpeg2DecFilter::SetDeinterlaceMethod(const ditype di)
{
	CAutoLock cAutoLock(&m_csProps);

	if ((di < DIAuto) || (di > DIBob)) {
		return E_INVALIDARG;
	}

	m_ditype = di;
	return S_OK;
}

STDMETHODIMP_(ditype) CMpeg2DecFilter::GetDeinterlaceMethod()
{
	CAutoLock cAutoLock(&m_csProps);
	return m_ditype;
}

void CMpeg2DecFilter::ApplyBrContHueSat(BYTE* const srcy, BYTE* const srcu, BYTE* const srcv, const int w, const int h, const int pitch){
	BYTE* srcyPtr{ srcy };
	BYTE* srcuPtr{ srcu };
	BYTE* srcvPtr{ srcv };
	int chromaW{ w };
	int chromaH{ h };
	int chromaPitch{ pitch };
	CAutoLock cAutoLock(&m_csProps);

	if ((m_bright != 0) || (m_cont != 100)) {
		int size{ static_cast<int>(pitch*h) };

		if ((reinterpret_cast<DWORD_PTR>(srcy) & 15) == 0) {
			const short Cont{ static_cast<short>(std::clamp(m_cont * 512 / 100, 0, (1 << 16) - 1)) };
			const short Bright{ static_cast<short>((m_bright + 16)) };

			__m128i bc{ _mm_set_epi16(Bright, Cont, Bright, Cont, Bright, Cont, Bright, Cont) };

			__m128i zero{ _mm_setzero_si128() };
			__m128i _16{ _mm_set1_epi16(16) };
			__m128i _512{ _mm_set1_epi16(512) };

			for (int i{ 0 }, j{ size >> 4 }; i < j; ++i) {
				__m128i r{ _mm_load_si128(reinterpret_cast<__m128i*>(const_cast<void*>(static_cast<const void*>(&srcy[i * 16])))) };

				__m128i rl{ _mm_unpacklo_epi8(r, zero) };
				__m128i rh{ _mm_unpackhi_epi8(r, zero) };

				rl = _mm_subs_epi16(rl, _16);
				rh = _mm_subs_epi16(rh, _16);

				__m128i rll{ _mm_unpacklo_epi16(rl, _512) };
				__m128i rlh{ _mm_unpackhi_epi16(rl, _512) };
				__m128i rhl{ _mm_unpacklo_epi16(rh, _512) };
				__m128i rhh{ _mm_unpackhi_epi16(rh, _512) };

				rll = _mm_madd_epi16(rll, bc);
				rlh = _mm_madd_epi16(rlh, bc);
				rhl = _mm_madd_epi16(rhl, bc);
				rhh = _mm_madd_epi16(rhh, bc);

				rll = _mm_srai_epi32(rll, 9);
				rlh = _mm_srai_epi32(rlh, 9);
				rhl = _mm_srai_epi32(rhl, 9);
				rhh = _mm_srai_epi32(rhh, 9);

				rl = _mm_packs_epi32(rll, rlh);
				rh = _mm_packs_epi32(rhl, rhh);

				r = _mm_packus_epi16(rl, rh);

				_mm_store_si128(reinterpret_cast<__m128i*>(const_cast<void*>(static_cast<const void*>(&srcy[i * 16]))), r);
			}

			srcyPtr += size>>4;
			size &= 15;
		}

		for (; size > 0; --size) {
			*srcyPtr++ = m_YTbl[*srcyPtr];
		}
	}

	if ((m_hue != 0) || (m_sat != 100)) {
		chromaPitch /= 2;
		chromaW /= 2;
		chromaH /= 2;
		for (int size{ static_cast<int>(chromaPitch*chromaH) }; size > 0; --size) {
			const WORD uv{ static_cast<WORD>((*srcvPtr << 8) | *srcuPtr) };
			*srcuPtr++ = m_UTbl[uv];
			*srcvPtr++ = m_VTbl[uv];
		}
	}
}

[[nodiscard]] STDMETHODIMP CMpeg2DecFilter::SetBrightness(const int bright) {
	CAutoLock cAutoLock(&m_csProps);
	CalcBrCont(m_YTbl.data(), m_bright = bright, m_cont);
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CMpeg2DecFilter::SetContrast(const int cont) {
	CAutoLock cAutoLock(&m_csProps);
	CalcBrCont(m_YTbl.data(), m_bright, m_cont = cont);
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CMpeg2DecFilter::SetHue(const int hue) {
	CAutoLock cAutoLock(&m_csProps);
	CalcHueSat(m_UTbl.data(), m_VTbl.data(), m_hue = hue, m_sat);
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CMpeg2DecFilter::SetSaturation(const int sat) {
	CAutoLock cAutoLock(&m_csProps);
	CalcHueSat(m_UTbl.data(), m_VTbl.data(), m_hue, m_sat = sat);
	return S_OK;
}

STDMETHODIMP_(int) CMpeg2DecFilter::GetBrightness()
{
	CAutoLock cAutoLock(&m_csProps);
	return m_bright;
}

STDMETHODIMP_(int) CMpeg2DecFilter::GetContrast()
{
	CAutoLock cAutoLock(&m_csProps);
	return m_cont;
}

STDMETHODIMP_(int) CMpeg2DecFilter::GetHue()
{
	CAutoLock cAutoLock(&m_csProps);
	return m_hue;
}

STDMETHODIMP_(int) CMpeg2DecFilter::GetSaturation()
{
	CAutoLock cAutoLock(&m_csProps);
	return m_sat;
}

[[nodiscard]] STDMETHODIMP CMpeg2DecFilter::EnableForcedSubtitles(const bool fEnable) {
	CAutoLock cAutoLock(&m_csProps);
	m_fForcedSubs = fEnable;
	return S_OK;
}

STDMETHODIMP_(bool) CMpeg2DecFilter::IsForcedSubtitlesEnabled()
{
	CAutoLock cAutoLock(&m_csProps);
	return m_fForcedSubs;
}

[[nodiscard]] STDMETHODIMP CMpeg2DecFilter::EnableInterlaced(const bool fEnable) {
	CAutoLock cAutoLock(&m_csProps);
	m_fInterlaced = fEnable;
	return S_OK;
}

STDMETHODIMP_(bool) CMpeg2DecFilter::IsInterlacedEnabled()
{
	CAutoLock cAutoLock(&m_csProps);
	return m_fInterlaced;
}

//
// CMpeg2DecInputPin
//

CMpeg2DecInputPin::CMpeg2DecInputPin(CTransformFilter* const pFilter, HRESULT* const phr, const LPCWSTR pName)
	: CDeCSSInputPin{L"CMpeg2DecInputPin", pFilter, phr, pName}
{
}

// IKsPropertySet

[[nodiscard]] STDMETHODIMP CMpeg2DecInputPin::Set(REFGUID PropSet, const ULONG Id, const LPVOID pInstanceData, const ULONG InstanceLength, const LPVOID pPropertyData, const ULONG DataLength) {
	if (PropSet != AM_KSPROPSETID_TSRateChange /*&& PropSet != AM_KSPROPSETID_DVD_RateChange*/) {
		return __super::Set(PropSet, Id, pInstanceData, InstanceLength, pPropertyData, DataLength);
	}

	if (PropSet == AM_KSPROPSETID_TSRateChange)
		{ switch (Id) {
			case AM_RATE_SimpleRateChange: {
				AM_SimpleRateChange* const p{ reinterpret_cast<AM_SimpleRateChange*>(const_cast<void*>(static_cast<const void*>(pPropertyData))) };
				if (!m_CorrectTS) {
					return E_PROP_ID_UNSUPPORTED;
				}
				CAutoLock cAutoLock(&m_csRateLock);
				m_ratechange = *p;
				DLog(L"DVD TSRateChange Event : StartTime = %20I64d, Rate = %ld", p->StartTime, p->Rate);
			}
			break;
			case AM_RATE_UseRateVersion: {
				WORD* const p{ reinterpret_cast<WORD*>(const_cast<void*>(static_cast<const void*>(pPropertyData))) };
				if (*p > 0x0101) {
					return E_PROP_ID_UNSUPPORTED;
				}
			}
			break;
			case AM_RATE_CorrectTS: {
				LONG* const p{ reinterpret_cast<LONG*>(const_cast<void*>(static_cast<const void*>(pPropertyData))) };
				m_CorrectTS = *p;
			}
			break;
			default:
				return E_PROP_ID_UNSUPPORTED;
		} }
	/*
		if(PropSet == AM_KSPROPSETID_DVD_RateChange)
		switch(Id)
		{
		case AM_RATE_ChangeRate:
			{
				AM_DVD_ChangeRate* p = (AM_DVD_ChangeRate*)pPropertyData;
			}
			break;
		default:
			return E_PROP_ID_UNSUPPORTED;
		}
	*/
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CMpeg2DecInputPin::Get(REFGUID PropSet, const ULONG Id, const LPVOID pInstanceData, const ULONG InstanceLength, const LPVOID pPropertyData, const ULONG DataLength, ULONG* const pBytesReturned){
	if (PropSet != AM_KSPROPSETID_TSRateChange /*&& PropSet != AM_KSPROPSETID_DVD_RateChange*/) {
		return __super::Get(PropSet, Id, pInstanceData, InstanceLength, pPropertyData, DataLength, pBytesReturned);
	}

	if (PropSet == AM_KSPROPSETID_TSRateChange)
		{ switch (Id) {
			case AM_RATE_SimpleRateChange: {
				[[maybe_unused]] AM_SimpleRateChange* p{ reinterpret_cast<AM_SimpleRateChange*>(const_cast<void*>(static_cast<const void*>(pPropertyData))) };
				return E_PROP_ID_UNSUPPORTED;
			}
			break;
			case AM_RATE_MaxFullDataRate: {
				[[maybe_unused]] AM_MaxFullDataRate* p{ reinterpret_cast<AM_MaxFullDataRate*>(const_cast<void*>(static_cast<const void*>(pPropertyData))) };
				*p = 8 * 10000;
				*pBytesReturned = sizeof(AM_MaxFullDataRate);
			}
			break;
			case AM_RATE_QueryFullFrameRate: {
				AM_QueryRate* const p{ reinterpret_cast<AM_QueryRate*>(const_cast<void*>(static_cast<const void*>(pPropertyData))) };
				p->lMaxForwardFullFrame = 8 * 10000;
				p->lMaxReverseFullFrame = 8 * 10000;
				*pBytesReturned = sizeof(AM_QueryRate);
			}
			break;
			case AM_RATE_QueryLastRateSegPTS: {
				//REFERENCE_TIME* p = (REFERENCE_TIME*)pPropertyData;
				return E_PROP_ID_UNSUPPORTED;
			}
			break;
			default:
				return E_PROP_ID_UNSUPPORTED;
		} }
	/*
		if(PropSet == AM_KSPROPSETID_DVD_RateChange)
		switch(Id)
		{
		case AM_RATE_FullDataRateMax:
			{
				AM_MaxFullDataRate* p = (AM_MaxFullDataRate*)pPropertyData;
			}
			break;
		case AM_RATE_ReverseDecode:
			{
				LONG* p = (LONG*)pPropertyData;
			}
			break;
		case AM_RATE_DecoderPosition:
			{
				AM_DVD_DecoderPosition* p = (AM_DVD_DecoderPosition*)pPropertyData;
			}
			break;
		case AM_RATE_DecoderVersion:
			{
				LONG* p = (LONG*)pPropertyData;
			}
			break;
		default:
			return E_PROP_ID_UNSUPPORTED;
		}
	*/
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CMpeg2DecInputPin::QuerySupported(REFGUID PropSet, const ULONG Id, ULONG* const pTypeSupport){
	if (PropSet != AM_KSPROPSETID_TSRateChange /*&& PropSet != AM_KSPROPSETID_DVD_RateChange*/) {
		return __super::QuerySupported(PropSet, Id, pTypeSupport);
	}

	if (PropSet == AM_KSPROPSETID_TSRateChange)
		{ switch (Id) {
			case AM_RATE_SimpleRateChange:
				*pTypeSupport = KSPROPERTY_SUPPORT_GET | KSPROPERTY_SUPPORT_SET;
				break;
			case AM_RATE_MaxFullDataRate:
			case AM_RATE_QueryFullFrameRate:
			case AM_RATE_QueryLastRateSegPTS:
				*pTypeSupport = KSPROPERTY_SUPPORT_GET;
				break;
			case AM_RATE_UseRateVersion:
			case AM_RATE_CorrectTS:
				*pTypeSupport = KSPROPERTY_SUPPORT_SET;
				break;
			default:
				return E_PROP_ID_UNSUPPORTED;
		} }
	/*
		if(PropSet == AM_KSPROPSETID_DVD_RateChange)
		switch(Id)
		{
		case AM_RATE_ChangeRate:
			*pTypeSupport = KSPROPERTY_SUPPORT_SET;
			break;
		case AM_RATE_FullDataRateMax:
		case AM_RATE_ReverseDecode:
		case AM_RATE_DecoderPosition:
		case AM_RATE_DecoderVersion:
			*pTypeSupport = KSPROPERTY_SUPPORT_GET;
			break;
		default:
			return E_PROP_ID_UNSUPPORTED;
		}
	*/
	return S_OK;
}

//
// CSubpicInputPin
//

#define PTS2RT(pts) (10000i64*pts/90)

CSubpicInputPin::CSubpicInputPin(CTransformFilter* const pFilter, HRESULT* const phr)
	: CMpeg2DecInputPin{pFilter, phr, L"SubPicture"}
{
	m_sppal[0].Y = 0x00;
	m_sppal[0].U = m_sppal[0].V = 0x80;
	m_sppal[1].Y = 0xe0;
	m_sppal[1].U = m_sppal[1].V = 0x80;
	m_sppal[2].Y = 0x80;
	m_sppal[2].U = m_sppal[2].V = 0x80;
	m_sppal[3].Y = 0x20;
	m_sppal[3].U = m_sppal[3].V = 0x80;
}

[[nodiscard]] HRESULT CSubpicInputPin::CheckMediaType(const CMediaType* const mtIn) {
	return ((// Base subpicture type of DVD Navigator filter
			mtIn->majortype == MEDIATYPE_DVD_ENCRYPTED_PACK) && (mtIn->subtype == MEDIASUBTYPE_DVD_SUBPICTURE))
		   ? S_OK
		   : VFW_E_TYPE_NOT_ACCEPTED;
}

[[nodiscard]] HRESULT CSubpicInputPin::SetMediaType(const CMediaType* const mtIn){
	return CBasePin::SetMediaType(mtIn);
}

[[nodiscard]] bool CSubpicInputPin::HasAnythingToRender(const REFERENCE_TIME rt) {
	if (!IsConnected()) {
		return false;
	}

	CAutoLock cAutoLock(&m_csReceive);

	for (const auto& sp : m_dvdspus) {
		if ((sp->m_rtStart <= rt) && (rt < sp->m_rtStop) && (sp->m_fForced || m_spon)) {
			return true;
		}
	}

	return false;
}

void CSubpicInputPin::RenderSubpics(const REFERENCE_TIME rt, BYTE** const yuv, const int w, const int h){
	CAutoLock cAutoLock(&m_csReceive);

	// remove no longer needed things first
	for (auto it{ m_dvdspus.begin() }; it != m_dvdspus.end();) {
		if ((*it)->m_rtStop <= rt) {
			it = m_dvdspus.erase(it);
		} else {
			++it;
		}
	}

	for (const auto& sp : m_dvdspus) {
		if ((sp->m_rtStart <= rt) && (rt < sp->m_rtStop)
				&& (m_spon || (sp->m_fForced && ((static_cast<CMpeg2DecFilter*>(m_pFilter))->IsForcedSubtitlesEnabled())))) {

			const AM_PROPERTY_SPHLI* const psphli{ (m_sphli && (sp->m_rtStart <= PTS2RT(m_sphli->StartPTM)) && (PTS2RT(m_sphli->StartPTM) < sp->m_rtStop)) ? m_sphli.get() : nullptr };

			sp->Render(rt, yuv, w, h, m_sppal.data(), m_fsppal, psphli);
		}
	}
}

[[nodiscard]] HRESULT CSubpicInputPin::Transform(IMediaSample* const pSample) {
	AM_MEDIA_TYPE* pmt;
	HRESULT hr{ static_cast<HRESULT>(pSample->GetMediaType(&pmt)) };
	if (SUCCEEDED(hr) && pmt) {
		CMediaType mt(*pmt);
		SetMediaType(&mt);
		DeleteMediaType(pmt);
	}

	BYTE* pDataIn{ nullptr };
	hr = pSample->GetPointer(&pDataIn);
	if (FAILED(hr)) {
		return hr;
	}

	long len{ static_cast<long>(pSample->GetActualDataLength()) };

	StripPacket(pDataIn, len);

	if (len <= 0) {
		return S_FALSE;
	}

	CAutoLock cAutoLock(&m_csReceive);

	REFERENCE_TIME rtStart{ 0 }, rtStop{ 0 };
	hr = pSample->GetTime(&rtStart, &rtStop);

	if (FAILED(hr)) {
		if (m_dvdspus.size()) {
			auto& sp{ m_dvdspus.back() };
			sp->m_data.insert(sp->m_data.end(), pDataIn, pDataIn + len);
		}
	} else {
		for (auto it{ m_dvdspus.rbegin() }; it != m_dvdspus.rend(); ++it) {
			auto& sp{ *it };
			if (sp->m_rtStop == _I64_MAX) {
				sp->m_rtStop = rtStart;
				break;
			}
		}

		auto p{ std::make_unique<dvdspu>() };

		p->m_rtStart = rtStart;
		p->m_rtStop = _I64_MAX;

		p->m_data.assign(pDataIn, pDataIn + len);

		m_dvdspus.emplace_back(std::move(p));
	}

	if (m_dvdspus.size()) {
		m_dvdspus.back()->Parse();
	}

	return S_FALSE;
}

[[nodiscard]] STDMETHODIMP CSubpicInputPin::EndFlush() {
	CAutoLock cAutoLock(&m_csReceive);
	m_dvdspus.clear();
	return S_OK;
}

// IKsPropertySet

[[nodiscard]] static bool IsSPHLIEqual(AM_PROPERTY_SPHLI* const pSPHLI1, AM_PROPERTY_SPHLI* const pSPHLI2) {
	return (pSPHLI1 && pSPHLI2
			&& (pSPHLI1->StartX == pSPHLI2->StartX)
			&& (pSPHLI1->StopX  == pSPHLI2->StopX)
			&& (pSPHLI1->StartY == pSPHLI2->StartY)
			&& (pSPHLI1->StopY  == pSPHLI2->StopY)
			&& !std::memcmp(&pSPHLI1->ColCon, &pSPHLI2->ColCon, sizeof(AM_COLCON)));
}

[[nodiscard]] STDMETHODIMP CSubpicInputPin::Set(REFGUID PropSet, const ULONG Id, const LPVOID pInstanceData, const ULONG InstanceLength, const LPVOID pPropertyData, const ULONG DataLength) {
	if (PropSet != AM_KSPROPSETID_DvdSubPic) {
		return __super::Set(PropSet, Id, pInstanceData, InstanceLength, pPropertyData, DataLength);
	}

	bool bRefresh{ false };

	switch (Id) {
		case AM_PROPERTY_DVDSUBPIC_PALETTE: {
			CAutoLock cAutoLock(&m_csReceive);

			AM_PROPERTY_SPPAL* const pSPPAL{ reinterpret_cast<AM_PROPERTY_SPPAL*>(const_cast<void*>(static_cast<const void*>(pPropertyData))) };
			std::memcpy(m_sppal.data(), pSPPAL->sppal, sizeof(AM_PROPERTY_SPPAL));
			m_fsppal = true;

			DLog(L"DVD Palette Event");
		}
		break;
		case AM_PROPERTY_DVDSUBPIC_HLI: {
			CAutoLock cAutoLock(&m_csReceive);

			AM_PROPERTY_SPHLI* const pSPHLI{ reinterpret_cast<AM_PROPERTY_SPHLI*>(const_cast<void*>(static_cast<const void*>(pPropertyData))) };

			if (pSPHLI->HLISS) {
				if (!m_sphli || !IsSPHLIEqual(pSPHLI, m_sphli.get())) {
					bRefresh = true;
					m_sphli.reset(DNew AM_PROPERTY_SPHLI(*pSPHLI));

					DLog(L"DVD HLI Event: %20I64d -> %20I64d, (%u,%u) - (%u,%u)",
						 PTS2RT(pSPHLI->StartPTM), PTS2RT(pSPHLI->EndPTM),
						 pSPHLI->StartX, pSPHLI->StartY, pSPHLI->StopX, pSPHLI->StopY);
				}
			} else {
				m_sphli.reset();
			}
		}
		break;
		case AM_PROPERTY_DVDSUBPIC_COMPOSIT_ON: {
			CAutoLock cAutoLock(&m_csReceive);

			AM_PROPERTY_COMPOSIT_ON* const pCompositOn{ reinterpret_cast<AM_PROPERTY_COMPOSIT_ON*>(const_cast<void*>(static_cast<const void*>(pPropertyData))) };
			m_spon = *pCompositOn;

			DLog(L"DVD Composit Event");
		}
		break;
		default:
			return E_PROP_ID_UNSUPPORTED;
	}

	if (bRefresh) {
		(static_cast<CMpeg2DecFilter*>(m_pFilter))->ControlCmd(CMpeg2DecFilter::CNTRL_REDRAW);
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSubpicInputPin::QuerySupported(REFGUID PropSet, const ULONG Id, ULONG* const pTypeSupport){
	if (PropSet != AM_KSPROPSETID_DvdSubPic) {
		return __super::QuerySupported(PropSet, Id, pTypeSupport);
	}

	switch (Id) {
		case AM_PROPERTY_DVDSUBPIC_PALETTE:
		case AM_PROPERTY_DVDSUBPIC_HLI:
		case AM_PROPERTY_DVDSUBPIC_COMPOSIT_ON:
			*pTypeSupport = KSPROPERTY_SUPPORT_SET;
			break;
		default:
			return E_PROP_ID_UNSUPPORTED;
	}

	return S_OK;
}

// CSubpicInputPin::dvdspu

bool CSubpicInputPin::dvdspu::Parse()
{
	m_offsets.clear();

	const auto p{ m_data.data() };

	const WORD packetsize{ static_cast<WORD>((p[0] << 8) | p[1]) };
	const WORD datasize{ static_cast<WORD>((p[2] << 8) | p[3]) };

	if ((packetsize > m_data.size()) || (datasize > packetsize)) {
		return false;
	}

	int i, next = datasize;

#define GetWORD (p[i] << 8) | p[i + 1]; i += 2

	do {
		i = next;

		const int pts = GetWORD;
		next = GetWORD;

		if ((next > packetsize) || (next < datasize)) {
			return false;
		}

		const REFERENCE_TIME rt{ m_rtStart + 1024 * PTS2RT(pts) };

		for (bool fBreak{ false }; !fBreak; ) {
			int len{ 0 };

			switch (p[i]) {
				case 0x00:
					len = 0;
					break;
				case 0x01:
					len = 0;
					break;
				case 0x02:
					len = 0;
					break;
				case 0x03:
					len = 2;
					break;
				case 0x04:
					len = 2;
					break;
				case 0x05:
					len = 6;
					break;
				case 0x06:
					len = 4;
					break;
				case 0x07:
					len = 0;
					break; // TODO
				default:
					len = 0;
					break;
			}

			if (i+len >= packetsize) {
				DLog(L"Warning: Wrong subpicture parameter block ending");
				break;
			}

			switch (p[i++]) {
				case 0x00: // forced start displaying
					m_fForced = true;
					break;
				case 0x01: // normal start displaying
					m_fForced = false;
					break;
				case 0x02: // stop displaying
					m_rtStop = rt;
					break;
				case 0x03:
					m_sphli.ColCon.emph2col	= p[i] >> 4;
					m_sphli.ColCon.emph1col	= p[i] & 0xf;
					m_sphli.ColCon.patcol	= p[i + 1] >> 4;
					m_sphli.ColCon.backcol	= p[i + 1] & 0xf;
					i += 2;
					break;
				case 0x04:
					if (p[i] || p[i + 1]) {
						m_sphli.ColCon.emph2con	= p[i] >> 4;
						m_sphli.ColCon.emph1con	= p[i] & 0xf;
						m_sphli.ColCon.patcon	= p[i + 1] >> 4;
						m_sphli.ColCon.backcon	= p[i + 1] & 0xf;
					}
					i += 2;
					break;
				case 0x05:
					m_sphli.StartX	= (p[i] << 4) + (p[i + 1] >> 4);
					m_sphli.StopX	= ((p[i + 1] & 0x0f) << 8) + p[i + 2] + 1;
					m_sphli.StartY	= (p[i + 3] << 4) + (p[i + 4] >> 4);
					m_sphli.StopY	= ((p[i + 4] & 0x0f) << 8) + p[i + 5] + 1;
					i += 6;
					break;
				case 0x06:
					m_offset[0] = GetWORD;
					m_offset[1] = GetWORD;
					break;
				case 0x07:
					// TODO
					break;
				case 0xff: // end of ctrlblk
					fBreak = true;
					continue;
				default: // skip this ctrlblk
					fBreak = true;
					break;
			}
		}

		offset_t o {rt, m_sphli};
		m_offsets.push_back(o); // is it always going to be sorted?
	} while ((i <= next) && (i < packetsize));

#undef GetWORD

	return true;
}

[[nodiscard]] static BYTE GetNibble(const BYTE* const p, std::uint32_t* const offset, const int& nField, int& fAligned) {
	const BYTE ret{ static_cast<BYTE>((p[offset[nField]] >> (fAligned << 2)) & 0x0f) };
	offset[nField] += 1 - fAligned;
	fAligned = !fAligned;
	return ret;
}

static void DrawPixel(BYTE** const yuv, const CPoint pt, const int pitch, const AM_DVD_YUV c) {
	if (c.Reserved == 0) {
		return;
	}
	const int contrast{ static_cast<int>(c.Reserved) };
	CPoint pixel{ pt };
	int rowPitch{ pitch };

	BYTE* p{ &yuv[0][pixel.y * rowPitch + pixel.x] };
	//*p = (*p*(15-contrast) + c.Y*contrast)>>4;
	*p -= (*p - c.Y) * contrast >> 4;

	if (pixel.y & 1) {
		return;    // since U/V is half res there is no need to overwrite the same line again
	}

	pixel.x = (pixel.x + 1) / 2;
	pixel.y = (pixel.y /*+ 1*/) / 2; // only paint the upper field always, don't round it
	rowPitch /= 2;

	// U/V is exchanged? wierd but looks true when comparing the outputted colors from other decoders

	p = &yuv[1][pixel.y * rowPitch + pixel.x];
	//*p = (BYTE)(((((int)*p-0x80)*(15-contrast) + ((int)c.V-0x80)*contrast) >> 4) + 0x80);
	*p -= (*p - c.V) * contrast >> 4;

	p = &yuv[2][pixel.y * rowPitch + pixel.x];
	//*p = (BYTE)(((((int)*p-0x80)*(15-contrast) + ((int)c.U-0x80)*contrast) >> 4) + 0x80);
	*p -= (*p - c.U) * contrast >> 4;

	// Neighter of the blending formulas are accurate (">>4" should be "/15").
	// Even though the second one is a bit worse, since we are scaling the difference only,
	// the error is still not noticable.
}

template<typename Func>
static void DrawPixels(BYTE** const yuv, const int pitch, const CPoint pt, const int len, const CRect& rc, const std::uint32_t code, const Func& ColorFunc){
	CPoint pixel{ pt };
	int remaining{ len };
	if ((pixel.y < rc.top) || (pixel.y >= rc.bottom)) {
		return;
	}
	if (pixel.x < rc.left) {
		remaining -= rc.left - pixel.x;
		pixel.x = rc.left;
	}
	if (pixel.x + remaining > rc.right) {
		remaining = rc.right - pixel.x;
	}
	if ((remaining <= 0) || (pixel.x >= rc.right)) {
		return;
	}

	while (remaining-- > 0) {
		DrawPixel(yuv, pixel, pitch, ColorFunc(pixel, code));
		++pixel.x;
	}
}

void CSubpicInputPin::dvdspu::Render(const REFERENCE_TIME rt, BYTE** const yuv, const int w, const int h, AM_DVD_YUV* const sppal, const bool fsppal, const AM_PROPERTY_SPHLI* const psphli)
{
	auto getSphli { [&]() -> const AM_PROPERTY_SPHLI& {
		if (m_offsets.size() > 1U) {
			for (const auto& o : m_offsets) {
				if (rt >= o.rt) {
					return o.sphli;
				}
			}
		}

		return m_sphli;
	}};

	const auto p{ m_data.data() };
	std::array<std::uint32_t, 2U> offset{m_offset[0], m_offset[1]};

	auto& sphli{ getSphli() };
	CPoint pt{sphli.StartX, sphli.StartY};
	CRect rc{pt, CPoint{sphli.StopX, sphli.StopY}};

	CRect rcclip{0, 0, w, h};
	rcclip &= rc;

	std::array<AM_DVD_YUV, 4U> pal{};
	pal[0] = sppal[fsppal ? sphli.ColCon.backcol : 0];
	pal[0].Reserved = sphli.ColCon.backcon;
	pal[1] = sppal[fsppal ? sphli.ColCon.patcol : 1];
	pal[1].Reserved = sphli.ColCon.patcon;
	pal[2] = sppal[fsppal ? sphli.ColCon.emph1col : 2];
	pal[2].Reserved = sphli.ColCon.emph1con;
	pal[3] = sppal[fsppal ? sphli.ColCon.emph2col : 3];
	pal[3].Reserved = sphli.ColCon.emph2con;

	CRect rcSphli;
	std::array<AM_DVD_YUV, 4U> palSphli{};
	if (psphli) {
		rcSphli = rcclip;
		rcSphli &= CRect{psphli->StartX, psphli->StartY, psphli->StopX, psphli->StopY};

		palSphli[0] = sppal[fsppal ? psphli->ColCon.backcol : 0];
		palSphli[0].Reserved = psphli->ColCon.backcon;
		palSphli[1] = sppal[fsppal ? psphli->ColCon.patcol : 1];
		palSphli[1].Reserved = psphli->ColCon.patcon;
		palSphli[2] = sppal[fsppal ? psphli->ColCon.emph1col : 2];
		palSphli[2].Reserved = psphli->ColCon.emph1con;
		palSphli[3] = sppal[fsppal ? psphli->ColCon.emph2col : 3];
		palSphli[3].Reserved = psphli->ColCon.emph2con;
	}

	int nField{ 0 };
	int fAligned{ 1 };

	std::array<DWORD, 2U> end{offset[1], (p[2] << 8) | p[3]};
	if (offset[0] > offset[1]) {
		end[0] = (p[2] << 8) | p[3];
		end[1] = offset[0];
	}

	auto ColorFunc { [&](const CPoint pt, const std::uint32_t code) {
		if (psphli && rcSphli.PtInRect(pt)) {
			return palSphli[code];
		}
		return pal[code];
	}};

	while (((nField == 0) && (offset[0] < end[0])) || ((nField == 1) && (offset[1] < end[1]))) {
		std::uint32_t code;

		if (((code = GetNibble(p, offset.data(), nField, fAligned)) >= 0x4)
				|| ((code = (code << 4) | GetNibble(p, offset.data(), nField, fAligned)) >= 0x10)
				|| ((code = (code << 4) | GetNibble(p, offset.data(), nField, fAligned)) >= 0x40)
				|| ((code = (code << 4) | GetNibble(p, offset.data(), nField, fAligned)) >= 0x100)) {
			const auto len{ code >> 2 };
			DrawPixels(yuv, w, pt, len, rcclip, code & 3, ColorFunc);
			if ((pt.x += len) < rc.right) {
				continue;
			}
		}

		DrawPixels(yuv, w, pt, rc.right - pt.x, rcclip, code & 3, ColorFunc);

		if (!fAligned) {
			GetNibble(p, offset.data(), nField, fAligned);    // align to byte
		}

		pt.x = rc.left;
		++pt.y;
		nField = 1 - nField;
	}
}

//
// CClosedCaptionOutputPin
//

CClosedCaptionOutputPin::CClosedCaptionOutputPin(CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr)
	: CBaseOutputPin{L"CClosedCaptionOutputPin", pFilter, pLock, phr, L"~CC"}
{
}

[[nodiscard]] HRESULT CClosedCaptionOutputPin::CheckMediaType(const CMediaType* const mtOut) {
	return (mtOut->majortype == MEDIATYPE_AUXLine21Data) && (mtOut->subtype == MEDIASUBTYPE_Line21_GOPPacket)
		   ? S_OK
		   : VFW_E_TYPE_NOT_ACCEPTED;
}

[[nodiscard]] HRESULT CClosedCaptionOutputPin::GetMediaType(const int iPosition, CMediaType* const pmt) {
	if (iPosition < 0) {
		return E_INVALIDARG;
	}
	if (iPosition > 0) {
		return VFW_S_NO_MORE_ITEMS;
	}

	pmt->InitMediaType();
	pmt->majortype = MEDIATYPE_AUXLine21Data;
	pmt->subtype = MEDIASUBTYPE_Line21_GOPPacket;
	pmt->formattype = FORMAT_None;
	pmt->lSampleSize = 200;

	return S_OK;
}

[[nodiscard]] HRESULT CClosedCaptionOutputPin::DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties){
	pProperties->cBuffers = 1;
	pProperties->cbBuffer = 2048;
	pProperties->cbAlign  = 1;
	pProperties->cbPrefix = 0;

	ALLOCATOR_PROPERTIES Actual;
	const HRESULT hr{ static_cast<HRESULT>(pAllocator->SetProperties(pProperties, &Actual)) };
	if (FAILED(hr)) {
		return hr;
	}

	return (pProperties->cBuffers > Actual.cBuffers) || (pProperties->cbBuffer > Actual.cbBuffer)
		   ? E_FAIL
		   : NOERROR;
}

[[nodiscard]] HRESULT CClosedCaptionOutputPin::Deliver(const void* const ptr, const int len){
	HRESULT hr{ static_cast<HRESULT>(S_FALSE) };

	if ((len > 4) && ptr && (GETU32(ptr) == 0xf8014343) && IsConnected()) {
		CComPtr<IMediaSample> pSample;
		GetDeliveryBuffer(&pSample, nullptr, nullptr, 0);
		BYTE* pData{ nullptr };
		pSample->GetPointer(&pData);
		GETU32(pData) = 0xb2010000;
		std::memcpy(pData + 4, ptr, len);
		pSample->SetActualDataLength(len + 4);
		hr = __super::Deliver(pSample);
	}

	return hr;
}
