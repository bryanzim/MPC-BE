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

#include <cstddef>


#include "DSUtil/DSUtil.h"

template<class TStream>
class CBaseSource
	: public CSource
	, public IFileSourceFilter
	, public IAMFilterMiscFlags
{
protected:
	CStringW m_fn;

public:
	CBaseSource(LPCWSTR name, LPUNKNOWN lpunk, HRESULT* const phr, const CLSID& clsid)
		: CSource{name, lpunk, clsid} {
		if (phr) {
			*phr = S_OK;
		}
	}

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv){
		CheckPointer(ppv, E_POINTER);

		return
			QI(IFileSourceFilter)
			QI(IAMFilterMiscFlags)
			__super::NonDelegatingQueryInterface(riid, ppv);
	}

	// IFileSourceFilter

	[[nodiscard]] STDMETHODIMP Load(const LPCOLESTR pszFileName, [[maybe_unused]] const AM_MEDIA_TYPE* const pmt) {
		// TODO: destroy any already existing pins and create new, now we are just going die nicely instead of doing it :)
		if (GetPinCount() > 0) {
			return VFW_E_ALREADY_CONNECTED;
		}

		HRESULT hr{ static_cast<HRESULT>(S_OK) };
		if (!(DNew TStream(pszFileName, this, &hr))) {
			return E_OUTOFMEMORY;
		}

		if (FAILED(hr)) {
			return hr;
		}

		m_fn = pszFileName;

		return S_OK;
	}

	[[nodiscard]] STDMETHODIMP GetCurFile(LPOLESTR* const ppszFileName, [[maybe_unused]] AM_MEDIA_TYPE* const pmt){
		CheckPointer(ppszFileName, E_POINTER);

		const std::size_t nCount{ static_cast<std::size_t>(m_fn.GetLength() + 1) };
		*ppszFileName = reinterpret_cast<LPOLESTR>(const_cast<void*>(static_cast<const void*>(::CoTaskMemAlloc(nCount * sizeof(WCHAR)))));
		CheckPointer(*ppszFileName, E_OUTOFMEMORY);

		::wcscpy_s(*ppszFileName, nCount, m_fn);
		return S_OK;
	}

	// IAMFilterMiscFlags

	STDMETHODIMP_(ULONG) GetMiscFlags() {
		return AM_FILTER_MISC_FLAGS_IS_SOURCE;
	}
};

class CBaseStream
	: public CSourceStream
	, public CSourceSeeking
{
protected:
	CCritSec m_cSharedState;

	REFERENCE_TIME m_AvgTimePerFrame{ 0 };
	REFERENCE_TIME m_rtSampleTime{ 0 };
	REFERENCE_TIME m_rtPosition{ 0 };

	BOOL m_bDiscontinuity{ static_cast<BOOL>(FALSE) };
	BOOL m_bFlushing{ static_cast<BOOL>(FALSE) };

	[[nodiscard]] HRESULT OnThreadStartPlay();
	[[nodiscard]] HRESULT OnThreadCreate();

private:
	void UpdateFromSeek();
	[[nodiscard]] STDMETHODIMP SetRate(const double dRate);

	[[nodiscard]] HRESULT ChangeStart();
	[[nodiscard]] HRESULT ChangeStop();
	[[nodiscard]] HRESULT ChangeRate() {
		return S_OK;
	}

public:
	CBaseStream(const LPCWSTR name, CSource* const pParent, HRESULT* const phr);
	virtual ~CBaseStream();

	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] HRESULT FillBuffer(IMediaSample* const pSample);

	virtual HRESULT FillBuffer(IMediaSample* const pSample, const int nFrame, BYTE* const pOut, long& len /*in+out*/) PURE;

	[[nodiscard]] STDMETHODIMP Notify(IBaseFilter* const pSender, const Quality q);

	[[nodiscard]] HRESULT SetName(const LPCWSTR pName);
};
