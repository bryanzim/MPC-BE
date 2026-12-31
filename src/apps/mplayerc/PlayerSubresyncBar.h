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

#include <cstddef>


#include <afxcview.h>
#include "PlayerBar.h"
#include "PlayerListCtrl.h"
#include "Subtitles/RTS.h"
#include "Subtitles/VobSubFile.h"

class CMainFrame;

// CPlayerSubresyncBar

class CPlayerSubresyncBar : public CPlayerBar
{
	DECLARE_DYNAMIC(CPlayerSubresyncBar)

private:
	CMainFrame* m_pMainFrame;

	CPlayerListCtrl m_list;
	CFont m_font;

	CCritSec* m_pSubLock{ nullptr };
	CComPtr<ISubStream> m_pSubStream;
	double m_fps{ 0.0 };

	int m_lastSegment{ -1 };
	REFERENCE_TIME m_rt{ 0 };

	enum {
		// TEXTSUB
		COL_START = 0,
		COL_END,
		COL_PREVSTART,
		COL_PREVEND,
		COL_TEXT,
		COL_STYLE,
		COL_FONT,
		COL_CHARSET,
		COL_LAYER,
		COL_ACTOR,
		COL_EFFECT,
		// VOBSUB same as TEXTSUB
		COL_VOBID = COL_TEXT,
		COL_CELLID,
		COL_FORCED
	};

	enum {
		NONE = 0,
		VOBSUB,
		TEXTSUB
	};
	int m_mode{ 0 };

	bool m_fUnlink{ false };

	struct SubTime {
		int orgstart, newstart, orgend, newend;
	};
	std::vector<SubTime> m_subtimes;

	//  CRenderedTextSubtitle m_sts;
	CSimpleTextSubtitle m_sts;

	[[nodiscard]] int GetStartTime(const int iItem), GetEndTime(const int iItem);
	void FormatTime(const int iItem, WCHAR* const buff, const std::size_t buffLen, const int time /* 0:start, 1:newstart, 2:preview */, const bool fEnd) const;

	void UpdatePreview(), UpdateStrings();

	enum {
		TSMOD = 1,
		TEMOD = 2,
		TSADJ = 4,
		TEADJ = 8,
		TSEP  = 0x80000000
	};

	void SetSTS0(int& start, const int end, const int ti0);
	void SetSTS1(int& start, const int end, const int ti0, const double m, const int i0);

	void GetCheck(const int iItem, bool& fStartMod, bool& fEndMod, bool& fStartAdj, bool& fEndAdj) const;
	void SetCheck(const int iItem, const bool fStart, const bool fEnd);

	[[nodiscard]] bool ModStart(const int iItem, const int t, const bool fReset = false);
	[[nodiscard]] bool ModEnd(const int iItem, const int t, const bool fReset = false);

public:
	explicit CPlayerSubresyncBar(CMainFrame* const pMainFrame);
	virtual ~CPlayerSubresyncBar();

	[[nodiscard]] BOOL Create(CWnd* const pParentWnd, const UINT defDockBarID, CCritSec* const pSubLock);

	virtual void ReloadTranslatableResources();

	void SetTime(const REFERENCE_TIME rt);
	void SetFPS(const double fps);

	void SetSubtitle(ISubStream* const pSubStream, const double fps);
	void ReloadSubtitle();
	void ResetSubtitle();
	void SaveSubtitle();

	[[nodiscard]] int FindNearestSub(REFERENCE_TIME& rtPos, const bool bForward) const;
	[[nodiscard]] bool ShiftSubtitle(const int nItem, const long lValue, REFERENCE_TIME& rtPos);
	[[nodiscard]] bool SaveToDisk();

	// Re-applies or strips the dark theme on the list to match the current "Use dark theme" state.
	// The list is themed once in Create; without this it stays dark (dark header/border/background,
	// light rows) after the theme is toggled off. Called from the Interface page's toggle handler.
	void RefreshListDarkTheme();
	void RefreshDarkTheme()override   { __super::RefreshDarkTheme(); RefreshListDarkTheme(); }


protected:
	[[nodiscard]] virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);

	[[nodiscard]] bool IsShortCut(const MSG* const pMsg);

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnSize(const UINT nType, const int cx, const int cy);
	afx_msg void OnBeginlabeleditList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnDolabeleditList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnEndlabeleditList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnRclickList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnNMDblclkList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnLvnKeydownList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnCustomdrawList(NMHDR* const pNMHDR, LRESULT* const pResult);
};
