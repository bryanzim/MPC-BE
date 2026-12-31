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
#include <cstring>
#include <cstdint>

#include "Wave64File.h"

[[maybe_unused]] const std::array<std::uint8_t, 16U> w64_guid_list{'l', 'i', 's', 't', 0x2E, 0x91, 0xCF, 0x11, 0xA5, 0xD6, 0x28, 0xDB, 0x04, 0xC1, 0x00, 0x00};
const std::array<std::uint8_t, 16U> w64_guid_fmt{'f', 'm', 't', ' ', 0xF3, 0xAC, 0xD3, 0x11, 0x8C, 0xD1, 0x00, 0xC0, 0x4F, 0x8E, 0xDB, 0x8A};
[[maybe_unused]] const std::array<std::uint8_t, 16U> w64_guid_fact{'f', 'a', 'c', 't', 0xF3, 0xAC, 0xD3, 0x11, 0x8C, 0xD1, 0x00, 0xC0, 0x4F, 0x8E, 0xDB, 0x8A};
const std::array<std::uint8_t, 16U> w64_guid_data{'d', 'a', 't', 'a', 0xF3, 0xAC, 0xD3, 0x11, 0x8C, 0xD1, 0x00, 0xC0, 0x4F, 0x8E, 0xDB, 0x8A};
[[maybe_unused]] const std::array<std::uint8_t, 16U> w64_guid_levl{'l', 'e', 'v', 'l', 0xF3, 0xAC, 0xD3, 0x11, 0x8C, 0xD1, 0x00, 0xC0, 0x4F, 0x8E, 0xDB, 0x8A};
[[maybe_unused]] const std::array<std::uint8_t, 16U> w64_guid_junk{'j', 'u', 'n', 'k', 0xF3, 0xAC, 0xD3, 0x11, 0x8C, 0xD1, 0x00, 0xC0, 0x4F, 0x8E, 0xDB, 0x8A};
[[maybe_unused]] const std::array<std::uint8_t, 16U> w64_guid_bext{'b', 'e', 'x', 't', 0xF3, 0xAC, 0xD3, 0x11, 0x8C, 0xD1, 0x00, 0xC0, 0x4F, 0x8E, 0xDB, 0x8A};
const std::array<std::uint8_t, 16U> w64_guid_id3{'i', 'd', '3', ' ', 0xF3, 0xAC, 0xD3, 0x11, 0x8C, 0xD1, 0x00, 0xC0, 0x4F, 0x8E, 0xDB, 0x8A};
[[maybe_unused]] const std::array<std::uint8_t, 16U> w64_guid_marker{0x56, 0x62, 0xF7, 0xAB, 0x2D, 0x39, 0xD2, 0x11, 0x86, 0xC7, 0x00, 0xC0, 0x4F, 0x8E, 0xDB, 0x8A};
[[maybe_unused]] const std::array<std::uint8_t, 16U> w64_guid_summarylist{0xBC, 0x94, 0x5F, 0x92, 0x5A, 0x52, 0xD2, 0x11, 0x86, 0xDC, 0x00, 0xC0, 0x4F, 0x8E, 0xDB, 0x8A};

union chunk64_t {
	struct {
		BYTE guid[16];
		LONGLONG size;
	};
	BYTE data[24];
};

//
// Wave64File
//

CWave64File::CWave64File()
	: CWAVFile{}
{
}

[[nodiscard]] HRESULT CWave64File::Open(CBaseSplitterFile* const pFile, const int headerpos) {
	m_pFile = pFile;
	m_pFile->Seek(headerpos);
	m_startpos = -1;

	alignas(8) std::array<BYTE, 40U> data;
	if ((m_pFile->ByteRead(data.data(), sizeof(data)) != S_OK)
			|| (std::memcmp(data.data(), w64_guid_riff.data(), w64_guid_riff.size()) != 0)
			|| ((*reinterpret_cast<LONGLONG*>(const_cast<void*>(static_cast<const void*>((data.data()+16))))< (16 + 16 + 4 + sizeof(PCMWAVEFORMAT) + 16 + 16)))
			// w64_guid_wave + w64_guid_fmt + fmt.size + sizeof(PCMWAVEFORMAT) + w64_guid_data + data.size)
			|| (std::memcmp(data.data()+24, w64_guid_wave.data(), w64_guid_wave.size()) != 0)) {
		return E_FAIL;
	}
	const __int64 end{ static_cast<__int64>(std::min(static_cast<__int64>(*reinterpret_cast<LONGLONG*>(const_cast<void*>(static_cast<const void*>((data.data() + 16))))), m_pFile->GetLength())) };

	chunk64_t Chunk64;

	while ((m_pFile->ByteRead(Chunk64.data, sizeof(Chunk64)) == S_OK) && (m_pFile->GetPos() < end)) {
		if (Chunk64.size < sizeof(Chunk64)) {
			DLog(L"CWave64File::Open() : bad chunk size");
			return E_FAIL;
		}

		const __int64 pos{ static_cast<__int64>(m_pFile->GetPos()) };
		Chunk64.size -= sizeof(Chunk64);

		if (std::memcmp(Chunk64.guid, w64_guid_fmt.data(), 16) == 0) {
			if (m_fmtdata || (Chunk64.size < sizeof(PCMWAVEFORMAT)) || (Chunk64.size > 65536)) {
				DLog(L"CWave64File::Open() : bad format");
				return E_FAIL;
			}
			m_fmtsize = std::max(Chunk64.size, static_cast<__int64>(sizeof(WAVEFORMATEX))); // PCMWAVEFORMAT to WAVEFORMATEX
			m_fmtdata.reset(DNew BYTE[m_fmtsize]);
			std::memset(m_fmtdata.get(), 0, m_fmtsize);
			if (m_pFile->ByteRead(m_fmtdata.get(), Chunk64.size) != S_OK) {
				DLog(L"CWave64File::Open() : format can not be read.");
				return E_FAIL;
			}
		}
		else if (std::memcmp(Chunk64.guid, w64_guid_data.data(), 16) == 0) {
			m_startpos	= m_pFile->GetPos();
			m_length	= std::min(Chunk64.size, m_pFile->GetLength() - m_startpos);
		}
		else if (std::memcmp(Chunk64.guid, w64_guid_id3.data(), 16) == 0) {
			ReadID3Tag(Chunk64.size);
		}
#ifdef _DEBUG
		else if ((std::memcmp(Chunk64.guid, w64_guid_list.data(), 16) != 0)
				&& (std::memcmp(Chunk64.guid, w64_guid_fact.data(), 16) != 0)
				&& (std::memcmp(Chunk64.guid, w64_guid_levl.data(), 16) != 0)
				&& (std::memcmp(Chunk64.guid, w64_guid_junk.data(), 16) != 0)
				&& (std::memcmp(Chunk64.guid, w64_guid_bext.data(), 16) != 0)
				&& (std::memcmp(Chunk64.guid, w64_guid_marker.data(), 16) != 0)
				&& (std::memcmp(Chunk64.guid, w64_guid_summarylist.data(), 16) != 0)) {
			const CStringW guidstr{ CStringFromGUID(*reinterpret_cast<GUID*>(const_cast<void*>(static_cast<const void*>(&Chunk64.guid)))) };
			DLog(L"CWave64File::Open() : bad or unknown chunk guid - %s", guidstr);
		}
#endif

		m_pFile->Seek(ALIGN(pos + Chunk64.size, 8));
	}

	if ((m_startpos < 0) || !ProcessWAVEFORMATEX()) {
		return E_FAIL;
	}

	m_length		-= m_length % m_nBlockAlign;
	m_endpos		= m_startpos + m_length;
	m_rtduration	= 10000000i64 * m_length / m_nAvgBytesPerSec;

	CheckDTSAC3CD();

	return S_OK;
}
