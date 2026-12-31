/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2021 see Authors.txt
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

#include <ExtLib/compat/ResizableLib/ResizableDialog.h>


// CPPageBase dialog

class CPPageBase : public CCmdUIPropertyPage
{
	DECLARE_DYNAMIC(CPPageBase)

protected:
	CToolTipCtrl m_wndToolTip;
	void CreateToolTip();

	// dark theme: apply the dark visual style to child controls once, on first activation
	bool m_bDarkThemeApplied{ false };

public:
	explicit CPPageBase(const UINT nIDTemplate, const UINT nIDCaption = 0U);
	virtual ~CPPageBase();

protected:
	virtual void DoDataExchange(CDataExchange* const pDX);
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);
	[[nodiscard]] virtual BOOL OnInitDialog();
	[[nodiscard]] virtual BOOL OnSetActive();
	[[nodiscard]] virtual BOOL OnApply();
	[[nodiscard]] virtual BOOL OnNotify(const WPARAM wParam, const LPARAM lParam, LRESULT* const pResult);

	[[nodiscard]] int ScaleY(const int y);

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnDestroy();
	afx_msg HBRUSH OnCtlColor(CDC* const pDC, CWnd* const pWnd, const UINT nCtlColor);
	afx_msg BOOL OnEraseBkgnd(CDC* const pDC);
};
