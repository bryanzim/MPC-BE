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

#include <afxwin.h>
#include <afxcmn.h>
#include "DSUtil/DSMPropertyBag.h"
#include "PPageBase.h"


// CPPageFileInfoRes dialog

class CPPageFileInfoRes : public CPPageBase
{
	DECLARE_DYNAMIC(CPPageFileInfoRes)

private:
	HICON     m_hIcon{ nullptr };
	std::list<CDSMResource> m_resources;
	CDPI* m_pSheetDpi;

	CStatic   m_icon;
	CStringW  m_fn;
	CStringW  m_fullfn;
	CListCtrl m_list;
	CStatic   m_picPreview;

	[[nodiscard]] const CDSMResource* GetResource(const int idx) const;

public:
	CPPageFileInfoRes(const CStringW& fn, IFilterGraph* const pFG, CDPI* const pSheetDpi);
	virtual ~CPPageFileInfoRes();

	[[nodiscard]] UINT GetResourceCount() const;

	enum { IDD = IDD_FILEPROPRES };

protected:
	virtual void DoDataExchange(CDataExchange* const pDX);
	[[nodiscard]] virtual BOOL OnInitDialog();
	afx_msg void OnSize(const UINT nType, const int cx, const int cy);
	[[nodiscard]] virtual BOOL OnSetActive();
	[[nodiscard]] virtual LRESULT OnSetPageFocus(const WPARAM wParam, const LPARAM lParam);

	DECLARE_MESSAGE_MAP()
	CRect  m_rCrt;
public:
	afx_msg void OnItemchangedList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnSaveAs();
};
