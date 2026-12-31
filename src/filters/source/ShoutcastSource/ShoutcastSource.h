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

#include <cstring>
#include <cstddef>


#include <afxinet.h>
#include <qnetwork.h>
#include "MPCSocket.h"
#include "filters/parser/BaseSplitter/BaseSplitter.h"

#define ShoutcastSourceName   L"MPC ShoutCast Source"

enum StreamFormat {
	AUDIO_NONE,
	AUDIO_MPEG,
	AUDIO_AAC,
	AUDIO_PLS,
	AUDIO_M3U,
	AUDIO_XSPF,
};

class __declspec(uuid("68F540E9-766F-44d2-AB07-E26CC6D27A79"))
	CShoutcastSource
	: public CSource
	, public IFileSourceFilter
	, public IAMFilterMiscFlags
	, public IAMOpenProgress
	, public IAMMediaContent
	, public CExFilterConfigImpl
{
	CStringW m_fn;
	UINT m_codePage{ static_cast<UINT>(CP_ACP) };

public:
	CShoutcastSource(const LPUNKNOWN lpunk, HRESULT* const phr);
	virtual ~CShoutcastSource();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// IFileSourceFilter
	[[nodiscard]] STDMETHODIMP Load(const LPCOLESTR pszFileName, const AM_MEDIA_TYPE* const pmt);
	[[nodiscard]] STDMETHODIMP GetCurFile(LPOLESTR* const ppszFileName, AM_MEDIA_TYPE* const pmt);

	// IAMFilterMiscFlags
	STDMETHODIMP_(ULONG) GetMiscFlags();

	// IAMOpenProgress
	[[nodiscard]] STDMETHODIMP QueryProgress(LONGLONG* const pllTotal, LONGLONG* const pllCurrent);
	[[nodiscard]] STDMETHODIMP AbortOperation();

	// IAMMediaContent
	[[nodiscard]] STDMETHODIMP GetTypeInfoCount([[maybe_unused]] UINT* const pctinfo) {
		return E_NOTIMPL;
	}
	[[nodiscard]] STDMETHODIMP GetTypeInfo([[maybe_unused]] const UINT itinfo, [[maybe_unused]] const LCID lcid, [[maybe_unused]] ITypeInfo** const pptinfo) {
		return E_NOTIMPL;
	}
	[[nodiscard]] STDMETHODIMP GetIDsOfNames([[maybe_unused]] REFIID riid, [[maybe_unused]] OLECHAR** const rgszNames, [[maybe_unused]] const UINT cNames, [[maybe_unused]] const LCID lcid, [[maybe_unused]] DISPID* const rgdispid) {
		return E_NOTIMPL;
	}
	[[nodiscard]] STDMETHODIMP Invoke([[maybe_unused]] const DISPID dispidMember, [[maybe_unused]] REFIID riid, [[maybe_unused]] const LCID lcid, [[maybe_unused]] const WORD wFlags, [[maybe_unused]] DISPPARAMS* const pdispparams, [[maybe_unused]] VARIANT* const pvarResult, [[maybe_unused]] EXCEPINFO* const pexcepinfo, [[maybe_unused]] UINT* const puArgErr) {
		return E_NOTIMPL;
	}
	[[nodiscard]] STDMETHODIMP get_AuthorName([[maybe_unused]] BSTR* const pbstrAuthorName) {
		return E_NOTIMPL;
	}
	[[nodiscard]] STDMETHODIMP get_Title(BSTR* const pbstrTitle);
	[[nodiscard]] STDMETHODIMP get_Rating([[maybe_unused]] BSTR* const pbstrRating) {
		return E_NOTIMPL;
	}
	[[nodiscard]] STDMETHODIMP get_Description(BSTR* const pbstrDescription);
	[[nodiscard]] STDMETHODIMP get_Copyright([[maybe_unused]] BSTR* const pbstrCopyright) {
		return E_NOTIMPL;
	}
	[[nodiscard]] STDMETHODIMP get_BaseURL(BSTR* const pbstrBaseURL);
	[[nodiscard]] STDMETHODIMP get_LogoURL([[maybe_unused]] BSTR* const pbstrLogoURL) {
		return E_NOTIMPL;
	}
	[[nodiscard]] STDMETHODIMP get_LogoIconURL([[maybe_unused]] BSTR* const pbstrLogoURL) {
		return E_NOTIMPL;
	}
	[[nodiscard]] STDMETHODIMP get_WatermarkURL([[maybe_unused]] BSTR* const pbstrWatermarkURL) {
		return E_NOTIMPL;
	}
	[[nodiscard]] STDMETHODIMP get_MoreInfoURL([[maybe_unused]] BSTR* const pbstrMoreInfoURL) {
		return E_NOTIMPL;
	}
	[[nodiscard]] STDMETHODIMP get_MoreInfoBannerImage([[maybe_unused]] BSTR* const pbstrMoreInfoBannerImage) {
		return E_NOTIMPL;
	}
	[[nodiscard]] STDMETHODIMP get_MoreInfoBannerURL([[maybe_unused]] BSTR* const pbstrMoreInfoBannerURL) {
		return E_NOTIMPL;
	}
	[[nodiscard]] STDMETHODIMP get_MoreInfoText([[maybe_unused]] BSTR* const pbstrMoreInfoText) {
		return E_NOTIMPL;
	}

	// CBaseFilter
	[[nodiscard]] STDMETHODIMP QueryFilterInfo(FILTER_INFO* const pInfo);

	// IExFilterConfig
	[[nodiscard]] STDMETHODIMP Flt_SetInt(const LPCSTR field, const int value);
};

class CShoutcastStream : public CSourceStream
{
	class CShoutCastPacket
	{
	public:
		std::unique_ptr<BYTE[]> data;
		std::size_t size{ 0U };
		CStringW title;
		REFERENCE_TIME rtStart{ INVALID_TIME };
		REFERENCE_TIME rtStop{ INVALID_TIME };
		CShoutCastPacket(const void* const ptr, const int len)
			: size{static_cast<std::size_t>(len)}
		{
			ASSERT(len >= 0);
			data.reset(new BYTE[size]);
			std::memcpy(data.get(), ptr, size);
		}
	};

	class ShoutCastQueue
		: public std::deque<std::unique_ptr<CShoutCastPacket>>
		, public CCritSec
	{
	public:
		[[nodiscard]] REFERENCE_TIME GetDuration() {
			CAutoLock cAutoLock(this);
			return size() ? (back()->rtStop - front()->rtStart) : 0;
		}
	};

	ShoutCastQueue m_queue;

	class CShoutcastSocket : public CMPCSocket
	{
		DWORD m_nBytesRead{ 0U };

	public:
		explicit CShoutcastSocket() {
			SetTimeOut(3000, 3000);
		}

		void SetCodePage(const UINT codePage);
		[[nodiscard]] int Receive(void* const lpBuf, const int nBufLen, const int nFlags = 0)override;

		StreamFormat m_format{ AUDIO_NONE };
		unsigned m_metaint{ 0U };
		unsigned m_bitrate{ 0U };
		unsigned m_samplerate{ 0U };
		unsigned m_channels{ 0U };
		unsigned m_framesize{ 0U };
		unsigned m_aacprofile{ 0U };

		UINT m_codepage{ static_cast<UINT>(CP_ACP) };
		CStringW m_title;
		CStringW m_url;
		CStringW m_description;

		[[nodiscard]] bool Connect(const CUrlParser& urlParser, CStringW& redirectUrl);
		[[nodiscard]] bool FindSync();

		CShoutcastSocket& operator = (const CShoutcastSocket& soc) {
			m_format		= soc.m_format;
			m_metaint		= soc.m_metaint;
			m_bitrate		= soc.m_bitrate;
			m_samplerate	= soc.m_samplerate;
			m_channels		= soc.m_channels;
			m_framesize		= soc.m_framesize;
			m_aacprofile	= soc.m_aacprofile;
			m_nBytesRead	= soc.m_nBytesRead;

			m_codepage		= soc.m_codepage;
			m_title			= soc.m_title;
			m_url			= soc.m_url;
			m_description	= soc.m_description;

			return *this;
		}

	} m_socket;

	HANDLE m_hSocketThread{ nullptr };
	SOCKET m_hSocket{ INVALID_SOCKET };

	CUrlParser m_urlParser;

	bool m_bBuffering{ false };
	volatile bool m_bExitThread{ false };;

	CStringW m_StationName;
	CStringW m_StationUrl;
	CStringW m_Description;

	CStringW m_StreamTitle;
	//CStringW m_StreamUrl;

public:
	CShoutcastStream(const WCHAR* const wfn, CShoutcastSource* const pParent, const UINT codePage, HRESULT* const phr);
	virtual ~CShoutcastStream();

	[[nodiscard]] UINT SocketThreadProc();

	void EmptyBuffer();
	[[nodiscard]] LONGLONG GetBufferFullness();

	[[nodiscard]] CStringW GetTitle();
	[[nodiscard]] CStringW GetDescription();
	[[nodiscard]] CStringW GetBaseURL();

	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pIMemAlloc, ALLOCATOR_PROPERTIES* const pProperties);
	[[nodiscard]] HRESULT FillBuffer(IMediaSample* const pSample);
	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pMediaType);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pmt);

	[[nodiscard]] STDMETHODIMP Notify([[maybe_unused]] IBaseFilter* const pSender, [[maybe_unused]] const Quality q) {
		return E_NOTIMPL;
	}

	[[nodiscard]] HRESULT OnThreadCreate();
	[[nodiscard]] HRESULT OnThreadDestroy();
	[[nodiscard]] HRESULT Inactive();

	[[nodiscard]] HRESULT SetName(const LPCWSTR pName);
};
