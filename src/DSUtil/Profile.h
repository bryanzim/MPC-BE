/*
 * (C) 2018-2024 see Authors.txt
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

#include <mutex>
#include <map>

enum SettingsLocation {
	SETS_REGISTRY,
	SETS_USERPROFILE,
	SETS_PROGRAMDIR
};

class CProfile
{
private:
	std::recursive_mutex m_Mutex;

	// registry
	HKEY m_hAppRegKey{ nullptr };

	// INI file
	CStringW m_IniPath;
	bool     m_bIniProgDir{ false };
	struct KeyCmp {
		bool operator()(const CStringW& str1, const CStringW& str2) const {
			return str1.CompareNoCase(str2) < 0;
		}
	};
	// There should be a std::map here, because the sorting of the sections is important (see EnumSectionNames).
	std::map<CStringW, std::map<CStringW, CStringW, KeyCmp>, KeyCmp> m_ProfileMap;
	bool  m_bIniFirstInit{ false };
	bool  m_bIniNeedFlush{ false };
	ULONGLONG m_IniLastAccessTick{ 0U };

public:
	explicit CProfile();

private:
	[[nodiscard]] LONG OpenRegistryKey();
	// read all the fields from the ini file
	void InitIni();

public:
	[[nodiscard]] bool StoreSettingsTo(const SettingsLocation newLocation);

	[[nodiscard]] bool ReadBool(const wchar_t* const section, const wchar_t* const entry, bool&     value);
	[[nodiscard]] bool ReadInt(const wchar_t* const section, const wchar_t* const entry, int&      value);
	[[nodiscard]] bool ReadInt(const wchar_t* const section, const wchar_t* const entry, int&      value, const int lo, const int hi);
	[[nodiscard]] bool ReadUInt(const wchar_t* const section, const wchar_t* const entry, unsigned& value);
	[[nodiscard]] bool ReadUInt(const wchar_t* const section, const wchar_t* const entry, unsigned& value, const unsigned lo, const unsigned hi);
	[[nodiscard]] bool ReadInt64(const wchar_t* const section, const wchar_t* const entry, __int64&  value);
	[[nodiscard]] bool ReadInt64(const wchar_t* const section, const wchar_t* const entry, __int64&  value, const __int64 lo, const __int64 hi);
	[[nodiscard]] bool ReadDouble(const wchar_t* const section, const wchar_t* const entry, double&   value);
	[[nodiscard]] bool ReadDouble(const wchar_t* const section, const wchar_t* const entry, double&   value, const double lo, const double hi);
	[[nodiscard]] bool ReadHex32(const wchar_t* const section, const wchar_t* const entry, unsigned& value);
	[[nodiscard]] bool ReadString(const wchar_t* const section, const wchar_t* const entry, CStringW& value);
	[[nodiscard]] bool ReadBinaryOld(const wchar_t* const section, const wchar_t* const entry, BYTE** const ppdata, unsigned& nbytes);
	[[nodiscard]] bool ReadBinary(const wchar_t* const section, const wchar_t* const entry, BYTE** const ppdata, unsigned& nbytes);

	[[nodiscard]] bool WriteBool(const wchar_t* const section, const wchar_t* const entry, const bool      value);
	[[nodiscard]] bool WriteInt(const wchar_t* const section, const wchar_t* const entry, const int       value);
	[[nodiscard]] bool WriteUInt(const wchar_t* const section, const wchar_t* const entry, const unsigned  value);
	[[nodiscard]] bool WriteInt64(const wchar_t* const section, const wchar_t* const entry, const __int64   value);
	[[nodiscard]] bool WriteDouble(const wchar_t* const section, const wchar_t* const entry, const double    value);
	[[nodiscard]] bool WriteHex32(const wchar_t* const section, const wchar_t* const entry, const unsigned  value);
	[[nodiscard]] bool WriteString(const wchar_t* const section, const wchar_t* const entry, const CStringW& value);
	[[nodiscard]] bool WriteBinaryOld(const wchar_t* const section, const wchar_t* const entry, const BYTE* const pdata, const unsigned nbytes);
	[[nodiscard]] bool WriteBinary(const wchar_t* const section, const wchar_t* const entry, const BYTE* const pdata, const unsigned nbytes);

	void EnumValueNames(const wchar_t* const section, std::vector<CStringW>& valuenames);
	void EnumSectionNames(const wchar_t* const section, std::vector<CStringW>& sectionnames);

	[[nodiscard]] bool DeleteValue(const wchar_t* const section, const wchar_t* const entry);
	[[nodiscard]] bool DeleteSection(const wchar_t* const section);

	void Flush(const bool bForce);
	void Clear();

	[[nodiscard]] SettingsLocation GetSettingsLocation() const;

	[[nodiscard]] CStringW GetIniPath() const noexcept { return m_IniPath; }
};

class CModApp : public CWinApp
{
public:
	CProfile m_Profile;

private:
	// Must override GetProfile and WriteProfile functions, because it uses MFC and other MFC dependent libraries.
	[[nodiscard]] UINT GetProfileInt(const LPCTSTR lpszSection, const LPCTSTR lpszEntry, const int nDefault)override   {
		int value;
		if (m_Profile.ReadInt(lpszSection, lpszEntry, value)) {
			return value;
		}
		return nDefault;
	}
	[[nodiscard]] BOOL WriteProfileInt(const LPCTSTR lpszSection, const LPCTSTR lpszEntry, const int nValue)override   {
		return m_Profile.WriteInt(lpszSection, lpszEntry, nValue);
	}
	[[nodiscard]] CString GetProfileString(const LPCTSTR lpszSection, const LPCTSTR lpszEntry, const LPCTSTR lpszDefault = nullptr)override   {
		CString value;
		if (!m_Profile.ReadString(lpszSection, lpszEntry, value) && lpszDefault) {
			value.SetString(lpszDefault);
		}
		return value;
	}
	[[nodiscard]] BOOL WriteProfileString(const LPCTSTR lpszSection, const LPCTSTR lpszEntry, const LPCTSTR lpszValue)override   {
		if (!lpszValue) {
			if (!lpszEntry) {
				return m_Profile.DeleteSection(lpszSection);
			}
			return m_Profile.DeleteValue(lpszSection, lpszEntry);
		}
		return m_Profile.WriteString(lpszSection, lpszEntry, lpszValue);
	}
	[[nodiscard]] BOOL GetProfileBinary(const LPCTSTR lpszSection, const LPCTSTR lpszEntry, LPBYTE* const ppData, UINT* const pBytes)override   {
		if (m_Profile.ReadBinary(lpszSection, lpszEntry, ppData, *pBytes)) {
			return TRUE;
		}
		return FALSE;
	}
	[[nodiscard]] BOOL WriteProfileBinary(const LPCTSTR lpszSection, const LPCTSTR lpszEntry, const LPBYTE pData, const UINT nBytes)override   {
		return m_Profile.WriteBinary(lpszSection, lpszEntry, pData, nBytes);
	}
};

#define AfxGetProfile() static_cast<CModApp*>(AfxGetApp())->m_Profile
