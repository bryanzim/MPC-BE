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

#include "controls/StatusLabel.h"

class CMainFrame;

// CPlayerStatusBar

class CPlayerStatusBar : public CDialogBar
{
	DECLARE_DYNAMIC(CPlayerStatusBar)

private:
	CMainFrame* m_pMainFrame;

	CStatic m_type;
	CStatusLabel m_time;
	CBitmap m_bm;
	UINT m_bmid{ 0U };

	CRect m_time_rect  { -1, -1, -1, -1 };
	CRect m_time_rect2 { -1, -1, -1, -1 };

	CFont m_font;

	CMenu m_TimeMenu;
	CStatusLabel m_status;

public:
	explicit CPlayerStatusBar(CMainFrame* const pMainFrame);
	virtual ~CPlayerStatusBar() = default;

	void Clear();

	void SetStatusBitmap(const UINT id);
	void SetStatusMessage(const CString str);
	void SetStatusTimer(const CString str);
	void SetStatusTimer(const REFERENCE_TIME rtNow, const REFERENCE_TIME rtDur, const bool bShowMilliSecs, const GUID& timeFormat);

	[[nodiscard]] CString GetStatusTimer() const;

	void ShowTimer(const bool fShow);

	[[nodiscard]] virtual BOOL Create(CWnd* const pParentWnd);
	[[nodiscard]] virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	[[nodiscard]] virtual CSize CalcFixedLayout(const BOOL bStretch, const BOOL bHorz);

	void ScaleFont();
	void SetMenu();

	void Relayout();

	DECLARE_MESSAGE_MAP()

protected:
	afx_msg BOOL OnEraseBkgnd(CDC* const pDC);
	afx_msg void OnPaint();
	afx_msg void OnSize(const UINT nType, const int cx, const int cy);
	afx_msg int OnCreate(const LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnLButtonDown(const UINT nFlags, CPoint point);
	afx_msg void OnRButtonDown(const UINT nFlags, const CPoint point);
	afx_msg BOOL OnSetCursor(CWnd* const pWnd, const UINT nHitTest, const UINT message);
	afx_msg void OnDrawItem(const int nIDCtl, const LPDRAWITEMSTRUCT lpDrawItemStruct);
	afx_msg void OnMeasureItem(const int nIDCtl, const LPMEASUREITEMSTRUCT lpMeasureItemStruct);

	void ScaleFontInternal();

public:
	afx_msg HBRUSH OnCtlColor(CDC* const pDC, CWnd* const pWnd, const UINT nCtlColor);
};
