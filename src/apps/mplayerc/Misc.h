/*
 * (C) 2016-2026 see Authors.txt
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

#include <array>

[[nodiscard]] bool SetPrivilege(const LPCWSTR privilege, const bool bEnable = true);
[[nodiscard]] bool ExploreToFile(const CString path);
[[nodiscard]] BOOL IsUserAdmin();
[[nodiscard]] CString GetLastErrorMsg(const LPWSTR lpszFunction, const DWORD dw = ::GetLastError());

[[nodiscard]] HICON LoadFileIcon(const CStringW& fn, const bool fSmall);
[[nodiscard]] bool LoadType(const CString& fn, CString& type);
[[nodiscard]] bool LoadResource(const UINT resid, CStringA& str, const LPCWSTR restype);
[[nodiscard]] HRESULT LoadResourceFile(const UINT resid, BYTE** const ppData, UINT& size);

[[nodiscard]] CStringW GetDragQueryFileName(const HDROP hDrop, const UINT iFile);

void ConvertLongPath(CStringW& path);

[[nodiscard]] WORD AssignedKeyToCmd(const UINT keyValue);

HACCEL HandlerForCreateAcceleratorTable(std::vector<ACCEL>& Accel);

enum :UINT {
	MOUSE_CLICK_LEFT = 1,
	MOUSE_CLICK_LEFT_DBL,
	MOUSE_CLICK_MIDLE,
	MOUSE_CLICK_RIGHT,
	MOUSE_CLICK_X1,
	MOUSE_CLICK_X2,
	MOUSE_WHEEL_UP,
	MOUSE_WHEEL_DOWN,
	MOUSE_WHEEL_LEFT,
	MOUSE_WHEEL_RIGHT,
};

[[nodiscard]] WORD AssignedMouseToCmd(const UINT mouseValue, const UINT nFlags);

void SetAudioRenderer(const CStringW& str);
void ThemeRGB(const int iR, const int iG, const int iB, int& iRed, int& iGreen, int& iBlue);
[[nodiscard]] COLORREF ThemeRGB(const int iR, const int iG, const int iB);

inline constexpr std::array<LPCWSTR, 4U> MonospaceFonts{ L"Consolas", L"Lucida Console", L"Courier New", L"" };
[[nodiscard]] bool IsFontInstalled(const LPCWSTR lpszFont);

enum cdrom_t {
	CDROM_NotFound,
	CDROM_Audio,
	CDROM_VideoCD,
	CDROM_DVDVideo,
	CDROM_BDVideo,
	CDROM_DVDAudio,
	CDROM_Unknown
};
[[nodiscard]] cdrom_t GetCDROMType(const WCHAR drive, std::list<CStringW>& files);

//
// CMPCGradient
//

class CMPCGradient
{
	std::unique_ptr<BYTE[]> m_pData;
	UINT m_size{ 0U };
	UINT m_width{ 0U };
	UINT m_height{ 0U };

public:
	[[nodiscard]] constexpr UINT Size() const noexcept { return m_size; }
	void Clear();
	[[nodiscard]] HRESULT Create(IWICBitmapSource* const pBitmapSource);
	[[nodiscard]] bool Paint(CDC* const dc, const CRect r, const int ptop, const int br = -1, const int rc = -1, const int gc = -1, const int bc = -1);
};
