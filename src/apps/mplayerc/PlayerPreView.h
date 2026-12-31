/*
 * (C) 2012-2026 see Authors.txt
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

// CPreView

class CPreView : public CWnd
{
	DECLARE_DYNAMIC(CPreView)

private:
	CMainFrame* m_pMainFrame;

	const int m_border{ 5 };

	int m_caption{ 20 };
	int m_relativeSize{ 15 };

	CString	m_tooltipstr;
	CWnd	m_view;
	CRect	m_videorect;

	CFont m_font;
	COLORREF m_crText;

	struct t_color {
		int R1, G1, B1;
		int R2, G2, B2;
	};
	t_color m_cr1, m_cr2, m_cr3, m_cr4, m_cr5, m_cr6, m_cr7, m_cr8, m_cr9;

	[[nodiscard]] static COLORREF RGBFill(const t_color& c, const int i, const int k);

public:
	explicit CPreView(CMainFrame* const pMainFrame);
	virtual ~CPreView() = default;

	[[nodiscard]] virtual BOOL SetWindowTextW(const LPCWSTR lpString);

	void SetRelativeSize(const int relativesize) noexcept { m_relativeSize = relativesize; }
	void GetVideoRect(const LPRECT lpRect) const;
	[[nodiscard]] HWND GetVideoHWND() const;

	void SetWindowSize();

	void ScaleFont();
	void SetColor();

protected:
	[[nodiscard]] virtual BOOL PreCreateWindow(CREATESTRUCT& cs);

	afx_msg int OnCreate(const LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnPaint();
	afx_msg void OnShowWindow(const BOOL bShow, const UINT nStatus);

	DECLARE_MESSAGE_MAP()
};
