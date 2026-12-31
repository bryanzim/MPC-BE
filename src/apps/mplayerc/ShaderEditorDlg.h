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

#include <filters/renderer/VideoRenderers/PixelShaderCompiler.h>
#include "controls/LineNumberEdit.h"
#include "ShaderAutoCompleteDlg.h"
#include <ExtLib/compat/ResizableLib/ResizableDialog.h>

// CShaderEdit

class CShaderEdit : public CLineNumberEdit
{
	int m_nEndChar;
	UINT_PTR m_nIDEvent;

public:
	explicit CShaderEdit();
	~CShaderEdit();

	CShaderAutoCompleteDlg m_acdlg;

	DECLARE_MESSAGE_MAP()
	afx_msg void OnUpdate();
	afx_msg void OnKillFocus(CWnd* const pNewWnd);
	afx_msg void OnTimer(const UINT_PTR nIDEvent);
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);
};

// CShaderEditorDlg dialog

class CPixelShaderCompiler;

class CShaderEditorDlg : public CResizableDialog
{
private:
	bool m_fSplitterGrabbed{ false };
	CPixelShaderCompiler* m_pPSC{ nullptr };
	[[maybe_unused]] ShaderC* m_pShader{ nullptr };

	enum { IDD = IDD_SHADEREDITOR_DLG };

	bool m_bD3D11{ false };
	CComboBox m_cbDXNum;
	CComboBox m_cbLabels;
	CComboBox m_cbProfile;
	CShaderEdit m_edSrcdata;
	CEdit m_edOutput;
	CFont m_Font;

	[[nodiscard]] bool HitTestSplitter(const CPoint p);
	void NewShader();
	void DeleteShader();

public:
	explicit CShaderEditorDlg();
	virtual ~CShaderEditorDlg();

	[[nodiscard]] BOOL Create(CWnd* const pParent = nullptr);
	void UpdateShaderList();
	void RefreshDarkTheme();

protected:
	virtual void DoDataExchange(CDataExchange* const pDX);
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);
	virtual void OnOK() {}
	virtual void OnCancel() {}

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnCbnSelchangeCombo3();
	afx_msg void OnCbnSelchangeCombo1();
	afx_msg void OnBnClickedSave();
	afx_msg void OnBnClickedMenu();
	afx_msg void OnBnClickedApply();
	afx_msg void OnLButtonDown(const UINT nFlags, const CPoint point);
	afx_msg void OnLButtonUp(const UINT nFlags, const CPoint point);
	afx_msg void OnMouseMove(const UINT nFlags, const CPoint point);
	afx_msg BOOL OnSetCursor(CWnd* const pWnd, const UINT nHitTest, const UINT message);
};
