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

#include "stdafx.h"
#include <cstring>
#include <cstdint>

#include "DSUtil/AudioParser.h"
#include "DTSHDFile.h"

// ATSC A/103:2014 Non-Real-Time Content Delivery, Annex E: DTS-HD File Structure

const std::array<std::uint8_t, 8U> chk_FILEINFO{'F', 'I', 'L', 'E', 'I', 'N', 'F', 'O'};
const std::array<std::uint8_t, 8U> chk_CORESSMD{'C', 'O', 'R', 'E', 'S', 'S', 'M', 'D'};
const std::array<std::uint8_t, 8U> chk_EXTSS_MD{'E', 'X', 'T', 'S', 'S', '_', 'M', 'D'};
const std::array<std::uint8_t, 8U> chk_AUPR_HDR{'A', 'U', 'P', 'R', '-', 'H', 'D', 'R'};
const std::array<std::uint8_t, 8U> chk_AUPRINFO{'A', 'U', 'P', 'R', 'I', 'N', 'F', 'O'};
const std::array<std::uint8_t, 8U> chk_NAVI_TBL{'N', 'A', 'V', 'I', '-', 'T', 'B', 'L'};
const std::array<std::uint8_t, 8U> chk_BITSHVTB{'B', 'I', 'T', 'S', 'H', 'V', 'T', 'B'};
const std::array<std::uint8_t, 8U> chk_STRMDATA{'S', 'T', 'R', 'M', 'D', 'A', 'T', 'A'};
const std::array<std::uint8_t, 8U> chk_TIMECODE{'T', 'I', 'M', 'E', 'C', 'O', 'D', 'E'};
const std::array<std::uint8_t, 8U> chk_BUILDVER{'B', 'U', 'I', 'L', 'D', 'V', 'E', 'R'};
const std::array<std::uint8_t, 8U> chk_BLACKOUT{'B', 'L', 'A', 'C', 'K', 'O', 'U', 'T'};
const std::array<std::uint8_t, 8U> chk_BRANCHPT{'B', 'R', 'A', 'N', 'C', 'H', 'P', 'T'};

union chunk_t {
	struct {
		std::uint8_t id[8];
		std::uint64_t size;
	};
	BYTE data[16];
};

//
// DTSHDFile
//

CDTSHDFile::CDTSHDFile()
	: CAudioFile{}
{
	m_subtype = MEDIASUBTYPE_DTS2;
	m_wFormatTag = WAVE_FORMAT_DTS2;
}

[[nodiscard]] HRESULT CDTSHDFile::Open(CBaseSplitterFile* const pFile, const int headerpos) {
	m_pFile = pFile;
	m_pFile->Seek(headerpos);
	m_startpos = -1;

	chunk_t chunk;

	if ((m_pFile->ByteRead(chunk.data, sizeof(chunk)) != S_OK)
			|| (std::memcmp(chunk.id, chk_DTSHDHDR.data(), chk_DTSHDHDR.size()) != 0)) {
		return E_FAIL;
	}
	chunk.size = _byteswap_uint64(chunk.size);

	const __int64 end{ static_cast<__int64>(m_pFile->GetLength()) };

	m_pFile->Seek(sizeof(chunk.data) + chunk.size);

	while ((m_pFile->ByteRead(chunk.data, sizeof(chunk)) == S_OK) && (m_pFile->GetPos() < end)) {
		chunk.size = _byteswap_uint64(chunk.size);
		const __int64 pos{ static_cast<__int64>(m_pFile->GetPos()) };


		if (std::memcmp(chunk.id, chk_AUPR_HDR.data(), 8) == 0) {
			if (chunk.size < 21) {
				DLog(L"CCDTSHDFile::Open() : broken 'AUPR_HDR' chunk");
				return E_FAIL;
			}
			m_pFile->Skip(3);
			const std::uint32_t MaxSampleRateHz{ static_cast<std::uint32_t>(m_pFile->BitRead(24)) };
			const std::uint32_t NumFramesTotal{ static_cast<std::uint32_t>(m_pFile->BitRead(32)) };
			const std::uint32_t SamplesPerFrameAtMaxFs{ static_cast<std::uint32_t>(m_pFile->BitRead(16)) };
			m_pFile->Skip(5);
			const std::uint32_t ChannelMask{ static_cast<std::uint32_t>(m_pFile->BitRead(16)) };
			[[maybe_unused]] const std::uint32_t CodecDelayAtMaxFs{ static_cast<std::uint32_t>(m_pFile->BitRead(16)) };

			if (MaxSampleRateHz && ChannelMask && SamplesPerFrameAtMaxFs) {
				m_samplerate = MaxSampleRateHz;
				m_bitdepth = 16;
				m_channels = CountBits((ChannelMask & 0xffff) | ((ChannelMask & 0xae66) << 16));
				m_layout = 0; // not used for MEDIASUBTYPE_DTS/MEDIASUBTYPE_DTS2
				m_rtduration = RescaleI64x32(UNITS * NumFramesTotal, SamplesPerFrameAtMaxFs, MaxSampleRateHz);
			}
			else {
				return E_FAIL;
			}

		}
		else if (std::memcmp(chunk.id, chk_STRMDATA.data(), 8) == 0) {
			m_startpos = pos;
			m_length = chunk.size;
			m_endpos = pos + chunk.size;

			if (!m_pFile->IsRandomAccess()) {
				break;
			}

			const auto len{ std::min(chunk.size, 16ui64 * KILOBYTE) };
			std::vector<BYTE> pData(len);
			if (S_OK == m_pFile->ByteRead(pData.data(), pData.size())) {
				BYTE* const start{ pData.data() };
				BYTE* const end{ start + pData.size() };
				audioframe_t aframe;
				const auto size{ ParseDTSHeader(start, &aframe) };
				if (size
						&& (start + size + 40 <= end)
						&& ParseDTSHDHeader(start + size, end - start - size, &aframe)) {
					m_extradata.SetSize(1);
					m_extradata[0] = static_cast<BYTE>(aframe.param2);
				}
			}
		}
		else if (std::memcmp(chunk.id, chk_FILEINFO.data(), 8) == 0) {
			if (chunk.size < 32 * KILOBYTE) { // set limit for 'FILEINFO' chunk
				CStringA info;
				if (S_OK == m_pFile->ByteRead(info.GetBufferSetLength(chunk.size), chunk.size)) {
					DLog(L"CCDTSHDFile::Open() : 'FILEINFO' = %hs", info);
				}
			}
		}
		else if ((std::memcmp(chunk.id, chk_CORESSMD.data(), 8) != 0)
				&& (std::memcmp(chunk.id, chk_EXTSS_MD.data(), 8) != 0)
				&& (std::memcmp(chunk.id, chk_AUPRINFO.data(), 8) != 0)
				&& (std::memcmp(chunk.id, chk_NAVI_TBL.data(), 8) != 0)
				&& (std::memcmp(chunk.id, chk_BITSHVTB.data(), 8) != 0)
				&& (std::memcmp(chunk.id, chk_TIMECODE.data(), 8) != 0)
				&& (std::memcmp(chunk.id, chk_BUILDVER.data(), 8) != 0)
				&& (std::memcmp(chunk.id, chk_BLACKOUT.data(), 8) != 0)
				&& (std::memcmp(chunk.id, chk_BRANCHPT.data(), 8) != 0)) {
			DLog(L"CCDTSHDFile::Open() : bad or unknown chunk id.");
			ASSERT(0);
			if (m_length) {
				break;
			} else {
				return E_FAIL;
			}
		}

		m_pFile->Seek(pos + chunk.size);
	}

	if (m_startpos < 0) {
		return E_FAIL;
	}

	if (m_endpos > end) {
		// truncated file?
		m_rtduration = SCALE64(m_rtduration, end - m_startpos, m_length);
		m_endpos = end;
		m_length = end - m_startpos;
	}

	return S_OK;
}

[[nodiscard]] REFERENCE_TIME CDTSHDFile::Seek(const REFERENCE_TIME rt) {
	if (rt <= 0) {
		m_pFile->Seek(m_startpos);
		return 0;
	}

	const __int64 len{ static_cast<__int64>(SCALE64(m_length, rt , m_rtduration)) };
	m_pFile->Seek(m_startpos + len);

	return rt;
}

[[nodiscard]] int CDTSHDFile::GetAudioFrame(CPacket* const packet, const REFERENCE_TIME rtStart) {
	const __int64 start{ static_cast<__int64>(m_pFile->GetPos()) };

	if (start >= m_endpos) {
		return 0;
	}

	const int size{ static_cast<int>(std::min(1024LL, m_endpos - start)) };

	if ((!packet->SetCount(size)) || (m_pFile->ByteRead(packet->data(), size) != S_OK)) {
		return 0;
	}

	const __int64 len{ static_cast<__int64>(start - m_startpos) };
	packet->rtStart = SCALE64(m_rtduration, len, m_length);
	packet->rtStop  = SCALE64(m_rtduration, (len + size), m_length);

	return size;
}

[[nodiscard]] LPCWSTR CDTSHDFile::GetName() const   {
	if (m_extradata.Size() == 1) {
		const auto profile{ m_extradata[0] };
		const LPCWSTR desc{ GetDTSHDDescription(profile) };
		if (desc) {
			return desc;
		}
	}

	return L"DTS-HD";
};