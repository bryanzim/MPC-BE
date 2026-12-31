/*
 * (C) 2008-2026 see Authors.txt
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

#include "../mplayerc/MpcApi.h"
#include "HScrollListBox.h"

// CRegisterCopyDataDlg dialog

class CRegisterCopyDataDlg : public CDialog
{
	// Construction
public:
	HWND m_RemoteWindow{ nullptr };
	explicit CRegisterCopyDataDlg(CWnd* const pParent = nullptr);

	// Dialog Data
	//{{AFX_DATA(CRegisterCopyDataDlg)
	enum { IDD = IDD_REGISTERCOPYDATA_DIALOG };
	// NOTE: the ClassWizard will add data members here
	//}}AFX_DATA

	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CRegisterCopyDataDlg)
protected:
	virtual void DoDataExchange(CDataExchange* const pDX);
	//}}AFX_VIRTUAL

	// Implementation
protected:
	HICON m_hIcon{ nullptr };
	HWND m_hWndMPC{ nullptr };

	// Generated message map functions
	//{{AFX_MSG(CRegisterCopyDataDlg)
	[[nodiscard]] virtual BOOL OnInitDialog();
	afx_msg void OnSysCommand(const UINT nID, const LPARAM lParam);
	afx_msg void OnPaint();
	[[nodiscard]] afx_msg HCURSOR OnQueryDragIcon();
	afx_msg void OnButtonFindwindow();
	[[nodiscard]] afx_msg BOOL OnCopyData([[maybe_unused]] CWnd* const pWnd, COPYDATASTRUCT* const pCopyDataStruct);
	//}}AFX_MSG
	DECLARE_MESSAGE_MAP()
public:
	CString m_strMPCPath;
	CHScrollListBox m_listBox;
	CString m_txtCommand;
	CComboBox m_cbCommand;
	CString m_txtHWnd;
	afx_msg void OnBnClickedButtonSendcommand();
	void SendData(const MPCAPI_COMMAND nCmd, const LPCWSTR strCommand);
};
