/*
 * (C) 2020-2026 see Authors.txt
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

#include <cstdint>


#include "AudioFile.h"

class CFLACFile : public CAudioFile
{
	void* m_pDecoder{ nullptr };

	std::uint64_t m_offset{ 0U };
	std::uint64_t m_curPos{ 0U };
	std::uint64_t m_totalsamples{ 0U };

	struct {
		CStringW title;
		CStringW artist;
		CStringW comment;
		CStringW year;
		CStringW album;
		bool got_vorbis_comments{ false };
	} m_info;

	std::list<Chapters> m_chapters;

	struct CoverInfo_t {
		CStringW name;
		CStringW desc;
		CStringW mime;
		std::vector<BYTE> picture;
	};
	std::vector<CoverInfo_t> m_covers;

public:
	explicit CFLACFile();
	~CFLACFile();

	void SetProperties(IBaseFilter* const pBF)override;

	[[nodiscard]] HRESULT Open(CBaseSplitterFile* const pFile, const int headerpos)override;
	[[nodiscard]] REFERENCE_TIME Seek(const REFERENCE_TIME rt)override;
	[[nodiscard]] int GetAudioFrame(CPacket* const packet, const REFERENCE_TIME rtStart)override;
	[[nodiscard]] LPCWSTR GetName() const override   { return L"Flac"; }

	void UpdateFromMetadata(void* const pBuffer);
	[[nodiscard]] constexpr auto* GetFile() const noexcept { return m_pFile; }
	bool m_bIsEOF{ false };
};
