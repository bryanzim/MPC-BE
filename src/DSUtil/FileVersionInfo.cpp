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
#include <cstring>

#include "FileVersionInfo.h"

CFileVersionInfo::CFileVersionInfo()
{
}

CFileVersionInfo::~CFileVersionInfo()
{
}

BOOL CFileVersionInfo::GetTranslationId(const LPVOID lpData, const UINT unBlockSize, const WORD wLangId, DWORD &dwId, const BOOL bPrimaryEnough/*= FALSE*/)
{
	LPWORD lpwData;

	for (lpwData = reinterpret_cast<LPWORD>(const_cast<void*>(static_cast<const void*>(lpData))); reinterpret_cast<LPBYTE>(const_cast<void*>(static_cast<const void*>(lpwData))) < (reinterpret_cast<LPBYTE>(const_cast<void*>(static_cast<const void*>(lpData)))) + unBlockSize; lpwData += 2) {
		if (*lpwData == wLangId) {
			dwId = *(reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(lpwData))));
			return TRUE;
		}
	}

	if (!bPrimaryEnough) {
		return FALSE;
	}

	for (lpwData = reinterpret_cast<LPWORD>(const_cast<void*>(static_cast<const void*>(lpData))); reinterpret_cast<LPBYTE>(const_cast<void*>(static_cast<const void*>(lpwData))) < (reinterpret_cast<LPBYTE>(const_cast<void*>(static_cast<const void*>(lpData)))) + unBlockSize; lpwData += 2) {
		if (((*lpwData)&0x00FF) == (wLangId&0x00FF)) {
			dwId = *(reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(lpwData))));
			return TRUE;
		}
	}

	return FALSE;
}

[[nodiscard]] BOOL CFileVersionInfo::Create(const LPCWSTR lpszFileName, VS_FIXEDFILEINFO& FileInfo) {
	FullFileInfo fullFileInfo;

	return Create(lpszFileName, FileInfo, fullFileInfo);
}

[[nodiscard]] BOOL CFileVersionInfo::Create(const LPCWSTR lpszFileName, VS_FIXEDFILEINFO& FileInfo, FullFileInfo& fullFileInfo) {
	DWORD dwHandle{ 0U };
	const DWORD dwFileVersionInfoSize{ static_cast<DWORD>(::GetFileVersionInfoSizeW(lpszFileName, &dwHandle)) };

	std::memset(&FileInfo, 0, sizeof(FileInfo));

	if (!dwFileVersionInfoSize) {
		return FALSE;
	}

	const auto lpData{ DNew BYTE[dwFileVersionInfoSize] };

	if (!lpData) {
		return FALSE;
	}

	try
	{
		if (!::GetFileVersionInfoW(lpszFileName, dwHandle, dwFileVersionInfoSize, lpData)) {
			throw FALSE;
		}

		LPVOID lpInfo;
		UINT   unInfoLen;
		if (::VerQueryValueW(lpData, L"\\", &lpInfo, &unInfoLen)) {
			ASSERT(unInfoLen == sizeof(FileInfo));
			if (unInfoLen == sizeof(FileInfo)) {
				std::memcpy(&FileInfo, lpInfo, unInfoLen);
			}
		}

		::VerQueryValueW(lpData, L"\\VarFileInfo\\Translation", &lpInfo, &unInfoLen);

		DWORD dwLangCode{ 0U };
		if (!GetTranslationId(lpInfo, unInfoLen, ::GetUserDefaultLangID(), dwLangCode, FALSE)) {
			if (!GetTranslationId(lpInfo, unInfoLen, ::GetUserDefaultLangID(), dwLangCode, TRUE)) {
				if (!GetTranslationId(lpInfo, unInfoLen, MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL), dwLangCode, TRUE)) {
					if (!GetTranslationId(lpInfo, unInfoLen, MAKELANGID(LANG_ENGLISH, SUBLANG_NEUTRAL), dwLangCode, TRUE)) {
						// use the first one we can get
						dwLangCode = *(reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(lpInfo))));
					}
				}
			}
		}

		CStringW strSubBlock;
		strSubBlock.Format(L"\\StringFileInfo\\%04X%04X\\", dwLangCode & 0x0000FFFF, (dwLangCode & 0xFFFF0000) >> 16);

		if (::VerQueryValueW(lpData, strSubBlock + L"CompanyName", &lpInfo, &unInfoLen)) {
			fullFileInfo.strCompanyName = reinterpret_cast<LPCWSTR>(const_cast<void*>(static_cast<const void*>(lpInfo)));
		}
		if (::VerQueryValueW(lpData, strSubBlock + L"FileDescription", &lpInfo, &unInfoLen)) {
			fullFileInfo.strFileDescription = reinterpret_cast<LPCWSTR>(const_cast<void*>(static_cast<const void*>(lpInfo)));
		}
		if (::VerQueryValueW(lpData, strSubBlock + L"FileVersion", &lpInfo, &unInfoLen)) {
			fullFileInfo.strFileVersion = reinterpret_cast<LPCWSTR>(const_cast<void*>(static_cast<const void*>(lpInfo)));
		}
		if (::VerQueryValueW(lpData, strSubBlock + L"InternalName", &lpInfo, &unInfoLen)) {
			fullFileInfo.strInternalName = reinterpret_cast<LPCWSTR>(const_cast<void*>(static_cast<const void*>(lpInfo)));
		}
		if (::VerQueryValueW(lpData, strSubBlock + L"LegalCopyright", &lpInfo, &unInfoLen)) {
			fullFileInfo.strLegalCopyright = reinterpret_cast<LPCWSTR>(const_cast<void*>(static_cast<const void*>(lpInfo)));
		}
		if (::VerQueryValueW(lpData, strSubBlock + L"OriginalFileName", &lpInfo, &unInfoLen)) {
			fullFileInfo.strOriginalFileName = reinterpret_cast<LPCWSTR>(const_cast<void*>(static_cast<const void*>(lpInfo)));
		}
		if (::VerQueryValueW(lpData, strSubBlock + L"ProductName", &lpInfo, &unInfoLen)) {
			fullFileInfo.strProductName = reinterpret_cast<LPCWSTR>(const_cast<void*>(static_cast<const void*>(lpInfo)));
		}
		if (::VerQueryValueW(lpData, strSubBlock + L"ProductVersion", &lpInfo, &unInfoLen)) {
			fullFileInfo.strProductVersion = reinterpret_cast<LPCWSTR>(const_cast<void*>(static_cast<const void*>(lpInfo)));
		}
		if (::VerQueryValueW(lpData, strSubBlock + L"Comments", &lpInfo, &unInfoLen)) {
			fullFileInfo.strComments = reinterpret_cast<LPCWSTR>(const_cast<void*>(static_cast<const void*>(lpInfo)));
		}
		if (::VerQueryValueW(lpData, strSubBlock + L"LegalTrademarks", &lpInfo, &unInfoLen)) {
			fullFileInfo.strLegalTrademarks = reinterpret_cast<LPCWSTR>(const_cast<void*>(static_cast<const void*>(lpInfo)));
		}
		if (::VerQueryValueW(lpData, strSubBlock + L"PrivateBuild", &lpInfo, &unInfoLen)) {
			fullFileInfo.strPrivateBuild = reinterpret_cast<LPCWSTR>(const_cast<void*>(static_cast<const void*>(lpInfo)));
		}
		if (::VerQueryValueW(lpData, strSubBlock + L"SpecialBuild", &lpInfo, &unInfoLen)) {
			fullFileInfo.strSpecialBuild = reinterpret_cast<LPCWSTR>(const_cast<void*>(static_cast<const void*>(lpInfo)));
		}

		delete[] lpData;
	}
	catch (BOOL) {
		delete[] lpData;
		return FALSE;
	}

	return TRUE;
}

/*
WORD CFileVersionInfo::GetFileVersion(int nIndex)
{
	switch(nIndex) {
		case 0:
			return (WORD)(m_FileInfo.dwFileVersionLS & 0x0000FFFF);
		case 1:
			return (WORD)((m_FileInfo.dwFileVersionLS & 0xFFFF0000) >> 16);
		case 2:
			return (WORD)(m_FileInfo.dwFileVersionMS & 0x0000FFFF);
		case 3:
			return (WORD)((m_FileInfo.dwFileVersionMS & 0xFFFF0000) >> 16);
		default:
			return 0;
	}
}

WORD CFileVersionInfo::GetProductVersion(int nIndex)
{
	switch(nIndex) {
		case 0:
			return (WORD)(m_FileInfo.dwProductVersionLS & 0x0000FFFF);
		case 1:
			return (WORD)((m_FileInfo.dwProductVersionLS & 0xFFFF0000) >> 16);
		case 2:
			return (WORD)(m_FileInfo.dwProductVersionMS & 0x0000FFFF);
		case 3:
			return (WORD)((m_FileInfo.dwProductVersionMS & 0xFFFF0000) >> 16);
		default:
			return 0;
	}
}
*/

[[nodiscard]] CStringW CFileVersionInfo::GetFileVersionEx(const LPCWSTR lpszFileName) {
	CStringW         strFileVersion;
	VS_FIXEDFILEINFO FileInfo;
	if (Create(lpszFileName, FileInfo)) {
		strFileVersion.Format(L"%d.%d.%d.%d",
							 (FileInfo.dwFileVersionMS & 0xFFFF0000) >> 16,
							 (FileInfo.dwFileVersionMS & 0x0000FFFF),
							 (FileInfo.dwFileVersionLS & 0xFFFF0000) >> 16,
							 (FileInfo.dwFileVersionLS & 0x0000FFFF));
	}

	return strFileVersion;
}

[[nodiscard]] CStringW CFileVersionInfo::GetFileVersionExShort(const LPCWSTR lpszFileName) {
	CStringW         strFileVersion;
	VS_FIXEDFILEINFO FileInfo;
	if (Create(lpszFileName, FileInfo)) {
		strFileVersion.Format(L"%d.%d.%d",
							 (FileInfo.dwFileVersionMS & 0xFFFF0000) >> 16,
							 (FileInfo.dwFileVersionMS & 0x0000FFFF),
							 (FileInfo.dwFileVersionLS & 0xFFFF0000) >> 16);
	}

	return strFileVersion;
}

[[nodiscard]] UINT64 CFileVersionInfo::GetFileVersion(const LPCWSTR lpszFileName) {
	UINT64           uFileVersion{ 0U };
	VS_FIXEDFILEINFO FileInfo;
	if (Create(lpszFileName, FileInfo)) {
		uFileVersion = (static_cast<UINT64>(FileInfo.dwFileVersionMS) << 32) | FileInfo.dwFileVersionLS;
	}

	return uFileVersion;
}
