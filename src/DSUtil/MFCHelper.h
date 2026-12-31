/*
 * (C) 2016-2026 see Authors.txt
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

#include <cstddef>


[[nodiscard]] extern CStringW ResStr(const UINT nID);

extern void SetCursor(const HWND m_hWnd, const LPCWSTR lpCursorName);
extern void SetCursor(const HWND m_hWnd, const UINT nID, const LPCWSTR lpCursorName);

extern void CorrectComboListWidth(CComboBox& ComboBox);
extern void CorrectCWndWidth(CWnd* const pWnd);

extern void SetMenuRadioCheck(CCmdUI* const pCmdUI, const bool bCheck);

extern inline void AddStringData(CComboBox& ComboBox, const LPCWSTR str, const DWORD_PTR data);
extern inline void AddStringData(CListBox& ListBox, const LPCWSTR str, const DWORD_PTR data);
[[nodiscard]] extern inline DWORD_PTR GetCurItemData(CComboBox& ComboBox);
[[nodiscard]] extern inline DWORD_PTR GetCurItemData(CListBox& ListBox);
extern void SelectByItemData(CComboBox& ComboBox, const DWORD_PTR data);
extern void SelectByItemData(CListBox& ListBox, const DWORD_PTR data);

void CopyDataToClipboard(const HWND hWnd, const UINT uFormat, const void* const data, const std::size_t size);
void CopyStringToClipboard(const HWND hWnd, const CStringW& str);
