/*
 * (C) 2003-2006 Gabest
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

#include "controls/WinHotkeyCtrl.h"

#define LVN_DOLABELEDIT (LVN_FIRST+1)

class CInPlaceWinHotkey : public CWinHotkeyCtrl
{
private:
	int m_iItem;
	int m_iSubItem;
	CString m_sInitText;
	BOOL m_bESC; // To indicate whether ESC key was pressed

public:
	CInPlaceWinHotkey(const int iItem, const int iSubItem, const CString sInitText);
	virtual ~CInPlaceWinHotkey();

protected:
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnKillFocus(CWnd* const pNewWnd);
	afx_msg void OnNcDestroy();
	afx_msg void OnChar(const UINT nChar, const UINT nRepCnt, const UINT nFlags);
	afx_msg int OnCreate(const LPCREATESTRUCT lpCreateStruct);
};

class CInPlaceEdit : public CEdit
{
protected:
	int m_iItem;
	int m_iSubItem;
	CString m_sInitText;
	BOOL m_bESC; // To indicate whether ESC key was pressed

public:
	CInPlaceEdit(const int iItem, const int iSubItem, const CString sInitText);
	virtual ~CInPlaceEdit();

protected:
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnKillFocus(CWnd* const pNewWnd);
	afx_msg void OnNcDestroy();
	afx_msg void OnChar(const UINT nChar, const UINT nRepCnt, const UINT nFlags);
	afx_msg int OnCreate(const LPCREATESTRUCT lpCreateStruct);
};

class CInPlaceFloatEdit : public CInPlaceEdit
{
public:
	CInPlaceFloatEdit(const int iItem, const int iSubItem, const CString sInitText);
	virtual ~CInPlaceFloatEdit();

protected:
	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnChar(const UINT nChar, const UINT nRepCnt, const UINT nFlags);
};

class CInPlaceComboBox : public CComboBox
{
private:
	int m_iItem;
	int m_iSubItem;
	std::list<CString> m_lstItems;
	int m_nSel;
	BOOL m_bESC; // To indicate whether ESC key was pressed

public:
	CInPlaceComboBox(const int iItem, const int iSubItem, const std::list<CString>& plstItems, const int nSel);
	virtual ~CInPlaceComboBox();

protected:
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnKillFocus(CWnd* const pNewWnd);
	afx_msg void OnNcDestroy();
	afx_msg void OnChar(const UINT nChar, const UINT nRepCnt, const UINT nFlags);
	afx_msg int OnCreate(const LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnCloseup();
	afx_msg HBRUSH OnCtlColor(CDC* const pDC, CWnd* const pWnd, const UINT nCtlColor);
};

class CInPlaceListBox : public CListBox
{
private:
	int m_iItem;
	int m_iSubItem;
	std::list<CString> m_lstItems;
	int m_nSel;
	BOOL m_bESC; // To indicate whether ESC key was pressed

public:
	CInPlaceListBox(const int iItem, const int iSubItem, const std::list<CString>& plstItems, const int nSel);
	virtual ~CInPlaceListBox();

protected:
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnKillFocus(CWnd* const pNewWnd);
	afx_msg void OnNcDestroy();
	afx_msg void OnChar(const UINT nChar, const UINT nRepCnt, const UINT nFlags);
	afx_msg int OnCreate(const LPCREATESTRUCT lpCreateStruct);
};

// CPlayerListCtrl

class CPlayerListCtrl : public CListCtrl
{
	DECLARE_DYNAMIC(CPlayerListCtrl)

private:
	int m_nItemClicked{ -1 };
	int m_nSubItemClicked{ -1 };
	int m_tStartEditingDelay;
	UINT_PTR m_nTimerID{ 0 };

	[[nodiscard]] bool PrepareInPlaceControl(const int nRow, const int nCol, CRect& rect);

public:
	explicit CPlayerListCtrl(const int tStartEditingDelay = 500);
	virtual ~CPlayerListCtrl();

	[[nodiscard]] int HitTestEx(CPoint& point, int* const col) const;
	[[nodiscard]] CImageList* CreateDragImageEx(const LPPOINT lpPoint);

	[[nodiscard]] int GetBottomIndex() const;

	[[nodiscard]] CWinHotkeyCtrl* ShowInPlaceWinHotkey(const int nItem, const int nCol);
	[[nodiscard]] CEdit* ShowInPlaceEdit(const int nItem, const int nCol);
	[[nodiscard]] CEdit* ShowInPlaceFloatEdit(const int nItem, const int nCol);
	CComboBox* ShowInPlaceComboBox(const int nItem, const int nCol, const std::list<CString>& lstItems, const int nSel, const bool bShowDropDown=false);
	CListBox* ShowInPlaceListBox(const int nItem, const int nCol, const std::list<CString>& lstItems, const int nSel);

	bool m_fInPlaceDirty{ false };

	// "Locked" keeps the control enabled (so the dark theme keeps painting it, instead of
	// the ugly light native disabled rendering) while blocking all user interaction, so it
	// behaves like a disabled list. Used by the dark Fullscreen page.
	void SetLocked(const bool bLocked) noexcept { m_bLocked = bLocked; }
	[[nodiscard]] constexpr bool IsLocked() const noexcept { return m_bLocked; }

protected:
	bool m_bLocked{ false };

	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);
	virtual void PreSubclassWindow();
	[[nodiscard]] virtual INT_PTR OnToolHitTest(const CPoint point, TOOLINFO* const pTI) const;
	[[nodiscard]] virtual ULONG GetGestureStatus([[maybe_unused]] const CPoint point) { return 0; };

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnVScroll(const UINT nSBCode, const UINT nPos, CScrollBar* const pScrollBar);
	afx_msg void OnHScroll(const UINT nSBCode, const UINT nPos, CScrollBar* const pScrollBar);
	afx_msg void OnLButtonDown(const UINT nFlags, const CPoint point);
	afx_msg BOOL OnMouseWheel(const UINT nFlags, const short zDelta, const CPoint pt);
	afx_msg void OnTimer(const UINT_PTR nIDEvent);
	afx_msg void OnLButtonDblClk(const UINT nFlags, const CPoint point);
	afx_msg void OnLvnMarqueeBegin(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnLvnInsertitem(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnLvnDeleteitem(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnEnChangeEdit1();
	afx_msg void OnEnChangeWinHotkey1();
	afx_msg void OnCbnDropdownCombo1();
	afx_msg void OnCbnSelendokCombo1();
	afx_msg void OnLbnSelChangeList1();
	afx_msg BOOL OnHdnItemchanging(const UINT id, NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg BOOL OnToolTipNotify(const UINT id, NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg HBRUSH OnCtlColor(CDC* const pDC, CWnd* const pWnd, const UINT nCtlColor);

	[[nodiscard]] int InsertColumn(_In_ int nCol, const _In_z_ LPCWSTR lpszColumnHeading,
		const _In_ int nFormat = LVCFMT_LEFT, const _In_ int nWidth = -1, const _In_ int nSubItem = -1, const _In_ int nMinWidth = 20);
};
