/*
 * (C) 2024 see Authors.txt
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

//
// COpenFileDialog
//

class COpenFileDialog : public CFileDialog
{
	DECLARE_DYNAMIC(COpenFileDialog)

private:
	using CFileDialog::GetStartPosition;
	using CFileDialog::GetNextPathName;

	CStringW m_strInitialDir;
	CStringW m_strFileBuffer;

public:
	explicit COpenFileDialog(
		const LPCWSTR lpszDefExt = nullptr,
		const LPCWSTR lpszFileName = nullptr,
		const DWORD dwFlags = OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT,
		const LPCWSTR lpszFilter = nullptr,
		CWnd* const pParentWnd = nullptr);
	virtual ~COpenFileDialog() = default;

	// Returns the file path selected for opening. Long paths are supported.
	// PS: parent CFileDialog::GetPathName does not work for long paths.
	[[nodiscard]] CStringW GetPathName();

	// Returns the file paths selected for opening. Long paths are supported.
	// PS: parent CFileDialog::GetNextPathName does not work for long paths.
	void GetFilePaths(std::list<CStringW>& filepaths);
};

//
// CSaveFileDialog
//

class CSaveFileDialog : public CFileDialog
{
	DECLARE_DYNAMIC(CSaveFileDialog)

private:
	CStringW m_strInitialDir;

public:
	explicit CSaveFileDialog(
		const LPCWSTR lpszDefExt = nullptr,
		const LPCWSTR lpszFileName = nullptr,
		const DWORD dwFlags = OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT,
		const LPCWSTR lpszFilter = nullptr,
		CWnd* const pParentWnd = nullptr);
	virtual ~CSaveFileDialog() = default;

	// Returns the file path selected for saving. Long paths are supported.
	// PS: parent CFileDialog::GetPathName does not work for long paths.
	[[nodiscard]] CStringW GetPathName();
};
