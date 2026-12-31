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

#include "stdafx.h"
#include <cstddef>

#include "MultiFiles.h"

CMultiFiles::CMultiFiles()
{
}

CMultiFiles::~CMultiFiles()
{
	Close();
}

[[nodiscard]] BOOL CMultiFiles::Open(const LPCWSTR lpszFileName) {
	Reset();
	m_strFiles.emplace_back(lpszFileName);

	return OpenPart(0);
}

[[nodiscard]] BOOL CMultiFiles::OpenFiles(CHdmvClipInfo::CPlaylist& files) {
	LARGE_INTEGER llSize{};
	std::size_t         nPart{ 0U };
	REFERENCE_TIME rtDur{ 0 };

	Reset();

	for (const auto& Item : files) {
		m_strFiles.emplace_back(Item.m_strFileName);
		if (!OpenPart(nPart)) {
			return false;
		}

		llSize.QuadPart = 0;
		::GetFileSizeEx(m_hFile, &llSize);
		m_llTotalLength += llSize.QuadPart;
		m_FilesSize.emplace_back(llSize.QuadPart);

		m_rtPtsOffsets.emplace_back((Item.m_rtStartTime - Item.m_rtIn) + files.begin()->m_rtIn);
		rtDur += Item.Duration();
		++nPart;
	}

	if (files.size() > 1U) {
		ClosePart();
	}

	return TRUE;
}

[[nodiscard]] ULONGLONG CMultiFiles::Seek(const LONGLONG lOff, const UINT nFrom) {
	LARGE_INTEGER llNewPos{};
	LARGE_INTEGER llOff{};

	if (m_strFiles.size() == 1U) {
		llOff.QuadPart = lOff;
		if (!::SetFilePointerEx(m_hFile, llOff, &llNewPos, nFrom)) {
			if (Reopen()) {
				::SetFilePointerEx(m_hFile, llOff, &llNewPos, nFrom);
			}
		}

		return llNewPos.QuadPart;
	} else {
		const LONGLONG lAbsolutePos{ static_cast<LONGLONG>(GetAbsolutePosition(lOff, nFrom)) };
		std::size_t   nNewPart{ 0U };
		LONGLONG llSum{ 0 };

		while (m_FilesSize[nNewPart] + llSum <= lAbsolutePos) {
			llSum += m_FilesSize[nNewPart];
			++nNewPart;
		}

		OpenPart(nNewPart);
		llOff.QuadPart = lAbsolutePos - llSum;
		if (!::SetFilePointerEx(m_hFile, llOff, &llNewPos, FILE_BEGIN)) {
			if (Reopen()) {
				::SetFilePointerEx(m_hFile, llOff, &llNewPos, FILE_BEGIN);
			}
		}

		return llSum + llNewPos.QuadPart;
	}
}

[[nodiscard]] ULONGLONG CMultiFiles::GetLength() {
	if (m_strFiles.size() == 1U) {
		LARGE_INTEGER llSize{};
		if (!::GetFileSizeEx(m_hFile, &llSize)) {
			if (Reopen()) {
				::GetFileSizeEx(m_hFile, &llSize);
			}
		}
		return llSize.QuadPart;
	} else {
		return m_llTotalLength;
	}
}

[[nodiscard]] UINT CMultiFiles::Read(BYTE* const lpBuf, const UINT nCount, DWORD& dwError){
	if (m_hFile == INVALID_HANDLE_VALUE) {
		dwError = ERROR_INVALID_HANDLE;
		return 0;
	}

	dwError         = ERROR_SUCCESS;
	DWORD dwRead{ 0U };
	std::size_t nCurPart{ 0U };
	BYTE* buf{ lpBuf };

	do {
		LARGE_INTEGER llNoMove{};
		LARGE_INTEGER llCurPos{};
		::SetFilePointerEx(m_hFile, llNoMove, &llCurPos, FILE_CURRENT);

again:
		DWORD nNumberOfBytesRead{ 0U };
		if (!::ReadFile(m_hFile, buf, nCount - dwRead, &nNumberOfBytesRead, nullptr)) {
			if (Reopen(&dwError)) {
				LARGE_INTEGER llNewPos{};
				if (::SetFilePointerEx(m_hFile, llCurPos, &llNewPos, FILE_BEGIN) && (llCurPos.QuadPart == llNewPos.QuadPart)) {
					goto again;
				}
			}

			break;
		}

		dwRead   += nNumberOfBytesRead;
		nCurPart = m_nCurPart;

		if ((dwRead != nCount) && ((nCurPart == SIZE_T_MAX) || (nCurPart < m_strFiles.size() - 1))) {
			OpenPart(nCurPart + 1);
			buf += dwRead;
		}
	} while ((nCount != dwRead) && ((nCurPart == SIZE_T_MAX) || (nCurPart < m_strFiles.size() - 1)));

	return dwRead;
}

void CMultiFiles::Close() {
	ClosePart();
	Reset();
}

[[nodiscard]] BOOL CMultiFiles::OpenPart(const std::size_t nPart) {
	if (m_nCurPart == nPart) {
		return TRUE;
	} else {
		ClosePart();

		const CString& lpFileName{ m_strFiles[nPart] };
		m_hFile = ::CreateFileW(lpFileName, GENERIC_READ, FILE_SHARE_DELETE | FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
		if (m_hFile != INVALID_HANDLE_VALUE) {
			m_nCurPart = nPart;
			if (m_pCurrentPTSOffset) {
				*m_pCurrentPTSOffset = m_rtPtsOffsets[nPart];
			}
		}

		return (m_hFile != INVALID_HANDLE_VALUE);
	}
}

void CMultiFiles::ClosePart() {
	if (m_hFile != INVALID_HANDLE_VALUE) {
		::CloseHandle(m_hFile);
		m_hFile    = INVALID_HANDLE_VALUE;
		m_nCurPart = SIZE_T_MAX;
	}
}

void CMultiFiles::Reset() {
	m_strFiles.clear();
	m_FilesSize.clear();
	m_rtPtsOffsets.clear();
	m_nCurPart = SIZE_T_MAX;
	m_llTotalLength = 0;
	m_pCurrentPTSOffset = nullptr;
}

BOOL CMultiFiles::Reopen(DWORD* const dwError/* = nullptr*/)
{
	const DWORD dwLastError{ static_cast<DWORD>(::GetLastError()) };
	if (dwError) {
		*dwError = dwLastError;
	}
	if (dwLastError != ERROR_SUCCESS) {
		const std::size_t nCurPart{ static_cast<std::size_t>(m_nCurPart) };
		ClosePart();
		if (OpenPart(nCurPart)) {
			return TRUE;
		}
	}

	return FALSE;
}

[[nodiscard]] LONGLONG CMultiFiles::GetAbsolutePosition(const LONGLONG lOff, const UINT nFrom) {
	LARGE_INTEGER llNoMove{};
	LARGE_INTEGER llCurPos{};

	switch (nFrom) {
		case FILE_BEGIN :
			return lOff;
		case FILE_CURRENT :
			if (!::SetFilePointerEx(m_hFile, llNoMove, &llCurPos, FILE_CURRENT)) {
				if (Reopen()) {
					::SetFilePointerEx(m_hFile, llNoMove, &llCurPos, FILE_CURRENT);
				}
			}
			return llCurPos.QuadPart + lOff;
		case FILE_END :
			return m_llTotalLength - lOff;
		default:
			return 0; // just used to quash "not all control paths return a value" warning
	}
}
