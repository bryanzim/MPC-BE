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

class CMPC7File : public CAudioFile
{
	struct mpc_frame_t {
		std::uint64_t pos{ 0U };
		std::uint32_t size{ 0U };
		std::uint8_t curbits{ 0U };
	};
	std::vector<mpc_frame_t> m_frames;

	std::uint32_t m_frames_cnt{ 0U };
	std::uint32_t m_currentframe{ 0U };

public:
	explicit CMPC7File();
	~CMPC7File();

	void SetProperties(IBaseFilter* const pBF)override;

	[[nodiscard]] HRESULT Open(CBaseSplitterFile* const pFile, const int headerpos)override;
	[[nodiscard]] REFERENCE_TIME Seek(const REFERENCE_TIME rt)override;
	[[nodiscard]] int GetAudioFrame(CPacket* const packet, const REFERENCE_TIME rtStart)override;
	[[nodiscard]] LPCWSTR GetName() const override   { return L"MusePack 7"; };
};
