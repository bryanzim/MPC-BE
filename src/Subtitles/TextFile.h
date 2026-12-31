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

#include <afx.h>
#include <stdio.h>
#include <memory>

// https://learn.microsoft.com/en-us/windows/win32/intl/code-page-identifiers
// The windows SDK already declares the CP_ACP and CP_UTF-8 code pages.
// We declare others that we use frequently.

#ifndef CP_UTF16LE
#define CP_UTF16LE 1200
#endif

#ifndef CP_UTF16BE
#define CP_UTF16BE 1201
#endif

#ifndef CP_ASCII
#define CP_ASCII 20127
#endif

class CTextFile
{
private:
	UINT m_encoding, m_defaultencoding;
	bool m_bAutoDetectCodePage;
	int m_offset{ 0 };
	ULONGLONG m_posInFile{ 0U };
	std::unique_ptr<char[]> m_buffer;
	std::unique_ptr<WCHAR[]> m_wbuffer;
	LONGLONG m_posInBuffer{ 0 };
	LONGLONG m_nInBuffer{ 0 };

	std::unique_ptr<FILE, std::integral_constant<decltype(&fclose), &fclose>> m_pFile;
	std::unique_ptr<CStdioFile> m_pStdioFile;
	CStringW m_strFileName;

	[[nodiscard]] bool OpenFile(const LPCWSTR lpszFileName, const LPCWSTR mode);

public:
	explicit CTextFile(const UINT encoding = CP_ASCII, const UINT defaultencoding = CP_ASCII, const bool bAutoDetectCodePage = false);
	virtual ~CTextFile();

	[[nodiscard]] bool Open(const LPCWSTR lpszFileName);
	bool Save(const LPCWSTR lpszFileName, const UINT e /*= ASCII*/);
	void Close();

	[[nodiscard]] UINT GetEncoding() const;
	[[nodiscard]] bool IsUnicode() const;

	[[nodiscard]] CStringW GetFilePath() const;

	// CStdioFile

	[[nodiscard]] ULONGLONG GetPosition() const;
	[[nodiscard]] ULONGLONG GetLength() const;
	[[nodiscard]] ULONGLONG Seek(const LONGLONG lOff, const UINT nFrom);

	void WriteString(const LPCSTR lpsz/*CStringA str*/);
	void WriteString(const LPCWSTR lpsz/*CStringW str*/);
	[[nodiscard]] bool ReadString(CStringW& str);

protected:
	[[nodiscard]] bool ReopenAsText();
	[[nodiscard]] bool FillBuffer();
	[[nodiscard]] ULONGLONG GetPositionFastBuffered() const;
};

class CWebTextFile final : public CTextFile
{
	LONGLONG m_llMaxSize;
	CStringW m_tempfn;

	CStringW m_url_redirect_str;

public:
	explicit CWebTextFile(const UINT encoding = CP_ASCII, const UINT defaultencoding = CP_ASCII, const bool bAutoDetectCodePage = false, const LONGLONG llMaxSize = 1024 * 1024);
	~CWebTextFile();

	[[nodiscard]] bool Open(const LPCWSTR lpszFileName);
	void Close();

	[[nodiscard]] const CStringW& GetRedirectURL() const;
};

[[nodiscard]] extern CStringW AToT(const CStringA str);
[[nodiscard]] extern CStringA TToA(const CStringW str);
