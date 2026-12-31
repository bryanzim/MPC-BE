/*
 * (C) 2026 see Authors.txt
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

#include "RF64File.h"

union  chunk_t{
	struct {
		DWORD id;
		DWORD size;
	};
	BYTE data[8];
};

//
// Wave64File
//

CRF64File::CRF64File()
	: CWAVFile{}
{
}

[[nodiscard]] HRESULT CRF64File::Open(CBaseSplitterFile* const pFile, const int headerpos) {
	m_pFile = pFile;
	m_pFile->Seek(headerpos);
	m_startpos = -1;

	alignas(4) std::array<BYTE, 48U> data;
	if ((m_pFile->ByteRead(data.data(), sizeof(data)) != S_OK)
			|| (GETU32(data.data()) != FCC('RF64'))
			|| (GETU32(data.data()+8) != FCC('WAVE'))
			|| (GETU32(data.data()+12) != FCC('ds64'))) {
		return E_FAIL;
	}

	[[maybe_unused]] const std::uint32_t ds64_size{ static_cast<std::uint32_t>(GETU32(data.data() + 16)) };
	const std::uint64_t riff_size{ static_cast<std::uint64_t>(GETU64(data.data() + 20)) };
	const std::uint64_t data_size{ static_cast<std::uint64_t>(GETU64(data.data() + 28)) };
	[[maybe_unused]] const std::uint64_t sample_count{ static_cast<std::uint64_t>(GETU64(data.data() + 36)) };
	const std::uint32_t table_length{ static_cast<std::uint32_t>(GETU32(data.data() + 44)) };

	m_pFile->Skip(table_length);

	const __int64 end{ static_cast<__int64>(std::min(static_cast<__int64>((riff_size + 8)), m_pFile->GetLength())) };

	chunk_t Chunk;

	while ((m_pFile->ByteRead(Chunk.data, sizeof(Chunk)) == S_OK) && (m_pFile->GetPos() < end)) {
		const __int64 pos{ static_cast<__int64>(m_pFile->GetPos()) };

		DLog(L"CRF64File::Open() : found '%c%c%c%c' chunk.",
			static_cast<WCHAR>((Chunk.id >> 0) & 0xff),
			static_cast<WCHAR>((Chunk.id >> 8) & 0xff),
			static_cast<WCHAR>((Chunk.id >> 16) & 0xff),
			static_cast<WCHAR>((Chunk.id >> 24) & 0xff));

		switch (Chunk.id) {
		case FCC('fmt '):
			if (m_fmtdata || (Chunk.size < sizeof(PCMWAVEFORMAT)) || (Chunk.size > 65536)) {
				DLog(L"CRF64File::Open() : bad format");
				return E_FAIL;
			}
			m_fmtsize = std::max(Chunk.size, static_cast<DWORD>(sizeof(WAVEFORMATEX))); // PCMWAVEFORMAT to WAVEFORMATEX
			m_fmtdata.reset(DNew BYTE[m_fmtsize]);
			std::memset(m_fmtdata.get(), 0, m_fmtsize);
			if (m_pFile->ByteRead(m_fmtdata.get(), Chunk.size) != S_OK) {
				DLog(L"CRF64File::Open() : format can not be read.");
				return E_FAIL;
			}
			break;
		case FCC('data'):
			m_startpos = pos;
			m_length = std::min(static_cast<__int64>(data_size), m_pFile->GetLength() - m_startpos);
			break;
		case FCC('LIST'):
			ReadRIFFINFO(Chunk.size);
			break;
		case FCC('wavl'): // not supported
		case FCC('slnt'): // not supported
			DLog(L"CRF64File::Open() : WAVE file is not supported!");
			return E_FAIL;
		case FCC('ID3 '):
		case FCC('id3 '):
			ReadID3Tag(Chunk.size);
			break;
		case FCC('list'):
			ReadADTLTag(Chunk.size);
			break;
		case FCC('cue '):
			ReadCueTag(Chunk.size);
			break;
		default:
			for (int i{ 0 }; i < sizeof(Chunk.id); ++i) {
				const BYTE ch{ static_cast<BYTE>(Chunk.data[i]) };
				if ((ch != 0x20) && ((ch < '0') || (ch > '9')) && ((ch < 'A') || (ch > 'Z')) && ((ch < 'a') || (ch > 'z')) && (ch != '_')) {
					DLog(L"CRF64File::Open() : broken file!");
					return E_FAIL;
				}
			}
			break;
		}

		if (Chunk.id == FCC('data')) {
			m_pFile->Seek(pos + data_size);
		} else {
			m_pFile->Seek(pos + Chunk.size);
		}
	}

	if ((m_startpos < 0) || !ProcessWAVEFORMATEX()) {
		return E_FAIL;
	}

	m_length    -= m_length % m_nBlockAlign;
	m_endpos     = m_startpos + m_length;
	m_rtduration = 10000000i64 * m_length / m_nAvgBytesPerSec;

	CheckDTSAC3CD();

	return S_OK;
}
