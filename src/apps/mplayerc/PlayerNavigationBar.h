/*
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

#include <array>

#include <afxwin.h>
#include <afxcmn.h>
#include "filters/transform/BufferFilter/BufferFilter.h"
#include "controls/FloatEdit.h"
#include "DVBChannel.h"
#include <ExtLib/compat/ResizableLib/ResizableDialog.h>
#include "PlayerBar.h"
#include "controls/DarkTheme.h"

#define MAX_CHANNELS_ALLOWED 200

// CPlayerNavigationDialog dialog

class CPlayerNavigationDialog : public CResizableDialog
{

public:
	explicit CPlayerNavigationDialog();
	virtual ~CPlayerNavigationDialog();

	[[nodiscard]] BOOL Create(CWnd* const pParent = nullptr);
	void UpdateElementList();
	void UpdatePos(const int nID);
	void SetupAudioSwitcherSubMenu(CDVBChannel* const Channel = nullptr);
	std::array<int, MAX_CHANNELS_ALLOWED> p_nItems{};
	std::array<DVBStreamInfo, DVB_MAX_AUDIO> m_audios;
	bool m_bTVStations;

	// Dialog Data
	enum { IDD = IDD_NAVIGATION_DLG };

	CListBox m_ChannelList;
	CComboBox m_ComboAudio;
	CButton m_ButtonInfo;
	CButton m_ButtonScan;
	CButton m_ButtonFilterStations;
	CWnd* m_pParent;
	//CMenu m_subtitles, m_audios;

protected:
	virtual void DoDataExchange(CDataExchange* const pDX);
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);
	[[nodiscard]] virtual BOOL OnInitDialog();

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnDestroy();
	afx_msg void OnChangeChannel();
	afx_msg void OnTunerScan();
	afx_msg void OnSelChangeComboAudio();
	afx_msg void OnButtonInfo();
	afx_msg void OnTvRadioStations();
};

// CPlayerNavigationBar

class CPlayerNavigationBar : public CPlayerBar
{
	DECLARE_DYNAMIC(CPlayerNavigationBar)

public:
	CWnd* m_pParent;
	explicit CPlayerNavigationBar();
	virtual ~CPlayerNavigationBar();
	[[nodiscard]] BOOL Create(CWnd* const pParentWnd, const UINT defDockBarID);
	virtual void ReloadTranslatableResources();
	void RefreshDarkTheme()override   { __super::RefreshDarkTheme(); DarkTheme::RefreshDialog(m_navdlg.GetSafeHwnd()); }

	void ShowControls(CWnd* const pMainfrm, const bool bShow);

public:
	CPlayerNavigationDialog m_navdlg;

protected:
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnSize(const UINT nType, const int cx, const int cy);
	afx_msg void OnNcLButtonUp(const UINT nHitTest, const CPoint point);
};
