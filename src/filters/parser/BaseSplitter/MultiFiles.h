/*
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

#include <cstddef>


#include "DSUtil/HdmvClipInfo.h"

class CMultiFiles
{
protected:
	std::vector<CString>        m_strFiles;
	std::vector<LONGLONG>       m_FilesSize;
	std::vector<REFERENCE_TIME> m_rtPtsOffsets;

	LONGLONG                    m_llTotalLength{ 0 };
	HANDLE                      m_hFile{ INVALID_HANDLE_VALUE };
	std::size_t m_nCurPart{ static_cast<std::size_t>(SIZE_T_MAX) };
	REFERENCE_TIME* m_pCurrentPTSOffset{ nullptr };

public:
	explicit CMultiFiles();
	virtual ~CMultiFiles();

	[[nodiscard]] virtual BOOL Open(const LPCWSTR lpszFileName);
	[[nodiscard]] virtual BOOL OpenFiles(CHdmvClipInfo::CPlaylist& files);

	[[nodiscard]] virtual ULONGLONG Seek(const LONGLONG lOff, const UINT nFrom);
	[[nodiscard]] virtual ULONGLONG GetLength();
	[[nodiscard]] virtual UINT Read(BYTE* const lpBuf, const UINT nCount, DWORD& dwError);
	virtual void Close();

private:
	[[nodiscard]] BOOL OpenPart(const std::size_t nPart);
	void ClosePart();
	void Reset();
	[[nodiscard]] BOOL Reopen(DWORD* const dwError = nullptr);
	[[nodiscard]] LONGLONG GetAbsolutePosition(const LONGLONG lOff, const UINT nFrom);
};
