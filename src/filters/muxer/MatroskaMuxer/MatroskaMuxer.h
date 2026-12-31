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

#include "MatroskaFile.h"

#define MAXCLUSTERTIME 1000
#define MAXBLOCKS 50

#define MatroskaMuxerName L"MPC Matroska Muxer"

class CMatroskaMuxerInputPin : public CBaseInputPin
{
	std::unique_ptr<MatroskaWriter::TrackEntry> m_pTE;
	std::vector<std::unique_ptr<MatroskaWriter::CBinary>> m_pVorbisHdrs;

	bool m_fActive;
	CCritSec m_csReceive;

	REFERENCE_TIME m_rtLastStart, m_rtLastStop;

public:
	CMatroskaMuxerInputPin(const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
	virtual ~CMatroskaMuxerInputPin();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] MatroskaWriter::TrackEntry* GetTrackEntry() const { return m_pTE.get(); }

	REFERENCE_TIME m_rtDur;

	CCritSec m_csQueue;
	std::list<std::unique_ptr<MatroskaWriter::BlockGroup>> m_blocks;
	bool m_fEndOfStreamReceived;

	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);
	[[nodiscard]] HRESULT BreakConnect();
	[[nodiscard]] HRESULT CompleteConnect(IPin* const pPin);
	HRESULT Active(), Inactive();

	[[nodiscard]] STDMETHODIMP NewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);
	[[nodiscard]] STDMETHODIMP BeginFlush();
	[[nodiscard]] STDMETHODIMP EndFlush();

	[[nodiscard]] STDMETHODIMP Receive(IMediaSample* const pSample);
	[[nodiscard]] STDMETHODIMP EndOfStream();
};

class CMatroskaMuxerOutputPin : public CBaseOutputPin
{
public:
	CMatroskaMuxerOutputPin(const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
	virtual ~CMatroskaMuxerOutputPin();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAlloc, ALLOCATOR_PROPERTIES* const pProperties);

	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pmt);

	[[nodiscard]] STDMETHODIMP Notify(IBaseFilter* const pSender, const Quality q);
};

interface __declspec(uuid("38E2D43D-915D-493C-B373-888DB16EE3DC"))
IMatroskaMuxer :
public IUnknown {
	STDMETHOD(CorrectTimeOffset)(bool fNegative, bool fPositive) PURE;
	// TODO: chapters
};

class __declspec(uuid("1E1299A2-9D42-4F12-8791-D79E376F4143"))
	CMatroskaMuxerFilter
	: public CBaseFilter
	, public CCritSec
	, public CAMThread
	, public IAMFilterMiscFlags
	, public IMediaSeeking
	, public IMatroskaMuxer
{
protected:
	std::list<std::unique_ptr<CMatroskaMuxerInputPin>> m_pInputs;
	std::unique_ptr<CMatroskaMuxerOutputPin> m_pOutput;

	REFERENCE_TIME m_rtCurrent;

	bool m_fNegative, m_fPositive;

	enum { CMD_EXIT, CMD_RUN };
	[[nodiscard]] DWORD ThreadProc();

public:
	CMatroskaMuxerFilter(const LPUNKNOWN pUnk, HRESULT* const phr);
	virtual ~CMatroskaMuxerFilter();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	void AddInput();
	[[nodiscard]] UINT GetTrackNumber(const CBasePin* const pPin) const;

	[[nodiscard]] int GetPinCount();
	[[nodiscard]] CBasePin* GetPin(const int n);

	[[nodiscard]] STDMETHODIMP Stop();
	[[nodiscard]] STDMETHODIMP Pause();
	[[nodiscard]] STDMETHODIMP Run(const REFERENCE_TIME tStart);

	// IAMFilterMiscFlags

	STDMETHODIMP_(ULONG) GetMiscFlags();

	// IMediaSeeking

	[[nodiscard]] STDMETHODIMP GetCapabilities(DWORD* const pCapabilities);
	[[nodiscard]] STDMETHODIMP CheckCapabilities(DWORD* const pCapabilities);
	[[nodiscard]] STDMETHODIMP IsFormatSupported(const GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP QueryPreferredFormat(GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP GetTimeFormat(GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP IsUsingTimeFormat(const GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP SetTimeFormat(const GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP GetDuration(LONGLONG* const pDuration);
	[[nodiscard]] STDMETHODIMP GetStopPosition(LONGLONG* const pStop);
	[[nodiscard]] STDMETHODIMP GetCurrentPosition(LONGLONG* const pCurrent);
	[[nodiscard]] STDMETHODIMP ConvertTimeFormat(LONGLONG* const pTarget, const GUID* const pTargetFormat,
								   const LONGLONG Source, const GUID* const pSourceFormat);
	[[nodiscard]] STDMETHODIMP SetPositions(LONGLONG* const pCurrent, const DWORD dwCurrentFlags,
							  LONGLONG* const pStop, const DWORD dwStopFlags);
	[[nodiscard]] STDMETHODIMP GetPositions(LONGLONG* const pCurrent, LONGLONG* const pStop);
	[[nodiscard]] STDMETHODIMP GetAvailable(LONGLONG* const pEarliest, LONGLONG* const pLatest);
	[[nodiscard]] STDMETHODIMP SetRate(const double dRate);
	[[nodiscard]] STDMETHODIMP GetRate(double* const pdRate);
	[[nodiscard]] STDMETHODIMP GetPreroll(LONGLONG* const pllPreroll);

	// IMatroskaMuxer

	[[nodiscard]] STDMETHODIMP CorrectTimeOffset(const bool fNegative, const bool fPositive);
};
