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

#include <array>
#include <cstddef>


#include "PPageBase.h"
#include "PlayerListCtrl.h"
#include "controls/StaticLink.h"
#include "controls/WinHotkeyCtrl.h"
#include "vkCodes.h"

// CPPageAccelTbl dialog

class CPPageAccelTbl : public CPPageBase
{
	DECLARE_DYNAMIC(CPPageAccelTbl)

private:
	enum {
		COL_CMD,
		COL_KEY,
		COL_ID,
		COL_APPCMD,
		COL_RMCMD,
		COL_RMREPCNT,
		COL_COUNT
	};

	std::array<int, COL_COUNT> m_headerColWidths{};

	std::vector<wmcmd> m_wmcmds;

	void UpdateKeyDupFlags();
	void UpdateAppcmdDupFlags();
	void UpdateRmcmdDupFlags();
	void UpdateAllDupFlags();

	int m_counter{ 0 };

	struct ITEMDATA
	{
		std::size_t index{ 0U };
		DWORD flag{ 0U };
	};
	std::vector<std::unique_ptr<ITEMDATA>> m_pItemsData;

public:
	explicit CPPageAccelTbl();
	virtual ~CPPageAccelTbl() = default;

	[[nodiscard]] static CString MakeAccelModLabel(const BYTE fVirt);
	[[nodiscard]] static CString MakeAccelShortcutLabel(const UINT id);
	[[nodiscard]] static CString MakeAccelShortcutLabel(const ACCEL& a);
	[[nodiscard]] static CString MakeAppCommandLabel(const UINT id);

	enum {APPCOMMAND_LAST=APPCOMMAND_DWM_FLIP3D};

	enum { IDD = IDD_PPAGEACCELTBL };
	CPlayerListCtrl m_list;
	BOOL m_bWinLirc{ static_cast<BOOL>(FALSE) };
	CString m_WinLircAddr;
	CEdit m_WinLircEdit;
	CStaticLink m_WinLircLink;
	BOOL m_bGlobalMedia{ static_cast<BOOL>(FALSE) };

	UINT_PTR m_nStatusTimerID{ 0 };
	UINT_PTR m_nFilterTimerID{ 0 };

	CEdit m_FilterEdit;

protected:
	virtual void DoDataExchange(CDataExchange* const pDX);
	[[nodiscard]] virtual BOOL OnInitDialog();
	[[nodiscard]] virtual BOOL OnApply();
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);
	[[nodiscard]] virtual BOOL OnSetActive();
	[[nodiscard]] virtual BOOL OnKillActive();

	void SetupList();
	void SetupColWidths(const bool bUserValue);
	void FilterList();

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnBeginlabeleditList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnDolabeleditList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnEndlabeleditList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnBnClickedSelectAll();
	afx_msg void OnBnClickedResetSelected();
	afx_msg HBRUSH OnCtlColor(CDC* const pDC, CWnd* const pWnd, const UINT nCtlColor);
	afx_msg void OnCustomdrawList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnTimer(const UINT_PTR nIDEvent);

	afx_msg void OnChangeFilterEdit();

	virtual void OnCancel();
};
