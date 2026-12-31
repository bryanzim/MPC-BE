/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2018 see Authors.txt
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

#if !defined(AFX_LINENUMBEREDIT_H__CAB7A465_709C_42B8_80D0_2B0AF6D25AD4__INCLUDED_)
#define AFX_LINENUMBEREDIT_H__CAB7A465_709C_42B8_80D0_2B0AF6D25AD4__INCLUDED_

// CLineNumberStatic window

class CLineNumberStatic : public CStatic
{
// Construction/destruction
public:
	explicit CLineNumberStatic();
	virtual ~CLineNumberStatic();

// Operations
public:
	void SetFgColor( const COLORREF col, const BOOL redraw );
	void SetBgColor( const COLORREF col, const BOOL redraw );
	void SetTopAndBottom( const int topline, const int bottomline );
	void SetTopMargin( const int topmargin );
	void SetLineNumberFormat( const CString format );

protected:
	[[nodiscard]] afx_msg BOOL OnEraseBkgnd(CDC* const pDC);
	afx_msg void OnPaint();
	afx_msg void OnLButtonDown(const UINT nFlags, const CPoint point);
	DECLARE_MESSAGE_MAP()

private:
// Attributes
	COLORREF			m_fgcol;
	COLORREF			m_bgcol;
	CString				m_format;

	int m_topmargin;	// Current top margin
	int m_topline;		// Current top line number
	int m_bottomline;	// Current bottom line number
};

// CLineNumberEdit window

class CLineNumberEdit : public CEdit
{
// Construction/destruction
public:
	explicit CLineNumberEdit();
	virtual ~CLineNumberEdit();

// Operations
public:
	void SetMarginForegroundColor( const COLORREF col, const BOOL redraw = TRUE, const BOOL bEnabled = TRUE );
	void SetMarginBackgroundColor( const COLORREF col, const BOOL redraw = TRUE, const BOOL bEnabled = TRUE );
	void SetLineNumberFormat( const CString format );
	void SetLineNumberRange( const UINT nMin, const UINT nMax = 0U );
	void UseSystemColours( const BOOL bUseEnabled = TRUE, const BOOL bUseDisabled = TRUE );

	[[nodiscard]] constexpr int GetLineHeight() const noexcept {
		return m_zero.cy;
	}

protected:
	virtual void PreSubclassWindow();

	virtual afx_msg void OnEnable(const BOOL bEnable);
	virtual afx_msg void OnSysColorChange();
	virtual afx_msg void OnChange();
	virtual afx_msg void OnVScroll(const UINT nSBCode, const UINT nPos, CScrollBar* const pScrollBar);
	virtual afx_msg void OnVscroll();
	virtual afx_msg void OnSize(const UINT nType, const int cx, const int cy);
	virtual afx_msg LRESULT OnSetFont(const WPARAM wParam, const LPARAM lParam); // Maps to WM_SETFONT
	virtual afx_msg LRESULT OnSetText(const WPARAM wParam, const LPARAM lParam); // Maps to WM_SETTEXT
	virtual afx_msg LRESULT OnLineScroll(const WPARAM wParam, const LPARAM lParam); // Maps to EM_LINESCROLL
	virtual afx_msg LRESULT OnSelectLine(const WPARAM wParam, const LPARAM lParam);
	DECLARE_MESSAGE_MAP()

private:
	void Prepare();
	[[nodiscard]] int CalcLineNumberWidth();
	void UpdateTopAndBottom();

	// Method to set window colour only
	void SetWindowColour( const BOOL bEnable = TRUE );

// Attributes
	BOOL				m_bUseEnabledSystemColours;
	COLORREF			m_EnabledFgCol;
	COLORREF			m_EnabledBgCol;
	BOOL				m_bUseDisabledSystemColours;
	COLORREF			m_DisabledFgCol;
	COLORREF			m_DisabledBgCol;

	CLineNumberStatic	m_line;
	CSize				m_zero;
	int					m_maxval;
	CString				m_format;
	int                 m_LineDelta;
};

#endif // !defined(AFX_LINENUMBEREDIT_H__CAB7A465_709C_42B8_80D0_2B0AF6D25AD4__INCLUDED_)
