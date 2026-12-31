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

// CVolumeCtrl

class CVolumeCtrl : public CSliderCtrl
{
	DECLARE_DYNAMIC(CVolumeCtrl)

private:
	bool m_bSelfDrawn;
	bool m_bItemRedraw{ false };

	CMPCGradient m_BackGroundGradient;
	CMPCGradient m_VolumeGradient;

	int m_nThemeBrightness{ -1 };
	int m_nThemeRed{ -1 };
	int m_nThemeGreen{ -1 };
	int m_nThemeBlue{ -1 };

	COLORREF m_clrFaceABGR{ static_cast<COLORREF>(-1) };
	COLORREF m_clrOutlineABGR{ static_cast<COLORREF>(-1) };

	CBitmap m_bmUnderCtrl;
	CBitmap m_cashedBitmap;

	bool m_bRedraw{ true };
	bool m_bMute{ false };
	bool m_bDrag{ false };

	void SetPosInternal(const CPoint& point, const bool bUpdateToolTip = false);

	HWND m_toolTipHandle{ nullptr };

public:
	explicit CVolumeCtrl(const bool bSelfDrawn = true);
	virtual ~CVolumeCtrl() = default;

	[[nodiscard]] bool Create(CWnd* const pParentWnd);

	void IncreaseVolume(), DecreaseVolume();

	void SetPosInternal(const int pos);

	int m_nUseDarkTheme{ 0 };

protected:
	afx_msg BOOL OnSetCursor(CWnd* const pWnd, const UINT nHitTest, const UINT message);
	afx_msg BOOL OnEraseBkgnd(CDC* const pDC);

	DECLARE_MESSAGE_MAP()

public:
	afx_msg BOOL OnToolTipNotify(const UINT id, NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnNMCustomdraw(NMHDR * const pNMHDR, LRESULT * const pResult);
	afx_msg void OnSetFocus(CWnd* const pOldWnd);
	afx_msg void HScroll(const UINT nSBCode, const UINT nPos);
	afx_msg BOOL OnMouseWheel(const UINT nFlags, const short zDelta, const CPoint point);

	afx_msg void OnLButtonDown(const UINT nFlags, const CPoint point);
	afx_msg void OnMouseMove(const UINT nFlags, const CPoint point);
	afx_msg void OnLButtonUp(const UINT nFlags, const CPoint point);

	virtual void Invalidate(const BOOL bErase = TRUE) { m_bItemRedraw = true; CSliderCtrl::Invalidate(bErase); }
};
