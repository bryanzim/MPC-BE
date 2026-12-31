/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2024 see Authors.txt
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

#include "DSUtil/DSMPropertyBag.h"

// CPlayerSeekBar

class CMainFrame;

class CPlayerSeekBar : public CDialogBar
{
	DECLARE_DYNAMIC(CPlayerSeekBar)

	friend class CMainFrame;

private:
	enum tooltip_state { TOOLTIP_HIDDEN, TOOLTIP_TRIGGERED, TOOLTIP_VISIBLE };

	REFERENCE_TIME m_stop{ 0 };
	REFERENCE_TIME m_pos{ 0 };
	REFERENCE_TIME m_posreal{ 0 };
	REFERENCE_TIME m_pos_preview{ 0 };
	bool           m_bEnabled{ false };
	tooltip_state  m_tooltipState{ TOOLTIP_HIDDEN };
	REFERENCE_TIME m_tooltipPos{ 0 };
	REFERENCE_TIME m_tooltipLastPos{ -1 };
	UINT_PTR       m_tooltipTimer{ 1 };

	TOOLINFOW       m_ti            { sizeof(TOOLINFOW), TTF_IDISHWND | TTF_TRACK | TTF_ABSOLUTE };
	CToolTipCtrl    m_tooltip;
	CCritSec        m_CBLock;
	CComPtr<IDSMChapterBag> m_pChapterBag;
	CString         m_strChap;
	CRect           m_rLock;

	CMainFrame*     m_pMainFrame;

	CPoint          m_CurrentPoint;

	CFont           m_font;

	[[nodiscard]] REFERENCE_TIME CalculatePosition(const CPoint point);

	void MoveThumb(const CPoint point);
	void SetPosInternal(const REFERENCE_TIME pos);

	void MoveThumbPreview(const CPoint point);
	void SetPosInternalPreview(const REFERENCE_TIME pos);

	void UpdateTooltip(const CPoint point);

	[[nodiscard]] CRect GetChannelRect() const;
	[[nodiscard]] CRect GetThumbRect() const;
	[[nodiscard]] CRect GetInnerThumbRect() const;

	struct t_color {
		int R,G,B;
	};

	t_color m_crBackground;
	std::array<TRIVERTEX, 2U> tvBackground{};

	CPen m_penPlayed1, m_penPlayed2, m_penChapters;
	CPen m_penRepeatAB;

	std::array<TRIVERTEX, 2U> tvBufferingProgress{};

	std::array<TRIVERTEX, 2U> tvBackgroundEnabledLeft{};
	std::array<TRIVERTEX, 2U> tvBackgroundEnabledRight{};

	COLORREF m_crText;
	COLORREF m_crHighlightedText;
	COLORREF m_crTimeText;

	int m_scaleX1{ 1 };
	int m_scaleX4{ 4 };
	int m_scaleX8{ 8 };

	int m_scaleY2{ 2 };
	int m_scaleY5{ 5 };
	int m_scaleY7{ 7 };
	int m_scaleY14{ 14 };

	std::unique_ptr<CDC> m_pEnabledThumb;
	std::unique_ptr<CDC> m_pDisabledThumb;

public:
	explicit CPlayerSeekBar(CMainFrame* const pMainFrame);
	virtual ~CPlayerSeekBar() = default;

	void Enable(const bool bEnable);

	[[nodiscard]] constexpr REFERENCE_TIME GetRange() const noexcept { return m_stop; }
	void SetRange(const REFERENCE_TIME stop);
	void SetPos(const REFERENCE_TIME pos);

	[[nodiscard]] constexpr REFERENCE_TIME GetPos() const noexcept { return m_pos; }
	[[nodiscard]] constexpr REFERENCE_TIME GetPosReal() const noexcept { return m_posreal; }
	[[nodiscard]] constexpr BOOL HasDuration() const   noexcept { return m_stop > 0; }

	void HideToolTip();
	void UpdateToolTipPosition(const CPoint point);
	void UpdateToolTipText();

	void SetChapterBag(CComPtr<IDSMChapterBag>& pCB);
	void RemoveChapters();

	[[nodiscard]] virtual BOOL Create(CWnd* const pParentWnd);
	[[nodiscard]] virtual CSize CalcFixedLayout(const BOOL bStretch, const BOOL bHorz)override;

	[[nodiscard]] BOOL OnPlayStop(const UINT nID);

	void PreviewWindowShow();

	void ScaleFont();

	void SetColor();

protected:
	[[nodiscard]] virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);
	[[nodiscard]] virtual ULONG GetGestureStatus([[maybe_unused]] const CPoint point) { return 0; }

	afx_msg void OnPaint();
	afx_msg void OnSize(const UINT nType, const int cx, const int cy);
	afx_msg void OnLButtonDown(const UINT nFlags, CPoint point);
	afx_msg void OnLButtonUp(const UINT nFlags, const CPoint point);
	afx_msg void OnRButtonDown(const UINT nFlags, const CPoint point);
	afx_msg void OnMouseMove(const UINT nFlags, const CPoint point);
	afx_msg void OnMouseLeave();
	afx_msg BOOL OnEraseBkgnd([[maybe_unused]] CDC* const pDC) { return TRUE; }
	afx_msg BOOL OnSetCursor(CWnd* const pWnd, const UINT nHitTest, const UINT message);
	afx_msg void OnTimer(const UINT_PTR nIDEvent);
	afx_msg void OnMButtonDown(const UINT nFlags, const CPoint point);

	DECLARE_MESSAGE_MAP()
};
