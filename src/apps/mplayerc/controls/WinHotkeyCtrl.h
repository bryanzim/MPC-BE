/*
 * (C) 2011-2018 see Authors.txt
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

#include "EditWithButton.h"

// CWinHotkeyCtrl

class CWinHotkeyCtrl : public CEditWithButton
{
	DECLARE_DYNAMIC(CWinHotkeyCtrl)

public:
	explicit CWinHotkeyCtrl();
	virtual ~CWinHotkeyCtrl();

	void UpdateText();
	[[nodiscard]] DWORD GetWinHotkey() const;
	[[nodiscard]] BOOL GetWinHotkey(UINT* const pvkCode, UINT* const pfModifiers) const;
	void SetWinHotkey(const DWORD dwHk);
	void SetWinHotkey(const UINT vkCode, const UINT fModifiers);

private:
	static HHOOK sm_hhookKb;
	static CWinHotkeyCtrl* sm_pwhcFocus;

	UINT m_vkCode, m_vkCode_def;
	DWORD m_fModSet, m_fModRel, m_fModSet_def;
	BOOL m_fIsPressed;

private:
	[[nodiscard]] BOOL InstallKbHook();
	[[nodiscard]] BOOL UninstallKbHook();

	static LRESULT CALLBACK LowLevelKeyboardProc(const int nCode, const WPARAM wParam, const LPARAM lParam);

	afx_msg LRESULT OnKey(const WPARAM wParam, const LPARAM lParam);

protected:
	DECLARE_MESSAGE_MAP()
public:
	afx_msg void OnChar(const UINT nChar, const UINT nRepCnt, const UINT nFlags);
	afx_msg BOOL OnSetCursor(CWnd* const pWnd, const UINT nHitTest, const UINT message);
	afx_msg void OnSetFocus(CWnd* const pOldWnd);
	afx_msg void OnKillFocus(CWnd* const pNewWnd);
	afx_msg void OnContextMenu([[maybe_unused]] CWnd* const pWnd, const CPoint pt);
	afx_msg void OnDestroy();
	afx_msg LRESULT OnLeftClick(const WPARAM wParam, const LPARAM lParam);
protected:
	virtual void PreSubclassWindow();
};
