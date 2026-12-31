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

#include "ComPropertyPage.h"
#include "controls/DarkTabCtrl.h"


interface IComPropertyPageDirty {
	virtual void OnSetDirty(const bool fDirty) PURE;
};

// CComPropertySheet

class CComPropertySheet : public CPropertySheet, public IComPropertyPageDirty
{
	DECLARE_DYNAMIC(CComPropertySheet)

	CComPtr<IPropertyPageSite> m_pSite;
	std::list<CComPtr<ISpecifyPropertyPages>> m_spp;
	std::list<CComPropertyPage> m_pages;
	CSize m_size;
	CDarkTabCtrl m_dark_tab; // owner-drawn dark tab, attached in OnInitDialog when the dark theme is on

public:
	explicit CComPropertySheet(const UINT nIDCaption, CWnd* const pParentWnd = nullptr, const UINT iSelectPage = 0U);
	explicit CComPropertySheet(const LPCWSTR pszCaption, CWnd* const pParentWnd = nullptr, const UINT iSelectPage = 0U);
	virtual ~CComPropertySheet();

	[[nodiscard]] int AddPages(ISpecifyPropertyPages* const pSPP);
	[[nodiscard]] bool AddPage(IPropertyPage* const pPage, IUnknown* const pUnk);

	void OnActivated(CPropertyPage* const pPage);

	void OnSetDirty(const bool fDirty) {
		if (CPropertyPage* p{ GetActivePage() }) {
			p->SetModified(fDirty);
		}
	}

	[[nodiscard]] virtual BOOL OnInitDialog();

protected:
	DECLARE_MESSAGE_MAP()
};
