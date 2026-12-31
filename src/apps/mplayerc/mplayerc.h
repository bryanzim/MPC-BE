/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2026 see Authors.txt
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
#include <cstddef>


#ifndef __AFXWIN_H__
#error include 'stdafx.h' before including this file for PCH
#endif

#include <afxadv.h>
#include <afxmt.h>
#include <atlsync.h>
#include "DSUtil/Profile.h"
#include "HistoryFile.h"
#include "AppSettings.h"

#include <mutex>

#define DEF_LOGO IDF_LOGO1

#define WM_MYMOUSELAST WM_XBUTTONDBLCLK

struct LanguageResource {
	const UINT resourceID;
	const LANGID localeID;
	LPCWSTR name;
	LPCWSTR strcode;
	LPCWSTR iso6392;
};

class CMPlayerCApp : public CModApp
{
private:
	ATL::CMutex m_mutexOneInstance;

	HMODULE m_hNTDLL{ nullptr };

	std::list<CString> m_cmdln;
	void PreProcessCommandLine();
	[[nodiscard]] BOOL SendCommandLine(const HWND hWnd);
	[[nodiscard]] UINT GetVKFromAppCommand(const UINT nAppCommand) const;

	[[nodiscard]] static UINT GetRemoteControlCodeMicrosoft(const UINT nInputcode, const HRAWINPUT hRawInput);
	[[nodiscard]] static UINT GetRemoteControlCodeSRM7500(const UINT nInputcode, const HRAWINPUT hRawInput);

	[[nodiscard]] virtual BOOL OnIdle(const LONG lCount)override;
public:
	CAppSettings m_s;

	CHistoryFile m_HistoryFile;
	CFavoritesFile m_FavoritesFile;

	CString m_AudioRendererDisplayName_CL;

	explicit CMPlayerCApp();
	~CMPlayerCApp();

	void ShowCmdlnSwitches() const;

	using PTR_GetRemoteControlCode = UINT (*)(UINT nInputcode, HRAWINPUT hRawInput);

	PTR_GetRemoteControlCode	GetRemoteControlCode;

	static const std::array<LanguageResource, 31U> languageResources;
	static const std::size_t languageResourcesCount;

	static void SetLanguage(const int nLanguage, const bool bSave = true);
	[[nodiscard]] static CString GetSatelliteDll(const int nLanguage);
	[[nodiscard]] static int GetLanguageIndex(const UINT resID);
	[[nodiscard]] static int GetLanguageIndex(const CString langcode);
	[[nodiscard]] static int GetDefLanguage();

	static void RunAsAdministrator(const LPCWSTR strCommand, const LPCWSTR strArgs, const bool bWaitProcess);

	void RegisterHotkeys();
	void UnregisterHotkeys();

private:
	[[nodiscard]] bool ClearSettings();

	bool m_bRunAdmin{ false };

public:
	[[nodiscard]] bool ChangeSettingsLocation(const SettingsLocation newSetLocation);
	void ExportSettings();
	[[nodiscard]] bool GetAppSavePath(CString& path) const;

	[[nodiscard]] virtual BOOL InitInstance();
	[[nodiscard]] virtual int ExitInstance();

	DECLARE_MESSAGE_MAP()
	afx_msg void OnAppAbout();
	afx_msg void OnFileExit();
	afx_msg void OnHelpShowcommandlineswitches();
};

#define AfxGetMyApp()       static_cast<CMPlayerCApp*>(AfxGetApp())
#define AfxGetAppSettings() static_cast<CMPlayerCApp*>(AfxGetApp())->m_s
#define AfxGetMainFrame()   static_cast<CMainFrame*>(AfxGetMainWnd())
#define AfxFindMainFrame()  dynamic_cast<CMainFrame*>(AfxGetMainWnd())
