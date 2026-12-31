/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2018 see Authors.txt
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

#include "STS.h"

class CCDecoder
{
	CSimpleTextSubtitle m_sts;
	CString m_fn, m_rawfn;
	__int64 m_time;
	bool m_fEndOfCaption;
	std::array<std::array<WCHAR, 33U>, 16U> m_buff{};
	std::array<std::array<WCHAR, 33U>, 16U> m_disp{};
	CPoint m_cursor;

	void SaveDisp(const __int64 time);
	void MoveCursor(const int x, const int y);
	void OffsetCursor(const int x, const int y);
	void PutChar(const WCHAR c);

public:
	explicit CCDecoder(const CString fn = L"", const CString rawfn = L"");
	virtual ~CCDecoder();
	void DecodeCC(BYTE* const buff, const int len, const __int64 time);
	void ExtractCC(BYTE* const buff, const int len, const __int64 time);
	[[nodiscard]] CSimpleTextSubtitle& GetSTS() {
		return m_sts;
	}
};
