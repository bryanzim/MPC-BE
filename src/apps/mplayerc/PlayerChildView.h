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

class CMainFrame;

class CChildView : public CWnd
{
	CRect m_videoRect;
	CRect m_logoRect;

	CCritSec m_csLogo;
	CComPtr<IWICBitmap> m_pBitmap;
	CComPtr<IWICBitmap> m_pBitmapResized;

	HCURSOR m_hCursor{ nullptr };
	CPoint m_lastMousePoint{ -1, -1 };

	CMainFrame* m_pMainFrame{ nullptr };

public:
	explicit CChildView(CMainFrame* const pMainFrame);
	~CChildView() = default;

	afx_msg int OnCreate(const LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnMouseLeave();

	DECLARE_DYNAMIC(CChildView)

	void SetVideoRect(const CRect r = {});

	[[nodiscard]] CRect GetVideoRect() const   {
		return(m_videoRect);
	}
	[[nodiscard]] CRect GetLogoRect() const   {
		return(m_logoRect);
	}

	void LoadLogo();
	[[nodiscard]] CSize GetLogoSize() const;

	void ClearResizedImage();

protected:
	[[nodiscard]] virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);
	[[nodiscard]] virtual ULONG GetGestureStatus([[maybe_unused]] const CPoint point) { return 0; };

	[[nodiscard]] virtual BOOL OnTouchInput(const CPoint pt, const int nInputNumber, const int nInputsCount, const PTOUCHINPUT pInput);

	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* const pDC);
	afx_msg void OnSize(const UINT nType, const int cx, const int cy);
	afx_msg BOOL OnSetCursor(CWnd* const pWnd, const UINT nHitTest, const UINT message);
	afx_msg LRESULT OnNcHitTest(const CPoint point);
	afx_msg void OnNcLButtonDown(const UINT nHitTest, const CPoint point);

	DECLARE_MESSAGE_MAP()

	bool m_bTrackingMouseLeave{ false };
};
