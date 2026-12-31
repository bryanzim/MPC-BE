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

#include <cstddef>


struct PresentFollowing {
	CString cPresent;
	CString SummaryDesc;
	CString StartTime;
	CString Duration;
	CMapStringToString ExtendedDescriptorsItems;
	CStringList ExtendedDescriptorsTexts;
	CString cFollowing;
};

interface __declspec(uuid("165BE9D6-0929-4363-9BA3-580D735AA0F6"))
IGraphBuilder2 :
public IFilterGraph2 {
	STDMETHOD(IsPinDirection) (IPin* pPin, PIN_DIRECTION dir) PURE;
	STDMETHOD(IsPinConnected) (IPin* pPin) PURE;
	STDMETHOD(ConnectFilter) (IBaseFilter* pBF, IPin* pPinIn) PURE;
	STDMETHOD(ConnectFilter) (IPin* pPinOut, IBaseFilter* pBF) PURE;
	STDMETHOD(ConnectFilterDirect) (IPin* pPinOut, IBaseFilter* pBF, const AM_MEDIA_TYPE* pmt) PURE;
	STDMETHOD(NukeDownstream) (IUnknown* pUnk) PURE;
	STDMETHOD(FindInterface) (REFIID iid, void** ppv, BOOL bRemove) PURE;
	STDMETHOD(AddToROT) () PURE;
	STDMETHOD(RemoveFromROT) () PURE;
};

// private use only
interface __declspec(uuid("43CDA93D-6A4E-4A07-BD3E-49D161073EE7"))
IGraphBuilderDeadEnd :
public IUnknown {
	STDMETHOD_(std::size_t, GetCount)() PURE;
	STDMETHOD(GetDeadEnd) (int iIndex, std::list<CStringW>& path, std::list<CMediaType>& mts) PURE;
};

// private use only
interface __declspec(uuid("F3698B5C-2561-46DB-813E-52D3853A2B5F"))
IGraphBuilderSub :
public IUnknown {
	STDMETHOD(RenderSubFile) (LPCWSTR lpcwstrFileName) PURE;
};

// private use only
interface __declspec(uuid("4EBE052F-3BF0-450D-90F8-33DDC9551FD0"))
IGraphBuilderAudio :
public IUnknown {
	STDMETHOD(RenderAudioFile) (LPCWSTR lpcwstrFileName) PURE;
};

// private use only
interface __declspec(uuid("43CDA93D-6A4E-4A07-BD3E-49D161073EE7"))
IBDATuner :
public IUnknown {
	STDMETHOD(SetChannel)	(int nChannelPrefNumber) PURE;
	STDMETHOD(SetAudio)		(int nAudioIndex) PURE;
	STDMETHOD(SetFrequency)	(ULONG ulFrequency) PURE;
	STDMETHOD(Scan)			(ULONG ulFrequency, HWND hWnd) PURE;
	STDMETHOD(GetStats)		(BOOLEAN& bPresent, BOOLEAN& bLocked, LONG& lStrength, LONG& lQuality) PURE;
	STDMETHOD(UpdatePSI)	(PresentFollowing &NowNext) PURE;
};

class CPlayerWindow : public CWnd
{
public:
	explicit CPlayerWindow() {}

protected:
	[[nodiscard]] virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	afx_msg BOOL OnEraseBkgnd(CDC* const pDC);
	DECLARE_MESSAGE_MAP()
};

enum {
	EC_BG_AUDIO_CHANGED = EC_USER+1,
	EC_BG_ERROR
};

class CBaseGraph
	: public CUnknown
	, public IGraphBuilder2
	, public IMediaControl
	, public IMediaEventEx
	, public IMediaSeeking
	, public IVideoWindow
	, public IBasicVideo
	, public IBasicAudio
	, public IAMOpenProgress
{
	OAHWND m_hNotifyWnd{ 0 };
	long m_lNotifyMsg{ 0 };
	LONG_PTR m_lNotifyInstData{ 0 };

	struct GMSG {
		long m_lEventCode;
		LONG_PTR m_lParam1, m_lParam2;
	};
	std::list<GMSG> m_msgqueue;

protected:
	void ClearMessageQueue();

public:
	explicit CBaseGraph();
	virtual ~CBaseGraph();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	void NotifyEvent(const long lEventCode, const LONG_PTR lParam1 = 0, const LONG_PTR lParam2 = 0);

protected:
	// IDispatch
	[[nodiscard]] STDMETHODIMP GetTypeInfoCount(UINT* const pctinfo);
	[[nodiscard]] STDMETHODIMP GetTypeInfo(const UINT iTInfo, const LCID lcid, ITypeInfo** const ppTInfo);
	[[nodiscard]] STDMETHODIMP GetIDsOfNames(REFIID riid, LPOLESTR* const rgszNames, const UINT cNames, const LCID lcid, DISPID* const rgDispId);
	[[nodiscard]] STDMETHODIMP Invoke(const DISPID dispIdMember, REFIID riid, const LCID lcid, const WORD wFlags, DISPPARAMS* const pDispParams, VARIANT* const pVarResult, EXCEPINFO* const pExcepInfo, UINT* const puArgErr);

	// IFilterGraph
	[[nodiscard]] STDMETHODIMP AddFilter(IBaseFilter* const pFilter, const LPCWSTR pName);
	[[nodiscard]] STDMETHODIMP RemoveFilter(IBaseFilter* const pFilter);
	[[nodiscard]] STDMETHODIMP EnumFilters(IEnumFilters** const ppEnum);
	[[nodiscard]] STDMETHODIMP FindFilterByName(const LPCWSTR pName, IBaseFilter** const ppFilter);
	[[nodiscard]] STDMETHODIMP ConnectDirect(IPin* const ppinOut, IPin* const ppinIn, const AM_MEDIA_TYPE* const pmt);
	[[nodiscard]] STDMETHODIMP Reconnect(IPin* const ppin);
	[[nodiscard]] STDMETHODIMP Disconnect(IPin* const ppin);
	[[nodiscard]] STDMETHODIMP SetDefaultSyncSource();

	// IGraphBuilder
	[[nodiscard]] STDMETHODIMP Connect(IPin* const ppinOut, IPin* const ppinIn);
	[[nodiscard]] STDMETHODIMP Render(IPin* const ppinOut);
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

	// IMediaControl
	[[nodiscard]] STDMETHODIMP Run();
	[[nodiscard]] STDMETHODIMP Pause();
	[[nodiscard]] STDMETHODIMP Stop();
	[[nodiscard]] STDMETHODIMP GetState(const LONG msTimeout, OAFilterState* const pfs);
	[[nodiscard]] STDMETHODIMP RenderFile(const BSTR strFilename);
	[[nodiscard]] STDMETHODIMP AddSourceFilter(const BSTR strFilename, IDispatch** const ppUnk);
	[[nodiscard]] STDMETHODIMP get_FilterCollection(IDispatch** const ppUnk);
	[[nodiscard]] STDMETHODIMP get_RegFilterCollection(IDispatch** const ppUnk);
	[[nodiscard]] STDMETHODIMP StopWhenReady();

	// IMediaEvent
	[[nodiscard]] STDMETHODIMP GetEventHandle(OAEVENT* const hEvent);
	[[nodiscard]] STDMETHODIMP GetEvent(long* const lEventCode, LONG_PTR* const lParam1, LONG_PTR* const lParam2, const long msTimeout);
	[[nodiscard]] STDMETHODIMP WaitForCompletion(const long msTimeout, long* const pEvCode);
	[[nodiscard]] STDMETHODIMP CancelDefaultHandling(const long lEvCode);
	[[nodiscard]] STDMETHODIMP RestoreDefaultHandling(const long lEvCode);
	[[nodiscard]] STDMETHODIMP FreeEventParams(const long lEvCode, const LONG_PTR lParam1, const LONG_PTR lParam2);

	// IMediaEventEx
	[[nodiscard]] STDMETHODIMP SetNotifyWindow(const OAHWND hwnd, const long lMsg, const LONG_PTR lInstanceData);
	[[nodiscard]] STDMETHODIMP SetNotifyFlags(const long lNoNotifyFlags);
	[[nodiscard]] STDMETHODIMP GetNotifyFlags(long* const lplNoNotifyFlags);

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
	[[nodiscard]] STDMETHODIMP ConvertTimeFormat(LONGLONG* const pTarget, const GUID* const pTargetFormat, const LONGLONG Source, const GUID* const pSourceFormat);
	[[nodiscard]] STDMETHODIMP SetPositions(LONGLONG* const pCurrent, const DWORD dwCurrentFlags, LONGLONG* const pStop, const DWORD dwStopFlags);
	[[nodiscard]] STDMETHODIMP GetPositions(LONGLONG* const pCurrent, LONGLONG* const pStop);
	[[nodiscard]] STDMETHODIMP GetAvailable(LONGLONG* const pEarliest, LONGLONG* const pLatest);
	[[nodiscard]] STDMETHODIMP SetRate(const double dRate);
	[[nodiscard]] STDMETHODIMP GetRate(double* const pdRate);
	[[nodiscard]] STDMETHODIMP GetPreroll(LONGLONG* const pllPreroll);

	// IVideoWindow
	[[nodiscard]] STDMETHODIMP put_Caption(const BSTR strCaption);
	[[nodiscard]] STDMETHODIMP get_Caption(BSTR* const strCaption);
	[[nodiscard]] STDMETHODIMP put_WindowStyle(const long WindowStyle);
	[[nodiscard]] STDMETHODIMP get_WindowStyle(long* const WindowStyle);
	[[nodiscard]] STDMETHODIMP put_WindowStyleEx(const long WindowStyleEx);
	[[nodiscard]] STDMETHODIMP get_WindowStyleEx(long* const WindowStyleEx);
	[[nodiscard]] STDMETHODIMP put_AutoShow(const long AutoShow);
	[[nodiscard]] STDMETHODIMP get_AutoShow(long* const AutoShow);
	[[nodiscard]] STDMETHODIMP put_WindowState(const long WindowState);
	[[nodiscard]] STDMETHODIMP get_WindowState(long* const WindowState);
	[[nodiscard]] STDMETHODIMP put_BackgroundPalette(const long BackgroundPalette);
	[[nodiscard]] STDMETHODIMP get_BackgroundPalette(long* const pBackgroundPalette);
	[[nodiscard]] STDMETHODIMP put_Visible(const long Visible);
	[[nodiscard]] STDMETHODIMP get_Visible(long* const pVisible);
	[[nodiscard]] STDMETHODIMP put_Left(const long Left);
	[[nodiscard]] STDMETHODIMP get_Left(long* const pLeft);
	[[nodiscard]] STDMETHODIMP put_Width(const long Width);
	[[nodiscard]] STDMETHODIMP get_Width(long* const pWidth);
	[[nodiscard]] STDMETHODIMP put_Top(const long Top);
	[[nodiscard]] STDMETHODIMP get_Top(long* const pTop);
	[[nodiscard]] STDMETHODIMP put_Height(const long Height);
	[[nodiscard]] STDMETHODIMP get_Height(long* const pHeight);
	[[nodiscard]] STDMETHODIMP put_Owner(const OAHWND Owner);
	[[nodiscard]] STDMETHODIMP get_Owner(OAHWND* const Owner);
	[[nodiscard]] STDMETHODIMP put_MessageDrain(const OAHWND Drain);
	[[nodiscard]] STDMETHODIMP get_MessageDrain(OAHWND* const Drain);
	[[nodiscard]] STDMETHODIMP get_BorderColor(long* const Color);
	[[nodiscard]] STDMETHODIMP put_BorderColor(const long Color);
	[[nodiscard]] STDMETHODIMP get_FullScreenMode(long* const FullScreenMode);
	[[nodiscard]] STDMETHODIMP put_FullScreenMode(const long FullScreenMode);
	[[nodiscard]] STDMETHODIMP SetWindowForeground(const long Focus);
	[[nodiscard]] STDMETHODIMP NotifyOwnerMessage(const OAHWND hwnd, const long uMsg, const LONG_PTR wParam, const LONG_PTR lParam);
	[[nodiscard]] STDMETHODIMP SetWindowPosition(const long Left, const long Top, const long Width, const long Height);
	[[nodiscard]] STDMETHODIMP GetWindowPosition(long* const pLeft, long* const pTop, long* const pWidth, long* const pHeight);
	[[nodiscard]] STDMETHODIMP GetMinIdealImageSize(long* const pWidth, long* const pHeight);
	[[nodiscard]] STDMETHODIMP GetMaxIdealImageSize(long* const pWidth, long* const pHeight);
	[[nodiscard]] STDMETHODIMP GetRestorePosition(long* const pLeft, long* const pTop, long* const pWidth, long* const pHeight);
	[[nodiscard]] STDMETHODIMP HideCursor(const long HideCursor);
	[[nodiscard]] STDMETHODIMP IsCursorHidden(long* const CursorHidden);

	// IBasicVideo
	[[nodiscard]] STDMETHODIMP get_AvgTimePerFrame(REFTIME* const pAvgTimePerFrame);
	[[nodiscard]] STDMETHODIMP get_BitRate(long* const pBitRate);
	[[nodiscard]] STDMETHODIMP get_BitErrorRate(long* const pBitErrorRate);
	[[nodiscard]] STDMETHODIMP get_VideoWidth(long* const pVideoWidth);
	[[nodiscard]] STDMETHODIMP get_VideoHeight(long* const pVideoHeight);
	[[nodiscard]] STDMETHODIMP put_SourceLeft(const long SourceLeft);
	[[nodiscard]] STDMETHODIMP get_SourceLeft(long* const pSourceLeft);
	[[nodiscard]] STDMETHODIMP put_SourceWidth(const long SourceWidth);
	[[nodiscard]] STDMETHODIMP get_SourceWidth(long* const pSourceWidth);
	[[nodiscard]] STDMETHODIMP put_SourceTop(const long SourceTop);
	[[nodiscard]] STDMETHODIMP get_SourceTop(long* const pSourceTop);
	[[nodiscard]] STDMETHODIMP put_SourceHeight(const long SourceHeight);
	[[nodiscard]] STDMETHODIMP get_SourceHeight(long* const pSourceHeight);
	[[nodiscard]] STDMETHODIMP put_DestinationLeft(const long DestinationLeft);
	[[nodiscard]] STDMETHODIMP get_DestinationLeft(long* const pDestinationLeft);
	[[nodiscard]] STDMETHODIMP put_DestinationWidth(const long DestinationWidth);
	[[nodiscard]] STDMETHODIMP get_DestinationWidth(long* const pDestinationWidth);
	[[nodiscard]] STDMETHODIMP put_DestinationTop(const long DestinationTop);
	[[nodiscard]] STDMETHODIMP get_DestinationTop(long* const pDestinationTop);
	[[nodiscard]] STDMETHODIMP put_DestinationHeight(const long DestinationHeight);
	[[nodiscard]] STDMETHODIMP get_DestinationHeight(long* const pDestinationHeight);
	[[nodiscard]] STDMETHODIMP SetSourcePosition(const long Left, const long Top, const long Width, const long Height);
	[[nodiscard]] STDMETHODIMP GetSourcePosition(long* const pLeft, long* const pTop, long* const pWidth, long* const pHeight);
	[[nodiscard]] STDMETHODIMP SetDefaultSourcePosition();
	[[nodiscard]] STDMETHODIMP SetDestinationPosition(const long Left, const long Top, const long Width, const long Height);
	[[nodiscard]] STDMETHODIMP GetDestinationPosition(long* const pLeft, long* const pTop, long* const pWidth, long* const pHeight);
	[[nodiscard]] STDMETHODIMP SetDefaultDestinationPosition();
	[[nodiscard]] STDMETHODIMP GetVideoSize(long* const pWidth, long* const pHeight);
	[[nodiscard]] STDMETHODIMP GetVideoPaletteEntries(const long StartIndex, const long Entries, long* const pRetrieved, long* const pPalette);
	[[nodiscard]] STDMETHODIMP GetCurrentImage(long* const pBufferSize, long* const pDIBImage);
	[[nodiscard]] STDMETHODIMP IsUsingDefaultSource();
	[[nodiscard]] STDMETHODIMP IsUsingDefaultDestination();

	// IBasicAudio
	[[nodiscard]] STDMETHODIMP put_Volume(const long lVolume);
	[[nodiscard]] STDMETHODIMP get_Volume(long * const plVolume);
	[[nodiscard]] STDMETHODIMP put_Balance(const long lBalance);
	[[nodiscard]] STDMETHODIMP get_Balance(long * const plBalance);

	// IAMOpenProgress
	[[nodiscard]] STDMETHODIMP QueryProgress(LONGLONG* const pllTotal, LONGLONG* const pllCurrent);
	[[nodiscard]] STDMETHODIMP AbortOperation();
};
