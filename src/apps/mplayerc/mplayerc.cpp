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

#include "stdafx.h"
#include <array>

#include <cstring>
#include <cstddef>

#include <thread>
#include "AboutDlg.h"
#include "CmdLineHelpDlg.h"
#include <Tlhelp32.h>
#include "MainFrm.h"
#include "Misc.h"
#include "controls/DarkTheme.h"
#include <winternl.h>
#include "Ifo.h"
#include "MultiMonitor.h"
#include "DSUtil/SysVersion.h"
#include "DSUtil/FileHandle.h"
#include "DSUtil/FileVersion.h"
#include "DSUtil/GUIDString.h"
#include <ExtLib/Detours/src/detours.h>
#include <afxsock.h>
#include "UpdateChecker.h"

#include "Version.h"

extern "C" {
	// hack to avoid error "unresolved external symbol" when linking
	int mingw_app_type{ 1 };
}

#define MPC_HISTORY_FILENAME "history.mpc_lst"
#define MPC_FAVORITES_FILENAME "favorites.mpc_lst"

const std::array<LanguageResource, 31U> CMPlayerCApp::languageResources{{
	{ID_LANGUAGE_ARABIC,				1025,	L"Arabic",					L"ar",	L"ara"},
	{ID_LANGUAGE_ARMENIAN,				1067,	L"Armenian",				L"hy",	L"arm"},
	{ID_LANGUAGE_BASQUE,				1069,	L"Basque",					L"eu",	L"baq"},
	{ID_LANGUAGE_BELARUSIAN,			1059,	L"Belarusian",				L"by",	L"bel"},
	{ID_LANGUAGE_BULGARIAN,				1026,	L"Bulgarian",				L"bg",	L"bul"},
	{ID_LANGUAGE_CATALAN,				1027,	L"Catalan",					L"ca",	L"cat"},
	{ID_LANGUAGE_CHINESE_SIMPLIFIED,	2052,	L"Chinese (Simplified)",	L"sc",	L"chi"},
	{ID_LANGUAGE_CHINESE_TRADITIONAL,	3076,	L"Chinese (Traditional)",	L"tc",	L"zht"},
	{ID_LANGUAGE_CROATIAN,				1050,	L"Croatian",				L"hr",	L"hrv"},
	{ID_LANGUAGE_CZECH,					1029,	L"Czech",					L"cz",	L"cze"},
	{ID_LANGUAGE_DUTCH,					1043,	L"Dutch",					L"nl",	L"dut"},
	{ID_LANGUAGE_ENGLISH,				0,		L"English",					L"en",	L"eng"},
	{ID_LANGUAGE_FRENCH,				1036,	L"French",					L"fr",	L"fre"},
	{ID_LANGUAGE_GERMAN,				1031,	L"German",					L"de",	L"deu"},
	{ID_LANGUAGE_GREEK,					1032,	L"Greek",					L"el",	L"gre"},
	{ID_LANGUAGE_HEBREW,				1037,	L"Hebrew",					L"he",	L"heb"},
	{ID_LANGUAGE_HUNGARIAN,				1038,	L"Hungarian",				L"hu",	L"hun"},
	{ID_LANGUAGE_ITALIAN,				1040,	L"Italian",					L"it",	L"ita"},
	{ID_LANGUAGE_JAPANESE,				1041,	L"Japanese",				L"ja",	L"jpn"},
	{ID_LANGUAGE_KOREAN,				1042,	L"Korean",					L"kr",	L"kor"},
	{ID_LANGUAGE_POLISH,				1045,	L"Polish",					L"pl",	L"pol"},
	{ID_LANGUAGE_PORTUGUESE_BR,			1046,	L"Portuguese (Brazil)",		L"br",	L"por"},
	{ID_LANGUAGE_ROMANIAN,				1048,	L"Romanian",				L"ro",	L"ron"},
	{ID_LANGUAGE_RUSSIAN,				1049,	L"Russian",					L"ru",	L"rus"},
	{ID_LANGUAGE_SLOVAK,				1051,	L"Slovak",					L"sk",	L"slo"},
	{ID_LANGUAGE_SLOVENIAN,				1060,	L"Slovenian",				L"sl",	L"slv"},
	{ID_LANGUAGE_SWEDISH,				1053,	L"Swedish",					L"sv",	L"swe"},
	{ID_LANGUAGE_SPANISH,				1034,	L"Spanish",					L"es",	L"spa"},
	{ID_LANGUAGE_TURKISH,				1055,	L"Turkish",					L"tr",	L"tur"},
	{ID_LANGUAGE_UKRAINIAN,				1058,	L"Ukrainian",				L"ua",	L"ukr"},
	{ID_LANGUAGE_VIETNAMESE,			1066,	L"Vietnamese",				L"vi",	L"vie"},
}};
// LANGIDs: https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/available-language-packs-for-windows

const std::size_t CMPlayerCApp::languageResourcesCount = std::size(CMPlayerCApp::languageResources);

struct _PEB_FREE_BLOCK // Size = 8
{
	struct _PEB_FREE_BLOCK *Next;
	ULONG Size;
};
using PEB_FREE_BLOCK = _PEB_FREE_BLOCK;
using PPEB_FREE_BLOCK = PEB_FREE_BLOCK*;

using PPEBLOCKROUTINE = void (*)(PVOID);

// PEB (Process Environment Block) data structure (FS:[0x30])
// Located at addr. 0x7FFDF000

struct _PEB_NT // Size = 0x1E8
{
	BOOLEAN				InheritedAddressSpace;			//000
	BOOLEAN				ReadImageFileExecOptions;		//001
	BOOLEAN				BeingDebugged;					//002
	BOOLEAN				SpareBool;						//003 Allocation size
	HANDLE				Mutant;							//004
	HINSTANCE			ImageBaseAddress;				//008 Instance
	PPEB_LDR_DATA		LdrData;						//00C
	PRTL_USER_PROCESS_PARAMETERS	ProcessParameters;	//010
	ULONG				SubSystemData;					//014
	HANDLE				ProcessHeap;					//018
	KSPIN_LOCK			FastPebLock;					//01C
	PPEBLOCKROUTINE		FastPebLockRoutine;				//020
	PPEBLOCKROUTINE		FastPebUnlockRoutine;			//024
	ULONG				EnvironmentUpdateCount;			//028
	PVOID *				KernelCallbackTable;			//02C
	PVOID				EventLogSection;				//030
	PVOID				EventLog;						//034
	PPEB_FREE_BLOCK		FreeList;						//038
	ULONG				TlsExpansionCounter;			//03C
	ULONG				TlsBitmap;						//040
	LARGE_INTEGER		TlsBitmapBits;					//044
	PVOID				ReadOnlySharedMemoryBase;		//04C
	PVOID				ReadOnlySharedMemoryHeap;		//050
	PVOID *				ReadOnlyStaticServerData;		//054
	PVOID				AnsiCodePageData;				//058
	PVOID				OemCodePageData;				//05C
	PVOID				UnicodeCaseTableData;			//060
	ULONG				NumberOfProcessors;				//064
	LARGE_INTEGER		NtGlobalFlag;					//068 Address of a local copy
	LARGE_INTEGER		CriticalSectionTimeout;			//070
	ULONG				HeapSegmentReserve;				//078
	ULONG				HeapSegmentCommit;				//07C
	ULONG				HeapDeCommitTotalFreeThreshold;	//080
	ULONG				HeapDeCommitFreeBlockThreshold;	//084
	ULONG				NumberOfHeaps;					//088
	ULONG				MaximumNumberOfHeaps;			//08C
	PVOID **			ProcessHeaps;					//090
	PVOID				GdiSharedHandleTable;			//094
	PVOID				ProcessStarterHelper;			//098
	PVOID				GdiDCAttributeList;				//09C
	KSPIN_LOCK			LoaderLock;						//0A0
	ULONG				OSMajorVersion;					//0A4
	ULONG				OSMinorVersion;					//0A8
	USHORT				OSBuildNumber;					//0AC
	USHORT				OSCSDVersion;					//0AE
	ULONG				OSPlatformId;					//0B0
	ULONG				ImageSubsystem;					//0B4
	ULONG				ImageSubsystemMajorVersion;		//0B8
	ULONG				ImageSubsystemMinorVersion;		//0BC
	ULONG				ImageProcessAffinityMask;		//0C0
	ULONG				GdiHandleBuffer[0x22];			//0C4
	ULONG				PostProcessInitRoutine;			//14C
	ULONG				TlsExpansionBitmap;				//150
	UCHAR				TlsExpansionBitmapBits[0x80];	//154
	ULONG				SessionId;						//1D4
	void *				AppCompatInfo;					//1D8
	UNICODE_STRING		CSDVersion;						//1DC
};
using PEB_NT = _PEB_NT;
using PPEB_NT = PEB_NT*;

/////////////////////////////////////////////////////////////////////////////
// CMPlayerCApp

BEGIN_MESSAGE_MAP(CMPlayerCApp, CWinApp)
	//{{AFX_MSG_MAP(CMPlayerCApp)
	ON_COMMAND(ID_HELP_ABOUT, OnAppAbout)
	ON_COMMAND(ID_FILE_EXIT, OnFileExit)
	//}}AFX_MSG_MAP
	ON_COMMAND(ID_HELP_SHOWCOMMANDLINESWITCHES, OnHelpShowcommandlineswitches)
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CMPlayerCApp construction

CMPlayerCApp::CMPlayerCApp()
	: GetRemoteControlCode{GetRemoteControlCodeMicrosoft}
{
}

CMPlayerCApp::~CMPlayerCApp()
{
	if (m_hNTDLL) {
		::FreeLibrary(m_hNTDLL);
	}

	// Wait for any pending I/O operations to be canceled
	while (WAIT_IO_COMPLETION == ::SleepEx(0, TRUE));
}

[[nodiscard]] BOOL CMPlayerCApp::OnIdle(const LONG lCount) {
	const BOOL ret{ static_cast<BOOL>(__super::OnIdle(lCount)) };
	if (!ret) {
		m_Profile.Flush(false);
	}

	return ret;
}

[[nodiscard]] bool CMPlayerCApp::ClearSettings() {
	// We want the other instances to be closed before resetting the settings.
	HWND hWnd{ FindWindowW(MPC_WND_CLASS_NAMEW, nullptr) };
	while (hWnd) {
		::Sleep(500);
		hWnd = FindWindowW(MPC_WND_CLASS_NAMEW, nullptr);
		if (hWnd && (MessageBoxW(nullptr, ResStr(IDS_RESET_SETTINGS_MUTEX), ResStr(IDS_RESET_SETTINGS), MB_ICONEXCLAMATION | MB_RETRYCANCEL) == IDCANCEL)) {
			return false;
		}
	}

	m_Profile.Clear();

	return true;
}

void CMPlayerCApp::ShowCmdlnSwitches() const
  {
	CString s;

	if (m_s.nCLSwitches & CLSW_UNRECOGNIZEDSWITCH) {
		std::list<CString> sl;
		for (int i{ 0 }; i < __argc; ++i) {
			sl.emplace_back(__wargv[i]);
		}
		s += ResStr(IDS_UNKNOWN_SWITCH) + Implode(sl, ' ') + L"\n\n";
	}


	CmdLineHelpDlg dlg(s);
	dlg.DoModal();
}

/////////////////////////////////////////////////////////////////////////////
// The one and only CMPlayerCApp object

CMPlayerCApp theApp;

HWND g_hWnd{ nullptr };

[[nodiscard]] bool CMPlayerCApp::GetAppSavePath(CString& path) const {
	path.Empty();

	if (m_Profile.GetSettingsLocation() == SETS_PROGRAMDIR) { // If settings ini file found, store stuff in the same folder as the exe file
		path = GetProgramDir();
	} else {
		PWSTR pathRoamingAppData{ nullptr };
		const HRESULT hr{ static_cast<HRESULT>(::SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &pathRoamingAppData)) };
		path = CStringW(pathRoamingAppData) + L"\\MPC-BE\\";
		::CoTaskMemFree(pathRoamingAppData);

		if (FAILED(hr)) {
			return false;
		}
	}

	return true;
}

[[nodiscard]] bool CMPlayerCApp::ChangeSettingsLocation(const SettingsLocation newSetLocation) {
	CString oldpath;
	AfxGetMyApp()->GetAppSavePath(oldpath);
	const bool needFilesMove{ static_cast<bool>((m_Profile.GetSettingsLocation() == SETS_PROGRAMDIR) != (newSetLocation == SETS_PROGRAMDIR)) };

	const bool success{ static_cast<bool>(m_Profile.StoreSettingsTo(newSetLocation)) };
	if (!success) {
		return false;
	}

	// Save external filters to the new location
	m_s.SaveExternalFilters();

	// Write settings immediately
	m_s.SaveSettings();

	if (needFilesMove) {
		HRESULT hr{ static_cast<HRESULT>(S_OK) };

		const CStringW oldHistoryPath{oldpath + MPC_HISTORY_FILENAME};
		const CStringW oldFavoritesPath{oldpath + MPC_FAVORITES_FILENAME};

		CString newpath;
		AfxGetMyApp()->GetAppSavePath(newpath); // call it after saving the settings

		if ((newSetLocation != SETS_PROGRAMDIR) && !::PathFileExistsW(newpath)) {
			EXECUTE_ASSERT(::CreateDirectoryW(newpath, nullptr));
		}

		m_HistoryFile.SetFilename(newpath + MPC_HISTORY_FILENAME);
		m_FavoritesFile.SetFilename(newpath + MPC_FAVORITES_FILENAME);

		if (::PathFileExistsW(oldHistoryPath)) {
			// moving history file
			hr = ShellFileOperation(oldHistoryPath, newpath, nullptr, FO_MOVE, FOF_NO_UI);
			if (FAILED(hr)) {
				MessageBoxW(nullptr, L"Moving History file failed", ResStr(IDS_AG_ERROR), MB_OK);
			}
		}
		if (::PathFileExistsW(oldFavoritesPath)) {
			// moving favorites file
			hr = ShellFileOperation(oldFavoritesPath, newpath, nullptr, FO_MOVE, FOF_NO_UI);
			if (FAILED(hr)) {
				MessageBoxW(nullptr, L"Moving Favorites file failed", ResStr(IDS_AG_ERROR), MB_OK);
			}
		}

		// moving shader files
		CStringW oldFolderPath{ oldpath + L"Shaders" };
		if (::PathFileExistsW(oldFolderPath)) {
			// use IFileOperation::MoveItem, because MoveFile/MoveFileEx will fail on directory moves when the destination is on a different volume.
			hr = ShellFileOperation(oldFolderPath, newpath, nullptr, FO_MOVE, FOF_NO_UI);
			if (FAILED(hr)) {
				MessageBoxW(nullptr, L"Moving shader files failed", ResStr(IDS_AG_ERROR), MB_OK);
			}
		}

		oldFolderPath = oldpath + L"Shaders11";
		if (::PathFileExistsW(oldFolderPath)) {
			// use IFileOperation::MoveItem, because MoveFile/MoveFileEx will fail on directory moves when the destination is on a different volume.
			hr = ShellFileOperation(oldFolderPath, newpath, nullptr, FO_MOVE, FOF_NO_UI);
			if (FAILED(hr)) {
				MessageBoxW(nullptr, L"Moving shader 11 files failed", ResStr(IDS_AG_ERROR), MB_OK);
			}
		}
	}

	return true;
}

[[nodiscard]] static const CString GetHiveName(const HKEY hive) {
	if (hive == HKEY_CLASSES_ROOT) {
		return L"HKEY_CLASSES_ROOT";
	}
	if (hive == HKEY_CURRENT_USER) {
		return L"HKEY_CURRENT_USER";
	}
	if (hive == HKEY_LOCAL_MACHINE) {
		return L"HKEY_LOCAL_MACHINE";
	}
	if (hive == HKEY_USERS) {
		return L"HKEY_USERS";
	}
	if (hive == HKEY_PERFORMANCE_DATA) {
		return L"HKEY_PERFORMANCE_DATA";
	}
	if (hive == HKEY_CURRENT_CONFIG) {
		return L"HKEY_CURRENT_CONFIG";
	}
	if (hive == HKEY_DYN_DATA) {
		return L"HKEY_DYN_DATA";
	}
	if (hive == HKEY_PERFORMANCE_TEXT) {
		return L"HKEY_PERFORMANCE_TEXT";
	}
	if (hive == HKEY_PERFORMANCE_NLSTEXT) {
		return L"HKEY_PERFORMANCE_NLSTEXT";
	}
	return L"";
}

[[nodiscard]] static bool ExportRegistryKey(CStdioFile& file, const HKEY hKeyRoot, const CString keyName) {
	HKEY hKey{ nullptr };
	if (::RegOpenKeyExW(hKeyRoot, keyName, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
		return false;
	}

	DWORD subKeysCount{ 0U }, maxSubKeyLen{ 0U };
	DWORD valuesCount{ 0U }, maxValueNameLen{ 0U }, maxValueDataLen{ 0U };
	if (::RegQueryInfoKeyW(hKey, nullptr, nullptr, nullptr, &subKeysCount, &maxSubKeyLen, nullptr, &valuesCount, &maxValueNameLen, &maxValueDataLen, nullptr, nullptr) != ERROR_SUCCESS) {
		return false;
	}
	maxSubKeyLen += 1;
	maxValueNameLen += 1;

	CString buffer;

	buffer.Format(L"[%s\\%s]\n", GetHiveName(hKeyRoot), keyName);
	file.WriteString(buffer);

	CString valueName;
	DWORD valueNameLen, valueDataLen, type;
	BYTE* const data{ DNew BYTE[maxValueDataLen] };

	for (DWORD indexValue{ 0U }; indexValue < valuesCount; ++indexValue) {
		valueNameLen = maxValueNameLen;
		valueDataLen = maxValueDataLen;

		if (::RegEnumValueW(hKey, indexValue, valueName.GetBuffer(maxValueNameLen), &valueNameLen, nullptr, &type, data, &valueDataLen) != ERROR_SUCCESS) {
			delete [] data;
			return false;
		}

		switch (type) {
			case REG_SZ:
				{
					CString str{reinterpret_cast<WCHAR*>(const_cast<void*>(static_cast<const void*>(data)))};
					str.Replace(L"\\", L"\\\\");
					str.Replace(L"\"", L"\\\"");
					buffer.Format(L"\"%s\"=\"%s\"\n", valueName, str);
					file.WriteString(buffer);
				}
				break;
			case REG_BINARY:
			case REG_QWORD:
				buffer.Format(L"\"%s\"=hex%s:%02x", valueName, type == REG_QWORD ? L"(b)" : L"", data[0]);
				file.WriteString(buffer);
				for (DWORD i{ 1U }; i < valueDataLen; ++i) {
					buffer.Format(L",%02x", data[i]);
					file.WriteString(buffer);
				}
				file.WriteString(L"\n");
				break;
			case REG_DWORD:
				buffer.Format(L"\"%s\"=dword:%08x\n", valueName, *(reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(data)))));
				file.WriteString(buffer);
				break;
			default:
				{
					CString msg;
					msg.Format(L"The value \"%s\\%s\\%s\" has an unsupported type and has been ignored.\nPlease report this error to the developers.",
							   GetHiveName(hKeyRoot), keyName, valueName);
					AfxMessageBox(msg, MB_ICONERROR | MB_OK);
				}
				delete [] data;
				return false;
		}
	}

	delete [] data;

	file.WriteString(L"\n");

	CString subKeyName;
	DWORD subKeyLen;

	for (DWORD indexSubKey{ 0U }; indexSubKey < subKeysCount; ++indexSubKey) {
		subKeyLen = maxSubKeyLen;

		if (::RegEnumKeyExW(hKey, indexSubKey, subKeyName.GetBuffer(maxSubKeyLen), &subKeyLen, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) {
			return false;
		}

		buffer.Format(L"%s\\%s", keyName, subKeyName);

		if (!ExportRegistryKey(file, hKeyRoot, buffer)) {
			return false;
		}
	}

	::RegCloseKey(hKey);

	return true;
}

void CMPlayerCApp::ExportSettings() {
	const SettingsLocation setsLocation{ m_Profile.GetSettingsLocation() };

	const CString ext{ (setsLocation == SETS_REGISTRY) ? L"reg" : L"ini" };
	CString ext_list;
	ext_list.Format(L"Export files (*.%s)|*.%s|", ext, ext);

	CFileDialog fileSaveDialog(
		FALSE, 0,
#ifdef _WIN64
		L"mpc-be64-settings." + ext,
#else
		L"mpc-be-settings." + ext,
#endif
		OFN_EXPLORER | OFN_ENABLESIZING | OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR,
		 ext_list
	);

	if (fileSaveDialog.DoModal() == IDOK) {
		CString savePath{ fileSaveDialog.GetPathName() };
		if (ext.CompareNoCase(fileSaveDialog.GetFileExt()) != 0) {
			savePath.Append(L"." + ext);
		}

		auto& s{ AfxGetAppSettings() };
		const int nLastUsedPage{ static_cast<int>(s.nLastUsedPage) };
		s.nLastUsedPage = 0;

		bool success{ false };
		s.SaveSettings();

		if (setsLocation == SETS_REGISTRY) {
			FILE* fStream;
			const errno_t error{ ::_wfopen_s(&fStream, savePath, L"wt,ccs=UNICODE") };
			CStdioFile file(fStream);
			file.WriteString(L"Windows Registry Editor Version 5.00\n\n");

			success = !error && ExportRegistryKey(file, HKEY_CURRENT_USER, L"Software\\MPC-BE");

			file.Close();
		}
		else {
			success = !!::CopyFileW(m_Profile.GetIniPath(), savePath, FALSE);
		}

		s.nLastUsedPage = nLastUsedPage;

		if (success) {
			MessageBoxW(GetMainWnd()->m_hWnd, ResStr(IDS_EXPORT_SETTINGS_SUCCESS), ResStr(IDS_EXPORT_SETTINGS), MB_ICONINFORMATION | MB_OK);
		} else {
			MessageBoxW(GetMainWnd()->m_hWnd, ResStr(IDS_EXPORT_SETTINGS_FAILED), ResStr(IDS_EXPORT_SETTINGS), MB_ICONERROR | MB_OK);
		}
	}
}

void CMPlayerCApp::PreProcessCommandLine() {
	m_cmdln.clear();

	for (int i{ 1 }; i < __argc; ++i) {
		m_cmdln.emplace_back(CString(__wargv[i]).Trim(L" \""));
	}
}

[[nodiscard]] BOOL CMPlayerCApp::SendCommandLine(const HWND hWnd) {
	if (m_cmdln.empty()) {
		return FALSE;
	}

	std::size_t bufflen{ static_cast<std::size_t>(sizeof(DWORD)) };

	for (const auto& item : m_cmdln) {
		bufflen += (item.GetLength() + 1) * sizeof(WCHAR);
	}

	std::vector<BYTE> buff(bufflen);
	if (buff.empty()) {
		return FALSE;
	}

	BYTE* p{ buff.data() };

	*reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(p))) = m_cmdln.size();
	p += sizeof(DWORD);

	for (const auto& item : m_cmdln) {
		const std::size_t len{ static_cast<std::size_t>((item.GetLength() + 1) * sizeof(WCHAR)) };
		std::memcpy(p, item, len);
		p += len;
	}

	COPYDATASTRUCT cds;
	cds.dwData = 0x6ABE51;
	cds.cbData = bufflen;
	cds.lpData = buff.data();
	return SendMessageW(hWnd, WM_COPYDATA, static_cast<WPARAM>(0), reinterpret_cast<LPARAM>(&cds));
}

/////////////////////////////////////////////////////////////////////////////
// CMPlayerCApp initialization

// This hook prevents the program from reporting that a debugger is attached
BOOL (__stdcall * Real_IsDebuggerPresent)() = IsDebuggerPresent;
BOOL WINAPI Mine_IsDebuggerPresent()
{
#ifdef _DEBUG
	static int count{ 0 };
	DLogIf((count++) == 0, L"Someone calls IsDebuggerPresent!");
#endif
	return FALSE;
}

// This hook prevents the program from reporting that a debugger is attached
NTSTATUS(WINAPI* Real_NtQueryInformationProcess)(HANDLE, PROCESSINFOCLASS, PVOID, ULONG, PULONG) = nullptr;
NTSTATUS WINAPI Mine_NtQueryInformationProcess(const HANDLE ProcessHandle, const PROCESSINFOCLASS ProcessInformationClass, const PVOID ProcessInformation, const ULONG ProcessInformationLength, const PULONG ReturnLength)
{
	NTSTATUS nRet;

	nRet = Real_NtQueryInformationProcess(ProcessHandle, ProcessInformationClass, ProcessInformation, ProcessInformationLength, ReturnLength);

	if (ProcessInformationClass == ProcessBasicInformation) {
		PROCESS_BASIC_INFORMATION* const pbi{ reinterpret_cast<PROCESS_BASIC_INFORMATION*>(const_cast<void*>(static_cast<const void*>(ProcessInformation))) };
		PEB_NT* const pPEB{ reinterpret_cast<PEB_NT*>(const_cast<void*>(static_cast<const void*>(pbi->PebBaseAddress))) };
		PEB_NT PEB;

		ReadProcessMemory(ProcessHandle, pPEB, &PEB, sizeof(PEB), nullptr);
		PEB.BeingDebugged = 0;
		WriteProcessMemory(ProcessHandle, pPEB, &PEB, sizeof(PEB), nullptr);
	} else if (ProcessInformationClass == 7) { // ProcessDebugPort
		BOOL* pDebugPort{ reinterpret_cast<BOOL*>(const_cast<void*>(static_cast<const void*>(ProcessInformation))) };
		*pDebugPort = FALSE;
	}

	return nRet;
}

LONG WINAPI Mine_ChangeDisplaySettingsEx(const LONG ret, const DWORD dwFlags, const LPVOID lParam)
{
	if (dwFlags & CDS_VIDEOPARAMETERS) {
		VIDEOPARAMETERS* const vp{ reinterpret_cast<VIDEOPARAMETERS*>(lParam) };

		if ((vp->Guid == GUIDFromCString(L"{02C62061-1097-11d1-920F-00A024DF156E}"))
				&& (vp->dwFlags&VP_FLAGS_COPYPROTECT)) {
			if (vp->dwCommand == VP_COMMAND_GET) {
				if ((vp->dwTVStandard&VP_TV_STANDARD_WIN_VGA)
						&& (vp->dwTVStandard != VP_TV_STANDARD_WIN_VGA)) {
					DLog(L"Ooops, tv-out enabled? macrovision checks suck...");
					vp->dwTVStandard = VP_TV_STANDARD_WIN_VGA;
				}
			} else if (vp->dwCommand == VP_COMMAND_SET) {
				DLog(L"Ooops, as I already told ya, no need for any macrovision bs here");
				return 0;
			}
		}
	}

	return ret;
}

// These two hooks prevent the program from requesting Macrovision checks
LONG (__stdcall * Real_ChangeDisplaySettingsExA)(LPCSTR, LPDEVMODEA, HWND, DWORD, LPVOID) = ChangeDisplaySettingsExA;
LONG (__stdcall * Real_ChangeDisplaySettingsExW)(LPCWSTR, LPDEVMODEW, HWND, DWORD, LPVOID) = ChangeDisplaySettingsExW;
LONG WINAPI Mine_ChangeDisplaySettingsExA(const LPCSTR lpszDeviceName, const LPDEVMODEA lpDevMode, const HWND hwnd, const DWORD dwFlags, const LPVOID lParam)
{
	return Mine_ChangeDisplaySettingsEx(Real_ChangeDisplaySettingsExA(lpszDeviceName, lpDevMode, hwnd, dwFlags, lParam), dwFlags, lParam);
}

LONG WINAPI Mine_ChangeDisplaySettingsExW(const LPCWSTR lpszDeviceName, const LPDEVMODEW lpDevMode, const HWND hwnd, const DWORD dwFlags, const LPVOID lParam)
{
	return Mine_ChangeDisplaySettingsEx(Real_ChangeDisplaySettingsExW(lpszDeviceName, lpDevMode, hwnd, dwFlags, lParam), dwFlags, lParam);
}

// This hook forces files to open even if they are currently being written
HANDLE (__stdcall * Real_CreateFileA)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE) = CreateFileA;
HANDLE WINAPI Mine_CreateFileA(const LPCSTR p1, const DWORD p2, DWORD p3, const LPSECURITY_ATTRIBUTES p4, const DWORD p5, const DWORD p6, const HANDLE p7)
{
	p3 |= FILE_SHARE_WRITE;

	return Real_CreateFileA(p1, p2, p3, p4, p5, p6, p7);
}

[[nodiscard]] BOOL CreateFakeVideoTS(const LPCWSTR strIFOPath, const LPWSTR strFakeFile, const std::size_t nFakeFileSize) {
	BOOL  bRet{ static_cast<BOOL>(FALSE) };
	std::array<WCHAR, MAX_PATH> szTempPath{};
	std::array<WCHAR, _MAX_FNAME> strFileName{};
	std::array<WCHAR, _MAX_EXT> strExt{};
	CIfo  Ifo;

	if (!::GetTempPathW(MAX_PATH, szTempPath.data())) {
		return FALSE;
	}

	::_wsplitpath_s(strIFOPath, nullptr, 0, nullptr, 0, strFileName.data(), std::size(strFileName), strExt.data(), std::size(strExt));
	::_snwprintf_s(strFakeFile, nFakeFileSize, _TRUNCATE, L"%sMPC%s%s", szTempPath.data(), strFileName.data(), strExt.data());

	if (Ifo.OpenFile(strIFOPath) && Ifo.RemoveUOPs() && Ifo.SaveFile(strFakeFile)) {
		bRet = TRUE;
	}

	return bRet;
}

// This hook forces files to open even if they are currently being written and hijacks
// IFO file opening so that a modified IFO with no forbidden operations is opened instead.
HANDLE (__stdcall * Real_CreateFileW)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE) = CreateFileW;
HANDLE WINAPI Mine_CreateFileW(const LPCWSTR p1, const DWORD p2, DWORD p3, const LPSECURITY_ATTRIBUTES p4, const DWORD p5, const DWORD p6, const HANDLE p7)
{
	HANDLE hFile{ INVALID_HANDLE_VALUE };
	const std::size_t nLen{ static_cast<std::size_t>(std::wcslen(p1)) };

	p3 |= FILE_SHARE_WRITE;

	if ((nLen >= 4) && (_wcsicmp(p1 + nLen - 4, L".ifo") == 0)) {
		std::array<WCHAR, MAX_PATH> strFakeFile{};
		if (CreateFakeVideoTS(p1, strFakeFile.data(), std::size(strFakeFile))) {
			hFile = Real_CreateFileW(strFakeFile.data(), p2, p3, p4, p5, p6, p7);

			if (hFile != INVALID_HANDLE_VALUE) {
				CAppSettings& s{ AfxGetAppSettings() };
				const CString tmpFile{ CString(strFakeFile.data()).MakeUpper() };

				if (std::find(s.slTMPFilesList.cbegin(), s.slTMPFilesList.cend(), tmpFile) == s.slTMPFilesList.cend()) {
					s.slTMPFilesList.emplace_back(tmpFile);
				}
			}
		}
	}

	if (hFile == INVALID_HANDLE_VALUE) {
		hFile = Real_CreateFileW(p1, p2, p3, p4, p5, p6, p7);
	}

	return hFile;
}

// This hooks disables the DVD version check
BOOL (__stdcall * Real_DeviceIoControl)(HANDLE, DWORD, LPVOID, DWORD, LPVOID, DWORD, LPDWORD, LPOVERLAPPED) = DeviceIoControl;
BOOL WINAPI Mine_DeviceIoControl(const HANDLE hDevice, const DWORD dwIoControlCode, const LPVOID lpInBuffer, const DWORD nInBufferSize, const LPVOID lpOutBuffer, const DWORD nOutBufferSize, const LPDWORD lpBytesReturned, const LPOVERLAPPED lpOverlapped)
{
	BOOL ret{ static_cast<BOOL>(Real_DeviceIoControl(hDevice, dwIoControlCode, lpInBuffer, nInBufferSize, lpOutBuffer, nOutBufferSize, lpBytesReturned, lpOverlapped)) };
	if ((IOCTL_DVD_GET_REGION == dwIoControlCode) && lpOutBuffer && (nOutBufferSize == sizeof(DVD_REGION))) {
		DVD_REGION* pDVDRegion{ reinterpret_cast<DVD_REGION*>(const_cast<void*>(static_cast<const void*>(lpOutBuffer))) };

		if (pDVDRegion->RegionData > 0) {
			const UCHAR disc_regions{ static_cast<UCHAR>(~pDVDRegion->RegionData) };
			if ((disc_regions & pDVDRegion->SystemRegion) == 0) {
				if      (disc_regions & 1)   { pDVDRegion->SystemRegion = 1; }
				else if (disc_regions & 2)   { pDVDRegion->SystemRegion = 2; }
				else if (disc_regions & 4)   { pDVDRegion->SystemRegion = 4; }
				else if (disc_regions & 8)   { pDVDRegion->SystemRegion = 8; }
				else if (disc_regions & 16)  { pDVDRegion->SystemRegion = 16; }
				else if (disc_regions & 32)  { pDVDRegion->SystemRegion = 32; }
				else if (disc_regions & 128) { pDVDRegion->SystemRegion = 128; }
				ret = true;
			}
		} else if (pDVDRegion->SystemRegion == 0) {
			pDVDRegion->SystemRegion = 1;
			ret = true;
		}
	}

	return ret;
}

MMRESULT (__stdcall * Real_mixerSetControlDetails)(HMIXEROBJ, LPMIXERCONTROLDETAILS, DWORD) = mixerSetControlDetails;
MMRESULT WINAPI Mine_mixerSetControlDetails(const HMIXEROBJ hmxobj, const LPMIXERCONTROLDETAILS pmxcd, const DWORD fdwDetails)
{
	if (fdwDetails == (MIXER_OBJECTF_HMIXER | MIXER_SETCONTROLDETAILSF_VALUE)) {
		return MMSYSERR_NOERROR;    // don't touch the mixer, kthx
	}
	return Real_mixerSetControlDetails(hmxobj, pmxcd, fdwDetails);
}

[[nodiscard]] static BOOL SetHeapOptions() {
	const HMODULE hLib{ ::LoadLibraryW(L"kernel32.dll") };
	if (hLib == nullptr) {
		return FALSE;
	}

	using HSI = BOOL (WINAPI *)(HANDLE, HEAP_INFORMATION_CLASS, PVOID, SIZE_T);
	const HSI pHsi{ reinterpret_cast<HSI>(::GetProcAddress(hLib,"HeapSetInformation")) };
	if (!pHsi) {
		::FreeLibrary(hLib);
		return FALSE;
	}

#ifndef HeapEnableTerminationOnCorruption
	#define HeapEnableTerminationOnCorruption static_cast<HEAP_INFORMATION_CLASS>(1)
#endif

	const BOOL fRet{ static_cast<BOOL>(pHsi(nullptr, HeapEnableTerminationOnCorruption, nullptr, 0)) };
	::FreeLibrary(hLib);

	return fRet;
}

[[nodiscard]] BOOL CMPlayerCApp::InitInstance() {
#ifdef _DEBUG
	DbgSetModuleLevel(LOG_TRACE, DWORD_MAX);
	DbgSetModuleLevel(LOG_ERROR, DWORD_MAX);
#endif
	SetExtraGuidStrings();

	// Remove the working directory from the search path to work around the DLL preloading vulnerability
	SetDllDirectory(L"");

	if (SetHeapOptions()) {
		DLog(L"Terminate on corruption enabled");
	} else {
		DLog(L"Terminate on corruption error = %u", ::GetLastError());
	}

	DetourRestoreAfterWith();
	DetourTransactionBegin();
	DetourUpdateThread(::GetCurrentThread());

	DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_IsDebuggerPresent)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_IsDebuggerPresent))));
	DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_ChangeDisplaySettingsExA)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_ChangeDisplaySettingsExA))));
	DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_ChangeDisplaySettingsExW)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_ChangeDisplaySettingsExW))));
	DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_CreateFileA)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_CreateFileA))));
	DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_CreateFileW)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_CreateFileW))));
	DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_mixerSetControlDetails)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_mixerSetControlDetails))));
	DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_DeviceIoControl)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_DeviceIoControl))));

	m_hNTDLL = ::LoadLibraryW(L"ntdll.dll");

#if 0
#ifndef _DEBUG // Disable NtQueryInformationProcess in debug (prevent VS debugger to stop on crash address)
	if (m_hNTDLL) {
		Real_NtQueryInformationProcess = (decltype(Real_NtQueryInformationProcess))::GetProcAddress (m_hNTDLL, "NtQueryInformationProcess");

		if (Real_NtQueryInformationProcess) {
			DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_NtQueryInformationProcess)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_NtQueryInformationProcess))));
		}
	}
#endif
#endif

	CFilterMapper2::Init();

	[[maybe_unused]] const LONG lError{ static_cast<LONG>(DetourTransactionCommit()) };
	ASSERT (lError == NOERROR);

	HRESULT hr;
	if (FAILED(hr = OleInitialize(0))) {
		AfxMessageBox(L"OleInitialize failed!");
		return FALSE;
	}

	WNDCLASS wndcls;
	std::memset(&wndcls, 0, sizeof(WNDCLASS));
	wndcls.style = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
	wndcls.lpfnWndProc = ::DefWindowProcW;
	wndcls.hInstance = AfxGetInstanceHandle();
	wndcls.hIcon = LoadIconW(IDR_MAINFRAME);
	wndcls.hCursor = LoadCursorW(IDC_ARROW);
	wndcls.hbrBackground = 0;//(HBRUSH)(COLOR_WINDOW + 1); // no bkg brush, the view and the bars should always fill the whole client area
	wndcls.lpszMenuName = nullptr;
	wndcls.lpszClassName = MPC_WND_CLASS_NAMEW;

	if (!AfxRegisterClass(&wndcls)) {
		AfxMessageBox(L"MainFrm class registration failed!");
		return FALSE;
	}

	if (!AfxSocketInit(nullptr)) {
		AfxMessageBox(L"AfxSocketInit failed!");
		return FALSE;
	}

	// process command line
	PreProcessCommandLine();
	m_s.ParseCommandLine(m_cmdln);

	if (m_s.nCLSwitches & (CLSW_HELP | CLSW_UNRECOGNIZEDSWITCH)) { // show comandline help window
		m_s.LoadSettings();
		ShowCmdlnSwitches();
		return FALSE;
	}

	if (m_s.nCLSwitches & CLSW_RESET) { // reset settings
		if (!ClearSettings()) {
			return FALSE;
		}
	}

	if ((m_s.nCLSwitches & CLSW_CLOSE) && m_s.slFiles.empty()) { // "/close" switch and empty file list
		return FALSE;
	}

	if (m_s.nCLSwitches & (CLSW_REGEXTVID | CLSW_REGEXTAUD | CLSW_REGEXTPL)) { // register file types
		if (!IsUserAdmin()) {
			AfxGetMyApp()->RunAsAdministrator(GetProgramPath(), m_lpCmdLine, false);
		} else {

			CPPageFormats::RegisterApp();

			const bool bIs64{ static_cast<bool>(SysVersion::IsW64()) };
			CPPageFormats::UnRegisterShellExt(ShellExt);
			if (bIs64) {
				CPPageFormats::UnRegisterShellExt(ShellExt64);
			}

			CMediaFormats& mf{ m_s.m_Formats };
			mf.UpdateData(false);

			for (auto& mfc : mf) {
				filetype_t filetype{ mfc.GetFileType() };

				if (((m_s.nCLSwitches & CLSW_REGEXTVID) && (filetype == TVideo))
						|| ((m_s.nCLSwitches & CLSW_REGEXTAUD) && (filetype == TAudio))
						|| ((m_s.nCLSwitches & CLSW_REGEXTPL) && (filetype == TPlaylist))) {
					int j{ 0 };
					const CString str{ mfc.GetExtsWithPeriod() };
					for (CString ext{ str.Tokenize(L" ", j) }; !ext.IsEmpty(); ext = str.Tokenize(L" ", j)) {
						CPPageFormats::RegisterExt(ext, mfc.GetDescription(), filetype);
					}
				}
			}

			CPPageFormats::RegisterShellExt(ShellExt);
			if (bIs64) {
				CPPageFormats::RegisterShellExt(ShellExt64);
			}

			if (SysVersion::IsWin8orLater() && !SysVersion::IsWin11orLater()) {
				CPPageFormats::RegisterUI();
			}

			SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
		}
		return FALSE;
	}

	if (m_s.nCLSwitches & CLSW_UNREGEXT) { // unregistered file types
		if (!IsUserAdmin()) {
			AfxGetMyApp()->RunAsAdministrator(GetProgramPath(), m_lpCmdLine, false);
		} else {
			CPPageFormats::UnRegisterShellExt(ShellExt);
			if (SysVersion::IsW64()) {
				CPPageFormats::UnRegisterShellExt(ShellExt64);
			}

			CMediaFormats& mf{ m_s.m_Formats };
			mf.UpdateData(false);

			for (auto& mfc : mf) {
				int j{ 0 };
				const CString str{ mfc.GetExtsWithPeriod() };
				for (CString ext{ str.Tokenize(L" ", j) }; !ext.IsEmpty(); ext = str.Tokenize(L" ", j)) {
					CPPageFormats::UnRegisterExt(ext);
				}
			}

			if (SysVersion::IsWin8orLater() && !SysVersion::IsWin11orLater()) {
				CPPageFormats::RegisterUI();
			}

			SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
		}

		return FALSE;
	}

	// Enable to open options with administrator privilege (for Vista UAC)
	if (m_s.nCLSwitches & CLSW_ADMINOPTION) {
		m_bRunAdmin = true;
		m_s.LoadFormats(true);
		// This elevated instance only loads the Formats settings, so bUseDarkTheme would stay at
		// its default (dark) and the dialog would appear dark even when the user turned the dark
		// theme off. Load the flag so the elevated Formats dialog matches the chosen theme.
		AfxGetProfile().ReadBool(IDS_R_THEME, IDS_RS_USEDARKTHEME, m_s.bUseDarkTheme);
		AfxGetProfile().ReadBool(IDS_R_THEME, IDS_RS_DARKDIALOGS, m_s.bDarkDialogs);

		switch (m_s.iAdminOption) {
			case CPPageFormats::IDD : {
				CPPageSheet options(ResStr(IDS_OPTIONS_CAPTION), nullptr, m_s.iAdminOption);
				options.LockPage();
				options.DoModal();
			}
			break;

			default :
				ASSERT (FALSE);
		}
		return FALSE;
	}

	m_mutexOneInstance.Create(nullptr, TRUE, MPC_WND_CLASS_NAMEW);

	if ((::GetLastError() == ERROR_ALREADY_EXISTS)
			&& !(m_s.nCLSwitches & CLSW_NEW)
			&& (m_s.nCLSwitches & CLSW_ADD ||
				((m_s.GetMultiInst() == 1) && !m_cmdln.empty()) ||
				(m_s.GetMultiInst() == 0))) {

		const DWORD result{ static_cast<DWORD>(::WaitForSingleObject(m_mutexOneInstance.m_h, 5000)) };
		if ((result == WAIT_OBJECT_0) || (result == WAIT_ABANDONED)) {
			const HWND hWnd{ ::FindWindowW(MPC_WND_CLASS_NAMEW, nullptr) };
			if (hWnd) {
				SendMessageW(hWnd, WM_RESTORE, 0, 0);
				DWORD dwProcessId{ 0U };
				if (::GetWindowThreadProcessId(hWnd, &dwProcessId) && dwProcessId) {
					VERIFY(::AllowSetForegroundWindow(dwProcessId));
				} else {
					ASSERT(FALSE);
				}

				if (!(m_s.nCLSwitches & CLSW_MINIMIZED) && IsIconic(hWnd)) {
					ShowWindow(hWnd, SW_RESTORE);
				}

				BOOL bDataIsSent{ static_cast<BOOL>(TRUE) };

				std::thread sendThread { std::thread([this, hWnd] { SendCommandLine(hWnd); }) };
				if (::WaitForSingleObject(sendThread.native_handle(), 5000) == WAIT_TIMEOUT) { // 5 seconds should be enough to send data
					bDataIsSent = FALSE;
					sendThread.detach();
				}

				if (sendThread.joinable()) {
					sendThread.join();
				}

				if (bDataIsSent) {
					m_mutexOneInstance.Close();
					return FALSE;
				}
			}
		}
	}

	// read settings
	m_s.LoadSettings();

	if (!__super::InitInstance()) {
		AfxMessageBox(L"InitInstance failed!");
		return FALSE;
	}

	CString appSavePath;
	GetAppSavePath(appSavePath);

	if (m_Profile.GetSettingsLocation() != SETS_PROGRAMDIR) {
		CRegKey key;
		if (ERROR_SUCCESS == key.Create(HKEY_LOCAL_MACHINE, L"Software\\MPC-BE")) {
			const CString path{ GetProgramPath() };
			key.SetStringValue(L"ExePath", path);
		}

		// checking for the existence of the Shader and Shaders11 folders
		const BOOL bShaderDirExists{ static_cast<BOOL>(::PathFileExistsW(appSavePath + L"Shaders")) };
		const BOOL bShader11DirExists{ static_cast<BOOL>(::PathFileExistsW(appSavePath + L"Shaders11")) };

		// restore shaders if the shader folders is missing only, existing folders do not overwrite
		if (!bShaderDirExists || !bShader11DirExists) {
			if (!::PathFileExistsW(appSavePath)) {
				EXECUTE_ASSERT(::CreateDirectoryW(appSavePath, nullptr));
			}

			PWSTR pathProgramData{ nullptr };
			::SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &pathProgramData);
			const CString appStorage{ CStringW(pathProgramData) + L"\\MPC-BE\\" };
			::CoTaskMemFree(pathProgramData);

			if (!bShaderDirExists) {
				hr = ShellFileOperation(appStorage + L"Shaders", appSavePath, nullptr, FO_COPY, FOF_NO_UI);
				if (SUCCEEDED(hr)) {
					DLog(L"CMPlayerCApp::InitInstance(): default Shaders folder restored");
				} else {
					DLog(L"CMPlayerCApp::InitInstance(): default Shaders folder are not copied. Error: %s", HR2Str(hr));
				}
			}

			if (!bShader11DirExists) {
				hr = ShellFileOperation(appStorage + L"Shaders11", appSavePath, nullptr, FO_COPY, FOF_NO_UI);
				if (SUCCEEDED(hr)) {
					DLog(L"CMPlayerCApp::InitInstance(): default Shaders11 folder restored");
				} else {
					DLog(L"CMPlayerCApp::InitInstance(): default Shaders11 folder are not copied. Error: %s", HR2Str(hr));
				}
			}
		}
	}

	m_HistoryFile.SetFilename(appSavePath + MPC_HISTORY_FILENAME);
	{
		const unsigned n{ static_cast<unsigned>(m_HistoryFile.GetSessionsCount()) };
		if (m_s.nHistoryEntriesMax < n) {
			m_s.nHistoryEntriesMax = std::clamp(RoundUp(n, 100), 100u, 900u);
		}
	}
	m_HistoryFile.SetMaxCount(m_s.nHistoryEntriesMax);
	m_FavoritesFile.SetFilename(appSavePath + MPC_FAVORITES_FILENAME);

	AfxEnableControlContainer();

	CMainFrame* const pFrame{ DNew CMainFrame };
	m_pMainWnd = pFrame;
	if (!pFrame->LoadFrame(IDR_MAINFRAME, WS_OVERLAPPEDWINDOW | FWS_ADDTOTITLE, nullptr, nullptr)) {
		AfxMessageBox(L"CMainFrame::LoadFrame failed!");
		return FALSE;
	}
	pFrame->RestoreControlBars();

	const auto ptLastWindowPos{ m_s.ptLastWindowPos };
	const auto szLastWindowSize{ m_s.szLastWindowSize };
	const auto nLastWindowType{ m_s.nLastWindowType };

	pFrame->SetDefaultWindowRect((m_s.nCLSwitches & CLSW_MONITOR) ? m_s.iMonitor : 0, !SysVersion::IsWin10orLater());
	pFrame->SetDefaultFullscreenState();
	pFrame->SetIcon(AfxGetApp()->LoadIconW(IDR_MAINFRAME), TRUE);
	pFrame->DragAcceptFiles();
	pFrame->ShowWindow((m_s.nCLSwitches& CLSW_MINIMIZED) ? SW_SHOWMINIMIZED : SW_SHOW);

	if (SysVersion::IsWin10orLater()) {
		m_s.ptLastWindowPos = ptLastWindowPos;
		m_s.szLastWindowSize = szLastWindowSize;
		m_s.nLastWindowType = nLastWindowType;

		pFrame->SetDefaultWindowRect((m_s.nCLSwitches & CLSW_MONITOR) ? m_s.iMonitor : 0, true);
	}

	pFrame->UpdateWindow();
	pFrame->m_hAccelTable = m_s.hAccel;
	m_s.WinLircClient.SetHWND(m_pMainWnd->m_hWnd);
	if (m_s.bWinLirc) {
		m_s.WinLircClient.Connect(m_s.strWinLircAddr);
	}

	if (m_s.bUpdaterAutoCheck && m_s.slFiles.empty() && !m_s.fLaunchfullscreen) {
		if (UpdateChecker::IsTimeToAutoUpdate(m_s.nUpdaterDelay, m_s.tUpdaterLastCheck)) {
			UpdateChecker::CheckForUpdate(true);
		}
	}

	SendCommandLine(m_pMainWnd->m_hWnd);
	RegisterHotkeys();

	pFrame->SetFocus();

	// set HIGH I/O Priority for better playback perfomance
	if (m_hNTDLL) {
		using FUNC_NTSETINFORMATIONPROCESS = NTSTATUS (WINAPI *)(HANDLE, ULONG, PVOID, ULONG);
		const FUNC_NTSETINFORMATIONPROCESS NtSetInformationProcess{ reinterpret_cast<FUNC_NTSETINFORMATIONPROCESS>(::GetProcAddress(m_hNTDLL, "NtSetInformationProcess")) };

		if (NtSetInformationProcess && SetPrivilege(SE_INC_BASE_PRIORITY_NAME)) {
			ULONG IoPriority{ 3U };
			const ULONG ProcessIoPriority{ 0x21U };
			[[maybe_unused]] NTSTATUS NtStatus{ NtSetInformationProcess(::GetCurrentProcess(), ProcessIoPriority, &IoPriority, sizeof(ULONG)) };
			DLog(L"Set I/O Priority - %d", NtStatus);
		}
	}

	m_mutexOneInstance.Release();

	return TRUE;
}

[[nodiscard]] UINT CMPlayerCApp::GetRemoteControlCodeMicrosoft([[maybe_unused]] const UINT nInputcode, const HRAWINPUT hRawInput) {
	UINT dwSize{ 0U };
	BYTE* pRawBuffer{ nullptr };
	UINT nMceCmd{ 0U };

	// Support for MCE remote control
	GetRawInputData(hRawInput, RID_INPUT, nullptr, &dwSize, sizeof(RAWINPUTHEADER));
	if (dwSize > 0) {
		pRawBuffer = DNew BYTE[dwSize];
		if (GetRawInputData(hRawInput, RID_INPUT, pRawBuffer, &dwSize, sizeof(RAWINPUTHEADER)) != -1) {
			RAWINPUT* const raw{ reinterpret_cast<RAWINPUT*>(const_cast<void*>(static_cast<const void*>(pRawBuffer))) };
			if (raw->header.dwType == RIM_TYPEHID) {
				nMceCmd = 0x10000 + (raw->data.hid.bRawData[1] | raw->data.hid.bRawData[2] << 8);
			}
		}
		delete [] pRawBuffer;
	}

	return nMceCmd;
}

[[nodiscard]] UINT CMPlayerCApp::GetRemoteControlCodeSRM7500([[maybe_unused]] const UINT nInputcode, const HRAWINPUT hRawInput) {
	UINT dwSize{ 0U };
	BYTE* pRawBuffer{ nullptr };
	UINT nMceCmd{ 0U };

	GetRawInputData(hRawInput, RID_INPUT, nullptr, &dwSize, sizeof(RAWINPUTHEADER));
	if (dwSize > 21) {
		pRawBuffer = DNew BYTE[dwSize];
		if (GetRawInputData(hRawInput, RID_INPUT, pRawBuffer, &dwSize, sizeof(RAWINPUTHEADER)) != -1) {
			RAWINPUT* const raw{ reinterpret_cast<RAWINPUT*>(const_cast<void*>(static_cast<const void*>(pRawBuffer))) };

			// data.hid.bRawData[21] set to one when key is pressed
			if ((raw->header.dwType == RIM_TYPEHID) && (raw->data.hid.bRawData[21] == 1)) {
				// data.hid.bRawData[21] has keycode
				switch (raw->data.hid.bRawData[20]) {
					case 0x0033 :
						nMceCmd = MCE_DETAILS;
						break;
					case 0x0022 :
						nMceCmd = MCE_GUIDE;
						break;
					case 0x0036 :
						nMceCmd = MCE_MYTV;
						break;
					case 0x0026 :
						nMceCmd = MCE_RECORDEDTV;
						break;
					case 0x0005 :
						nMceCmd = MCE_RED;
						break;
					case 0x0002 :
						nMceCmd = MCE_GREEN;
						break;
					case 0x0045 :
						nMceCmd = MCE_YELLOW;
						break;
					case 0x0046 :
						nMceCmd = MCE_BLUE;
						break;
					case 0x000A :
						nMceCmd = MCE_MEDIA_PREVIOUSTRACK;
						break;
					case 0x004A :
						nMceCmd = MCE_MEDIA_NEXTTRACK;
						break;
				}
			}
		}
		delete [] pRawBuffer;
	}

	return nMceCmd;
}

void CMPlayerCApp::RegisterHotkeys() {
	UINT nInputDeviceCount{ 0U }, nErrCode;
	RID_DEVICE_INFO deviceInfo;
	std::array<RAWINPUTDEVICE, 3U> MCEInputDevice{{
		// usUsagePage  usUsage  dwFlags  hwndTarget
		{  0xFFBC,      0x88,    0,       nullptr},
		{  0x000C,      0x01,    0,       nullptr},
		{  0x000C,      0x80,    0,       nullptr}
	}};

	// Register MCE Remote Control raw input
	for (unsigned int i{ 0U }; i<std::size(MCEInputDevice); ++i) {
		MCEInputDevice[i].hwndTarget = m_pMainWnd->m_hWnd;
	}

	// Get the size of the device list
	nErrCode = GetRawInputDeviceList(nullptr, &nInputDeviceCount, sizeof(RAWINPUTDEVICELIST));
	if ((nErrCode == static_cast<UINT>(-1)) || !nInputDeviceCount) {
		ASSERT(nErrCode != static_cast<UINT>(-1));
		return;
	}

	const auto inputDeviceList{ std::make_unique<RAWINPUTDEVICELIST[]>(nInputDeviceCount) };

	nErrCode = GetRawInputDeviceList(inputDeviceList.get(), &nInputDeviceCount, sizeof(RAWINPUTDEVICELIST));
	if (nErrCode == static_cast<UINT>(-1)) {
		ASSERT(FALSE);
		return;
	}

	for (UINT i{ 0U }; i<nInputDeviceCount; ++i) {
		UINT nTemp{ static_cast<UINT>(deviceInfo.cbSize = sizeof(deviceInfo)) };

		if (GetRawInputDeviceInfoW(inputDeviceList[i].hDevice, RIDI_DEVICEINFO, &deviceInfo, &nTemp) > 0) {
			if ((deviceInfo.hid.dwVendorId == 0x00000471) &&  (// Philips HID vendor id
				deviceInfo.hid.dwProductId == 0x00000617)) { // IEEE802.15.4 RF Dongle (SRM 7500)
				MCEInputDevice[0].usUsagePage = deviceInfo.hid.usUsagePage;
				MCEInputDevice[0].usUsage = deviceInfo.hid.usUsage;
				GetRemoteControlCode = GetRemoteControlCodeSRM7500;
			}
		}
	}

	RegisterRawInputDevices(MCEInputDevice.data(), std::size(MCEInputDevice), sizeof(RAWINPUTDEVICE));

	if (m_s.bGlobalMedia) {
		for (const auto& wc : m_s.wmcmds) {
			if (wc.appcmd != 0) {
				const UINT vkappcmd{ static_cast<UINT>(GetVKFromAppCommand(wc.appcmd)) };
				if (vkappcmd > 0) {
					::RegisterHotKey(m_pMainWnd->m_hWnd, wc.appcmd, 0, vkappcmd);
				}
			}
		}
	}
}

void CMPlayerCApp::UnregisterHotkeys() {
	if (m_s.bGlobalMedia) {
		for (const auto& wc : m_s.wmcmds) {
			if (wc.appcmd != 0) {
				::UnregisterHotKey(m_pMainWnd->m_hWnd, wc.appcmd);
			}
		}
	}
}

[[nodiscard]] UINT CMPlayerCApp::GetVKFromAppCommand(const UINT nAppCommand) const {
	switch (nAppCommand) {
		case APPCOMMAND_BROWSER_BACKWARD:    return VK_BROWSER_BACK;
		case APPCOMMAND_BROWSER_FORWARD:     return VK_BROWSER_FORWARD;
		case APPCOMMAND_BROWSER_REFRESH:     return VK_BROWSER_REFRESH;
		case APPCOMMAND_BROWSER_STOP:        return VK_BROWSER_STOP;
		case APPCOMMAND_BROWSER_SEARCH:      return VK_BROWSER_SEARCH;
		case APPCOMMAND_BROWSER_FAVORITES:   return VK_BROWSER_FAVORITES;
		case APPCOMMAND_BROWSER_HOME:        return VK_BROWSER_HOME;
		case APPCOMMAND_VOLUME_MUTE:         return VK_VOLUME_MUTE;
		case APPCOMMAND_VOLUME_DOWN:         return VK_VOLUME_DOWN;
		case APPCOMMAND_VOLUME_UP:           return VK_VOLUME_UP;
		case APPCOMMAND_MEDIA_NEXTTRACK:     return VK_MEDIA_NEXT_TRACK;
		case APPCOMMAND_MEDIA_PREVIOUSTRACK: return VK_MEDIA_PREV_TRACK;
		case APPCOMMAND_MEDIA_STOP:          return VK_MEDIA_STOP;
		case APPCOMMAND_MEDIA_PLAY_PAUSE:    return VK_MEDIA_PLAY_PAUSE;
		case APPCOMMAND_LAUNCH_MAIL:         return VK_LAUNCH_MAIL;
		case APPCOMMAND_LAUNCH_MEDIA_SELECT: return VK_LAUNCH_MEDIA_SELECT;
		case APPCOMMAND_LAUNCH_APP1:         return VK_LAUNCH_APP1;
		case APPCOMMAND_LAUNCH_APP2:         return VK_LAUNCH_APP2;
	}

	return 0;
}

[[nodiscard]] int CMPlayerCApp::ExitInstance() {
	if (m_s.bResetSettings) {
		ClearSettings();
		::ShellExecuteW(nullptr, L"open", GetProgramPath(), nullptr, nullptr, SW_SHOWNORMAL);
	} else {
		if (m_bRunAdmin) {
			m_s.SaveFormats();
		} else {
			m_s.SaveSettings();
		}
	}

	OleUninitialize();

	return CWinApp::ExitInstance();
}

/////////////////////////////////////////////////////////////////////////////
// CMPlayerCApp message handlers
// App command to run the dialog

void CMPlayerCApp::OnAppAbout() {
	CAboutDlg aboutDlg;
	aboutDlg.DoModal();
}

void CMPlayerCApp::OnFileExit() {
	OnAppExit();
}

// CRemoteCtrlClient

CRemoteCtrlClient::CRemoteCtrlClient()
{
}

void CRemoteCtrlClient::SetHWND(const HWND hWnd) {
	CAutoLock cAutoLock(&m_csLock);

	m_pWnd = CWnd::FromHandle(hWnd);
}

void CRemoteCtrlClient::Connect(const CString addr) {
	CAutoLock cAutoLock(&m_csLock);

	if ((m_nStatus == CONNECTING) && (m_addr == addr)) {
		DLog(L"CRemoteCtrlClient (Connect): already connecting to %s", addr);
		return;
	}

	if ((m_nStatus == CONNECTED) && (m_addr == addr)) {
		DLog(L"CRemoteCtrlClient (Connect): already connected to %s", addr);
		return;
	}

	m_nStatus = CONNECTING;

	DLog(L"CRemoteCtrlClient (Connect): connecting to %s", addr);

	Close();

	Create();

	const CString ip{ addr.Left(addr.Find(':')+1).TrimRight(':') };
	const int port{ static_cast<int>(std::wcstol(addr.Mid(addr.Find(':')+1), nullptr, 10)) };

	__super::Connect(ip, port);

	m_addr = addr;
}

void CRemoteCtrlClient::DisConnect() {
	CAutoLock cAutoLock(&m_csLock);

	ShutDown(2);
	Close();
}

void CRemoteCtrlClient::OnConnect(const int nErrorCode) {
	CAutoLock cAutoLock(&m_csLock);

	m_nStatus = (nErrorCode == 0 ? CONNECTED : DISCONNECTED);

	DLog(L"CRemoteCtrlClient (OnConnect): %d", nErrorCode);
}

void CRemoteCtrlClient::OnClose(const int nErrorCode) {
	CAutoLock cAutoLock(&m_csLock);

	if ((m_hSocket != INVALID_SOCKET) && (m_nStatus == CONNECTED)) {
		DLog(L"CRemoteCtrlClient (OnClose): connection lost");
	}

	m_nStatus = DISCONNECTED;

	DLog(L"CRemoteCtrlClient (OnClose): %d", nErrorCode);
}

void CRemoteCtrlClient::OnReceive(const int nErrorCode) {
	if ((nErrorCode != 0) || !m_pWnd) {
		return;
	}

	CStringA str;
	const int ret{ static_cast<int>(Receive(str.GetBuffer(256), 255, 0)) };
	if (ret <= 0) {
		return;
	}
	str.ReleaseBuffer(ret);

	DLog(L"CRemoteCtrlClient (OnReceive): %s", CString(str));

	OnCommand(str);

	__super::OnReceive(nErrorCode);
}

void CRemoteCtrlClient::ExecuteCommand(const CStringA cmd, const int repcnt) {
	CStringA cmdValue{ cmd };
	cmdValue.Trim();
	if (cmdValue.IsEmpty()) {
		return;
	}
	cmdValue.Replace(' ', '_');

	CAppSettings& s{ AfxGetAppSettings() };

	for (const auto& wc : s.wmcmds) {
		CStringA name{ TToA(wc.GetName()) };
		name.Replace(' ', '_');
		if ((((repcnt == 0) && (wc.rmrepcnt == 0)) || ((wc.rmrepcnt > 0) && ((repcnt%wc.rmrepcnt) == 0)))
				&& (!name.CompareNoCase(cmdValue) || !wc.rmcmd.CompareNoCase(cmdValue) || (wc.cmd == static_cast<WORD>(std::strtol(cmdValue, nullptr, 10))))) {
			CAutoLock cAutoLock(&m_csLock);
			DLog(L"CRemoteCtrlClient (calling command): %s", wc.GetName());
			m_pWnd->SendMessageW(WM_COMMAND, wc.cmd);
			break;
		}
	}
}

// CWinLircClient

CWinLircClient::CWinLircClient()
{
}

void CWinLircClient::OnCommand(const CStringA str) {
	DLog(L"CWinLircClient (OnCommand): %s", CString(str));

	int i{ 0 }, j{ 0 }, repcnt{ 0 };
	for (CStringA token{ str.Tokenize(" ", i) };
			!token.IsEmpty();
			token = str.Tokenize(" ", i), ++j) {
		if (j == 1) {
			repcnt = std::strtol(token, nullptr, 16);
		} else if (j == 2) {
			ExecuteCommand(token, repcnt);
		}
	}
}

void CMPlayerCApp::OnHelpShowcommandlineswitches() {
	ShowCmdlnSwitches();
}

LRESULT CALLBACK RTLWindowsLayoutCbtFilterHook(const int code, const WPARAM wParam, const LPARAM lParam)
{
	if (code == HCBT_CREATEWND)
	{
		//LPCREATESTRUCT lpcs = ((LPCBT_CREATEWND)lParam)->lpcs;

		//if ((lpcs->style & WS_CHILD) == 0)
		//	lpcs->dwExStyle |= WS_EX_LAYOUTRTL;	// doesn't seem to have any effect, but shouldn't hurt

		const HWND hWnd{ reinterpret_cast<HWND>(wParam) };
		if ((GetWindowLongPtrW(hWnd, GWL_STYLE) & WS_CHILD) == 0) {
			SetWindowLongPtrW(hWnd, GWL_EXSTYLE, GetWindowLongPtrW(hWnd, GWL_EXSTYLE) | WS_EX_LAYOUTRTL);
		}
	}
	return CallNextHookEx(nullptr, code, wParam, lParam);
}

[[nodiscard]] CString CMPlayerCApp::GetSatelliteDll(const int nLanguage) {
	CString path{ GetProgramDir() };

	if ((nLanguage < 0) || (nLanguage >= languageResourcesCount) || (languageResources[nLanguage].resourceID == ID_LANGUAGE_ENGLISH)) {
		path.Empty();
	} else {
		path.AppendFormat(L"Lang\\mpcresources.%s.dll", languageResources[nLanguage].strcode);
	}

	return path;
}

[[nodiscard]] int CMPlayerCApp::GetLanguageIndex(const UINT resID) {
	for (std::size_t i{ 0U }; i < languageResourcesCount; ++i) {
		if (resID == languageResources[i].resourceID) {
			return i;
		}
	}
	return -1;
}

[[nodiscard]] int CMPlayerCApp::GetLanguageIndex(const CString langcode) {
	for (std::size_t i{ 0U }; i < languageResourcesCount; ++i) {
		if (langcode == languageResources[i].strcode) {
			return i;
		}
	}
	return -1;
}

[[nodiscard]] int CMPlayerCApp::GetDefLanguage() {
	const LANGID userlangID{ ::GetUserDefaultUILanguage() };
	for (std::size_t i{ 0U }; i < languageResourcesCount; ++i) {
		if (userlangID == languageResources[i].localeID) {
			return static_cast<int>(i);
		}
	}
	return GetLanguageIndex(ID_LANGUAGE_ENGLISH);
}

void CMPlayerCApp::SetLanguage(const int nLanguage, const bool bSave/* = true*/)
{
	CAppSettings& s{ AfxGetAppSettings() };
	HMODULE hMod{ nullptr };

	const CString strSatellite{ GetSatelliteDll(nLanguage) };
	if (!strSatellite.IsEmpty()) {
		const FileVersion::Ver SatVersion{ FileVersion::GetVer(strSatellite) };
		if (SatVersion.value != 0) {
			if (SatVersion.value == FileVersion::Ver(MPC_VERSION_FULL_NUM).value) {
				hMod = ::LoadLibraryW(strSatellite);
				if (bSave) {
					s.iLanguage = nLanguage;
				}
			} else {
				// Dark-theme this box (it fires during early startup, before the persistent message-box
				// hook is installed in CMainFrame::OnCreate, so the RAII guard installs a scoped one).
				DarkTheme::CDarkMessageBoxHook mbHook;
				// This message should stay in English!
				MessageBoxW(nullptr, L"Your language pack will not work with this version. Please download a compatible one from the MPC-BE homepage.",
					L"MPC-BE", MB_OK);
			}
		}
	} else if (bSave && (nLanguage == GetLanguageIndex(ID_LANGUAGE_ENGLISH))) {
		s.iLanguage = nLanguage;
	}

	s.iCurrentLanguage = nLanguage;

	// In case no dll was loaded, load the English translation from the executable
	if (hMod == nullptr) {
		hMod = AfxGetApp()->m_hInstance;
		s.iCurrentLanguage = CMPlayerCApp::GetLanguageIndex(ID_LANGUAGE_ENGLISH);
	}
	// In case a dll was loaded, check if some special action is needed
	else if (nLanguage == GetLanguageIndex(ID_LANGUAGE_HEBREW)) {
		// Hebrew needs the RTL flag.
		SetProcessDefaultLayout(LAYOUT_RTL);
		SetWindowsHookExW(WH_CBT, RTLWindowsLayoutCbtFilterHook, nullptr, ::GetCurrentThreadId());
	}

	// Free the old resource if it was a dll
	if (AfxGetResourceHandle() != AfxGetApp()->m_hInstance) {
		::FreeLibrary(AfxGetResourceHandle());
	}

	// Set the new resource
	AfxSetResourceHandle(hMod);
}

void CMPlayerCApp::RunAsAdministrator(const LPCWSTR strCommand, const LPCWSTR strArgs, const bool bWaitProcess) {
	SHELLEXECUTEINFOW execinfo;
	std::memset(&execinfo, 0, sizeof(execinfo));
	execinfo.lpFile			= strCommand;
	execinfo.cbSize			= sizeof(execinfo);
	execinfo.lpVerb			= L"runas";
	execinfo.fMask			= SEE_MASK_NOCLOSEPROCESS;
	execinfo.nShow			= SW_SHOWDEFAULT;
	execinfo.lpParameters	= strArgs;

	ShellExecuteExW(&execinfo);

	if (bWaitProcess) {
		::WaitForSingleObject(execinfo.hProcess, INFINITE);
	}
}

[[nodiscard]] CRenderersSettings& GetRenderersSettings() {
	return AfxGetAppSettings().m_VRSettings;
}

#if _MSC_PLATFORM_TOOLSET > 143 && (defined(_M_X64) || defined(_M_AMD64))
// Win7 compat shim: VS 2026 toolset links CreateFile2 (Win8+) through std::filesystem, which breaks loading on Win7.
// We provide the import symbol ourselves and fall back to CreateFileW.

using CreateFile2_t = HANDLE(WINAPI*)(LPCWSTR, DWORD, DWORD, DWORD, LPCREATEFILE2_EXTENDED_PARAMETERS);

static HANDLE WINAPI CreateFile2_Wrapper(const LPCWSTR lpFileName, const DWORD dwDesiredAccess, const DWORD dwShareMode,
										 const DWORD dwCreationDisposition, const LPCREATEFILE2_EXTENDED_PARAMETERS pCreateExParams)
{
	static CreateFile2_t realCreateFile2{ reinterpret_cast<CreateFile2_t>(::GetProcAddress(::GetModuleHandleW(L"kernel32.dll"), "CreateFile2")) };
	if (realCreateFile2) {
		return realCreateFile2(lpFileName, dwDesiredAccess, dwShareMode,
							   dwCreationDisposition, pCreateExParams);
	} else {
		DWORD dwFlagsAndAttributes{ 0U };
		LPSECURITY_ATTRIBUTES lpSecurityAttributes{ nullptr };
		HANDLE hTemplateFile{ nullptr };

		if (pCreateExParams) {
			if (pCreateExParams->dwSize < sizeof(*pCreateExParams)) {
				::SetLastError(ERROR_INVALID_PARAMETER);
				return INVALID_HANDLE_VALUE;
			}

			dwFlagsAndAttributes = pCreateExParams->dwFileAttributes | pCreateExParams->dwFileFlags;

			if (pCreateExParams->dwSecurityQosFlags != 0) {
				dwFlagsAndAttributes |= SECURITY_SQOS_PRESENT | pCreateExParams->dwSecurityQosFlags;
			}

			lpSecurityAttributes = pCreateExParams->lpSecurityAttributes;
			hTemplateFile = pCreateExParams->hTemplateFile;
		}

		return ::CreateFileW(lpFileName, dwDesiredAccess, dwShareMode, lpSecurityAttributes, dwCreationDisposition, dwFlagsAndAttributes, hTemplateFile);
	}
}

extern "C" CreateFile2_t __imp_CreateFile2 { &CreateFile2_Wrapper };
#endif
