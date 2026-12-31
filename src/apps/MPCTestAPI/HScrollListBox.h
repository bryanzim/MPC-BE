/*
 * (C) 2008-2017 see Authors.txt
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

// CHScrollListBox window

class CHScrollListBox : public CListBox
{
	// Construction
public:
	explicit CHScrollListBox();

	// Attributes
public:

	// Operations
public:

	// Overrides
	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CHScrollListBox)
protected:
	virtual void PreSubclassWindow();
	//}}AFX_VIRTUAL

	// Implementation
public:
	virtual ~CHScrollListBox();

	// Generated message map functions
protected:
	//{{AFX_MSG(CHScrollListBox)
	// NOTE - the ClassWizard will add and remove member functions here.
	//}}AFX_MSG

	[[nodiscard]] afx_msg LRESULT OnAddString([[maybe_unused]] const WPARAM wParam, const LPARAM lParam); // wParam - none, lParam - string, returns - int
	[[nodiscard]] afx_msg LRESULT OnInsertString([[maybe_unused]] const WPARAM wParam, const LPARAM lParam); // wParam - index, lParam - string, returns - int
	[[nodiscard]] afx_msg LRESULT OnDeleteString([[maybe_unused]] const WPARAM wParam, [[maybe_unused]] const LPARAM lParam); // wParam - index, lParam - none, returns - int
	[[nodiscard]] afx_msg LRESULT OnResetContent([[maybe_unused]] const WPARAM wParam, [[maybe_unused]] const LPARAM lParam); // wParam - none, lParam - none, returns - int
	[[nodiscard]] afx_msg LRESULT OnDir([[maybe_unused]] const WPARAM wParam, [[maybe_unused]] const LPARAM lParam); // wParam - attr, lParam - wildcard, returns - int

	DECLARE_MESSAGE_MAP()

private:
	void ResetHExtent();
	void SetNewHExtent(const LPCWSTR lpszNewString);
	[[nodiscard]] int GetTextLen(const LPCWSTR lpszText);
};
