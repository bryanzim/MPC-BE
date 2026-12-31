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

#include "PPageBase.h"
#include "Subtitles/STS.h"

// CPPageSubStyle dialog

class CPPageSubStyle : public CPPageBase
{
	DECLARE_DYNAMIC(CPPageSubStyle)

private:
	CString m_title;
	STSStyle* m_stss;
	STSStyle m_stss_init;
	BOOL m_bUseDefaultStyle{ static_cast<BOOL>(TRUE) };

	void AskColor(const int i);

public:
	explicit CPPageSubStyle();
	virtual ~CPPageSubStyle();

	void InitSubStyle(const CString title, STSStyle* const stss);
	void GetSubStyle([[maybe_unused]] STSStyle* const stss) const {
	}

	enum { IDD = IDD_PPAGESUBSTYLE };
	CButton m_font;
	CFloatEdit m_spacing;
	CIntEdit m_angle;
	CSpinButtonCtrl m_anglespin;
	CIntEdit m_scalex;
	CSpinButtonCtrl m_scalexspin;
	CIntEdit m_scaley;
	CSpinButtonCtrl m_scaleyspin;
	int m_borderstyle{ 0 };
	CFloatEdit m_borderwidth;
	CFloatEdit m_shadowdepth;
	int m_screenalignment{ 0 };
	CIntEdit m_marginleft;
	CIntEdit m_marginright;
	CIntEdit m_margintop;
	CIntEdit m_marginbottom;
	CSpinButtonCtrl m_marginleftspin;
	CSpinButtonCtrl m_marginrightspin;
	CSpinButtonCtrl m_margintopspin;
	CSpinButtonCtrl m_marginbottomspin;
	std::array<int, 4U> m_alpha{};
	std::array<CSliderCtrl, 4U> m_alphasliders;
	BOOL m_linkalphasliders{ static_cast<BOOL>(FALSE) };
	BOOL m_relativeTo{ static_cast<BOOL>(FALSE) };

protected:
	virtual void DoDataExchange(CDataExchange* const pDX);
	[[nodiscard]] virtual BOOL OnInitDialog();
	[[nodiscard]] virtual BOOL OnApply();

	DECLARE_MESSAGE_MAP()
	afx_msg void OnBnClickedButton1();
	afx_msg void OnBnClickedButton2();
	afx_msg void OnStnClickedColorpri();
	afx_msg void OnStnClickedColorsec();
	afx_msg void OnStnClickedColoroutl();
	afx_msg void OnStnClickedColorshad();
	afx_msg void OnBnClickedCheck1();
	afx_msg void OnCustomDrawBtns(NMHDR * const pNMHDR, LRESULT * const pResult);
	afx_msg void OnHScroll(const UINT nSBCode, const UINT nPos, CScrollBar* const pScrollBar);

	void Init();

public:
	virtual void OnCancel();
};
