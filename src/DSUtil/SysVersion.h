/*
 * (C) 2013-2023 see Authors.txt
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

#include <VersionHelpers.h>

[[nodiscard]] static VERSIONHELPERAPI IsWindowsVersionOrGreaterBuild(const WORD wMajorVersion, const WORD wMinorVersion, const DWORD dwBuildNumber) {
    OSVERSIONINFOEXW osvi{ sizeof(osvi), 0, 0, 0, 0, {0}, 0, 0 };
    const DWORDLONG dwlConditionMask{ ::VerSetConditionMask(
        ::VerSetConditionMask(
        ::VerSetConditionMask(
            0, VER_MAJORVERSION, VER_GREATER_EQUAL),
               VER_MINORVERSION, VER_GREATER_EQUAL),
               VER_BUILDNUMBER, VER_GREATER_EQUAL)};

    osvi.dwMajorVersion = wMajorVersion;
    osvi.dwMinorVersion = wMinorVersion;
    osvi.dwBuildNumber = dwBuildNumber;

    return ::VerifyVersionInfoW(&osvi, VER_MAJORVERSION | VER_MINORVERSION | VER_BUILDNUMBER, dwlConditionMask) != FALSE;
}

[[nodiscard]] static bool IsWindows64() {
#ifdef _WIN64
	return true;
#else
	using LPFN_ISWOW64PROCESS = BOOL (WINAPI *)(HANDLE, PBOOL);
	LPFN_ISWOW64PROCESS fnIsWow64Process{ reinterpret_cast<LPFN_ISWOW64PROCESS>(::GetProcAddress(::GetModuleHandleW(L"kernel32"), "IsWow64Process")) };
	BOOL bIsWow64{ static_cast<BOOL>(FALSE) };
	if (fnIsWow64Process) {
		fnIsWow64Process(::GetCurrentProcess(), &bIsWow64);
	}

	return !!bIsWow64;
#endif
}

namespace SysVersion
{
	[[nodiscard]] inline const bool IsWin7orLater() {
		static const bool bIsWin7orLater { static_cast<bool>(IsWindows7OrGreater()) };
		return bIsWin7orLater;
	}
	[[nodiscard]] inline const bool IsWin8orLater() {
		static const bool bIsWin8orLater { static_cast<bool>(IsWindows8OrGreater()) };
		return bIsWin8orLater;
	}
	[[nodiscard]] inline const bool IsWin81orLater() {
		static const bool bIsWin81orLater { static_cast<bool>(IsWindows8Point1OrGreater()) };
		return bIsWin81orLater;
	}
	[[nodiscard]] inline const bool IsWin10orLater() {
		static const bool bIsWin10orLater { static_cast<bool>(IsWindows10OrGreater()) };
		return bIsWin10orLater;
	}
	[[nodiscard]] inline const bool IsWin10v1607orLater() { // LTSB 2016
		static const bool bIsWin10v1803orLater { static_cast<bool>(IsWindowsVersionOrGreaterBuild(HIBYTE(_WIN32_WINNT_WIN10), LOBYTE(_WIN32_WINNT_WIN10), 14393)) };
		return bIsWin10v1803orLater;
	}
	[[nodiscard]] inline const bool IsWin10v1803orLater() {
		static const bool bIsWin10v1803orLater { static_cast<bool>(IsWindowsVersionOrGreaterBuild(HIBYTE(_WIN32_WINNT_WIN10), LOBYTE(_WIN32_WINNT_WIN10), 17134)) };
		return bIsWin10v1803orLater;
	}
	[[nodiscard]] inline const bool IsWin10v1809orLater() { // LTSC 2019
		static const bool bIsWin10v1809orLater { static_cast<bool>(IsWindowsVersionOrGreaterBuild(HIBYTE(_WIN32_WINNT_WIN10), LOBYTE(_WIN32_WINNT_WIN10), 17763)) };
		return bIsWin10v1809orLater;
	}
	[[nodiscard]] inline const bool IsWin11orLater() {
		static const bool bIsWin11orLater { static_cast<bool>(IsWindowsVersionOrGreaterBuild(HIBYTE(_WIN32_WINNT_WIN10), LOBYTE(_WIN32_WINNT_WIN10), 22000)) };
		return bIsWin11orLater;
	}
	[[nodiscard]] inline const bool IsW64() {
		static const bool bIsW64 { static_cast<bool>(IsWindows64()) };
		return bIsW64;
	}
}
