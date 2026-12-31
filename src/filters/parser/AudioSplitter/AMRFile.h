/*
 * (C) 2014-2026 see Authors.txt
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
#include <cstdint>


#include "AudioFile.h"

const std::array<std::uint8_t, 6U> AMR_header{ '#', '!', 'A', 'M', 'R', 0x0A };
const std::array<std::uint8_t, 9U> AMRWB_header{ '#', '!', 'A', 'M', 'R', '-', 'W', 'B', 0x0A };

class CAMRFile : public CAudioFile
{
	struct frame_t {
		UINT64 size : 8, pos : 54;
	};

	int      m_framelen{ 0 };
	bool     m_isAMRWB{ false };
	unsigned m_currentframe{ 0U };
	std::vector<frame_t> m_seek_table;

public:
	explicit CAMRFile();
	~CAMRFile();

	[[nodiscard]] HRESULT Open(CBaseSplitterFile* const pFile, const int headerpos)override;
	[[nodiscard]] REFERENCE_TIME Seek(const REFERENCE_TIME rt)override;
	[[nodiscard]] int GetAudioFrame(CPacket* const packet, const REFERENCE_TIME rtStart)override;
	[[nodiscard]] LPCWSTR GetName() const override   { return L"AMR"; };
};
