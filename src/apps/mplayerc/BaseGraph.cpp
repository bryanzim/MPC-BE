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

#include "stdafx.h"
#include "BaseGraph.h"

//
// CPlayerWindow
//

[[nodiscard]] BOOL CPlayerWindow::PreCreateWindow(CREATESTRUCT& cs) {
	if (!CWnd::PreCreateWindow(cs)) {
		return FALSE;
	}

	cs.style &= ~WS_BORDER;
	cs.lpszClass = AfxRegisterWndClass(CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS, ::LoadCursorW(nullptr, IDC_HAND), nullptr, nullptr);

	return TRUE;
}

BEGIN_MESSAGE_MAP(CPlayerWindow, CWnd)
	ON_WM_ERASEBKGND()
END_MESSAGE_MAP()

[[nodiscard]] BOOL CPlayerWindow::OnEraseBkgnd(CDC* const pDC) {
	for (CWnd* pChild{ GetWindow(GW_CHILD) }; pChild; pChild = pChild->GetNextWindow()) {

		if (!pChild->IsWindowVisible()) {
			continue;
		}

		CRect r;
		pChild->GetClientRect(&r);
		pChild->MapWindowPoints(this, &r);
		pDC->ExcludeClipRect(&r);
	}

	CRect r;
	GetClientRect(&r);
	pDC->FillSolidRect(&r, 0);

	return TRUE;
}

//
// CBaseGraph
//

CBaseGraph::CBaseGraph()
	: CUnknown{L"CBaseGraph", nullptr}
{
}

CBaseGraph::~CBaseGraph()
{
}

[[nodiscard]] STDMETHODIMP CBaseGraph::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	CheckPointer(ppv, E_POINTER);

	return
		QI(IFilterGraph)
		QI(IGraphBuilder)
		QI(IFilterGraph2)
		QI(IGraphBuilder2)
		QI(IMediaControl)
		QI(IMediaSeeking)
		QI(IMediaEventEx)
		QI(IVideoWindow)
		QI(IBasicVideo)
		QI(IBasicAudio)
		QI(IAMOpenProgress)
		__super::NonDelegatingQueryInterface(riid, ppv);
}

void CBaseGraph::ClearMessageQueue() {
	while (!m_msgqueue.empty()) {
		const GMSG msg{ m_msgqueue.front() };
		m_msgqueue.pop_front();
		FreeEventParams(msg.m_lEventCode, msg.m_lParam1, msg.m_lParam2);
	}
}

void CBaseGraph::NotifyEvent(const long lEventCode, const LONG_PTR lParam1, const LONG_PTR lParam2) {
	if (!m_hNotifyWnd) {
		return;
	}

	GMSG msg;
	msg.m_lEventCode = lEventCode;
	msg.m_lParam1 = lParam1;
	msg.m_lParam2 = lParam2;
	m_msgqueue.emplace_back(msg);

	PostMessageW(reinterpret_cast<HWND>(m_hNotifyWnd), m_lNotifyMsg, 0, m_lNotifyInstData);
}

// IDispatch
[[nodiscard]] STDMETHODIMP CBaseGraph::GetTypeInfoCount([[maybe_unused]] UINT* const pctinfo) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetTypeInfo([[maybe_unused]] const UINT iTInfo, [[maybe_unused]] const LCID lcid, [[maybe_unused]] ITypeInfo** const ppTInfo) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetIDsOfNames([[maybe_unused]] REFIID riid, [[maybe_unused]] LPOLESTR* const rgszNames, [[maybe_unused]] const UINT cNames, [[maybe_unused]] const LCID lcid, [[maybe_unused]] DISPID* const rgDispId) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::Invoke([[maybe_unused]] const DISPID dispIdMember, [[maybe_unused]] REFIID riid, [[maybe_unused]] const LCID lcid, [[maybe_unused]] const WORD wFlags, [[maybe_unused]] DISPPARAMS* const pDispParams, [[maybe_unused]] VARIANT* const pVarResult, [[maybe_unused]] EXCEPINFO* const pExcepInfo, [[maybe_unused]] UINT* const puArgErr) {
	return E_NOTIMPL;
}

// IFilterGraph
[[nodiscard]] STDMETHODIMP CBaseGraph::AddFilter([[maybe_unused]] IBaseFilter* const pFilter, [[maybe_unused]] const LPCWSTR pName) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::RemoveFilter([[maybe_unused]] IBaseFilter* const pFilter) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::EnumFilters([[maybe_unused]] IEnumFilters** const ppEnum) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::FindFilterByName([[maybe_unused]] const LPCWSTR pName, [[maybe_unused]] IBaseFilter** const ppFilter) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::ConnectDirect([[maybe_unused]] IPin* const ppinOut, [[maybe_unused]] IPin* const ppinIn, [[maybe_unused]] const AM_MEDIA_TYPE* const pmt) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::Reconnect([[maybe_unused]] IPin* const ppin) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::Disconnect([[maybe_unused]] IPin* const ppin) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::SetDefaultSyncSource() {
	return E_NOTIMPL;
}

// IGraphBuilder
[[nodiscard]] STDMETHODIMP CBaseGraph::Connect([[maybe_unused]] IPin* const ppinOut, [[maybe_unused]] IPin* const ppinIn) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::Render([[maybe_unused]] IPin* const ppinOut) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::RenderFile([[maybe_unused]] const LPCWSTR lpcwstrFile, [[maybe_unused]] const LPCWSTR lpcwstrPlayList) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::AddSourceFilter(const LPCWSTR lpcwstrFileName, [[maybe_unused]] const LPCWSTR lpcwstrFilterName, IBaseFilter** const ppFilter) {
	*ppFilter = nullptr;
	return RenderFile(lpcwstrFileName, nullptr);
}//E_NOTIMPL;}

[[nodiscard]] STDMETHODIMP CBaseGraph::SetLogFile([[maybe_unused]] const DWORD_PTR hFile) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::Abort() {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::ShouldOperationContinue() {
	return E_NOTIMPL;
}

// IFilterGraph2
[[nodiscard]] STDMETHODIMP CBaseGraph::AddSourceFilterForMoniker([[maybe_unused]] IMoniker* const pMoniker, [[maybe_unused]] IBindCtx* const pCtx, [[maybe_unused]] const LPCWSTR lpcwstrFilterName, [[maybe_unused]] IBaseFilter** const ppFilter) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::ReconnectEx([[maybe_unused]] IPin* const ppin, [[maybe_unused]] const AM_MEDIA_TYPE* const pmt) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::RenderEx([[maybe_unused]] IPin* const pPinOut, [[maybe_unused]] const DWORD dwFlags, [[maybe_unused]] DWORD* const pvContext) {
	return E_NOTIMPL;
}

// IGraphBuilder2
[[nodiscard]] STDMETHODIMP CBaseGraph::IsPinDirection([[maybe_unused]] IPin* const pPin, [[maybe_unused]] const PIN_DIRECTION dir) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::IsPinConnected([[maybe_unused]] IPin* const pPin) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::ConnectFilter([[maybe_unused]] IBaseFilter* const pBF, [[maybe_unused]] IPin* const pPinIn) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::ConnectFilter([[maybe_unused]] IPin* const pPinOut, [[maybe_unused]] IBaseFilter* const pBF) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::ConnectFilterDirect([[maybe_unused]] IPin* const pPinOut, [[maybe_unused]] IBaseFilter* const pBF, [[maybe_unused]] const AM_MEDIA_TYPE* const pmt) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::NukeDownstream([[maybe_unused]] IUnknown* const pUnk) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::FindInterface(REFIID iid, void** const ppv, [[maybe_unused]] const BOOL bRemove){
	return QueryInterface(iid, ppv);
}

[[nodiscard]] STDMETHODIMP CBaseGraph::AddToROT() {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::RemoveFromROT() {
	return E_NOTIMPL;
}

// IMediaControl
[[nodiscard]] STDMETHODIMP CBaseGraph::Run() {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::Pause() {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::Stop() {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetState([[maybe_unused]] const LONG msTimeout, [[maybe_unused]] OAFilterState* const pfs) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::RenderFile([[maybe_unused]] const BSTR strFilename) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::AddSourceFilter([[maybe_unused]] const BSTR strFilename, [[maybe_unused]] IDispatch** const ppUnk) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_FilterCollection([[maybe_unused]] IDispatch** const ppUnk) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_RegFilterCollection([[maybe_unused]] IDispatch** const ppUnk) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::StopWhenReady() {
	return Stop();
}

// IMediaEvent
[[nodiscard]] STDMETHODIMP CBaseGraph::GetEventHandle([[maybe_unused]] OAEVENT* const hEvent) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetEvent(long* const lEventCode, LONG_PTR* const lParam1, LONG_PTR* const lParam2, [[maybe_unused]] const long msTimeout){
	if (m_msgqueue.empty()) {
		return E_FAIL;
	}

	const GMSG msg{ m_msgqueue.front() };
	m_msgqueue.pop_front();
	if (lEventCode) {
		*lEventCode = msg.m_lEventCode;
	}
	if (lParam1) {
		*lParam1 = msg.m_lParam1;
	}
	if (lParam2) {
		*lParam2 = msg.m_lParam2;
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::WaitForCompletion([[maybe_unused]] const long msTimeout, [[maybe_unused]] long* const pEvCode) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::CancelDefaultHandling([[maybe_unused]] const long lEvCode) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::RestoreDefaultHandling([[maybe_unused]] const long lEvCode) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::FreeEventParams(const long lEvCode, const LONG_PTR lParam1, [[maybe_unused]] const LONG_PTR lParam2) {
	if (EC_BG_ERROR == lEvCode) {
		if (lParam1) {
			::CoTaskMemFree(reinterpret_cast<void*>(lParam1));
		}
	}

	return S_OK;
}

// IMediaEventEx
[[nodiscard]] STDMETHODIMP CBaseGraph::SetNotifyWindow(const OAHWND hwnd, const long lMsg, const LONG_PTR lInstanceData) {
	m_hNotifyWnd = hwnd;
	m_lNotifyMsg = lMsg;
	m_lNotifyInstData = lInstanceData;

	if (!IsWindow(reinterpret_cast<HWND>(m_hNotifyWnd))) {
		m_hNotifyWnd = 0;
		return E_FAIL;
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::SetNotifyFlags([[maybe_unused]] const long lNoNotifyFlags) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetNotifyFlags([[maybe_unused]] long* const lplNoNotifyFlags) {
	return E_NOTIMPL;
}

// IMediaSeeking
[[nodiscard]] STDMETHODIMP CBaseGraph::GetCapabilities(DWORD* const pCapabilities) {
	return pCapabilities ? *pCapabilities = AM_SEEKING_CanSeekAbsolute|AM_SEEKING_CanGetCurrentPos|AM_SEEKING_CanGetDuration, S_OK : E_POINTER;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::CheckCapabilities(DWORD* const pCapabilities){
	CheckPointer(pCapabilities, E_POINTER);

	if (*pCapabilities == 0) {
		return S_OK;
	}

	DWORD caps;
	GetCapabilities(&caps);

	const DWORD caps2{ static_cast<DWORD>(caps & *pCapabilities) };

	return caps2 == 0 ? E_FAIL : caps2 == *pCapabilities ? S_OK : S_FALSE;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::IsFormatSupported(const GUID* const pFormat) {
	return !pFormat ? E_POINTER : *pFormat == TIME_FORMAT_MEDIA_TIME ? S_OK : S_FALSE;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::QueryPreferredFormat(GUID* const pFormat){
	return GetTimeFormat(pFormat);
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetTimeFormat(GUID* const pFormat) {
	return pFormat ? *pFormat = TIME_FORMAT_MEDIA_TIME, S_OK : E_POINTER;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::IsUsingTimeFormat(const GUID* const pFormat){
	return IsFormatSupported(pFormat);
}

[[nodiscard]] STDMETHODIMP CBaseGraph::SetTimeFormat(const GUID* const pFormat){
	return S_OK == IsFormatSupported(pFormat) ? S_OK : E_INVALIDARG;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetDuration([[maybe_unused]] LONGLONG* const pDuration) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetStopPosition([[maybe_unused]] LONGLONG* const pStop) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetCurrentPosition([[maybe_unused]] LONGLONG* const pCurrent) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::ConvertTimeFormat([[maybe_unused]] LONGLONG* const pTarget, [[maybe_unused]] const GUID* const pTargetFormat, [[maybe_unused]] const LONGLONG Source, [[maybe_unused]] const GUID* const pSourceFormat) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::SetPositions([[maybe_unused]] LONGLONG* const pCurrent, [[maybe_unused]] const DWORD dwCurrentFlags, [[maybe_unused]] LONGLONG* const pStop, [[maybe_unused]] const DWORD dwStopFlags) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetPositions([[maybe_unused]] LONGLONG* const pCurrent, [[maybe_unused]] LONGLONG* const pStop) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetAvailable([[maybe_unused]] LONGLONG* const pEarliest, [[maybe_unused]] LONGLONG* const pLatest) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::SetRate([[maybe_unused]] const double dRate) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetRate([[maybe_unused]] double* const pdRate) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetPreroll([[maybe_unused]] LONGLONG* const pllPreroll) {
	return E_NOTIMPL;
}

// IVideoWindow
[[nodiscard]] STDMETHODIMP CBaseGraph::put_Caption([[maybe_unused]] const BSTR strCaption) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_Caption([[maybe_unused]] BSTR* const strCaption) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_WindowStyle([[maybe_unused]] const long WindowStyle) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_WindowStyle([[maybe_unused]] long* const WindowStyle) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_WindowStyleEx([[maybe_unused]] const long WindowStyleEx) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_WindowStyleEx([[maybe_unused]] long* const WindowStyleEx) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_AutoShow([[maybe_unused]] const long AutoShow) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_AutoShow([[maybe_unused]] long* const AutoShow) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_WindowState([[maybe_unused]] const long WindowState) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_WindowState([[maybe_unused]] long* const WindowState) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_BackgroundPalette([[maybe_unused]] const long BackgroundPalette) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_BackgroundPalette([[maybe_unused]] long* const pBackgroundPalette) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_Visible([[maybe_unused]] const long Visible) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_Visible([[maybe_unused]] long* const pVisible) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_Left([[maybe_unused]] const long Left) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_Left([[maybe_unused]] long* const pLeft) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_Width([[maybe_unused]] const long Width) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_Width([[maybe_unused]] long* const pWidth) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_Top([[maybe_unused]] const long Top) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_Top([[maybe_unused]] long* const pTop) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_Height([[maybe_unused]] const long Height) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_Height([[maybe_unused]] long* const pHeight) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_Owner([[maybe_unused]] const OAHWND Owner) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_Owner([[maybe_unused]] OAHWND* const Owner) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_MessageDrain([[maybe_unused]] const OAHWND Drain) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_MessageDrain([[maybe_unused]] OAHWND* const Drain) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_BorderColor([[maybe_unused]] long* const Color) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_BorderColor([[maybe_unused]] const long Color) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_FullScreenMode([[maybe_unused]] long* const FullScreenMode) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_FullScreenMode([[maybe_unused]] const long FullScreenMode) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::SetWindowForeground([[maybe_unused]] const long Focus) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::NotifyOwnerMessage([[maybe_unused]] const OAHWND hwnd, [[maybe_unused]] const long uMsg, [[maybe_unused]] const LONG_PTR wParam, [[maybe_unused]] const LONG_PTR lParam) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::SetWindowPosition([[maybe_unused]] const long Left, [[maybe_unused]] const long Top, [[maybe_unused]] const long Width, [[maybe_unused]] const long Height) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetWindowPosition([[maybe_unused]] long* const pLeft, [[maybe_unused]] long* const pTop, [[maybe_unused]] long* const pWidth, [[maybe_unused]] long* const pHeight) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetMinIdealImageSize([[maybe_unused]] long* const pWidth, [[maybe_unused]] long* const pHeight) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetMaxIdealImageSize([[maybe_unused]] long* const pWidth, [[maybe_unused]] long* const pHeight) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetRestorePosition([[maybe_unused]] long* const pLeft, [[maybe_unused]] long* const pTop, [[maybe_unused]] long* const pWidth, [[maybe_unused]] long* const pHeight) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::HideCursor([[maybe_unused]] const long HideCursor) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::IsCursorHidden([[maybe_unused]] long* const CursorHidden) {
	return E_NOTIMPL;
}

// IBasicVideo
[[nodiscard]] STDMETHODIMP CBaseGraph::get_AvgTimePerFrame([[maybe_unused]] REFTIME* const pAvgTimePerFrame) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_BitRate([[maybe_unused]] long* const pBitRate) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_BitErrorRate([[maybe_unused]] long* const pBitErrorRate) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_VideoWidth([[maybe_unused]] long* const pVideoWidth) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_VideoHeight([[maybe_unused]] long* const pVideoHeight) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_SourceLeft([[maybe_unused]] const long SourceLeft) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_SourceLeft([[maybe_unused]] long* const pSourceLeft) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_SourceWidth([[maybe_unused]] const long SourceWidth) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_SourceWidth([[maybe_unused]] long* const pSourceWidth) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_SourceTop([[maybe_unused]] const long SourceTop) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_SourceTop([[maybe_unused]] long* const pSourceTop) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_SourceHeight([[maybe_unused]] const long SourceHeight) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_SourceHeight([[maybe_unused]] long* const pSourceHeight) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_DestinationLeft([[maybe_unused]] const long DestinationLeft) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_DestinationLeft([[maybe_unused]] long* const pDestinationLeft) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_DestinationWidth([[maybe_unused]] const long DestinationWidth) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_DestinationWidth([[maybe_unused]] long* const pDestinationWidth) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_DestinationTop([[maybe_unused]] const long DestinationTop) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_DestinationTop([[maybe_unused]] long* const pDestinationTop) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_DestinationHeight([[maybe_unused]] const long DestinationHeight) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_DestinationHeight([[maybe_unused]] long* const pDestinationHeight) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::SetSourcePosition([[maybe_unused]] const long Left, [[maybe_unused]] const long Top, [[maybe_unused]] const long Width, [[maybe_unused]] const long Height) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetSourcePosition([[maybe_unused]] long* const pLeft, [[maybe_unused]] long* const pTop, [[maybe_unused]] long* const pWidth, [[maybe_unused]] long* const pHeight) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::SetDefaultSourcePosition() {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::SetDestinationPosition([[maybe_unused]] const long Left, [[maybe_unused]] const long Top, [[maybe_unused]] const long Width, [[maybe_unused]] const long Height) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetDestinationPosition([[maybe_unused]] long* const pLeft, [[maybe_unused]] long* const pTop, [[maybe_unused]] long* const pWidth, [[maybe_unused]] long* const pHeight) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::SetDefaultDestinationPosition() {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetVideoSize([[maybe_unused]] long* const pWidth, [[maybe_unused]] long* const pHeight) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetVideoPaletteEntries([[maybe_unused]] const long StartIndex, [[maybe_unused]] const long Entries, [[maybe_unused]] long* const pRetrieved, [[maybe_unused]] long* const pPalette) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::GetCurrentImage([[maybe_unused]] long* const pBufferSize, [[maybe_unused]] long* const pDIBImage) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::IsUsingDefaultSource() {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::IsUsingDefaultDestination() {
	return E_NOTIMPL;
}

// IBasicAudio
[[nodiscard]] STDMETHODIMP CBaseGraph::put_Volume([[maybe_unused]] const long lVolume) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_Volume([[maybe_unused]] long* const plVolume) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::put_Balance([[maybe_unused]] const long lBalance) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::get_Balance([[maybe_unused]] long* const plBalance) {
	return E_NOTIMPL;
}

// IAMOpenProgress
[[nodiscard]] STDMETHODIMP CBaseGraph::QueryProgress([[maybe_unused]] LONGLONG* const pllTotal, [[maybe_unused]] LONGLONG* const pllCurrent) {
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CBaseGraph::AbortOperation() {
	return E_NOTIMPL;
}
