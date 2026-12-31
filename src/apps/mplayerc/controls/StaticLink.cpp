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
#include "StaticLink.h"

// CStaticLink

COLORREF CStaticLink::g_colorUnvisited = RGB(0,0,255);
COLORREF CStaticLink::g_colorVisited   = RGB(128,0,128);

IMPLEMENT_DYNAMIC(CStaticLink, CStatic)

BEGIN_MESSAGE_MAP(CStaticLink, CStatic)
	ON_WM_NCHITTEST()
	ON_WM_CTLCOLOR_REFLECT()
	ON_WM_LBUTTONDOWN()
	ON_WM_SETCURSOR()
END_MESSAGE_MAP()

CStaticLink::CStaticLink(const LPCTSTR lpText, const bool bDeleteOnDestroy)
{
	m_link = lpText;
	m_color = g_colorUnvisited;
	m_bDeleteOnDestroy = bDeleteOnDestroy;
}

[[nodiscard]] LRESULT CStaticLink::OnNcHitTest([[maybe_unused]] const CPoint point) {
	return HTCLIENT;
}

[[nodiscard]] HBRUSH CStaticLink::CtlColor(CDC* const pDC, const UINT nCtlColor) {
	ASSERT(nCtlColor == CTLCOLOR_STATIC);
	const DWORD dwStyle{ static_cast<DWORD>(GetStyle()) };

	HBRUSH hbr{ nullptr };
	if ((dwStyle & 0xFF) <= SS_RIGHT) {

		if (!reinterpret_cast<HFONT>(static_cast<void*>(m_font))) {

			LOGFONTW lf;
			GetFont()->GetObjectW(sizeof(lf), &lf);
			lf.lfUnderline = TRUE;
			m_font.CreateFontIndirectW(&lf);
		}

		pDC->SelectObject(&m_font);
		pDC->SetTextColor(m_color);
		pDC->SetBkMode(TRANSPARENT);

		hbr = reinterpret_cast<HBRUSH>(::GetStockObject(HOLLOW_BRUSH));
	}
	return hbr;
}

void CStaticLink::OnLButtonDown([[maybe_unused]] const UINT nFlags, [[maybe_unused]] const CPoint point) {
	if (m_link.IsEmpty()) {

		m_link.LoadString(GetDlgCtrlID()) || (GetWindowTextW(m_link),1);
		if (m_link.IsEmpty()) {
			return;
		}
	}

	const HINSTANCE h{ m_link.Navigate() };
	if (reinterpret_cast<UINT_PTR>(h) > 32) {
		m_color = g_colorVisited;
		Invalidate();
	} else {
		::MessageBeep(0U);
		DLog(L"*** WARNING: CStaticLink: unable to navigate link %s",
			  static_cast<LPCTSTR>(m_link));
	}
}

[[nodiscard]] BOOL CStaticLink::OnSetCursor([[maybe_unused]] CWnd* const pWnd, [[maybe_unused]] const UINT nHitTest, [[maybe_unused]] const UINT message) {
	::SetCursor(AfxGetApp()->LoadStandardCursor(IDC_HAND));

	return TRUE;
}

void CStaticLink::PostNcDestroy() {
	if (m_bDeleteOnDestroy) {
		delete this;
	}
}
