/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2020 see Authors.txt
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
#include "PPageBase.h"
#include "afxcmn.h"
#include "controls/FloatEdit.h"
#include "controls/DarkCheckListBox.h"
#include "controls/DarkTabCtrl.h"

enum {
	SOURCE,
	VIDEO,
	AUDIO
};

struct filter_t {
	LPCWSTR label;
	int type;
	int flag;
	UINT nHintID;
};

class CPPageInternalFiltersListBox : public CDarkCheckListBox
{
	DECLARE_DYNAMIC(CPPageInternalFiltersListBox)

public:
	explicit CPPageInternalFiltersListBox(const int n);

protected:
	virtual void PreSubclassWindow();
	[[nodiscard]] virtual INT_PTR OnToolHitTest(const CPoint point, TOOLINFO* const pTI) const;

	DECLARE_MESSAGE_MAP()
	afx_msg BOOL OnToolTipNotify(const UINT id, NMHDR* const pNMHDR, LRESULT* const pResult);

	CFont m_bold;
	int m_n;
	std::array<unsigned int, FILTER_TYPE_NB> m_nbFiltersPerType{};
	std::array<unsigned int, FILTER_TYPE_NB> m_nbChecked{};

public:
	[[nodiscard]] virtual int AddFilter(filter_t* const filter, const bool checked);
	virtual void UpdateCheckState();
	afx_msg void OnRButtonDown(const UINT nFlags, const CPoint point);
};

// CPPageInternalFilters dialog

class CPPageInternalFilters : public CPPageBase
{
	DECLARE_DYNAMIC(CPPageInternalFilters)

public:
	explicit CPPageInternalFilters();
	virtual ~CPPageInternalFilters();

	enum { IDD = IDD_PPAGEINTERNALFILTERS };
	CPPageInternalFiltersListBox m_listSrc;
	CPPageInternalFiltersListBox m_listVideo;
	CPPageInternalFiltersListBox m_listAudio;

	CButton m_btnAviCfg;
	CButton m_btnMpegCfg;
	CButton m_btnMatroskaCfg;
	CButton m_btnCDDACfg;
	CButton m_btnVTSCfg;
	CButton m_btnVideoCfg;
	CButton m_btnMPEG2Cfg;
	CButton m_btnAudioCfg;

	CIntEdit m_edtBufferDuration;
	CSpinButtonCtrl m_spnBufferDuration;

	CDarkTabCtrl m_Tab;

	void ShowPPage(CUnknown* (WINAPI * const CreateInstance)(LPUNKNOWN lpunk, HRESULT* phr));

protected:
	virtual void DoDataExchange(CDataExchange* const pDX);
	[[nodiscard]] virtual BOOL OnInitDialog();
	[[nodiscard]] virtual BOOL OnApply();

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnSelChange();
	afx_msg void OnCheckBoxChange();
	afx_msg void OnTcnSelchangeTab1(NMHDR * const pNMHDR, LRESULT * const pResult);
	afx_msg void OnAviSplitterConfig();
	afx_msg void OnMpegSplitterConfig();
	afx_msg void OnMatroskaSplitterConfig();
	afx_msg void OnCDDAReaderConfig();
	afx_msg void OnVTSReaderConfig();
	afx_msg void OnVideoDecConfig();
	afx_msg void OnMPEG2DecConfig();
	afx_msg void OnAudioDecConfig();
};
