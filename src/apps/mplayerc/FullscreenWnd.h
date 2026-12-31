/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2015 see Authors.txt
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

class CMainFrame;

class CFullscreenWnd : public CWnd
{
	DECLARE_DYNAMIC(CFullscreenWnd)

public:
	explicit CFullscreenWnd(CMainFrame* const pMainFrame);
	virtual ~CFullscreenWnd();

	afx_msg int OnCreate(const LPCREATESTRUCT lpCreateStruct);

	afx_msg void OnLButtonDown(const UINT nFlags, const CPoint point);
	afx_msg void OnLButtonUp(const UINT nFlags, const CPoint point);
	afx_msg void OnMouseMove(const UINT nFlags, const CPoint point);
	afx_msg void OnMouseLeave();

	afx_msg BOOL OnEraseBkgnd(CDC* const pDC);
	afx_msg BOOL OnSetCursor(CWnd* const pWnd, const UINT nHitTest, const UINT message);

	void ShowCursor(const bool bVisible);
	void SetCursor(const LPCWSTR lpCursorName);
	[[nodiscard]] constexpr bool IsWindow() const noexcept { return !!m_hWnd; }

protected:
	DECLARE_MESSAGE_MAP()

	BOOL PreCreateWindow(CREATESTRUCT& cs);
	[[nodiscard]] BOOL PreTranslateMessage(MSG* const pMsg);
	[[nodiscard]] LRESULT WindowProc(const UINT message, const WPARAM wParam, const LPARAM lParam);

	[[nodiscard]] virtual BOOL OnTouchInput(const CPoint pt, const int nInputNumber, const int nInputsCount, const PTOUCHINPUT pInput);

	CMainFrame*	m_pMainFrame;
	HCURSOR		m_hCursor;
	bool	 m_bCursorVisible{ false };
	bool	 m_bTrackingMouseLeave{ false };
};
