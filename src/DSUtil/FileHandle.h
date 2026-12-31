/*
 * (C) 2011-2026 see Authors.txt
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

[[nodiscard]] CStringW GetFileName(const LPCWSTR Path);

void AddSlash(CStringW& path);
[[nodiscard]] CStringW GetAddSlash(const LPCWSTR path);

void RemoveSlash(CStringW& path);
[[nodiscard]] CStringW GetRemoveSlash(const LPCWSTR path);

void RemoveFileSpec(CStringW& path);
[[nodiscard]] CStringW GetFolderPath(const LPCWSTR path);

 // gets the file extension with a dot. can also work for URLs
[[nodiscard]] CStringW GetFileExt(const LPCWSTR Path);

// removes file extension from path
void RemoveFileExt(CStringW& Path);
// creates a new path without file extension
[[nodiscard]] CStringW GetRemoveFileExt(const LPCWSTR Path);

// replaces the extension of a file path
void RenameFileExt(CStringW& Path, const LPCWSTR newExt);
// creates a new path with a new file extension
[[nodiscard]] CStringW GetRenameFileExt(const LPCWSTR Path, const LPCWSTR newExt);

void CombineFilePath(CStringW& path, const LPCWSTR file);
[[nodiscard]] CStringW GetCombineFilePath(const LPCWSTR dir, const LPCWSTR file);

// creates a full and canonical path
[[nodiscard]] CStringW GetFullCannonFilePath(const LPCWSTR path);

[[nodiscard]] bool ConvertFileUriToPath(CStringW& uri);

void StripToRoot(CStringW& path);
[[nodiscard]] CStringW GetStripToRoot(const LPCWSTR path);

[[nodiscard]] CStringW GetCurrentDir();

[[nodiscard]] BOOL GetTemporaryFilePath(const CStringW strExtension, CStringW& strFileName);
[[nodiscard]] CStringW CompactPath(const LPCWSTR Path, const UINT cchMax);

// Get path of specified module
[[nodiscard]] CStringW GetModulePath(const HMODULE hModule);

// Get path of the executable file of the current process
[[nodiscard]] CStringW GetProgramPath();

// Get programm directory with slash
[[nodiscard]] CStringW GetProgramDir();

// Get application path from "App Paths" subkey
[[nodiscard]] CStringW GetRegAppPath(const LPCWSTR appFileName, const bool bUser);

// Searches and checks for the presence of an executable file
// in the application folder,
// in the folders described in the PATH environment variable,
// in "App paths" (if bLookAppPaths is true).
// Returns the full path to the existing executable file, otherwise an empty string.
[[nodiscard]] CStringW GetFullExePath(const CStringW exePath, const bool bLookAppPaths);

void CleanPath(CStringW& path);

[[nodiscard]] bool CFileGetStatus(const LPCWSTR lpszFileName, CFileStatus& status);

[[nodiscard]] CStringW GetDriveLabel(const WCHAR drive);

// Converts a relative directory path to an existing absolute directory path and appends it to the set.
// The '*' wildcard character is allowed in the last folder.
void AddExistDirPaths(const CStringW& curentdir, const CStringW& str, std::vector<CStringW>& existDirs);

/////

[[nodiscard]] HRESULT FileOperationDelete(const CStringW& path);

// Copy or move file.
// 'func' can be FO_MOVE or FO_COPY
[[nodiscard]] HRESULT ShellFileOperation(const LPCWSTR source, const LPCWSTR target, const UINT func, const DWORD flags);

// Copy or move file or folder.
// If 'newName' is nullptr then the original name does not change
// func can be FO_MOVE or FO_COPY
[[nodiscard]] HRESULT ShellFileOperation(const LPCWSTR source, const LPCWSTR destFolder, const LPCWSTR newName, const UINT func, const DWORD flags);
