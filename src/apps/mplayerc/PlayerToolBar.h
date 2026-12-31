/*
 * (C) 2003-2006 Gabest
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

#include "PlayerVolumeCtrl.h"
#include "SvgHelper.h"

// CPlayerToolBar

class CMainFrame;

class CPlayerToolBar : public CToolBar
{
	DECLARE_DYNAMIC(CPlayerToolBar)

private:
	CMainFrame*	m_pMainFrame;

	int			m_nUseDarkTheme;
	bool		m_bMute;

	CSvgImage	m_svgToolbar;

	HICON	 m_hGPUIcon{ nullptr };
	LONG	 m_nGPUIconWidth{ 0 };
	LONG	 m_nGPUIconHeight{ 0 };
	bool	 m_bGPUIconShow{ false };
	CRect		m_GPUIconRect;

	CImageList	m_imgListActive;
	CImageList	m_imgListDisabled;

	int		 m_nWidthIncrease{ 0 };

	struct t_color {
		int R, G, B;
	};

	t_color m_crBackground;
	std::array<TRIVERTEX, 2U> tvBackground{};
	CPen m_penFrHot;

public:
	LONG		m_nButtonHeight;
	CVolumeCtrl	m_volctrl;

	BOOL	 m_bAudioEnable{ static_cast<BOOL>(FALSE) };
	BOOL	 m_bSubtitleEnable{ static_cast<BOOL>(FALSE) };

	explicit CPlayerToolBar(CMainFrame* const pMainFrame);
	virtual ~CPlayerToolBar();

	[[nodiscard]] virtual BOOL Create(CWnd* const pParentWnd);

	void SwitchTheme();

	[[nodiscard]] int GetVolume();
	[[nodiscard]] constexpr int GetMinWidth() const noexcept { return m_nButtonHeight * 12 + 155 + m_nWidthIncrease; }
	void SetVolume(const int volume);
	__declspec(property(get=GetVolume, put=SetVolume)) int Volume;

	void ScaleToolbar();

	void SetColor();

private:
	[[nodiscard]] bool IsMuted() const;
	void SetMute(const bool fMute = true);
	[[nodiscard]] int getHitButtonIdx(const CPoint point);

protected:
	[[nodiscard]] virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	[[nodiscard]] virtual ULONG GetGestureStatus([[maybe_unused]] const CPoint point) { return 0; };

	afx_msg void OnCustomDraw(NMHDR * const pNMHDR, LRESULT * const pResult);
	afx_msg void OnSize(const UINT nType, const int cx, const int cy);
	afx_msg void OnInitialUpdate();
	afx_msg BOOL OnVolumeMute(const UINT nID);
	afx_msg void OnUpdateVolumeMute(CCmdUI* const pCmdUI);

	afx_msg BOOL OnPause(const UINT nID);
	afx_msg BOOL OnPlay(const UINT nID);
	afx_msg BOOL OnStop(const UINT nID);

	afx_msg BOOL OnVolumeUp(const UINT nID);
	afx_msg BOOL OnVolumeDown(const UINT nID);

	afx_msg void OnNcPaint();
	afx_msg void OnLButtonDown(const UINT nFlags, CPoint point);
	afx_msg void OnRButtonDown(const UINT nFlags, const CPoint point);
	afx_msg BOOL OnToolTipNotify(const UINT id, NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnMouseMove(const UINT nFlags, const CPoint point);

	afx_msg void OnUpdateAudio(CCmdUI* const pCmdUI);
	afx_msg void OnUpdateSubtitle(CCmdUI* const pCmdUI);

	[[nodiscard]] virtual INT_PTR OnToolHitTest(const CPoint point, TOOLINFO* const pTI) const override;

	DECLARE_MESSAGE_MAP()
};
