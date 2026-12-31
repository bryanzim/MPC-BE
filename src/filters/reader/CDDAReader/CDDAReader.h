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

#include <cstddef>


#include <qnetwork.h>
#include <ExtLib/AsyncReader/asyncio.h>
#include <ExtLib/AsyncReader/asyncrdr.h>
#include "CDDAReaderSettingsWnd.h"

#define CCDDAReaderName L"MPC CDDA Reader"

struct ChunkHeader {
	UINT chunkID;
	long chunkSize;
};

#define RIFFID 'FFIR'
#define WAVEID 'EVAW'
struct RIFFChunk {
	ChunkHeader hdr;
	UINT WAVE;
};

#define FormatID ' tmf'
struct FormatChunk {
	ChunkHeader hdr;
	PCMWAVEFORMAT pcm;
};

#define DataID 'atad'
struct DataChunk {
	ChunkHeader hdr;
};

struct WAVEChunck {
	RIFFChunk riff;
	FormatChunk frm;
	DataChunk data;
};

class CCDDAStream : public CAsyncStream
{
private:
	CCritSec m_csLock;

	LONGLONG m_llPosition{ 0 };
	LONGLONG m_llLength{ 0 };

	HANDLE m_hDrive{ INVALID_HANDLE_VALUE };
	UINT m_nStartSector{ 0U };
	UINT m_nStopSector{ 0U };

	WAVEChunck m_header;

	std::vector<BYTE> m_buff;
	std::size_t m_buff_pos{ 0U };

public:
	explicit CCDDAStream();
	virtual ~CCDDAStream();

	CStringW m_discTitle;
	CStringW m_trackTitle;
	CStringW m_discArtist;
	CStringW m_trackArtist;

	[[nodiscard]] bool Load(const WCHAR* const fnw, const bool bReadTextInfo);

	// overrides
	[[nodiscard]] HRESULT SetPointer(const LONGLONG llPos);
	[[nodiscard]] HRESULT Read(const PBYTE pbBuffer, const DWORD dwBytesToRead, const BOOL bAlign, LPDWORD const pdwBytesRead);
	[[nodiscard]] LONGLONG Size(LONGLONG* const pSizeAvailable);
	[[nodiscard]] DWORD Alignment();
	void Lock();
	void Unlock();
};

class __declspec(uuid("54A35221-2C8D-4a31-A5DF-6D809847E393"))
	CCDDAReader
	: public CAsyncReader
	, public IFileSourceFilter
	, public IAMMediaContent
	, public ISpecifyPropertyPages2
	, public ICDDAReaderFilter
{
	CCritSec m_csProps;
	bool m_bReadTextInfo;

	CCDDAStream m_stream;
	CStringW m_fn;

public:
	CCDDAReader(IUnknown* const pUnk, HRESULT* const phr);
	~CCDDAReader();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// CBaseFilter
	[[nodiscard]] STDMETHODIMP QueryFilterInfo(FILTER_INFO* const pInfo);

	// IFileSourceFilter
	[[nodiscard]] STDMETHODIMP Load(const LPCOLESTR pszFileName, const AM_MEDIA_TYPE* const pmt);
	[[nodiscard]] STDMETHODIMP GetCurFile(LPOLESTR* const ppszFileName, AM_MEDIA_TYPE* const pmt);

	// IAMMediaContent
	[[nodiscard]] STDMETHODIMP GetTypeInfoCount(UINT* const pctinfo);
	[[nodiscard]] STDMETHODIMP GetTypeInfo(const UINT itinfo, const LCID lcid, ITypeInfo** const pptinfo);
	[[nodiscard]] STDMETHODIMP GetIDsOfNames(REFIID riid, OLECHAR** const rgszNames, const UINT cNames, const LCID lcid, DISPID* const rgdispid);
	[[nodiscard]] STDMETHODIMP Invoke(const DISPID dispidMember, REFIID riid, const LCID lcid, const WORD wFlags, DISPPARAMS* const pdispparams, VARIANT* const pvarResult, EXCEPINFO* const pexcepinfo, UINT* const puArgErr);

	[[nodiscard]] STDMETHODIMP get_AuthorName(BSTR* const pbstrAuthorName);
	[[nodiscard]] STDMETHODIMP get_Title(BSTR* const pbstrTitle);
	[[nodiscard]] STDMETHODIMP get_Rating(BSTR* const pbstrRating);
	[[nodiscard]] STDMETHODIMP get_Description(BSTR* const pbstrDescription);
	[[nodiscard]] STDMETHODIMP get_Copyright(BSTR* const pbstrCopyright);
	[[nodiscard]] STDMETHODIMP get_BaseURL(BSTR* const pbstrBaseURL);
	[[nodiscard]] STDMETHODIMP get_LogoURL(BSTR* const pbstrLogoURL);
	[[nodiscard]] STDMETHODIMP get_LogoIconURL(BSTR* const pbstrLogoURL);
	[[nodiscard]] STDMETHODIMP get_WatermarkURL(BSTR* const pbstrWatermarkURL);
	[[nodiscard]] STDMETHODIMP get_MoreInfoURL(BSTR* const pbstrMoreInfoURL);
	[[nodiscard]] STDMETHODIMP get_MoreInfoBannerImage(BSTR* const pbstrMoreInfoBannerImage);
	[[nodiscard]] STDMETHODIMP get_MoreInfoBannerURL(BSTR* const pbstrMoreInfoBannerURL);
	[[nodiscard]] STDMETHODIMP get_MoreInfoText(BSTR* const pbstrMoreInfoText);

	// ISpecifyPropertyPages2
	[[nodiscard]] STDMETHODIMP GetPages(CAUUID* const pPages);
	[[nodiscard]] STDMETHODIMP CreatePage(const GUID& guid, IPropertyPage** const ppPage);

	// ICDDAReaderFilter
	[[nodiscard]] STDMETHODIMP Apply();
	[[nodiscard]] STDMETHODIMP SetReadTextInfo(const BOOL nValue);
	STDMETHODIMP_(BOOL) GetReadTextInfo();
};
