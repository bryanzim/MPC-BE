/*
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

#include <afxwin.h>

// CEditWithButton_Base

class CEditWithButton_Base : public CEdit
{
public:
	explicit CEditWithButton_Base();

	virtual void OnLeftClick();

protected:
	afx_msg void OnNcCalcSize(const BOOL bCalcValidRects, NCCALCSIZE_PARAMS* const lpncsp);
	afx_msg void OnNcPaint();
	afx_msg void OnNcLButtonDown(const UINT nHitTest, const CPoint point);
	afx_msg void OnMouseMove(const UINT nFlags, CPoint point);
	afx_msg void OnNcMouseMove(const UINT nHitTest, const CPoint point);
	afx_msg void OnNcMouseLeave();
	afx_msg void OnLButtonUp(const UINT nFlags, CPoint point);
	afx_msg LRESULT OnNcHitTest(const CPoint point);
	virtual void PreSubclassWindow();
	afx_msg LRESULT OnRecalcNcSize(const WPARAM wParam, const LPARAM lParam);
	afx_msg void OnEnable(const BOOL bEnable);
	afx_msg LRESULT OnSetReadOnly(const WPARAM wParam, const LPARAM lParam);
	DECLARE_MESSAGE_MAP()

	[[nodiscard]] CRect GetButtonRect(const CRect& rectWindow) const;
	[[nodiscard]] int GetButtonThemeState() const;

	virtual void DrawButton(const CRect rectButton);
	virtual void DrawButtonContent(CDC& dc, const CRect rectButton, const HTHEME hButtonTheme) PURE;
	virtual int CalculateButtonWidth() PURE;

private:
	int m_TopBorder{ 0 };
	int m_BottomBorder{ 0 };
	int m_LeftBorder{ 0 };
	int m_RightBorder{ 0 };

	int m_ButtonWidth{ 1 };

	bool m_IsButtonPressed{ false };
	bool m_IsMouseActive{ false };

	bool m_IsButtonHot{ false };
};

// CEditWithButton

class CEditWithButton : public CEditWithButton_Base
{
public:
	explicit CEditWithButton(const LPCTSTR pszButtonText = L"...");

	[[nodiscard]] CString GetButtonText() const;
	void SetButtonText(const LPCTSTR buttonText);

private:
	virtual void DrawButtonContent(CDC& dc, const CRect rectButton, const HTHEME hButtonTheme);
	[[nodiscard]] virtual int CalculateButtonWidth();

	CString m_ButtonText;
};
