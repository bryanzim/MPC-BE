/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2025 see Authors.txt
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

#include <HighDPI.h>
#include "PPageFileInfoClip.h"
#include "PPageFileInfoDetails.h"
#include "PPageFileInfoRes.h"
#include "PPageFileMediaInfo.h"
#include "controls/DarkTabCtrl.h"


class CMainFrame;

class CMPCPropertySheet: public CPropertySheet
{
	DECLARE_DYNAMIC(CMPCPropertySheet)

public:
	explicit CMPCPropertySheet(const LPCWSTR pszCaption, CWnd* const pParentWnd = nullptr, const UINT iSelectPage = 0U);

	template <class T>
	void AddPage(T* const pPage){
		CPropertySheet::AddPage(pPage);
		m_IdMap[GetPageIndex(pPage)] = T::IDD;
	}

	void RemovePage(CPropertyPage* const pPage){
		m_IdMap.erase(GetPageIndex(pPage));
		CPropertySheet::RemovePage(pPage);
	}
	void RemovePage(const int nPage) {
		m_IdMap.erase(nPage);
		CPropertySheet::RemovePage(nPage);
	}

	[[nodiscard]] DWORD GetResourceId(const int nPage) const {
		const auto it{ m_IdMap.find(nPage) };
		return (it != m_IdMap.end()) ? it->second : 0U;
	}

protected:
	std::map<int, DWORD> m_IdMap;
};

// CPPageFileInfoSheet

class CPPageFileInfoSheet : public CMPCPropertySheet, public CDPI
{
	DECLARE_DYNAMIC(CPPageFileInfoSheet)

private:
	CPPageFileInfoDetails m_details;
	CPPageFileInfoClip    m_clip;
	CPPageFileInfoRes     m_res;
	CPPageFileMediaInfo   m_mi;

	CButton m_Button_MI_SaveAs;
	CButton m_Button_MI_Clipboard;

	CDarkTabCtrl m_dark_tab; // owner-drawn dark tab attached in OnInitDialog when the dark theme is on

	BOOL    m_bNeedInit{ static_cast<BOOL>(TRUE) };
	CRect   m_rCrt;
	CRect   m_rWnd;
	int     m_nMinCX{ 0 };
	int     m_nMinCY{ 0 };

public:
	CPPageFileInfoSheet(const std::list<CStringW>& files, CMainFrame* const pMainFrame, CWnd* const pParentWnd, const bool bOnlyMI = false);
	virtual ~CPPageFileInfoSheet();

	afx_msg void OnSaveAs();
	afx_msg void OnCopyToClipboard();
	[[nodiscard]] INT_PTR DoModal();

protected:
	[[nodiscard]] virtual BOOL OnInitDialog();
	static int CALLBACK XmnPropSheetCallback(const HWND hWnd, const UINT message, const LPARAM lParam);
	afx_msg void OnSize(const UINT nType, const int cx, const int cy);
	afx_msg void OnGetMinMaxInfo(MINMAXINFO FAR* const lpMMI);
	afx_msg void OnDestroy();
	[[nodiscard]] LRESULT OnDpiChanged(const WPARAM wParam, const LPARAM lParam);

	DECLARE_MESSAGE_MAP()
};
