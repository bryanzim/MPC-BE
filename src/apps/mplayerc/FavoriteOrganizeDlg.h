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

#include <afxcmn.h>
#include <afxwin.h>
#include <ExtLib/compat/ResizableLib/ResizableDialog.h>
#include "controls/DarkTabCtrl.h"

// CFavoriteOrganizeDlg dialog

class CFavoriteOrganizeDlg : public CResizableDialog
{
	//DECLARE_DYNAMIC(CFavoriteOrganizeDlg)

	std::list<SessionInfo> m_FavFiles;
	std::list<SessionInfo> m_FavDVDs;

public:
	explicit CFavoriteOrganizeDlg(CWnd* const pParent = nullptr);
	virtual ~CFavoriteOrganizeDlg();

	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);

	enum { IDD = IDD_FAVORGANIZE };

	CDarkTabCtrl m_tab; // owner-drawn dark tab (falls back to native when the dark theme is off)
	CListCtrl m_list;

protected:
	virtual void DoDataExchange(CDataExchange* const pDX);
	[[nodiscard]] virtual BOOL OnInitDialog();

	void SetupList();
	void SaveList();
	void UpdateColumnsSizes();
	void MoveItem(const int nItem, const int offset);
	void PlayFavorite(const int nItem);

	DECLARE_MESSAGE_MAP()
public:
	afx_msg void OnTcnSelChangeTab1(NMHDR * const pNMHDR, LRESULT * const pResult);
	afx_msg void OnDrawItem(const int nIDCtl, const LPDRAWITEMSTRUCT lpDrawItemStruct);
	afx_msg void OnEditBnClicked();
	afx_msg void OnUpdateEditBn(CCmdUI* const pCmdUI);
	afx_msg void OnDeleteBnClicked();
	afx_msg void OnUpdateDeleteBn(CCmdUI* const pCmdUI);
	afx_msg void OnUpBnClicked();
	afx_msg void OnUpdateUpBn(CCmdUI* const pCmdUI);
	afx_msg void OnDownBnClicked();
	afx_msg void OnUpdateDownBn(CCmdUI* const pCmdUI);
	afx_msg void OnTcnSelChangingTab1(NMHDR * const pNMHDR, LRESULT * const pResult);
	afx_msg void OnBnClickedOk();
	afx_msg void OnLvnEndLabelEditList2(NMHDR * const pNMHDR, LRESULT * const pResult);
	afx_msg void OnPlayFavorite(NMHDR * const pNMHDR, LRESULT * const pResult);
	afx_msg void OnKeyPressed(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnSize(const UINT nType, const int cx, const int cy);
	afx_msg void OnLvnGetInfoTipList(NMHDR* const pNMHDR, LRESULT* const pResult);
};
