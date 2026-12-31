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
#include <cstring>
#include <cmath>
#include <cstddef>

#include "MatroskaMuxer.h"
#include "DSUtil/DSUtil.h"
#include <moreuuids.h>

using namespace MatroskaWriter;

#ifdef REGISTER_FILTER

const AMOVIESETUP_MEDIATYPE sudPinTypesOut[] = {
	{&MEDIATYPE_Stream, &MEDIASUBTYPE_Matroska}
};

const AMOVIESETUP_PIN sudpPins[] = {
	{const_cast<LPWSTR>(L"Input"), FALSE, FALSE, FALSE, TRUE, &CLSID_NULL, nullptr, 0, nullptr},
	{const_cast<LPWSTR>(L"Output"), FALSE, TRUE, FALSE, FALSE, &CLSID_NULL, nullptr, std::size(sudPinTypesOut), sudPinTypesOut}
};

const AMOVIESETUP_FILTER sudFilter[] = {
	{&__uuidof(CMatroskaMuxerFilter), MatroskaMuxerName, MERIT_DO_NOT_USE, std::size(sudpPins), sudpPins, CLSID_LegacyAmFilterCategory}
};

CFactoryTemplate g_Templates[] = {
	{sudFilter[0].strName, sudFilter[0].clsID, CreateInstance<CMatroskaMuxerFilter>, nullptr, &sudFilter[0]}
};

int g_cTemplates{ static_cast<int>(std::size(g_Templates)) };

STDAPI DllRegisterServer() {
	return AMovieDllRegisterServer2(TRUE);
}

STDAPI DllUnregisterServer() {
	return AMovieDllRegisterServer2(FALSE);
}

#include "filters/filters/Filters.h"

CFilterApp theApp;

#endif

//
// CMatroskaMuxerFilter
//

CMatroskaMuxerFilter::CMatroskaMuxerFilter(const LPUNKNOWN pUnk, HRESULT* const phr)
	: CBaseFilter{L"CMatroskaMuxerFilter", pUnk, this, __uuidof(this)}
	, m_rtCurrent{0}
	, m_fNegative{true}
	, m_fPositive{false}
{
	if (phr) {
		*phr = S_OK;
	}

	m_pOutput.reset(DNew CMatroskaMuxerOutputPin(L"CMatroskaMuxerOutputPin", this, this, phr));

	AddInput();

	std::srand(std::clock());
}

CMatroskaMuxerFilter::~CMatroskaMuxerFilter()
{
	CAutoLock cAutoLock(this);
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	CheckPointer(ppv, E_POINTER);

	*ppv = nullptr;

	return
		//QI(IAMFilterMiscFlags)
		QI(IMediaSeeking)
		QI(IMatroskaMuxer)
		__super::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] UINT CMatroskaMuxerFilter::GetTrackNumber(const CBasePin* const pPin) const {
	UINT nTrackNumber{ 0U };

	for (const auto& pInput : m_pInputs) {
		++nTrackNumber;
		if (pInput.get() == pPin) {
			return nTrackNumber;
		}
	}

	return 0;
}

void CMatroskaMuxerFilter::AddInput() {
	for (const auto& pPin : m_pInputs) {
		if (!pPin->IsConnected()) {
			return;
		}
	}

	CStringW name;
	name.Format(L"Track %zu", m_pInputs.size() + 1);

	HRESULT hr;
	m_pInputs.emplace_back(DNew CMatroskaMuxerInputPin(name, this, this, &hr));
}

[[nodiscard]] int CMatroskaMuxerFilter::GetPinCount() {
	return static_cast<int>(m_pInputs.size()) + (m_pOutput ? 1 : 0);
}

[[nodiscard]] CBasePin* CMatroskaMuxerFilter::GetPin(const int n) {
	CAutoLock cAutoLock(this);

	if ((n >= 0) && (n < static_cast<int>(m_pInputs.size()))) {
		auto it{ m_pInputs.begin() };
		std::advance(it, n);

		return (*it).get();
	}

	if ((n == static_cast<int>(m_pInputs.size())) && m_pOutput) {
		return m_pOutput.get();
	}

	return nullptr;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::Stop() {
	CAutoLock cAutoLock(this);

	HRESULT hr;

	if (FAILED(hr = __super::Stop())) {
		return hr;
	}

	CallWorker(CMD_EXIT);

	return hr;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::Pause() {
	CAutoLock cAutoLock(this);

	const FILTER_STATE fs{ m_State };

	HRESULT hr;

	if (FAILED(hr = __super::Pause())) {
		return hr;
	}

	if ((fs == State_Stopped) && m_pOutput) {
		CAMThread::Create();
		CallWorker(CMD_RUN);
	}

	return hr;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::Run(const REFERENCE_TIME tStart) {
	CAutoLock cAutoLock(this);

	HRESULT hr;

	if (FAILED(hr = __super::Run(tStart))) {
		return hr;
	}

	return hr;
}

// IAMFilterMiscFlags

STDMETHODIMP_(ULONG) CMatroskaMuxerFilter::GetMiscFlags()
{
	return AM_FILTER_MISC_FLAGS_IS_RENDERER;
}

// IMediaSeeking

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::GetCapabilities(DWORD* const pCapabilities){
	CheckPointer(pCapabilities, E_POINTER);

	*pCapabilities = AM_SEEKING_CanGetDuration | AM_SEEKING_CanGetCurrentPos;

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::CheckCapabilities(DWORD* const pCapabilities){
	CheckPointer(pCapabilities, E_POINTER);
	if (*pCapabilities == 0) {
		return S_OK;
	}
	DWORD caps;
	GetCapabilities(&caps);
	caps &= *pCapabilities;
	return caps == 0 ? E_FAIL : caps == *pCapabilities ? S_OK : S_FALSE;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::IsFormatSupported(const GUID* const pFormat) {
	return !pFormat ? E_POINTER : *pFormat == TIME_FORMAT_MEDIA_TIME ? S_OK : S_FALSE;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::QueryPreferredFormat(GUID* const pFormat){
	return GetTimeFormat(pFormat);
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::GetTimeFormat(GUID* const pFormat){
	CheckPointer(pFormat, E_POINTER);

	*pFormat = TIME_FORMAT_MEDIA_TIME;

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::IsUsingTimeFormat(const GUID* const pFormat){
	return IsFormatSupported(pFormat);
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::SetTimeFormat(const GUID* const pFormat){
	return S_OK == IsFormatSupported(pFormat) ? S_OK : E_INVALIDARG;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::GetDuration(LONGLONG* const pDuration){
	CheckPointer(pDuration, E_POINTER);
	*pDuration = 0;
	for (const auto& pInput : m_pInputs) {
		const REFERENCE_TIME rt{ pInput->m_rtDur };
		if (rt > *pDuration) {
			*pDuration = rt;
		}
	}
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::GetStopPosition([[maybe_unused]] LONGLONG* const pStop) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::GetCurrentPosition(LONGLONG* const pCurrent){
	CheckPointer(pCurrent, E_POINTER);
	*pCurrent = m_rtCurrent;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::ConvertTimeFormat([[maybe_unused]] LONGLONG* const pTarget, [[maybe_unused]] const GUID* const pTargetFormat, [[maybe_unused]] const LONGLONG Source, [[maybe_unused]] const GUID* const pSourceFormat) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::SetPositions([[maybe_unused]] LONGLONG* const pCurrent, [[maybe_unused]] const DWORD dwCurrentFlags, [[maybe_unused]] LONGLONG* const pStop, [[maybe_unused]] const DWORD dwStopFlags) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::GetPositions([[maybe_unused]] LONGLONG* const pCurrent, [[maybe_unused]] LONGLONG* const pStop) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::GetAvailable([[maybe_unused]] LONGLONG* const pEarliest, [[maybe_unused]] LONGLONG* const pLatest) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::SetRate([[maybe_unused]] const double dRate) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::GetRate([[maybe_unused]] double* const pdRate) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::GetPreroll([[maybe_unused]] LONGLONG* const pllPreroll) {
	return E_NOTIMPL;
}

// IMatroskaMuxer

[[nodiscard]] STDMETHODIMP CMatroskaMuxerFilter::CorrectTimeOffset(const bool fNegative, const bool fPositive) {
	m_fNegative = fNegative;
	m_fPositive = fPositive;
	return S_OK;
}

//

[[nodiscard]] ULONGLONG GetStreamPosition(IStream* const pStream) {
	ULARGE_INTEGER pos {0, 0};
	pStream->Seek(*reinterpret_cast<LARGE_INTEGER*>(const_cast<void*>(static_cast<const void*>(&pos))), STREAM_SEEK_CUR, &pos);
	return pos.QuadPart;
}

[[nodiscard]] ULONGLONG SetStreamPosition(IStream* const pStream, const ULONGLONG seekpos){
	LARGE_INTEGER pos;
	pos.QuadPart = seekpos;
	ULARGE_INTEGER posnew;
	posnew.QuadPart = GetStreamPosition(pStream);
	pStream->Seek(pos, STREAM_SEEK_SET, &posnew);
	return posnew.QuadPart;
}

#pragma warning(push)
#pragma warning(disable: 4702)
[[nodiscard]] DWORD CMatroskaMuxerFilter::ThreadProc() {
	CComQIPtr<IStream> pStream;

	if (!m_pOutput || (!(pStream = m_pOutput->GetConnected()))) {
		for (;;) {
			const DWORD cmd{ static_cast<DWORD>(GetRequest()) };
			if (cmd == CMD_EXIT) {
				CAMThread::m_hThread = nullptr;
			}
			Reply(S_OK);
			if (cmd == CMD_EXIT) {
				return 0;
			}
		}
	}

	REFERENCE_TIME rtDur{ 0 };
	GetDuration(&rtDur);

	SetStreamPosition(pStream, 0);

	ULARGE_INTEGER uli {0};
	pStream->SetSize(uli);

	EBML hdr;
	hdr.DocType.Set("matroska");
	hdr.DocTypeVersion.Set(1);
	hdr.DocTypeReadVersion.Set(1);
	hdr.Write(pStream);

	Segment().Write(pStream);
	const ULONGLONG segpos{ static_cast<ULONGLONG>(GetStreamPosition(pStream)) };

	// TODO
	UINT64 voidlen{ 100U };
	if (rtDur > 0) {
		voidlen += static_cast<UINT64>(1.0 * rtDur / MAXCLUSTERTIME / 10000 + 0.5) * 20;
	} else {
		voidlen += static_cast<UINT64>(1.0 * 1000 * 60 * 60 * 24 / MAXCLUSTERTIME + 0.5) * 20; // when no duration is known, allocate for 24 hours (~340k)
	}
	const ULONGLONG voidpos{ static_cast<ULONGLONG>(GetStreamPosition(pStream)) };
	{
		Void v(voidlen);
		voidlen = v.Size();
		v.Write(pStream);
	}

	// Meta Seek

	Seek seek;
	std::unique_ptr<SeekHead> sh;

	// Segment Info

	sh.reset(DNew SeekHead());
	sh->ID.Set(0x1549A966);
	sh->Position.Set(GetStreamPosition(pStream) - segpos);
	seek.SeekHeads.emplace_back(std::move(sh));

	const ULONGLONG infopos{ static_cast<ULONGLONG>(GetStreamPosition(pStream)) };
	Info info;
	info.MuxingApp.Set(L"DirectShow Matroska Muxer");
	info.TimeCodeScale.Set(1000000);
	info.Duration.Set(static_cast<float>(rtDur) / 10000);
	struct tm _2001 {0, 0, 0, 1, 0, 101, 0, 0, 1};
	info.DateUTC.Set((_time64(nullptr) - _mktime64(&_2001)) * 1000000000);
	info.Write(pStream);

	// Tracks

	sh.reset(DNew SeekHead());
	sh->ID.Set(0x1654AE6B);
	sh->Position.Set(GetStreamPosition(pStream) - segpos);
	seek.SeekHeads.emplace_back(std::move(sh));

	UINT64 TrackNumber{ 0U };
	/*
		CNode<Track> Tracks;
		std::unique_ptr<Track> pT(DNew Track());
		POSITION pos = m_pInputs.GetHeadPosition();
		for (int i = 1; pos; i++)
		{
			CMatroskaMuxerInputPin* pPin = m_pInputs.GetNext(pos);
			if (!pPin->IsConnected()) continue;

			std::unique_ptr<TrackEntry> pTE(DNew TrackEntry());
			*pTE = *pPin->GetTrackEntry();
			if (TrackNumber == 0 && pTE->TrackType == TrackEntry::TypeVideo)
				TrackNumber = pTE->TrackNumber;
			pT->TrackEntries.AddTail(pTE);
		}
		Tracks.AddTail(pT);
		Tracks.Write(pStream);

		if (TrackNumber == 0) TrackNumber = 1;
	*/
	bool fTracksWritten{ false };

	//

	Cluster c;
	c.TimeCode.Set(0);

	bool fFirstBlock{ true };
	INT64 firstTimeCode{ 0 };

	std::list<CMatroskaMuxerInputPin*> pActivePins;

	for (const auto& pPin : m_pInputs) {
		if (pPin->IsConnected()) {
			pActivePins.push_back(pPin.get());
		}
	}

	for (;;) {
		const DWORD cmd{ static_cast<DWORD>(GetRequest()) };

		switch (cmd) {
			default:
			case CMD_EXIT:
				CAMThread::m_hThread = nullptr;
				Reply(S_OK);
				return 0;

			case CMD_RUN:
				Reply(S_OK);

				Cue cue;
				ULONGLONG lastcueclusterpos{ static_cast<ULONGLONG>(- 1) };
				INT64 lastcuetimecode{ static_cast<INT64>(- 1) };
				UINT64 nBlocksInCueTrack{ 0U };

				while (!CheckRequest(nullptr)) {
					if (m_State == State_Paused) {
						::Sleep(10);
						continue;
					}

					int nPinsGotSomething{ 0 }, nPinsNeeded{ 0 };
					CMatroskaMuxerInputPin* pPin{ nullptr };
					REFERENCE_TIME rtMin{ _I64_MAX };

					auto it{ pActivePins.begin() };
					while (it != pActivePins.end()) {
						CMatroskaMuxerInputPin* pTmp{ *it };

						CAutoLock cAutoLock(&pTmp->m_csQueue);

						if ((pTmp->m_blocks.empty()) && (pTmp->m_fEndOfStreamReceived)) {
							pActivePins.erase(it++);
							continue;
						} else {
							++it;
						}

						if (pTmp->GetTrackEntry()->TrackType != TrackEntry::TypeSubtitle) {
							++nPinsNeeded;
						}

						if (!pTmp->m_blocks.empty()) {
							if (pTmp->GetTrackEntry()->TrackType != TrackEntry::TypeSubtitle) {
								++nPinsGotSomething;
							}

							if (!pTmp->m_blocks.empty()) {
								const REFERENCE_TIME rt{ pTmp->m_blocks.front()->Block.TimeCode };
								if (rt < rtMin) {
									rtMin = rt;
									pPin = pTmp;
								}
							}
						}
					}

					if (pActivePins.empty()) {
						break;
					}

					if (!pPin || (nPinsNeeded > nPinsGotSomething) || (!pPin && (nPinsGotSomething == 0))) {
						::Sleep(1);
						continue;
					}

					if (!fTracksWritten) {
						CNode<Track> Tracks;
						std::unique_ptr<Track> pT{DNew Track()};

						for (const auto& pActivePin : pActivePins) {
							std::unique_ptr<TrackEntry> pTE{DNew TrackEntry()};
							*pTE = *pActivePin->GetTrackEntry();
							if ((TrackNumber == 0) && (pTE->TrackType == TrackEntry::TypeVideo)) {
								TrackNumber = pTE->TrackNumber;
							}
							pT->TrackEntries.emplace_back(std::move(pTE));
						}

						Tracks.emplace_back(std::move(pT));
						Tracks.Write(pStream);

						if (TrackNumber == 0) {
							TrackNumber = 1;
						}

						fTracksWritten = true;
					}

					ASSERT(pPin);

					std::unique_ptr<BlockGroup> b;

					{
						CAutoLock cAutoLock(&pPin->m_csQueue);
						b = std::move(pPin->m_blocks.front());
						pPin->m_blocks.pop_front();
					}

					if (b) {
						if (fFirstBlock) {
							if (((b->Block.TimeCode < 0) && m_fNegative) || ((b->Block.TimeCode > 0) && m_fPositive)) {
								firstTimeCode = b->Block.TimeCode;
							}
							fFirstBlock = false;
						}

						b->Block.TimeCode -= firstTimeCode;
						b->Block.TimeCodeStop -= firstTimeCode;

						/*
						TRACE(L"Muxing (%d): %I64d-%I64d dur=%I64d (c=%d, co=%dms), cnt=%d, ref=%d\n",
							GetTrackNumber(pPin),
							(INT64)b->Block.TimeCode, (INT64)b->Block.TimeCodeStop, (UINT64)b->BlockDuration,
							(int)((b->Block.TimeCode)/MAXCLUSTERTIME), (int)(b->Block.TimeCode%MAXCLUSTERTIME),
							b->Block.BlockData.GetCount(), (int)b->ReferenceBlock);
						*/
						if (b->Block.TimeCode < SHRT_MIN /*0*/) {
							ASSERT(0);
							continue;
						}

						while (static_cast<INT64>((c.TimeCode + MAXCLUSTERTIME))< b->Block.TimeCode) {
							if (!c.BlockGroups.empty()) {
								sh.reset(DNew SeekHead());
								sh->ID.Set(c.GetID()/*0x1F43B675*/);
								sh->Position.Set(GetStreamPosition(pStream) - segpos);
								seek.SeekHeads.emplace_back(std::move(sh));

								c.Write(pStream); // TODO: write blocks
							}

							c.TimeCode.Set(c.TimeCode + MAXCLUSTERTIME);
							c.BlockGroups.clear();
							nBlocksInCueTrack = 0;
						}

						if (b->Block.TrackNumber == TrackNumber) {
							++nBlocksInCueTrack;
						}

						if ((b->ReferenceBlock == 0) && (b->Block.TrackNumber == TrackNumber)) {
							const ULONGLONG clusterpos{ static_cast<ULONGLONG>(GetStreamPosition(pStream) - segpos) };
							if ((lastcueclusterpos != clusterpos) || (lastcuetimecode + 1000 < b->Block.TimeCode)) {
								std::unique_ptr<CueTrackPosition> ctp{DNew CueTrackPosition()};
								ctp->CueTrack.Set(b->Block.TrackNumber);
								ctp->CueClusterPosition.Set(clusterpos);
								if (!c.BlockGroups.empty()) {
									ctp->CueBlockNumber.Set(nBlocksInCueTrack);
								}
								std::unique_ptr<CuePoint> cp{DNew CuePoint()};
								cp->CueTime.Set(b->Block.TimeCode);
								cp->CueTrackPositions.emplace_back(std::move(ctp));
								cue.CuePoints.emplace_back(std::move(cp));
								lastcueclusterpos = clusterpos;
								lastcuetimecode = b->Block.TimeCode;
							}
						}

						info.Duration.Set(std::max<float>(info.Duration, static_cast<float>(b->Block.TimeCodeStop)));

						m_rtCurrent = b->Block.TimeCode * 10000;

						b->Block.TimeCode -= c.TimeCode;
						c.BlockGroups.emplace_back(std::move(b));
					}
				}

				if (!c.BlockGroups.empty()) {
					sh.reset(DNew SeekHead());
					sh->ID.Set(c.GetID()/*0x1F43B675*/);
					sh->Position.Set(GetStreamPosition(pStream) - segpos);
					seek.SeekHeads.emplace_back(std::move(sh));

					c.Write(pStream);
				}

				if (!cue.CuePoints.empty()) {
					sh.reset(DNew SeekHead());
					sh->ID.Set(cue.GetID()/*0x1C53BB6B*/);
					sh->Position.Set(GetStreamPosition(pStream) - segpos);
					seek.SeekHeads.emplace_back(std::move(sh));

					cue.Write(pStream);
				}

				{
					Tags tags;

					sh.reset(DNew SeekHead());
					sh->ID.Set(tags.GetID());
					sh->Position.Set(GetStreamPosition(pStream) - segpos);
					seek.SeekHeads.emplace_back(std::move(sh));

					tags.Write(pStream);
				}

				SetStreamPosition(pStream, voidpos);
				const UINT64 len{ static_cast<UINT64>(voidlen - seek.Size()) };
				ASSERT((len >= 0) && (len != 1));
				seek.Write(pStream);

				if (len == 0) {
					// nothing to do
				} else if (len >= 2) {
					for (UINT64 i{ 0U }; i < 8; ++i) {
						if ((len >= (static_cast<UINT64>(1) << i * 7) - 2) && (len <= (static_cast<UINT64>(1) << (i + 1) * 7) - 2)) {
							Void(len - 2 - i).Write(pStream);
							break;
						}
					}
				}

				if (std::abs(m_rtCurrent - static_cast<REFERENCE_TIME>(info.Duration) * 10000) > 10000000i64) {
					info.Duration.Set(static_cast<float>(m_rtCurrent) / 10000 + 1);
				}

				SetStreamPosition(pStream, infopos);
				info.Write(pStream);

				// TODO: write some tags

				m_pOutput->DeliverEndOfStream();

				break;
		}
	}

	ASSERT(0); // we should only exit via CMD_EXIT
#pragma warning(pop)
}

//
// CMatroskaMuxerInputPin
//

CMatroskaMuxerInputPin::CMatroskaMuxerInputPin(const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr)
	: CBaseInputPin{L"CMatroskaMuxerInputPin", pFilter, pLock, phr, pName}
	, m_fActive{false}
	, m_rtLastStart{0}
	, m_rtLastStop{0}
	, m_rtDur{0}
	, m_fEndOfStreamReceived{false}
{
}

CMatroskaMuxerInputPin::~CMatroskaMuxerInputPin()
{
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerInputPin::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	CheckPointer(ppv, E_POINTER);

	return
		__super::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] HRESULT CMatroskaMuxerInputPin::CheckMediaType(const CMediaType* const pmt) {
	return ((pmt->majortype == MEDIATYPE_Video) && ((pmt->formattype == FORMAT_VideoInfo)
												 || (pmt->formattype == FORMAT_VideoInfo2)))
		   //|| pmt->majortype == MEDIATYPE_Video && pmt->subtype == MEDIASUBTYPE_MPEG1Payload && pmt->formattype == FORMAT_MPEGVideo
		   //|| pmt->majortype == MEDIATYPE_Video && pmt->subtype == MEDIASUBTYPE_MPEG2_VIDEO && pmt->formattype == FORMAT_MPEG2_VIDEO
		   || ((pmt->majortype == MEDIATYPE_Video) && (pmt->subtype == MEDIASUBTYPE_DiracVideo) && (pmt->formattype == FORMAT_DiracVideoInfo))
		   || ((pmt->majortype == MEDIATYPE_Audio) && (pmt->formattype == FORMAT_WaveFormatEx) && (pmt->subtype == FOURCCMap((reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))))->wFormatTag)))
		   || ((pmt->majortype == MEDIATYPE_Audio) && (pmt->subtype == MEDIASUBTYPE_Vorbis) && (pmt->formattype == FORMAT_VorbisFormat))
		   || ((pmt->majortype == MEDIATYPE_Audio) && (pmt->subtype == MEDIASUBTYPE_Vorbis2) && (pmt->formattype == FORMAT_VorbisFormat2))
		   || ((pmt->majortype == MEDIATYPE_Audio) && ((pmt->subtype == MEDIASUBTYPE_14_4)
													|| (pmt->subtype == MEDIASUBTYPE_28_8)
													|| (pmt->subtype == MEDIASUBTYPE_ATRC)
													|| (pmt->subtype == MEDIASUBTYPE_COOK)
													|| (pmt->subtype == MEDIASUBTYPE_DNET)
													|| (pmt->subtype == MEDIASUBTYPE_SIPR)) && (pmt->formattype == FORMAT_WaveFormatEx))
		   || ((pmt->majortype == MEDIATYPE_Text) && (pmt->subtype == MEDIASUBTYPE_NULL) && (pmt->formattype == FORMAT_None))
		   || ((pmt->majortype == MEDIATYPE_Subtitle) && (pmt->formattype == FORMAT_SubtitleInfo))
		   ? S_OK
		   : E_INVALIDARG;
}

[[nodiscard]] HRESULT CMatroskaMuxerInputPin::BreakConnect() {
	HRESULT hr;

	if (FAILED(hr = __super::BreakConnect())) {
		return hr;
	}

	m_pTE.reset();

	return hr;
}

[[nodiscard]] HRESULT CMatroskaMuxerInputPin::CompleteConnect(IPin* const pPin){
	HRESULT hr;

	if (FAILED(hr = __super::CompleteConnect(pPin))) {
		return hr;
	}

	m_rtDur = 0;
	CComQIPtr<IMediaSeeking> pMS;
	if ((pMS = GetFilterFromPin(pPin)) || (pMS = pPin)) {
		pMS->GetDuration(&m_rtDur);
	}

	m_pTE.reset(DNew TrackEntry());

	m_pTE->TrackUID.Set(std::rand());
	m_pTE->MinCache.Set(1);
	m_pTE->MaxCache.Set(1);
	m_pTE->TrackNumber.Set((static_cast<CMatroskaMuxerFilter*>(m_pFilter))->GetTrackNumber(this));

	hr = E_FAIL;

	if (m_mt.majortype == MEDIATYPE_Video) {
		m_pTE->TrackType.Set(TrackEntry::TypeVideo);

		if (((m_mt.formattype == FORMAT_VideoInfo)
				&& (m_mt.subtype == MEDIASUBTYPE_RV10)) || (m_mt.subtype == MEDIASUBTYPE_RV20)
				|| (m_mt.subtype == MEDIASUBTYPE_RV30) || (m_mt.subtype == MEDIASUBTYPE_RV40)) {
			m_pTE->CodecID.Set("V_REAL/RV00");
			m_pTE->CodecID.data()[9] = static_cast<BYTE>((m_mt.subtype.Data1 >> 16));

			if (m_mt.formattype == FORMAT_VideoInfo) {
				VIDEOINFOHEADER* const vih{ reinterpret_cast<VIDEOINFOHEADER*>(m_mt.pbFormat) };
				if (m_mt.cbFormat > sizeof(VIDEOINFOHEADER)) {
					m_pTE->CodecPrivate.resize(m_mt.cbFormat - sizeof(VIDEOINFOHEADER));
					std::memcpy(m_pTE->CodecPrivate, m_mt.pbFormat + sizeof(VIDEOINFOHEADER), m_pTE->CodecPrivate.size());
				}
				m_pTE->DefaultDuration.Set(vih->AvgTimePerFrame * 100);
				m_pTE->DescType = TrackEntry::DescVideo;
				m_pTE->v.PixelWidth.Set(vih->bmiHeader.biWidth);
				m_pTE->v.PixelHeight.Set(std::abs(vih->bmiHeader.biHeight));
				if (vih->AvgTimePerFrame > 0) {
					m_pTE->v.FramePerSec.Set(static_cast<float>((10000000.0 / vih->AvgTimePerFrame)));
				}
			} else if (m_mt.formattype == FORMAT_VideoInfo2) {
				VIDEOINFOHEADER2* const vih{ reinterpret_cast<VIDEOINFOHEADER2*>(m_mt.pbFormat) };
				if (m_mt.cbFormat > sizeof(VIDEOINFOHEADER2)) {
					m_pTE->CodecPrivate.resize(m_mt.cbFormat - sizeof(VIDEOINFOHEADER2));
					std::memcpy(m_pTE->CodecPrivate, m_mt.pbFormat + sizeof(VIDEOINFOHEADER2), m_pTE->CodecPrivate.size());
				}
				m_pTE->DefaultDuration.Set(vih->AvgTimePerFrame * 100);
				m_pTE->DescType = TrackEntry::DescVideo;
				m_pTE->v.PixelWidth.Set(vih->bmiHeader.biWidth);
				m_pTE->v.PixelHeight.Set(std::abs(vih->bmiHeader.biHeight));
				if (vih->AvgTimePerFrame > 0) {
					m_pTE->v.FramePerSec.Set(static_cast<float>((10000000.0 / vih->AvgTimePerFrame)));
				}
				m_pTE->v.DisplayWidth.Set(vih->dwPictAspectRatioX);
				m_pTE->v.DisplayHeight.Set(vih->dwPictAspectRatioY);
			} else {
				ASSERT(0);
				return hr;
			}

			hr = S_OK;
		} else if (m_mt.formattype == FORMAT_VideoInfo) {
			m_pTE->CodecID.Set("V_MS/VFW/FOURCC");

			VIDEOINFOHEADER* vih{ reinterpret_cast<VIDEOINFOHEADER*>(m_mt.pbFormat) };
			m_pTE->CodecPrivate.resize(m_mt.cbFormat - FIELD_OFFSET(VIDEOINFOHEADER, bmiHeader));
			std::memcpy(m_pTE->CodecPrivate, &vih->bmiHeader, m_pTE->CodecPrivate.size());
			m_pTE->DefaultDuration.Set(vih->AvgTimePerFrame * 100);
			m_pTE->DescType = TrackEntry::DescVideo;
			m_pTE->v.PixelWidth.Set(vih->bmiHeader.biWidth);
			m_pTE->v.PixelHeight.Set(std::abs(vih->bmiHeader.biHeight));
			if (vih->AvgTimePerFrame > 0) {
				m_pTE->v.FramePerSec.Set(static_cast<float>((10000000.0 / vih->AvgTimePerFrame)));
			}

			hr = S_OK;
		} else if (m_mt.formattype == FORMAT_VideoInfo2) {
			m_pTE->CodecID.Set("V_MS/VFW/FOURCC");

			VIDEOINFOHEADER2* vih{ reinterpret_cast<VIDEOINFOHEADER2*>(m_mt.pbFormat) };
			m_pTE->CodecPrivate.resize(m_mt.cbFormat - FIELD_OFFSET(VIDEOINFOHEADER2, bmiHeader));
			std::memcpy(m_pTE->CodecPrivate, &vih->bmiHeader, m_pTE->CodecPrivate.size());
			m_pTE->DefaultDuration.Set(vih->AvgTimePerFrame * 100);
			m_pTE->DescType = TrackEntry::DescVideo;
			m_pTE->v.PixelWidth.Set(vih->bmiHeader.biWidth);
			m_pTE->v.PixelHeight.Set(std::abs(vih->bmiHeader.biHeight));
			m_pTE->v.DisplayWidth.Set(vih->dwPictAspectRatioX);
			m_pTE->v.DisplayHeight.Set(vih->dwPictAspectRatioY);
			if (vih->AvgTimePerFrame > 0) {
				m_pTE->v.FramePerSec.Set(static_cast<float>((10000000.0 / vih->AvgTimePerFrame)));
			}

			hr = S_OK;
		} else if (m_mt.formattype == FORMAT_DiracVideoInfo) {
			m_pTE->CodecID.Set("V_DIRAC");

			DIRACINFOHEADER* vih{ reinterpret_cast<DIRACINFOHEADER*>(m_mt.pbFormat) };
			m_pTE->CodecPrivate.resize(vih->cbSequenceHeader);
			std::memcpy(m_pTE->CodecPrivate, reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&vih->dwSequenceHeader[0]))), m_pTE->CodecPrivate.size());
			m_pTE->DefaultDuration.Set(vih->hdr.AvgTimePerFrame * 100);
			m_pTE->DescType = TrackEntry::DescVideo;
			m_pTE->v.PixelWidth.Set(vih->hdr.bmiHeader.biWidth);
			m_pTE->v.PixelHeight.Set(std::abs(vih->hdr.bmiHeader.biHeight));
			// m_pTE->v.DisplayWidth.Set(vih->dwPictAspectRatioX);
			// m_pTE->v.DisplayHeight.Set(vih->dwPictAspectRatioY);
			if (vih->hdr.AvgTimePerFrame > 0) {
				m_pTE->v.FramePerSec.Set(static_cast<float>((10000000.0 / vih->hdr.AvgTimePerFrame)));
			}

			hr = S_OK;
		}
		/*
				else if (m_mt.formattype == FORMAT_MPEGVideo)
				{
					m_pTE->CodecID.Set("V_DSHOW/MPEG1VIDEO"); // V_MPEG1

					MPEG1VIDEOINFO* pm1vi = (MPEG1VIDEOINFO*)m_mt.pbFormat;
					m_pTE->CodecPrivate.SetCount(m_mt.FormatLength());
					memcpy(m_pTE->CodecPrivate, m_mt.pbFormat, m_pTE->CodecPrivate.GetCount());
					m_pTE->DefaultDuration.Set(pm1vi->hdr.AvgTimePerFrame*100);
					m_pTE->DescType = TrackEntry::DescVideo;
					m_pTE->v.PixelWidth.Set(pm1vi->hdr.bmiHeader.biWidth);
					m_pTE->v.PixelHeight.Set(abs(pm1vi->hdr.bmiHeader.biHeight));
					if (pm1vi->hdr.AvgTimePerFrame > 0)
						m_pTE->v.FramePerSec.Set((float)(10000000.0 / pm1vi->hdr.AvgTimePerFrame));

					hr = S_OK;
				}
				else if (m_mt.formattype == FORMAT_MPEG2_VIDEO)
				{
					m_pTE->CodecID.Set("V_DSHOW/MPEG2VIDEO"); // V_MPEG2

					MPEG2VIDEOINFO* pm2vi = (MPEG2VIDEOINFO*)m_mt.pbFormat;
					m_pTE->CodecPrivate.SetCount(m_mt.FormatLength());
					memcpy(m_pTE->CodecPrivate, m_mt.pbFormat, m_pTE->CodecPrivate.GetCount());
					m_pTE->DefaultDuration.Set(pm2vi->hdr.AvgTimePerFrame*100);
					m_pTE->DescType = TrackEntry::DescVideo;
					m_pTE->v.PixelWidth.Set(pm2vi->hdr.bmiHeader.biWidth);
					m_pTE->v.PixelHeight.Set(abs(pm2vi->hdr.bmiHeader.biHeight));
					if (pm2vi->hdr.AvgTimePerFrame > 0)
						m_pTE->v.FramePerSec.Set((float)(10000000.0 / pm2vi->hdr.AvgTimePerFrame));

					hr = S_OK;
				}
		*/
	} else if (m_mt.majortype == MEDIATYPE_Audio) {
		m_pTE->TrackType.Set(TrackEntry::TypeAudio);

		if ((m_mt.formattype == FORMAT_WaveFormatEx)
				&& ((reinterpret_cast<WAVEFORMATEX*>(m_mt.pbFormat))->wFormatTag == WAVE_FORMAT_RAW_AAC1)
				&& (m_mt.cbFormat >= sizeof(WAVEFORMATEX) + 2)) {
			WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(m_mt.pbFormat) };
			BYTE* const p{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((wfe + 1)))) };

			DWORD nSamplesPerSec{ static_cast<DWORD>(wfe->nSamplesPerSec) };

			int profile{ static_cast<int>((p[0] >> 3) - 1) };
			const int rate1{ static_cast<int>(((p[0] & 7) << 1) | (p[1] >> 7)) };
			const int channels{ static_cast<int>(((p[1] >> 3) & 15)) };
			int rate2{ static_cast<int>(rate1) };

			if (wfe->cbSize >= 5) {
				profile = 4;

				[[maybe_unused]] const int exttype{ static_cast<int>((p[2] << 3) | (p[3] >> 5)) };
				ASSERT(exttype == 0x2B7);
				ASSERT((p[3] & 31) == 5);
				ASSERT((p[4] >> 7) == 1);
				rate2 = ((p[4] >> 3) & 15);

				if (rate2 < rate1) {
					m_pTE->a.OutputSamplingFrequency.Set(static_cast<float>(nSamplesPerSec));
					nSamplesPerSec /= 2;
				}
			}

			switch (profile) {
				default:
				case 0:
					m_pTE->CodecID.Set("A_AAC/MPEG2/MAIN");
					break;
				case 1:
					m_pTE->CodecID.Set("A_AAC/MPEG2/LC");
					break;
				case 2:
					m_pTE->CodecID.Set("A_AAC/MPEG2/SSR");
					break;
				case 3:
					m_pTE->CodecID.Set("A_AAC/MPEG4/LTP");
					break;
				case 4:
					m_pTE->CodecID.Set("A_AAC/MPEG4/LC/SBR");
					break;
			}

			ASSERT(channels == wfe->nChannels);

			m_pTE->DescType = TrackEntry::DescAudio;
			m_pTE->a.SamplingFrequency.Set(static_cast<float>(nSamplesPerSec));
			m_pTE->a.Channels.Set(channels);
			m_pTE->a.BitDepth.Set(wfe->wBitsPerSample);

			hr = S_OK;
		} else if ((m_mt.formattype == FORMAT_WaveFormatEx)
				   && ((reinterpret_cast<WAVEFORMATEX*>(m_mt.pbFormat))->wFormatTag == WAVE_FORMAT_DOLBY_AC3)) {
			m_pTE->CodecID.Set("A_AC3");

			WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(m_mt.pbFormat) };
			m_pTE->DescType = TrackEntry::DescAudio;
			m_pTE->a.SamplingFrequency.Set(static_cast<float>(wfe->nSamplesPerSec));
			m_pTE->a.Channels.Set(wfe->nChannels);
			m_pTE->a.BitDepth.Set(wfe->wBitsPerSample);

			hr = S_OK;
		} else if ((m_mt.formattype == FORMAT_WaveFormatEx)
				   && ((reinterpret_cast<WAVEFORMATEX*>(m_mt.pbFormat))->wFormatTag == WAVE_FORMAT_DTS2)) {
			m_pTE->CodecID.Set("A_DTS");

			WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(m_mt.pbFormat) };
			m_pTE->DescType = TrackEntry::DescAudio;
			m_pTE->a.SamplingFrequency.Set(static_cast<float>(wfe->nSamplesPerSec));
			m_pTE->a.Channels.Set(wfe->nChannels);
			m_pTE->a.BitDepth.Set(wfe->wBitsPerSample);

			hr = S_OK;
		} else if ((m_mt.formattype == FORMAT_WaveFormatEx)
				   && ((reinterpret_cast<WAVEFORMATEX*>(m_mt.pbFormat))->wFormatTag == WAVE_FORMAT_FLAC)) {
			m_pTE->CodecID.Set("A_FLAC");

			WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(m_mt.pbFormat) };
			m_pTE->DescType = TrackEntry::DescAudio;
			m_pTE->a.SamplingFrequency.Set(static_cast<float>(wfe->nSamplesPerSec));
			m_pTE->a.Channels.Set(wfe->nChannels);
			m_pTE->a.BitDepth.Set(wfe->wBitsPerSample);

			if (wfe->cbSize) {
				BYTE* const pExtra{ m_mt.pbFormat + sizeof(WAVEFORMATEX) };
				m_pTE->CodecPrivate.assign(pExtra, pExtra + wfe->cbSize);
			}

			hr = S_OK;
		} else if ((m_mt.formattype == FORMAT_WaveFormatEx)
				   && ((m_mt.subtype == MEDIASUBTYPE_14_4)
					   || (m_mt.subtype == MEDIASUBTYPE_28_8)
					   || (m_mt.subtype == MEDIASUBTYPE_ATRC)
					   || (m_mt.subtype == MEDIASUBTYPE_COOK)
					   || (m_mt.subtype == MEDIASUBTYPE_DNET)
					   || (m_mt.subtype == MEDIASUBTYPE_SIPR))) {
			CStringA id;
			id.Format("A_REAL/%c%c%c%c",
					  static_cast<char>(((m_mt.subtype.Data1 >> 0) & 0xff)),
					  static_cast<char>(((m_mt.subtype.Data1 >> 8) & 0xff)),
					  static_cast<char>(((m_mt.subtype.Data1 >> 16) & 0xff)),
					  static_cast<char>(((m_mt.subtype.Data1 >> 24) & 0xff)));

			m_pTE->CodecID.Set(id);

			WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(m_mt.pbFormat) };
			const DWORD cbSize{ static_cast<DWORD>(sizeof(WAVEFORMATEX) + wfe->cbSize) };
			if (m_mt.cbFormat > cbSize) {
				m_pTE->CodecPrivate.resize(m_mt.cbFormat - cbSize);
				std::memcpy(m_pTE->CodecPrivate, m_mt.pbFormat + cbSize, m_pTE->CodecPrivate.size());
			}
			m_pTE->DescType = TrackEntry::DescAudio;
			m_pTE->a.SamplingFrequency.Set(static_cast<float>(wfe->nSamplesPerSec));
			m_pTE->a.Channels.Set(wfe->nChannels);
			m_pTE->a.BitDepth.Set(wfe->wBitsPerSample);

			hr = S_OK;
		} else if ((m_mt.formattype == FORMAT_WaveFormatEx)
				   && ((reinterpret_cast<WAVEFORMATEX*>(m_mt.pbFormat))->wFormatTag == WAVE_FORMAT_PCM)) {
			m_pTE->CodecID.Set("A_PCM/INT/LIT");

			WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(m_mt.pbFormat) };
			m_pTE->DescType = TrackEntry::DescAudio;
			m_pTE->a.SamplingFrequency.Set(static_cast<float>(wfe->nSamplesPerSec));
			m_pTE->a.Channels.Set(wfe->nChannels);
			m_pTE->a.BitDepth.Set(wfe->wBitsPerSample);

			hr = S_OK;
		} else if (m_mt.formattype == FORMAT_WaveFormatEx) {
			m_pTE->CodecID.Set("A_MS/ACM");

			WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(m_mt.pbFormat) };
			m_pTE->CodecPrivate.resize(m_mt.cbFormat);
			std::memcpy(m_pTE->CodecPrivate, wfe, m_pTE->CodecPrivate.size());
			m_pTE->DescType = TrackEntry::DescAudio;
			m_pTE->a.SamplingFrequency.Set(static_cast<float>(wfe->nSamplesPerSec));
			m_pTE->a.Channels.Set(wfe->nChannels);
			m_pTE->a.BitDepth.Set(wfe->wBitsPerSample);

			hr = S_OK;
		} else if (m_mt.formattype == FORMAT_VorbisFormat) {
			m_pTE->CodecID.Set("A_VORBIS");

			VORBISFORMAT* const pvf{ reinterpret_cast<VORBISFORMAT*>(m_mt.pbFormat) };
			m_pTE->DescType = TrackEntry::DescAudio;
			m_pTE->a.SamplingFrequency.Set(static_cast<float>(pvf->nSamplesPerSec));
			m_pTE->a.Channels.Set(pvf->nChannels);

			// m_pTE->CodecPrivate will be filled later

			hr = S_OK;
		} else if (m_mt.formattype == FORMAT_VorbisFormat2) {
			m_pTE->CodecID.Set("A_VORBIS");

			VORBISFORMAT2* const pvf2{ reinterpret_cast<VORBISFORMAT2*>(m_mt.pbFormat) };
			m_pTE->DescType = TrackEntry::DescAudio;
			m_pTE->a.SamplingFrequency.Set(static_cast<float>(pvf2->SamplesPerSec));
			m_pTE->a.Channels.Set(pvf2->Channels);
			m_pTE->a.BitDepth.Set(pvf2->BitsPerSample);

			int len{ 1 };
			for (int i{ 0 }; i < 2; ++i) {
				len += pvf2->HeaderSize[i] / 255 + 1;
			}
			for (int i{ 0 }; i < 3; ++i) {
				len += pvf2->HeaderSize[i];
			}
			m_pTE->CodecPrivate.resize(len);

			BYTE* src{ reinterpret_cast<BYTE*>(m_mt.pbFormat) + sizeof(VORBISFORMAT2) };
			BYTE* dst{ m_pTE->CodecPrivate.data() };

			*dst++ = 2;
			for (int i{ 0 }; i < 2; ++i) {
				for (int len2{ static_cast<int>(pvf2->HeaderSize[i]) }; len2 >= 0; len2 -= 255) {
					*dst++ = static_cast<BYTE>(std::min(len2, BYTE_MAX));
				}
			}

			std::memcpy(dst, src, pvf2->HeaderSize[0]);
			dst += pvf2->HeaderSize[0];
			src += pvf2->HeaderSize[0];
			std::memcpy(dst, src, pvf2->HeaderSize[1]);
			dst += pvf2->HeaderSize[1];
			src += pvf2->HeaderSize[1];
			std::memcpy(dst, src, pvf2->HeaderSize[2]);
			dst += pvf2->HeaderSize[2];
			src += pvf2->HeaderSize[2];

			ASSERT(src <= m_mt.pbFormat + m_mt.cbFormat);
			ASSERT(dst <= m_pTE->CodecPrivate.data() + m_pTE->CodecPrivate.size());

			hr = S_OK;
		}
	} else if (m_mt.majortype == MEDIATYPE_Text) {
		m_pTE->TrackType.Set(TrackEntry::TypeSubtitle);

		if (m_mt.formattype == FORMAT_None) {
			m_pTE->CodecID.Set("S_TEXT/ASCII");
			hr = S_OK;
		}
	} else if (m_mt.majortype == MEDIATYPE_Subtitle) {
		m_pTE->TrackType.Set(TrackEntry::TypeSubtitle);

		m_pTE->CodecID.Set(
			m_mt.subtype == MEDIASUBTYPE_UTF8 ? "S_TEXT/UTF8" :
			m_mt.subtype == MEDIASUBTYPE_SSA ? "S_TEXT/SSA" :
			m_mt.subtype == MEDIASUBTYPE_ASS ? "S_TEXT/ASS" :
			m_mt.subtype == MEDIASUBTYPE_USF ? "S_TEXT/USF" :
			m_mt.subtype == MEDIASUBTYPE_VOBSUB ? "S_VOBSUB" :
			"");

		if (!m_pTE->CodecID.empty()) {
			hr = S_OK;

			SUBTITLEINFO* const psi{ reinterpret_cast<SUBTITLEINFO*>(m_mt.pbFormat) };
			if (psi->dwOffset) {
				m_pTE->CodecPrivate.resize(m_mt.cbFormat - psi->dwOffset);
				std::memcpy(m_pTE->CodecPrivate, m_mt.pbFormat + psi->dwOffset, m_pTE->CodecPrivate.size());
			}
		}
	}

	if (S_OK == hr) {
		(static_cast<CMatroskaMuxerFilter*>(m_pFilter))->AddInput();
	}

	return hr;
}

[[nodiscard]] HRESULT CMatroskaMuxerInputPin::Active() {
	m_fActive = true;
	m_rtLastStart = m_rtLastStop = -1;
	m_fEndOfStreamReceived = false;
	return __super::Active();
}

[[nodiscard]] HRESULT CMatroskaMuxerInputPin::Inactive() {
	m_fActive = false;
	CAutoLock cAutoLock(&m_csQueue);
	m_blocks.clear();
	m_pVorbisHdrs.clear();
	return __super::Inactive();
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerInputPin::NewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate) {
	CAutoLock cAutoLock(&m_csReceive);
	return __super::NewSegment(tStart, tStop, dRate);
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerInputPin::BeginFlush() {
	return __super::BeginFlush();
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerInputPin::EndFlush() {
	return __super::EndFlush();
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerInputPin::Receive(IMediaSample* const pSample){
	if (m_fEndOfStreamReceived) {
		/*ASSERT(0);*/
		return S_FALSE;
	}

	CAutoLock cAutoLock(&m_csReceive);

	while (m_fActive) {
		{
			CAutoLock cAutoLock2(&m_csQueue);
			if (m_blocks.size() < MAXBLOCKS) {
				break;
			}
		}

		::Sleep(1);
	}

	if (!m_fActive) {
		return S_FALSE;
	}

	HRESULT hr;

	if (FAILED(hr = __super::Receive(pSample))) {
		return hr;
	}

	BYTE* pData{ nullptr };
	if ((FAILED(hr = pSample->GetPointer(&pData))) || !pData) {
		return hr;
	}

	const long inputLen{ static_cast<long>(pSample->GetActualDataLength()) };

	REFERENCE_TIME rtStart{ -1 }, rtStop{ -1 };
	hr = pSample->GetTime(&rtStart, &rtStop);

	if (FAILED(hr) || (rtStart == -1) || (rtStop == -1)) {
		TRACE(L"No timestamp was set on the sample!!!");
		m_pFilter->NotifyEvent(EC_ERRORABORT, VFW_E_SAMPLE_TIME_NOT_SET, 0);
		return VFW_E_SAMPLE_TIME_NOT_SET;
	}

	//rtStart += m_tStart;
	//rtStop += m_tStart;

	TRACE(L"Received (%u): %I64d-%I64d (c=%d, co=%dms), len=%ld, d%d p%d s%d\n",
		  (static_cast<CMatroskaMuxerFilter*>(m_pFilter))->GetTrackNumber(this),
		  rtStart, rtStop, static_cast<int>(((rtStart / 10000) / MAXCLUSTERTIME)), static_cast<int>(((rtStart / 10000) % MAXCLUSTERTIME)),
		  inputLen,
		  pSample->IsDiscontinuity() == S_OK ? 1 : 0,
		  pSample->IsPreroll() == S_OK ? 1 : 0,
		  pSample->IsSyncPoint() == S_OK ? 1 : 0);

	if ((m_mt.subtype == MEDIASUBTYPE_Vorbis) && (m_pVorbisHdrs.size() < 3U)) {
		std::unique_ptr<CBinary> data{DNew CBinary(0)};
		data->assign(pData, pData + inputLen);
		m_pVorbisHdrs.emplace_back(std::move(data));

		if (m_pVorbisHdrs.size() == 3U) {
			int len{ 1 };
			for (std::size_t i{ 0U }; i < 2; ++i) {
				len += static_cast<int>(m_pVorbisHdrs[i]->size()) / 255 + 1;
			}
			for (std::size_t i{ 0U }; i < 3; ++i) {
				len += static_cast<int>(m_pVorbisHdrs[i]->size());
			}
			m_pTE->CodecPrivate.resize(len);

			BYTE* dst{ m_pTE->CodecPrivate.data() };

			*dst++ = 2;
			for (std::size_t i{ 0U }; i < 2; ++i) {
				for (INT_PTR len2{ static_cast<INT_PTR>(m_pVorbisHdrs[i]->size()) }; len2 >= 0; len2 -= 255) {
					*dst++ = static_cast<BYTE>(std::min<INT_PTR>(len2, 255));
				}
			}

			for (std::size_t i{ 0U }; i < 3; ++i) {
				std::memcpy(dst, m_pVorbisHdrs[i]->data(), m_pVorbisHdrs[i]->size());
				dst += m_pVorbisHdrs[i]->size();
			}
		}

		return S_OK;
	}

	if ((m_mt.formattype == FORMAT_WaveFormatEx)
			&& (((reinterpret_cast<WAVEFORMATEX*>(m_mt.pbFormat))->wFormatTag == WAVE_FORMAT_PCM)
				|| ((reinterpret_cast<WAVEFORMATEX*>(m_mt.pbFormat))->wFormatTag == WAVE_FORMAT_MPEGLAYER3))) {
		pSample->SetSyncPoint(TRUE);    // HACK: some capture filters don't set this
	}

	std::unique_ptr<BlockGroup> b{DNew BlockGroup()};
	/*
			// TODO: test this with a longer capture (pcm, mp3)
			if (S_OK == pSample->IsSyncPoint() && rtStart < m_rtLastStart)
			{
				TRACE(L"!!! timestamp went backwards, dropping this frame !!! rtStart (%I64) < m_rtLastStart (%I64)", rtStart, m_rtLastStart);
				return S_OK;
			}
	*/
	if (((S_OK != pSample->IsSyncPoint()) || (m_rtLastStart == rtStart)) && ((m_rtLastStart >= 0)) /*&& m_rtLastStart < rtStart*/) {
		ASSERT(m_rtLastStart - rtStart <= 0);
		const REFERENCE_TIME rtDiff{ m_rtLastStart - rtStart };
		b->ReferenceBlock.Set((rtDiff + (rtDiff >= 0 ? 5000 : -5000)) / 10000);
	}

	b->Block.TrackNumber = (static_cast<CMatroskaMuxerFilter*>(m_pFilter))->GetTrackNumber(this);

	b->Block.TimeCode = (rtStart + 5000) / 10000;
	b->Block.TimeCodeStop = (rtStop + 5000) / 10000;

	if (m_pTE->TrackType == TrackEntry::TypeSubtitle) {
		b->BlockDuration.Set((rtStop - rtStart + 5000) / 10000);
	}

	std::unique_ptr<CBinary> data{DNew CBinary(0)};
	data->assign(pData, pData + inputLen);
	b->Block.BlockData.emplace_back(std::move(data));

	CAutoLock cAutoLock2(&m_csQueue);
	m_blocks.emplace_back(std::move(b)); // TODO: lacing for audio

	m_rtLastStart = rtStart;
	m_rtLastStop = rtStop;

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerInputPin::EndOfStream() {
	HRESULT hr;

	if (FAILED(hr = __super::EndOfStream())) {
		return hr;
	}

	CAutoLock cAutoLock(&m_csQueue);

	m_fEndOfStreamReceived = true;

	return hr;
}

//
// CMatroskaMuxerOutputPin
//

CMatroskaMuxerOutputPin::CMatroskaMuxerOutputPin(const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr)
	: CBaseOutputPin{pName, pFilter, pLock, phr, L"Output"}
{
}

CMatroskaMuxerOutputPin::~CMatroskaMuxerOutputPin()
{
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerOutputPin::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	CheckPointer(ppv, E_POINTER);

	return
		__super::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] HRESULT CMatroskaMuxerOutputPin::DecideBufferSize(IMemAllocator* const pAlloc, ALLOCATOR_PROPERTIES* const pProperties){
	ASSERT(pAlloc);
	ASSERT(pProperties);

	HRESULT hr{ static_cast<HRESULT>(NOERROR) };

	pProperties->cBuffers = 1;
	pProperties->cbBuffer = 1;

	ALLOCATOR_PROPERTIES Actual;
	if (FAILED(hr = pAlloc->SetProperties(pProperties, &Actual))) {
		return hr;
	}

	if (Actual.cbBuffer < pProperties->cbBuffer) {
		return E_FAIL;
	}
	ASSERT(Actual.cBuffers == pProperties->cBuffers);

	return NOERROR;
}

[[nodiscard]] HRESULT CMatroskaMuxerOutputPin::CheckMediaType(const CMediaType* const pmt) {
	return (pmt->majortype == MEDIATYPE_Stream) && (pmt->subtype == MEDIASUBTYPE_Matroska)
		   ? S_OK
		   : E_INVALIDARG;
}

[[nodiscard]] HRESULT CMatroskaMuxerOutputPin::GetMediaType(const int iPosition, CMediaType* const pmt) {
	CAutoLock cAutoLock(m_pLock);

	if (iPosition < 0) {
		return E_INVALIDARG;
	}
	if (iPosition > 0) {
		return VFW_S_NO_MORE_ITEMS;
	}

	pmt->ResetFormatBuffer();
	pmt->InitMediaType();
	pmt->majortype = MEDIATYPE_Stream;
	pmt->subtype = MEDIASUBTYPE_Matroska;
	pmt->formattype = FORMAT_None;

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CMatroskaMuxerOutputPin::Notify([[maybe_unused]] IBaseFilter* const pSender, [[maybe_unused]] const Quality q) {
	return E_NOTIMPL;
}
