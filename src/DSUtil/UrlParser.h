/*
 * (C) 2020-2025 see Authors.txt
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

#include <WinInet.h>

class CUrlParser
{
	CStringW m_szUrl;
	CStringW m_szSchemeName;
	CStringW m_szHostName;
	CStringW m_szUserName;
	CStringW m_szPassword;
	CStringW m_szUrlPath;
	CStringW m_szExtraInfo;

	INTERNET_PORT m_nPortNumber{ 0 };
	INTERNET_SCHEME m_nScheme{ INTERNET_SCHEME_UNKNOWN };

public:
	explicit CUrlParser() = default;
	explicit CUrlParser(const LPCWSTR lpszUrl);
	~CUrlParser() = default;

	CUrlParser(const CUrlParser&) = delete;
	CUrlParser& operator=(const CUrlParser&) = delete;

	void Clear();

	[[nodiscard]] BOOL Parse(const LPCWSTR lpszUrl);

	[[nodiscard]] LPCWSTR GetUrl() const   { return m_szUrl.GetString(); }
	[[nodiscard]] int GetUrlLength() const   { return m_szUrl.GetLength(); }
	[[nodiscard]] LPCWSTR GetExtraInfo() const   { return m_szExtraInfo.GetString(); }
	[[nodiscard]] int GetExtraInfoLength() const   { return m_szExtraInfo.GetLength(); }
	[[nodiscard]] LPCWSTR GetHostName() const   { return m_szHostName.GetString(); }
	[[nodiscard]] int GetHostNameLength() const   { return m_szHostName.GetLength(); }
	[[nodiscard]] LPCWSTR GetPassword() const   { return m_szPassword.GetString(); }
	[[nodiscard]] int GetPasswordLength() const   { return m_szPassword.GetLength(); }
	[[nodiscard]] LPCWSTR GetSchemeName() const   { return m_szSchemeName.GetString(); }
	[[nodiscard]] int GetSchemeNameLength() const   { return m_szSchemeName.GetLength(); }
	[[nodiscard]] LPCWSTR GetUrlPath() const   { return m_szUrlPath.GetString(); }
	[[nodiscard]] int GetUrlPathLength() const   { return m_szUrlPath.GetLength(); }
	[[nodiscard]] LPCWSTR GetUserName() const   { return m_szUserName.GetString(); }
	[[nodiscard]] int GetUserNameLength() const   { return m_szUserName.GetLength(); }

	[[nodiscard]] constexpr INTERNET_PORT GetPortNumber() const noexcept { return m_nPortNumber; }
	[[nodiscard]] constexpr INTERNET_SCHEME GetScheme() const noexcept { return m_nScheme; }

	[[nodiscard]] BOOL IsValid() const   { return !m_szUrl.IsEmpty(); }

	[[nodiscard]] static CStringW CombineUrl(const CStringW strBase, const CStringW& strRelative);
};
