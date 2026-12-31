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

// CHyperlink

class CHyperlink : public CString
{
public:
	explicit CHyperlink(const LPCTSTR lpLink = nullptr) : CString{lpLink} { }
	~CHyperlink() { }
	const CHyperlink& operator=(const LPCTSTR lpsz) {
		CString::operator=(lpsz);
		return *this;
	}
	[[nodiscard]] operator LPCTSTR() const {
		return CString::operator LPCTSTR();
	}
	[[nodiscard]] HINSTANCE Navigate() const {
		return IsEmpty() ? nullptr :
			   ::ShellExecuteW(nullptr, L"open", *this, nullptr, nullptr, SW_SHOWNORMAL);
	}
};

// CStaticLink

class CStaticLink : public CStatic
{
public:
	DECLARE_DYNAMIC(CStaticLink)
	explicit CStaticLink(const LPCTSTR lpText = nullptr, const bool bDeleteOnDestroy = false);
	~CStaticLink() { }

	CHyperlink	m_link;
	COLORREF	m_color;

	static COLORREF g_colorUnvisited;
	static COLORREF g_colorVisited;

protected:
	CFont	m_font;
	bool	m_bDeleteOnDestroy;

	virtual void PostNcDestroy();

	DECLARE_MESSAGE_MAP()
	[[nodiscard]] afx_msg LRESULT OnNcHitTest(const CPoint point);
	[[nodiscard]] afx_msg HBRUSH CtlColor(CDC* const pDC, const UINT nCtlColor);
	afx_msg void OnLButtonDown(const UINT nFlags, const CPoint point);
	[[nodiscard]] afx_msg BOOL OnSetCursor(CWnd* const pWnd, const UINT nHitTest, const UINT message);
};
