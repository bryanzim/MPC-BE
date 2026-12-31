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

#include "PPageBase.h"
#include "controls/FloatEdit.h"
#include "PlayerListCtrl.h"

// CPPageFullscreen dialog

class CPPageFullscreen : public CPPageBase
{
	DECLARE_DYNAMIC(CPPageFullscreen)

private:
	std::vector<dispmode> m_dms;
	std::list<CString> m_displayModesString;

	struct monitor_t {
		CString name;
		CString id;
	};
	std::vector<monitor_t> m_monitors;

	BOOL m_bLaunchFullScreen{ static_cast<BOOL>(FALSE) };

	BOOL m_bEnableAutoMode{ static_cast<BOOL>(FALSE) };
	BOOL m_bBeforePlayback{ static_cast<BOOL>(FALSE) }; // change display mode before starting playback
	BOOL m_bSetDefault{ static_cast<BOOL>(FALSE) };

	CAppSettings::t_fullScreenModes m_fullScreenModes{};
	CString m_strFullScreenMonitor;
	CString m_strFullScreenMonitorID;

	CPlayerListCtrl m_list;
	int m_listLocked{ -1 }; // -1 = unset, 0/1 = current locked state
	enum {
		COL_Z,
		COL_VFR_F,
		COL_VFR_T,
		COL_SRR
	};

	int m_iMonitorType{ 0 };
	CComboBox m_iMonitorTypeCtrl;

	BOOL m_bShowBarsWhenFullScreen{ static_cast<BOOL>(FALSE) };
	BOOL m_bExitFullScreenAtTheEnd{ static_cast<BOOL>(FALSE) };
	BOOL m_bExitFullScreenAtFocusLost{ static_cast<BOOL>(FALSE) };
	CIntEdit m_edtTimeOut;
	CSpinButtonCtrl m_nTimeOutCtrl;
	CIntEdit m_edDMChangeDelay;
	CSpinButtonCtrl m_spnDMChangeDelay;

	BOOL m_bRestoreResAfterExit{ static_cast<BOOL>(TRUE) };

	void ReindexList();
	void GetCurDispModeString(CString& strMode) const;
	void ModesUpdate();
	void UpdateListLockState();
public:
	explicit CPPageFullscreen();
	~CPPageFullscreen() = default;

	enum { IDD = IDD_PPAGEFULLSCREEN };

protected:
	virtual void DoDataExchange(CDataExchange* const pDX);
	[[nodiscard]] virtual BOOL OnInitDialog();
	[[nodiscard]] virtual BOOL OnApply();

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnUpdateFullscreenRes(CCmdUI* const pCmdUI);
	afx_msg void OnUpdateFullscreenList(CCmdUI* const pCmdUI);
	afx_msg void OnBeginlabeleditList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnDolabeleditList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnEndlabeleditList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnCustomdrawList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnCheckChangeList();

	afx_msg void OnUpdateShowBarsWhenFullScreen(CCmdUI* const pCmdUI);
	afx_msg void OnUpdateShowBarsWhenFullScreenTimeOut(CCmdUI* const pCmdUI);
	afx_msg void OnUpdateStatic1(CCmdUI* const pCmdUI);
	afx_msg void OnUpdateStatic2(CCmdUI* const pCmdUI);

	afx_msg void OnUpdateFullScrCombo();
	afx_msg void OnUpdateTimeout(CCmdUI* const pCmdUI);
	afx_msg void OnRemove();
	afx_msg void OnUpdateRemove(CCmdUI* const pCmdUI);
	afx_msg void OnAdd();
	afx_msg void OnMoveUp();
	afx_msg void OnMoveDown();
	afx_msg void OnUpdateUp(CCmdUI* const pCmdUI);
	afx_msg void OnUpdateDown(CCmdUI* const pCmdUI);
};
