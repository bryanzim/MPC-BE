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

class CMPC8File : public CAudioFile
{
	struct chunk_t {
		std::uint16_t id{ 0U };
		std::uint64_t pos{ 0U };
		std::uint64_t size{ 0U };
	};

	std::uint64_t m_header_pos{ 0U };
	std::uint64_t m_samples{ 0U };

	std::uint32_t m_block_pwr{ 0U };
	std::uint32_t m_seek_pwr{ 0U };

	std::uint32_t m_currentframe{ 0U };
	std::uint32_t m_framesamples{ 0U };

	std::vector<std::uint64_t> m_index;

	std::vector<Chapters> m_chapters;

	[[nodiscard]] bool ReadChunkHeader(chunk_t& chunk);

	[[nodiscard]] std::uint64_t ReadVarLen();
	[[nodiscard]] std::int32_t ReadGolomb(const int bits);

	[[nodiscard]] bool ReadStreamHeader();
	[[nodiscard]] bool ReadSeekTable();
	void ReadChapter(const std::uint64_t size);

public:
	explicit CMPC8File();
	~CMPC8File() = default;

	void SetProperties(IBaseFilter* const pBF)override;

	[[nodiscard]] HRESULT Open(CBaseSplitterFile* const pFile, const int headerpos)override;
	[[nodiscard]] REFERENCE_TIME Seek(const REFERENCE_TIME rt)override;
	[[nodiscard]] int GetAudioFrame(CPacket* const packet, const REFERENCE_TIME rtStart)override;
	[[nodiscard]] LPCWSTR GetName() const override   { return L"MusePack 8"; };
};
