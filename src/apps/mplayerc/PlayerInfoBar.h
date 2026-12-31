/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2020 see Authors.txt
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

// CPlayerInfoBar

class CPlayerInfoBar : public CDialogBar
{
	DECLARE_DYNAMIC(CPlayerInfoBar)

private:
	CMainFrame* m_pMainFrame;

	std::vector<std::unique_ptr<CStatusLabel>> m_labels;
	std::vector<std::unique_ptr<CStatusLabel>> m_infos;

	int m_nFirstColWidth;
	CRect m_rc;

	void Relayout(const bool bForce = true);

public:
	explicit CPlayerInfoBar(CMainFrame* const pMainFrame, const int nFirstColWidth = 100);
	virtual ~CPlayerInfoBar() = default;

	[[nodiscard]] BOOL Create(CWnd* const pParentWnd);

	void SetLine(const CString& label, const CString& info);
	void GetLine(const CString& label, CString& info) const;
	void RemoveLine(const CString& label);
	void RemoveAllLines();

	void ScaleFont();

protected:
	[[nodiscard]] virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	[[nodiscard]] virtual CSize CalcFixedLayout(const BOOL bStretch, const BOOL bHorz)override;

public:
	afx_msg BOOL OnEraseBkgnd(CDC* const pDC);
	afx_msg void OnSize(const UINT nType, const int cx, const int cy);
	afx_msg void OnLButtonDown(const UINT nFlags, CPoint point);
	afx_msg void OnWindowPosChanged(WINDOWPOS* const lpwndpos);

	DECLARE_MESSAGE_MAP()
};
