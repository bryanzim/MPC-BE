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


// CFloatEdit

class CFloatEdit : public CEdit
{
	float m_lower{ -1000000000.0f };
	float m_upper{ 1000000000.0f };

public:
	[[nodiscard]] bool GetFloat(float& f) const;
	double operator=(const double d);
	[[nodiscard]] operator double() const;
	void SetRange(const float fLower, const float fUpper);

	DECLARE_DYNAMIC(CFloatEdit)
	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnChar(const UINT nChar, const UINT nRepCnt, const UINT nFlags);
	afx_msg LRESULT OnPaste(const WPARAM wParam, const LPARAM lParam);
};

// CIntEdit

class CIntEdit : public CEdit
{
	int m_lower{ static_cast<int>(INT_MIN) };
	int m_upper{ static_cast<int>(INT_MAX) };

public:
	[[nodiscard]] bool GetInt(int& integer) const;
	int operator=(const int integer);
	[[nodiscard]] operator int() const;
	void SetRange(const int nLower, const int nUpper);

	DECLARE_DYNAMIC(CIntEdit)
	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnChar(const UINT nChar, const UINT nRepCnt, const UINT nFlags);
	afx_msg LRESULT OnPaste(const WPARAM wParam, const LPARAM lParam);
	afx_msg void OnKillFocus(CWnd* const pNewWnd);
};

// CHexEdit

class CHexEdit : public CEdit
{
public:
	[[nodiscard]] bool GetDWORD(DWORD& dw) const;
	DWORD operator=(const DWORD dw);
	[[nodiscard]] operator DWORD() const;

	DECLARE_DYNAMIC(CHexEdit)
	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnChar(const UINT nChar, const UINT nRepCnt, const UINT nFlags);
	afx_msg LRESULT OnPaste(const WPARAM wParam, const LPARAM lParam);
};
