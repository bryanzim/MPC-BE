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

#include <basestruct.h>
#include "VobFile.h"

// CIfoFile

class CIfoFile
{
	CStringW m_ifoFilename;
	bool m_bAOB{ false };

	struct chapter_t {
		REFERENCE_TIME rtime;
		UINT32 first_sector;
		UINT32 last_sector;
		UINT32 title:16, track:8;
	};

	std::map<DWORD, CStringW> m_pStream_Lang;
	std::vector<chapter_t> m_pChapters;

	REFERENCE_TIME m_rtDuration{ 0 };
	fraction_t m_Aspect{};

public:
	explicit CIfoFile();

	[[nodiscard]] bool OpenIFO(const LPCWSTR fn, const ULONG nProgNum = 0U); // vts ifo
	[[nodiscard]] bool OpenVOB(CVobFile* const vobfile); // vts ifo

	[[nodiscard]] BSTR GetTrackName(const UINT aTrackIdx) const;
	[[nodiscard]] UINT GetChaptersCount() const   { return static_cast<UINT>(m_pChapters.size()); }
	[[nodiscard]] REFERENCE_TIME GetChapterTime(const UINT ChapterNumber) const;
	[[nodiscard]] __int64 GetChapterPos(const UINT ChapterNumber) const;
	[[nodiscard]] constexpr REFERENCE_TIME GetDuration() const noexcept { return m_rtDuration; }
	[[nodiscard]] constexpr fraction_t GetAspectRatio() const noexcept { return m_Aspect; }

	[[nodiscard]] static bool GetTitleInfo(const LPCWSTR fn, const ULONG nTitleNum, ULONG& VTSN /* out */, ULONG& TTN /* out */); // video_ts.ifo

private:
	CFile		m_ifoFile;
	[[nodiscard]] BYTE ReadByte();
	[[nodiscard]] WORD ReadWord();
	[[nodiscard]] DWORD ReadDword();
};
