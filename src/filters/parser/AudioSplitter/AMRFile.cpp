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

#include "stdafx.h"
#include <array>

#include <cstring>
#include <cstdint>

#include "AMRFile.h"

static const std::array<std::uint8_t, 16U> AMR_packed_size{ 13, 14, 16, 18, 20, 21, 27, 32, 6, 1, 1, 1, 1, 1, 1, 1 };
static const std::array<std::uint8_t, 16U> AMRWB_packed_size{ 18, 24, 33, 37, 41, 47, 51, 59, 61, 6, 6, 0, 0, 0, 1, 1 };

//
// CAMRFile
//

CAMRFile::CAMRFile()
	: CAudioFile{}
{
}

CAMRFile::~CAMRFile()
{
}

[[nodiscard]] HRESULT CAMRFile::Open(CBaseSplitterFile* const pFile, const int headerpos) {
	m_pFile = pFile;
	m_pFile->Seek(headerpos);

	std::array<BYTE, 9U> data{};
	if (m_pFile->ByteRead(data.data(), 9) != S_OK) {
		return E_FAIL;
	}

	if (std::memcmp(data.data(), AMR_header.data(), AMR_header.size()) == 0) {
		m_pFile->Seek(6);

		m_isAMRWB = false;
		m_subtype = MEDIASUBTYPE_SAMR;
		m_samplerate = 8000;
		m_framelen   = 160;
	}
	else if (std::memcmp(data.data(), AMRWB_header.data(), AMRWB_header.size()) == 0) {
		m_isAMRWB = true;
		m_subtype = MEDIASUBTYPE_SAWB;
		m_samplerate = 16000;
		m_framelen   = 320;
	}
	else {
		return E_FAIL;
	}

	m_channels = 1;
	m_layout   = SPEAKER_FRONT_CENTER;

	m_seek_table.clear();
	m_seek_table.reserve(512);
	BYTE toc{ 0U };
	while (m_pFile->ByteRead(&toc, 1) == S_OK) {
		frame_t frame;
		frame.pos = m_pFile->GetPos() - 1;

		const unsigned mode{ static_cast<unsigned>((toc >> 3) & 0x0F) };
		frame.size = m_isAMRWB ? AMRWB_packed_size[mode] : AMR_packed_size[mode];

		if (frame.size == 1) {
			continue;
		}
		if (!frame.size || (m_pFile->GetRemaining() < static_cast<__int64>(frame.size) - 1)) {
			break;
		}

		m_seek_table.push_back(frame);
		m_pFile->Seek(frame.pos + frame.size);
	}
	if (m_seek_table.empty()) {
		return E_FAIL;
	}

	m_startpos = m_seek_table[0].pos;
	const frame_t lastframe{ m_seek_table[m_seek_table.size() - 1] };
	m_endpos = lastframe.pos + lastframe.size;

	m_pFile->Seek(m_startpos);
	m_currentframe = 0;
	m_rtduration = 10000000i64 * m_framelen * m_seek_table.size() / m_samplerate;

	return S_OK;
}

[[nodiscard]] REFERENCE_TIME CAMRFile::Seek(const REFERENCE_TIME rt) {
	REFERENCE_TIME seekTime{ rt };
	if (seekTime <= 0) {
		m_currentframe = 0;
		m_pFile->Seek(m_seek_table[0].pos);
		return 0;
	}

	const __int64 samples{ static_cast<__int64>(seekTime * m_samplerate / 10000000) };
	m_currentframe = samples / m_framelen;

	if (m_currentframe >= m_seek_table.size()) {
		m_currentframe = m_seek_table.size();
		return m_rtduration;
	}

	m_pFile->Seek(m_seek_table[m_currentframe].pos);
	seekTime = 10000000i64 * m_currentframe * m_framelen / m_samplerate;

	return seekTime;
}

[[nodiscard]] int CAMRFile::GetAudioFrame(CPacket* const packet, const REFERENCE_TIME rtStart) {
	if (m_currentframe >= m_seek_table.size()) {
		return 0;
	}

	m_pFile->Seek(m_seek_table[m_currentframe].pos);
	const int size{ static_cast<int>(m_seek_table[m_currentframe].size) };

	packet->rtStart = 10000000i64 * m_currentframe * m_framelen / m_samplerate;
	++m_currentframe;
	packet->rtStop = 10000000i64 * m_currentframe * m_framelen / m_samplerate;

	if ((!packet->SetCount(size)) || (m_pFile->ByteRead(packet->data(), size) != S_OK)) {
		return 0;
	}

	return size;
}
