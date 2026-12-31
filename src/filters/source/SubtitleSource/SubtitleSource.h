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

#include "Subtitles/RTS.h"

#define SubtitleSourceName   L"MPC Subtitle Source"

class CSubtitleSource
	: public CSource
	, public IFileSourceFilter
	, public IAMFilterMiscFlags
{
protected:
	CStringW m_fn;

public:
	CSubtitleSource(const LPUNKNOWN lpunk, HRESULT* const phr, const CLSID& clsid);
	virtual ~CSubtitleSource();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// IFileSourceFilter
	[[nodiscard]] STDMETHODIMP Load(const LPCOLESTR pszFileName, const AM_MEDIA_TYPE* const pmt);
	[[nodiscard]] STDMETHODIMP GetCurFile(LPOLESTR* const ppszFileName, AM_MEDIA_TYPE* const pmt);

	// IAMFilterMiscFlags
	STDMETHODIMP_(ULONG) GetMiscFlags();

	virtual HRESULT GetMediaType(CMediaType* pmt) PURE;

	// CBaseFilter
	[[nodiscard]] STDMETHODIMP QueryFilterInfo(FILTER_INFO* const pInfo);
};

class CSubtitleStream
	: public CSourceStream
	, public CSourceSeeking
{
	CCritSec m_cSharedState;

	int m_nPosition{ 0 };

	BOOL m_bDiscontinuity{ static_cast<BOOL>(FALSE) };
	BOOL m_bFlushing{ static_cast<BOOL>(FALSE) };

	[[nodiscard]] HRESULT OnThreadStartPlay();
	[[nodiscard]] HRESULT OnThreadCreate();

	void UpdateFromSeek();
	[[nodiscard]] STDMETHODIMP SetRate(const double dRate);

	[[nodiscard]] HRESULT ChangeStart();
	[[nodiscard]] HRESULT ChangeStop();
	[[nodiscard]] HRESULT ChangeRate() {
		return S_OK;
	}

protected:
	CRenderedTextSubtitle m_rts;

public:
	CSubtitleStream(const WCHAR* const wfn, CSubtitleSource* const pParent, HRESULT* const phr);
	virtual ~CSubtitleStream();

	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pIMemAlloc, ALLOCATOR_PROPERTIES* const pProperties);
	[[nodiscard]] HRESULT FillBuffer(IMediaSample* const pSample);
	[[nodiscard]] HRESULT GetMediaType(CMediaType* const pmt);
	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);

	[[nodiscard]] STDMETHODIMP Notify(IBaseFilter* const pSender, const Quality q);
};

class __declspec(uuid("E44CA3B5-A0FF-41A0-AF16-42429B1095EA"))
	CSubtitleSourceASCII : public CSubtitleSource
{
public:
	CSubtitleSourceASCII(const LPUNKNOWN lpunk, HRESULT* const phr);

	[[nodiscard]] HRESULT GetMediaType(CMediaType* const pmt);
};

class __declspec(uuid("87864E0F-7073-4E39-B802-143DE0ED4964"))
	CSubtitleSourceUTF8 : public CSubtitleSource
{
public:
	CSubtitleSourceUTF8(const LPUNKNOWN lpunk, HRESULT* const phr);

	[[nodiscard]] HRESULT GetMediaType(CMediaType* const pmt);
};

class __declspec(uuid("18316B1A-5877-4CC4-85FD-EDE65CD489EC"))
	CSubtitleSourceSSA : public CSubtitleSource
{
public:
	CSubtitleSourceSSA(const LPUNKNOWN lpunk, HRESULT* const phr);

	[[nodiscard]] HRESULT GetMediaType(CMediaType* const pmt);
};

class __declspec(uuid("416782BC-1D87-48C0-8F65-F113A5CB8E15"))
	CSubtitleSourceASS : public CSubtitleSource
{
public:
	CSubtitleSourceASS(const LPUNKNOWN lpunk, HRESULT* const phr);

	[[nodiscard]] HRESULT GetMediaType(CMediaType* const pmt);
};

class __declspec(uuid("D7215AFC-DFE6-483B-9AF3-6BBECFF14CF4"))
	CSubtitleSourceUSF : public CSubtitleSource
{
public:
	CSubtitleSourceUSF(const LPUNKNOWN lpunk, HRESULT* const phr);

	[[nodiscard]] HRESULT GetMediaType(CMediaType* const pmt);
};

class __declspec(uuid("932E75D4-BBD4-4A0F-9071-6728FBDC4C98"))
	CSubtitleSourcePreview : public CSubtitleSource
{
public:
	CSubtitleSourcePreview(const LPUNKNOWN lpunk, HRESULT* const phr);

	[[nodiscard]] HRESULT GetMediaType(CMediaType* const pmt);
};

class __declspec(uuid("CF0D7280-527D-415E-BA02-56017484D73E"))
	CSubtitleSourceARGB : public CSubtitleSource
{
public:
	CSubtitleSourceARGB(const LPUNKNOWN lpunk, HRESULT* const phr);

	[[nodiscard]] HRESULT GetMediaType(CMediaType* const pmt);
};
