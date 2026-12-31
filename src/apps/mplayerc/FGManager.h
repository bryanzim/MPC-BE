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


#include "FGFilter.h"
#include "BaseGraph.h"

#define LowMerit(x) (x L" (low merit)")

class CFGManager
	: public CUnknown
	, public IGraphBuilder2
	, public IGraphBuilderDeadEnd
	, public IGraphBuilderSub
	, public IGraphBuilderAudio
	, public CCritSec
{
public:
	struct path_t {
		CLSID clsid;
		CString filter, pin;
	};

	class CStreamPath : public std::list<path_t>
	{
	public:
		void Append(IBaseFilter* const pBF, IPin* const pPin);
		[[nodiscard]] bool Compare(const CStreamPath& path);
	};

	class CStreamDeadEnd : public CStreamPath
	{
	public:
		std::list<CMediaType> mts;
	};

private:
	CComPtr<IUnknown> m_pUnkInner;
	DWORD m_dwRegister{ 0U };

	CStreamPath m_streampath;
	std::vector<std::unique_ptr<CStreamDeadEnd>> m_deadends;

protected:
	CComPtr<IFilterMapper2> m_pFM;
	std::list<CComQIPtr<IUnknown, &IID_IUnknown>> m_pUnks;
	std::list<CFGFilter*> m_source, m_transform, m_override;

	[[nodiscard]] bool CheckBytes(const HANDLE hFile, const CString chkbytes);
	[[nodiscard]] bool CheckBytes(const PBYTE buf, const DWORD size, const CString chkbytes);

	[[nodiscard]] HRESULT EnumSourceFilters(const LPCWSTR lpcwstrFileName, CFGFilterList& fl);
	[[nodiscard]] HRESULT AddSourceFilterInternal(CFGFilter* const pFGF, const LPCWSTR lpcwstrFileName, const LPCWSTR lpcwstrFilterName, IBaseFilter** const ppBF);
	[[nodiscard]] HRESULT ConnectInternal(IPin* const pPinOut, IPin* const pPinIn, const bool bContinueRender);

	// IFilterGraph

	[[nodiscard]] STDMETHODIMP AddFilter(IBaseFilter* const pFilter, const LPCWSTR pName);
	[[nodiscard]] STDMETHODIMP RemoveFilter(IBaseFilter* const pFilter);
	[[nodiscard]] STDMETHODIMP EnumFilters(IEnumFilters** const ppEnum);
	[[nodiscard]] STDMETHODIMP FindFilterByName(const LPCWSTR pName, IBaseFilter** const ppFilter);
	[[nodiscard]] STDMETHODIMP ConnectDirect(IPin* const pPinOut, IPin* const pPinIn, const AM_MEDIA_TYPE* const pmt);
	[[nodiscard]] STDMETHODIMP Reconnect(IPin* const ppin);
	[[nodiscard]] STDMETHODIMP Disconnect(IPin* const ppin);
	[[nodiscard]] STDMETHODIMP SetDefaultSyncSource();

	// IGraphBuilder

	[[nodiscard]] STDMETHODIMP Connect(IPin* const pPinOut, IPin* const pPinIn);
	[[nodiscard]] STDMETHODIMP Render(IPin* const pPinOut);
	[[nodiscard]] STDMETHODIMP RenderFile(const LPCWSTR lpcwstrFile, const LPCWSTR lpcwstrPlayList);
	[[nodiscard]] STDMETHODIMP AddSourceFilter(const LPCWSTR lpcwstrFileName, const LPCWSTR lpcwstrFilterName, IBaseFilter** const ppFilter);
	[[nodiscard]] STDMETHODIMP SetLogFile(const DWORD_PTR hFile);
	[[nodiscard]] STDMETHODIMP Abort();
	[[nodiscard]] STDMETHODIMP ShouldOperationContinue();

	// IFilterGraph2

	[[nodiscard]] STDMETHODIMP AddSourceFilterForMoniker(IMoniker* const pMoniker, IBindCtx* const pCtx, const LPCWSTR lpcwstrFilterName, IBaseFilter** const ppFilter);
	[[nodiscard]] STDMETHODIMP ReconnectEx(IPin* const ppin, const AM_MEDIA_TYPE* const pmt);
	[[nodiscard]] STDMETHODIMP RenderEx(IPin* const pPinOut, const DWORD dwFlags, DWORD* const pvContext);

	// IGraphBuilder2

	[[nodiscard]] STDMETHODIMP IsPinDirection(IPin* const pPin, const PIN_DIRECTION dir);
	[[nodiscard]] STDMETHODIMP IsPinConnected(IPin* const pPin);
	[[nodiscard]] STDMETHODIMP ConnectFilter(IBaseFilter* const pBF, IPin* const pPinIn);
	[[nodiscard]] STDMETHODIMP ConnectFilter(IPin* const pPinOut, IBaseFilter* const pBF);
	[[nodiscard]] STDMETHODIMP ConnectFilterDirect(IPin* const pPinOut, IBaseFilter* const pBF, const AM_MEDIA_TYPE* const pmt);
	[[nodiscard]] STDMETHODIMP NukeDownstream(IUnknown* const pUnk);
	[[nodiscard]] STDMETHODIMP FindInterface(REFIID iid, void** const ppv, const BOOL bRemove);
	[[nodiscard]] STDMETHODIMP AddToROT();
	[[nodiscard]] STDMETHODIMP RemoveFromROT();

	// IGraphBuilderDeadEnd

	[[nodiscard]] STDMETHODIMP_(std::size_t) GetCount();
	[[nodiscard]] STDMETHODIMP GetDeadEnd(const int iIndex, std::list<CStringW>& path, std::list<CMediaType>& mts);

	// IGraphBuilderSub
	[[nodiscard]] STDMETHODIMP RenderSubFile(const LPCWSTR lpcwstrFile);

	// IGraphBuilderAudio
	[[nodiscard]] STDMETHODIMP RenderAudioFile(const LPCWSTR lpcwstrFile);

	BOOL m_bOnlySub{ static_cast<BOOL>(FALSE) };
	BOOL m_bOnlyAudio{ static_cast<BOOL>(FALSE) };
	CStringW m_userAgent;
	CStringW m_referrer; // not used

	//
	HWND m_hWnd;

	//
	[[nodiscard]] HRESULT ConnectFilterDirect(IPin* const pPinOut, CFGFilter* const pFGF);

	bool m_bIsPreview;
	std::vector<CStringW> m_AudioRenderers;

	bool m_bOpeningAborted{ false };
	std::mutex m_mutexRender;

public:
	CFGManager(const LPCWSTR pName, const LPUNKNOWN pUnk, const HWND hWnd = 0, const bool IsPreview = false);
	virtual ~CFGManager();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);
};

class CFGManagerCustom : public CFGManager
{
public:
	// IFilterGraph

	[[nodiscard]] STDMETHODIMP AddFilter(IBaseFilter* const pFilter, const LPCWSTR pName)override;

public:
	CFGManagerCustom(const LPCWSTR pName, const LPUNKNOWN pUnk, const HWND hWnd = 0, const bool IsPreview = false);
};

class CFGManagerPlayer : public CFGManagerCustom
{
protected:
	// IFilterGraph

	[[nodiscard]] STDMETHODIMP ConnectDirect(IPin* const pPinOut, IPin* const pPinIn, const AM_MEDIA_TYPE* const pmt)override;

public:
	CFGManagerPlayer(const LPCWSTR pName, const LPUNKNOWN pUnk, const HWND hWnd, const int preview = 0);

	void SetUserAgent(const CStringW useragent) { m_userAgent = useragent; };
	void SetReferrer(const CStringW referrer) { m_referrer = referrer; };
};

class CFGManagerDVD : public CFGManagerPlayer
{
protected:
	// IGraphBuilder

	[[nodiscard]] STDMETHODIMP RenderFile(const LPCWSTR lpcwstrFile, const LPCWSTR lpcwstrPlayList)override;
	[[nodiscard]] STDMETHODIMP AddSourceFilter(const LPCWSTR lpcwstrFileName, const LPCWSTR lpcwstrFilterName, IBaseFilter** const ppFilter)override;

public:
	CFGManagerDVD(const LPCWSTR pName, const LPUNKNOWN pUnk, const HWND hWnd, const bool IsPreview = false);
};

class CFGManagerCapture : public CFGManagerPlayer
{
public:
	CFGManagerCapture(const LPCWSTR pName, const LPUNKNOWN pUnk, const HWND hWnd);
};

class CFGManagerMuxer : public CFGManagerCustom
{
public:
	CFGManagerMuxer(const LPCWSTR pName, const LPUNKNOWN pUnk);
};

//

class CFGAggregator : public CUnknown
{
protected:
	CComPtr<IUnknown> m_pUnkInner;

public:
	CFGAggregator(const CLSID& clsid, const LPCWSTR pName, const LPUNKNOWN pUnk, HRESULT& hr);
	virtual ~CFGAggregator();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);
};
