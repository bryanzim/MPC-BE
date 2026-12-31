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
#include "MainFrm.h"
#include "FullscreenWnd.h"

// CFullscreenWnd

IMPLEMENT_DYNAMIC(CFullscreenWnd, CWnd)

CFullscreenWnd::CFullscreenWnd(CMainFrame* const pMainFrame)
	: m_pMainFrame{pMainFrame}
	, m_hCursor{::LoadCursorW(nullptr, IDC_ARROW)}
{
}

CFullscreenWnd::~CFullscreenWnd()
{
}

// CFullscreenWnd message handlers

[[nodiscard]] int CFullscreenWnd::OnCreate(const LPCREATESTRUCT lpCreateStruct) {
	if (CWnd::OnCreate(lpCreateStruct) == -1)
		{ return -1; }

	const int digitizerStatus{ static_cast<int>(::GetSystemMetrics(SM_DIGITIZER)) };
	if ((digitizerStatus & (NID_READY + NID_MULTI_INPUT))) {
		DLog(L"CFullscreenWnd::OnCreate() : touch is ready for input + support multiple inputs");
		if (!RegisterTouchWindow()) {
			DLog(L"CFullscreenWnd::OnCreate() : RegisterTouchWindow() failed");
		}
	}

	return 0;
}

void CFullscreenWnd::OnLButtonDown(const UINT nFlags, const CPoint point) {
	if (m_pMainFrame) {
		if (!(m_pMainFrame->IsD3DFullScreenMode() && m_pMainFrame->m_OSD.OnLButtonDown(nFlags, point))) {
			m_pMainFrame->PostMessageW(WM_LBUTTONDOWN, nFlags, MAKELPARAM(point.x, point.y));
		}
		return;
	}

	CWnd::OnLButtonDown(nFlags, point);
}

void CFullscreenWnd::OnLButtonUp(const UINT nFlags, const CPoint point) {
	if (m_pMainFrame) {
		if (!(m_pMainFrame->IsD3DFullScreenMode() && m_pMainFrame->m_OSD.OnLButtonUp(nFlags, point))) {
			m_pMainFrame->PostMessageW(WM_LBUTTONUP, nFlags, MAKELPARAM(point.x, point.y));
		}
		return;
	}

	CWnd::OnLButtonUp(nFlags, point);
}

void CFullscreenWnd::OnMouseMove(const UINT nFlags, const CPoint point) {
	if (!m_bTrackingMouseLeave) {
		TRACKMOUSEEVENT tme { sizeof(tme), TME_LEAVE, this->m_hWnd };
		if (::TrackMouseEvent(&tme)) {
			m_bTrackingMouseLeave = true;
		}
	}

	if (m_pMainFrame) {
		if ((m_pMainFrame->IsD3DFullScreenMode()) && (m_pMainFrame->m_OSD.OnMouseMove(nFlags, point))) {
			m_pMainFrame->KillTimer(CMainFrame::TIMER_MOUSEHIDER);
		} else {
			m_pMainFrame->PostMessageW(WM_MOUSEMOVE, nFlags, MAKELPARAM(point.x, point.y));
		}
		return;
	}

	CWnd::OnMouseMove(nFlags, point);
}

void CFullscreenWnd::OnMouseLeave() {
	m_bTrackingMouseLeave = false;

	if (m_pMainFrame) {
		m_pMainFrame->m_OSD.OnMouseLeave();
		return;
	}

	CWnd::OnMouseLeave();
}

[[nodiscard]] BOOL CFullscreenWnd::OnEraseBkgnd([[maybe_unused]] CDC* const pDC) {
	return FALSE;
}

[[nodiscard]] BOOL CFullscreenWnd::OnSetCursor([[maybe_unused]] CWnd* const pWnd, [[maybe_unused]] const UINT nHitTest, [[maybe_unused]] const UINT message) {
	if (m_bCursorVisible) {
		::SetCursor(m_hCursor);
	} else {
		::SetCursor(nullptr);
	}

	return FALSE;
}


void CFullscreenWnd::ShowCursor(const bool bVisible) {
	if (m_bCursorVisible != bVisible) {
		m_bCursorVisible = bVisible;
		PostMessageW(WM_SETCURSOR, 0, 0);
	}
}

void CFullscreenWnd::SetCursor(const LPCWSTR lpCursorName) {
	m_hCursor = ::LoadCursorW(nullptr, lpCursorName);
	m_bCursorVisible = true;
	PostMessageW(WM_SETCURSOR, 0, 0);
}

BEGIN_MESSAGE_MAP(CFullscreenWnd, CWnd)
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONUP()
	ON_WM_MOUSEMOVE()
	ON_WM_MOUSELEAVE()
	ON_WM_ERASEBKGND()
	ON_WM_SETCURSOR()
	ON_WM_CREATE()
END_MESSAGE_MAP()

[[nodiscard]] BOOL CFullscreenWnd::PreTranslateMessage(MSG* const pMsg){
	switch (pMsg->message) {
		case WM_SYSKEYDOWN :
		case WM_SYSKEYUP :
		case WM_SYSCHAR :
		case WM_SYSCOMMAND :

		case WM_KEYDOWN :
		case WM_KEYUP :
		case WM_CHAR :

		case WM_LBUTTONDBLCLK :
		case WM_MBUTTONDOWN :
		case WM_MBUTTONUP :
		case WM_MBUTTONDBLCLK :
		case WM_RBUTTONDOWN :
		case WM_RBUTTONUP :
		case WM_RBUTTONDBLCLK :
		case WM_XBUTTONDOWN :
		case WM_XBUTTONUP :
		case WM_XBUTTONDBLCLK :

		case WM_MOUSEWHEEL :
		case WM_MOUSEHWHEEL :

			m_pMainFrame->PostMessageW(pMsg->message, pMsg->wParam, pMsg->lParam);
			return TRUE;
	}

	return CWnd::PreTranslateMessage(pMsg);
}

[[nodiscard]] BOOL CFullscreenWnd::PreCreateWindow(CREATESTRUCT& cs) {
	if (!CWnd::PreCreateWindow(cs)) {
		return FALSE;
	}

	m_hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
	m_bCursorVisible = false;
	m_bTrackingMouseLeave = false;

	cs.style &= ~WS_BORDER;
	cs.lpszClass = AfxRegisterWndClass(CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS | CS_NOCLOSE,
									   m_hCursor, reinterpret_cast<HBRUSH>(static_cast<ULONG_PTR>(COLOR_WINDOW + 1)));

	return TRUE;
}

[[nodiscard]] LRESULT CFullscreenWnd::WindowProc(const UINT message, const WPARAM wParam, const LPARAM lParam) {
	switch (message) {
		case WM_COMMAND :
			m_pMainFrame->PostMessageW(message, wParam, lParam);
			break;
		case WM_NCACTIVATE :
			if (!wParam && (!m_pMainFrame->CanShowDialog())) {
				return 0;
			}
			break;
	}

	return CWnd::WindowProc(message, wParam, lParam);
}

[[nodiscard]] BOOL CFullscreenWnd::OnTouchInput(const CPoint pt, const int nInputNumber, const int nInputsCount, const PTOUCHINPUT pInput) {
	return m_pMainFrame->OnTouchInput(pt, nInputNumber, nInputsCount, pInput);
}
