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

#include <afxwin.h>
#include "PPageBase.h"
#include "PlayerListCtrl.h"

#define ShellExt   GetProgramDir() + L"MPCBEShellExt.dll"
#define ShellExt64 GetProgramDir() + L"MPCBEShellExt64.dll"

inline constexpr auto shellExtKeyName { L"Software\\MPC-BE.ShellExt" };

// CPPageFormats dialog

class CPPageFormats : public CPPageBase
{
	DECLARE_DYNAMIC(CPPageFormats)

private:
	CImageList m_onoff;
	bool m_onoffDark{ false }; // the dark-theme state the m_onoff checkbox glyphs were built for
	bool m_bInsufficientPrivileges;
	bool m_bFileExtChanged;

	void BuildCheckImageList(); // (re)builds the checkbox glyph image list for the current theme

	[[nodiscard]] int GetChecked(const int iItem) const;
	void SetChecked(const int iItem, const int fChecked);

	enum autoplay_t {
		AP_VIDEO = 0,
		AP_MUSIC,
		AP_AUDIOCD,
		AP_DVDMOVIE,
		AP_BDMOVIE
	};

	void AddAutoPlayToRegistry(const autoplay_t ap, const bool fRegister);
	[[nodiscard]] bool IsAutoPlayRegistered(const autoplay_t ap) const;

	void SetListItemState(const int nItem);
	[[nodiscard]] static BOOL SetFileAssociation(const CString strExt, const CString extfile, const bool bRegister);
	[[nodiscard]] static CString GetOpenCommand();
	[[nodiscard]] static CString GetEnqueueCommand();

	static CComPtr<IApplicationAssociationRegistration> m_pAAR;

	std::list<CString> m_lUnRegisterExts;

public:
	explicit CPPageFormats();
	~CPPageFormats() = default;

	enum {COL_CATEGORY};

	[[nodiscard]] static bool RegisterApp();
	[[nodiscard]] static bool IsRegistered(const CString ext, const bool bCheckProgId = false);
	[[nodiscard]] static bool RegisterExt(const CString ext, const CString strLabel, const filetype_t filetype, const bool SetContextFiles = false, const bool setAssociatedWithIcon = true);
	[[nodiscard]] static bool UnRegisterExt(const CString ext);
	[[nodiscard]] static HRESULT RegisterUI();
	[[nodiscard]] static bool RegisterShellExt(const LPCWSTR lpszLibrary);
	[[nodiscard]] static bool UnRegisterShellExt(const LPCWSTR lpszLibrary);

	[[nodiscard]] static BOOL ShellExtExists();

	CPlayerListCtrl m_list;
	CString m_exts;
	CStatic m_autoplay;
	CButton m_apvideo;
	CButton m_apmusic;
	CButton m_apaudiocd;
	CButton m_apdvd;
	CButton m_chContextDir;
	CButton m_chContextFiles;
	CButton m_chAssociatedWithIcons;

	enum { IDD = IDD_PPAGEFORMATS };

protected:
	virtual void DoDataExchange(CDataExchange* const pDX);
	[[nodiscard]] virtual BOOL OnInitDialog();
	[[nodiscard]] virtual BOOL OnSetActive();
	[[nodiscard]] virtual BOOL OnApply();

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnNMClickList1(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnLvnItemchangedList1(NMHDR * const pNMHDR, LRESULT * const pResult);
	afx_msg void OnBeginlabeleditList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnDolabeleditList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnEndlabeleditList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnBnClickedAll();
	afx_msg void OnBnClickedVideo();
	afx_msg void OnBnClickedAudio();
	afx_msg void OnBnClickedDefault();
	afx_msg void OnBnClickedSet();
	afx_msg void OnBnClickedNone();
	afx_msg void OnBnRunAdmin();
	afx_msg void OnFilesAssocModified();
	afx_msg void OnUpdateButtonDefault(CCmdUI* const pCmdUI);
	afx_msg void OnUpdateButtonSet(CCmdUI* const pCmdUI);
};
