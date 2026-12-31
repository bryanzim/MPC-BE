/*
 * (C) 2014-2021 see Authors.txt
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

#include "stdafx.h"
#include "PlayerBar.h"
#include "Misc.h" // ThemeRGB
#include "controls/DarkTheme.h"

IMPLEMENT_DYNAMIC(CPlayerBar, CSizingControlBarG)

[[nodiscard]] COLORREF CPlayerBar::ColorThemeRGB(const int iR, const int iG, const int iB) const   {
	return ThemeRGB(iR, iG, iB);
}

CPlayerBar::CPlayerBar(void)
	: m_defDockBarID{0}
{
}

CPlayerBar::~CPlayerBar(void)
{
}

BEGIN_MESSAGE_MAP(CPlayerBar, CSizingControlBarG)
	ON_WM_WINDOWPOSCHANGED()
END_MESSAGE_MAP()

[[nodiscard]] BOOL CPlayerBar::Create(const LPCWSTR lpszWindowName, CWnd* const pParentWnd, const UINT nID, const UINT defDockBarID, const CString& strSettingName){
	m_defDockBarID = defDockBarID;
	m_strSettingName = strSettingName;

	return __super::Create(lpszWindowName, pParentWnd, nID);
}

void CPlayerBar::LoadState(CFrameWnd * const pParent) {
	CProfile& profile{ AfxGetProfile() };

	CRect r;
	pParent->GetWindowRect(r);
	CRect rDesktop;
	GetDesktopWindow()->GetWindowRect(&rDesktop);

	const CString section{ L"ToolBars\\" + m_strSettingName };

	__super::LoadState(section);

	UINT dockBarID{ static_cast<UINT>(m_defDockBarID) };
	profile.ReadInt(section, L"DockState", *reinterpret_cast<int*>(const_cast<void*>(static_cast<const void*>(&dockBarID))));

	if (dockBarID == AFX_IDW_DOCKBAR_FLOAT) {
		CPoint p{r.right, r.top};
		profile.ReadInt(section, L"DockPosX", *reinterpret_cast<int*>(const_cast<void*>(static_cast<const void*>(&p.x))));
		profile.ReadInt(section, L"DockPosY", *reinterpret_cast<int*>(const_cast<void*>(static_cast<const void*>(&p.y))));

		if (p.x < rDesktop.left) {
			p.x = rDesktop.left;
		}

		if (p.y < rDesktop.top) {
			p.y = rDesktop.top;
		}

		if (p.x >= rDesktop.right) {
			p.x = rDesktop.left;
		}

		if (p.y >= rDesktop.bottom) {
			p.y = rDesktop.top;
		}

		pParent->FloatControlBar(this, p);
	} else {
		pParent->DockControlBar(this, dockBarID);
	}
}

void CPlayerBar::SaveState() {
	CProfile& profile{ AfxGetProfile() };

	const CString section{ L"ToolBars\\" + m_strSettingName };

	__super::SaveState(section);

	const UINT dockBarID{ static_cast<UINT>(GetParent()->GetDlgCtrlID()) };

	if (dockBarID == AFX_IDW_DOCKBAR_FLOAT) {
		CRect r;
		GetParent()->GetParent()->GetWindowRect(r);
		profile.WriteInt(section, L"DockPosX", r.left);
		profile.WriteInt(section, L"DockPosY", r.top);
	}

	profile.WriteInt(section, L"DockState", dockBarID);
}

void CPlayerBar::OnWindowPosChanged(WINDOWPOS* const lpwndpos){
	__super::OnWindowPosChanged(lpwndpos);

	if (lpwndpos->flags & SWP_HIDEWINDOW) {
		GetParentFrame()->SetFocus();
	}

	ThemeMiniFrame(false);
}

void CPlayerBar::ThemeMiniFrame(const bool bForce) {
	// When floated, the bar lives in an MFC mini-frame that is an independent top-level window whose
	// caption Windows paints light. Give it the dark title bar (immersive dark mode + themed caption
	// colour) whenever the dialogs are dark, like the Options sheet and the auxiliary dialogs get -
	// they all follow the option, not "Enable dark title", which is the main window's own switch.
	// Do it once per mini-frame, not on every position change: dragging a floating bar fires this
	// continuously, and re-running EnableForWindow each time floods the DWM (RefreshImmersiveColor
	// PolicyState + DwmSetWindowAttribute) and leaves the window smearing across the screen.
	// bForce = the option was just toggled: re-apply or undo on the frame we already handled.
	// IsFloating() alone is not enough: it only says the bar is not docked on one of the four sides,
	// which is also true for a bar that has just been created and not laid out yet - and at that point
	// GetParentFrame() is still the MAIN window, so this used to give the player's own title bar the
	// dark caption at startup, ignoring "Enable dark title". Require a real floating mini-frame, the
	// way sizecbar itself does it (see CSizingControlBar::OnSetText).
	if (!IsFloating()) {
		m_hThemedMiniFrame = nullptr; // redocked / hidden - handle it again next time it floats
		return;
	}
	CFrameWnd* const pMiniFrame{ GetParentFrame() };
	if (!pMiniFrame || (!pMiniFrame->IsKindOf(RUNTIME_CLASS(CMiniDockFrameWnd)))) {
		m_hThemedMiniFrame = nullptr;
		return;
	}
	const HWND hMiniFrame{ pMiniFrame->GetSafeHwnd() };
	if ((hMiniFrame == m_hThemedMiniFrame) && !bForce) {
		return;
	}
	if (DarkTheme::IsActive()) {
		DarkTheme::EnableForWindow(hMiniFrame);
	} else if (bForce) {
		DarkTheme::DisableForWindow(hMiniFrame);
	}
	m_hThemedMiniFrame = hMiniFrame;
}

void CPlayerBar::RefreshDarkTheme() {
	ThemeMiniFrame(true);
}

[[nodiscard]] CSize CPlayerBar::CalcFixedLayout(const BOOL bStretch, const BOOL bHorz) {
	CSize ret{ __super::CalcFixedLayout(bStretch, bHorz) };
	if ((bStretch == TRUE) && (bHorz == TRUE) && IsVertDocked()) {
		ret.cy += m_cyGripper + 5;
	}
	return ret;
}
