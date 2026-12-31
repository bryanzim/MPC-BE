/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2025 see Authors.txt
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

#include <qnetwork.h>
#include "LiveStream.h"
#include <ExtLib/AsyncReader/asyncrdr.h>

#define StreamReaderName L"MPC Stream Reader"

class __declspec(uuid("0E49B128-9547-4423-88F9-897837E298F5"))
	CUDPReader
	: public CAsyncReader
	, public IFileSourceFilter
	, public IAMMediaContent
{
	CLiveStream m_stream;
	CStringW    m_fn;

public:
	CUDPReader(IUnknown* const pUnk, HRESULT* const phr);
	~CUDPReader() = default;

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// CBaseFilter
	[[nodiscard]] STDMETHODIMP QueryFilterInfo(FILTER_INFO* const pInfo);
	[[nodiscard]] STDMETHODIMP Stop();
	[[nodiscard]] STDMETHODIMP Pause();
	[[nodiscard]] STDMETHODIMP Run(const REFERENCE_TIME tStart);

	// IFileSourceFilter
	[[nodiscard]] STDMETHODIMP Load(const LPCOLESTR pszFileName, const AM_MEDIA_TYPE* const pmt);
	[[nodiscard]] STDMETHODIMP GetCurFile(LPOLESTR* const ppszFileName, AM_MEDIA_TYPE* const pmt);

	// IAMMediaContent
	[[nodiscard]] STDMETHODIMP GetTypeInfoCount([[maybe_unused]] UINT* const pctinfo) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP GetTypeInfo([[maybe_unused]] const UINT itinfo, [[maybe_unused]] const LCID lcid, [[maybe_unused]] ITypeInfo** const pptinfo) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP GetIDsOfNames([[maybe_unused]] REFIID riid, [[maybe_unused]] OLECHAR** const rgszNames, [[maybe_unused]] const UINT cNames, [[maybe_unused]] const LCID lcid, [[maybe_unused]] DISPID* const rgdispid) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP Invoke([[maybe_unused]] const DISPID dispidMember, [[maybe_unused]] REFIID riid, [[maybe_unused]] const LCID lcid, [[maybe_unused]] const WORD wFlags, [[maybe_unused]] DISPPARAMS* const pdispparams, [[maybe_unused]] VARIANT* const pvarResult, [[maybe_unused]] EXCEPINFO* const pexcepinfo, [[maybe_unused]] UINT* const puArgErr) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP get_AuthorName([[maybe_unused]] BSTR* const pbstrAuthorName) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP get_Title(BSTR* const pbstrTitle);
	[[nodiscard]] STDMETHODIMP get_Rating([[maybe_unused]] BSTR* const pbstrRating) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP get_Description(BSTR* const pbstrDescription);
	[[nodiscard]] STDMETHODIMP get_Copyright([[maybe_unused]] BSTR* const pbstrCopyright) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP get_BaseURL(BSTR* const pbstrBaseURL);
	[[nodiscard]] STDMETHODIMP get_LogoURL([[maybe_unused]] BSTR* const pbstrLogoURL) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP get_LogoIconURL([[maybe_unused]] BSTR* const pbstrLogoURL) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP get_WatermarkURL([[maybe_unused]] BSTR* const pbstrWatermarkURL) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP get_MoreInfoURL([[maybe_unused]] BSTR* const pbstrMoreInfoURL) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP get_MoreInfoBannerImage([[maybe_unused]] BSTR* const pbstrMoreInfoBannerImage) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP get_MoreInfoBannerURL([[maybe_unused]] BSTR* const pbstrMoreInfoBannerURL) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP get_MoreInfoText([[maybe_unused]] BSTR* const pbstrMoreInfoText) { return E_NOTIMPL; }
};
