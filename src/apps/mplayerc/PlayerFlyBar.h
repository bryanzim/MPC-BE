/*
 * (C) 2012-2023 see Authors.txt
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

// CFlyBar

class CFlyBar : public CWnd
{
	enum :int {
		IMG_EXIT = 0,
		IMG_EXIT_A,
		IMG_FULSCR,
		IMG_FULSCR_A,
		IMG_FULSCR_D,
		IMG_INFO,
		IMG_INFO_A,
		IMG_INFO_D,
		IMG_LOCK,
		IMG_LOCK_A,
		IMG_MAXWND,
		IMG_MAXWND_A,
		IMG_MAXWND_D,
		IMG_MINWND,
		IMG_MINWND_A,
		IMG_STDWND,
		IMG_STDWND_A,
		IMG_SETS,
		IMG_SETS_A,
		IMG_UNLOCK,
		IMG_UNLOCK_A,
		IMG_WINDOW,
		IMG_WINDOW_A,
		IMG_CLOSE,
		IMG_CLOSE_A,
	};

	DECLARE_DYNAMIC(CFlyBar)

private:
	CMainFrame* m_pMainFrame;

	CRect r_ExitIcon;
	CRect r_MinIcon;
	CRect r_RestoreIcon;
	CRect r_SettingsIcon;
	CRect r_InfoIcon;
	CRect r_FSIcon;
	CRect r_LockIcon;

	CToolTipCtrl m_tooltip;
	CImageList *m_pButtonImages = nullptr;

	int m_btIdx{ 0 };

	bool m_bTrackingMouseLeave{ false };

public:
	explicit CFlyBar(CMainFrame* const pMainFrame);
	~CFlyBar();

	[[nodiscard]] HRESULT Create(CWnd* const pWnd);

	int iw{ 0 };

	void CalcButtonsRect();
	void Scale();
	[[nodiscard]] bool UpdateButtonImages();

private:
	void DrawButton(CDC * const pDC, const int nImage, const int x, const int z);
	void UpdateWnd(const CPoint point);
	void DrawWnd();

protected:
	DECLARE_MESSAGE_MAP()

	virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);

	afx_msg int OnCreate(const LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnLButtonUp(const UINT nFlags, const CPoint point);
	afx_msg void OnMouseMove(const UINT nFlags, const CPoint point);
	afx_msg void OnMouseLeave();
	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* const pDC);
};
