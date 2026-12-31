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
#include <cstddef>

#include "TAKFile.h"

enum TAKMetaDataType {
	TAK_METADATA_END = 0,
	TAK_METADATA_STREAMINFO,
	TAK_METADATA_SEEKTABLE,
	TAK_METADATA_SIMPLE_WAVE_DATA,
	TAK_METADATA_ENCODER,
	TAK_METADATA_PADDING,
	TAK_METADATA_MD5,
	TAK_METADATA_LAST_FRAME,
};

enum TAKCodecType {
	TAK_CODEC_Integer24bit_TAK10 = 0,
	TAK_CODEC_Experimental,
	TAK_CODEC_Integer24bit_TAK20,
	TAK_CODEC_LossyWav_TAK21Beta,
	TAK_CODEC_Integer24bit_MC_TAK22
};

enum TAKFrameType {
	TAK_FRAME_94ms = 0,
	TAK_FRAME_125ms,
	TAK_FRAME_188ms,
	TAK_FRAME_250ms,
	TAK_FRAME_4096,
	TAK_FRAME_8192,
	TAK_FRAME_16384,
	TAK_FRAME_512,
	TAK_FRAME_1024,
	TAK_FRAME_2048,
};

#define BSWAP24(x) { x = (((x & 0xff) << 16) | (x >> 16) | (x & 0xff00)); }

#define CRC24_INIT 0xb704ceL
#define CRC24_POLY 0x1864cfbL

[[nodiscard]] inline long crc_octets(BYTE* const octets, const std::size_t len){
	BYTE* octetsPtr{ octets };
	std::size_t remaining{ len };
	long crc{ static_cast<long>(CRC24_INIT) };

	while (remaining--) {
		crc ^= (*octetsPtr++) << 16;
		for (int i{ 0 }; i < 8; ++i) {
			crc <<= 1;
			if (crc & 0x1000000) {
				crc ^= CRC24_POLY;
			}
		}
	}

	return crc & 0xffffffL;
}

[[nodiscard]] static int GetTAKFrameNumber(BYTE* const buf, const int size){
	if ((size < 32) || (GETU16(buf) != 0xA0FF)) { // sync
		return -1;
	}

	const std::uint8_t LastFrame{ static_cast<std::uint8_t>(buf[2] & 0x1) };
	const std::uint8_t HasInfo{ static_cast<std::uint8_t>(buf[2] >> 1 & 0x1) };
	const std::uint32_t FrameNumber{ static_cast<std::uint32_t>(*reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>((buf + 1))))>> 11) };

	int shiftbytes{ 5 }; // (16 + 1 + 1 + 1 + 21) bits

	if (LastFrame) {
		shiftbytes += 2; // (14 + 2) bits
	}

	if (HasInfo) {
		const std::uint8_t FrameSizeType{ static_cast<std::uint8_t>(buf[shiftbytes + 1] >> 2 & 0xF) };
		const std::uint8_t DataType{ static_cast<std::uint8_t>((buf[shiftbytes + 6] >> 1 & 0x7)) }; // 0 - PCM
		if ((FrameSizeType > TAK_FRAME_2048) || (DataType != 0)) {
			return -1;
		}

		int infobits{ static_cast<int>((6 + 4) + (4 + 35) + (3 + 18 + 5 + 4 + 1)) };
		const std::uint8_t ChannelNum{ static_cast<std::uint8_t>((buf[shiftbytes + 9] >> 3 & 0xF) + 1) };
		const std::uint8_t HasExtension{ static_cast<std::uint8_t>(buf[shiftbytes + 9] >> 7) };
		if (HasExtension) {
			infobits += (5 + 1);
			const std::uint8_t HasSpeakerAssignment{ static_cast<std::uint8_t>(buf[shiftbytes + 10] >> 5 & 0x1) };
			if (HasSpeakerAssignment) {
				infobits += ChannelNum * 6;
			}
		}
		const std::uint8_t PrevFramePos{ static_cast<std::uint8_t>(buf[shiftbytes + infobits/8] >> (infobits % 8) & 0x1) };
		infobits += (1 + 5); // Extra info
		if (PrevFramePos) {
			infobits += 25;
		}

		shiftbytes += (infobits + 7) / 8; // 0..7 bits for padding
	}

	const int crc{ static_cast<int>(static_cast<int>(*reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>((buf + shiftbytes - 1)))) >> 8)) };
	if (crc != crc_octets(buf, shiftbytes)) {
		return -1;
	}

	return static_cast<int>(FrameNumber);
}

//
// CTAKFile
//

CTAKFile::CTAKFile()
	: CAudioFile{}
{
	m_subtype = MEDIASUBTYPE_TAK;
}

[[nodiscard]] bool CTAKFile::ParseTAKStreamInfo(BYTE* const buf, const int size) {
	static const std::array<std::uint16_t, 10U> frame_duration_type_quants{ 3, 4, 6, 8, 4096, 8192, 16384, 512, 1024, 2048 };
	static const std::array<DWORD, 19U> tak_channels{
		0,
		SPEAKER_FRONT_LEFT,
		SPEAKER_FRONT_RIGHT,
		SPEAKER_FRONT_CENTER,
		SPEAKER_LOW_FREQUENCY,
		SPEAKER_BACK_LEFT,
		SPEAKER_BACK_RIGHT,
		SPEAKER_FRONT_LEFT_OF_CENTER,
		SPEAKER_FRONT_RIGHT_OF_CENTER,
		SPEAKER_BACK_CENTER,
		SPEAKER_SIDE_LEFT,
		SPEAKER_SIDE_RIGHT,
		SPEAKER_TOP_CENTER,
		SPEAKER_TOP_FRONT_LEFT,
		SPEAKER_TOP_FRONT_CENTER,
		SPEAKER_TOP_FRONT_RIGHT,
		SPEAKER_TOP_BACK_LEFT,
		SPEAKER_TOP_BACK_CENTER,
		SPEAKER_TOP_BACK_RIGHT,
	};

	if (size < 10) {
		return false;
	}

	// Encoder info
	[[maybe_unused]] const std::uint8_t Codec{ static_cast<std::uint8_t>(buf[0] & 0x3F) };
	[[maybe_unused]] const std::uint16_t Profile{ static_cast<std::uint16_t>(*reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(&buf[0]))) >> 6 & 0xF) };

	// Frame size information
	const std::uint8_t FrameSizeType{ static_cast<std::uint8_t>(buf[1] >> 2 & 0xF) };
	const std::uint64_t SampleNum{ static_cast<std::uint64_t>(*reinterpret_cast<std::uint64_t*>(const_cast<void*>(static_cast<const void*>(&buf[1]))) >> 6 & 0x1FFFFFFFFF) };
	if (FrameSizeType > TAK_FRAME_2048) {
		return false;
	}

	// Audio format
	const std::uint8_t DataType{ static_cast<std::uint8_t>((buf[6] >> 1 & 0x7)) }; // 0 - PCM
	const std::uint32_t SampleRate{ static_cast<std::uint32_t>((*reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(&buf[6]))) >> 4 & 0x3FFFF) + 6000) };
	const std::uint16_t SampleBits{ static_cast<std::uint16_t>((*reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(&buf[8]))) >> 6 & 0x1F) + 8) };
	const std::uint8_t ChannelNum{ static_cast<std::uint8_t>((buf[9] >> 3 & 0xF) + 1) };
	const std::uint8_t HasExtension{ static_cast<std::uint8_t>(buf[9] >> 7) };
	if (DataType != 0) {
		return false;
	}
	DWORD   ChannelMask{ 0U };
	if (HasExtension && (size >= 11)) {
		[[maybe_unused]] const std::uint8_t ValidBitsPerSample{ static_cast<std::uint8_t>((buf[10] & 0x1F) + 1) };
		const std::uint8_t HasSpeakerAssignment{ static_cast<std::uint8_t>((buf[10] >> 5 & 0x1)) };
		if (HasSpeakerAssignment && (size >= (80 + ChannelNum * 6 + 7) / 8)) {
			int ch{ 1 };
			int bytepos{ 10 };
			do {
				ChannelMask |= (ch++ <= ChannelNum) ? tak_channels[*reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(&buf[bytepos + 0]))) >> 6 & 0x3F] : 0;
				ChannelMask |= (ch++ <= ChannelNum) ? tak_channels[*reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(&buf[bytepos + 1]))) >> 4 & 0x3F] : 0;
				ChannelMask |= (ch++ <= ChannelNum) ? tak_channels[buf[bytepos + 2] >> 2 & 0x3F]              : 0;
				ChannelMask |= (ch++ <= ChannelNum) ? tak_channels[buf[bytepos + 3] & 0x3F]                   : 0;
				bytepos += 3;
			} while (ch <= ChannelNum);
		}
	}
	//if (ChannelMask == 0) {
	//	ChannelMask = GetDefChannelMask(ChannelNum);
	//}

	int nb_samples, max_nb_samples;
	if (FrameSizeType <= TAK_FRAME_250ms) {
		nb_samples     = SampleRate * frame_duration_type_quants[FrameSizeType] >> 5;
		max_nb_samples = 16384;
	} else if (FrameSizeType < std::size(frame_duration_type_quants)) {
		nb_samples     = frame_duration_type_quants[FrameSizeType];
		max_nb_samples = SampleRate * frame_duration_type_quants[TAK_FRAME_250ms] >> 5;
	} else {
		return false;
	}

	m_samplerate  = SampleRate;
	m_bitdepth    = SampleBits;
	m_channels    = ChannelNum;
	m_layout      = ChannelMask;
	m_samples     = SampleNum;
	m_framelen    = nb_samples;
	m_totalframes = m_samples / m_framelen;

	return true;
}

[[nodiscard]] HRESULT CTAKFile::Open(CBaseSplitterFile* const pFile, const int headerpos) {
	m_pFile = pFile;
	m_pFile->Seek(headerpos);

	DWORD id{ 0U };
	if ((m_pFile->ByteRead(&id, 4) != S_OK) || (id != FCC('tBaK'))) {
		return E_FAIL;
	}

	BOOL bLastFrame{ static_cast<BOOL>(FALSE) };
	BOOL bIsEnd{ static_cast<BOOL>(FALSE) };
	while ((m_pFile->GetRemaining() >= 4) && !bIsEnd) {
		TAKMetaDataType type{ static_cast<TAKMetaDataType>((m_pFile->BitRead(8) & 0x7f)) };
		int size{ static_cast<int>(m_pFile->BitRead(24)) };
		BSWAP24(size);

		m_startpos				= std::min(m_pFile->GetPos() + size, m_pFile->GetLength());

		std::unique_ptr<BYTE[]> buffer;

		switch (type) {
			case TAK_METADATA_STREAMINFO:
			case TAK_METADATA_LAST_FRAME:
				{
					buffer.reset(new(std::nothrow) BYTE[size]);
					if (!buffer) {
						return E_FAIL;
					}
					if (m_pFile->ByteRead(buffer.get(), size) != S_OK) {
						return E_FAIL;
					}

					// check crc
					m_pFile->Seek(m_pFile->GetPos() - 3);
					int crc{ static_cast<int>(m_pFile->BitRead(24)) };
					BSWAP24(crc);
					if (crc != crc_octets(buffer.get(), size - 3)) {
						return E_FAIL;
					}
				}
				break;
			case TAK_METADATA_END:
				{
					m_endpos += m_pFile->GetPos();

					// parse APE Tag Header
					const __int64 cur_pos{ static_cast<__int64>(m_pFile->GetPos()) };
					if (cur_pos + APE_TAG_FOOTER_BYTES < m_pFile->GetLength()) {
						std::size_t tag_size;
						ReadApeTag(tag_size);

						m_pFile->Seek(cur_pos);
					}

					bIsEnd = TRUE;
				}
				break;
			default:
				m_pFile->Seek(m_pFile->GetPos() + size);
		}

		if (type == TAK_METADATA_STREAMINFO) {
			if (!ParseTAKStreamInfo(buffer.get(), size - 3)) {
				return E_FAIL;
			}
			m_rtduration = m_samples * UNITS / m_samplerate;

			m_extradata.SetSize(size - 3);
			std::memcpy(m_extradata.Data(), buffer.get(), m_extradata.Bytes());
		}
		else if (type == TAK_METADATA_LAST_FRAME) {
			bLastFrame				= TRUE;
			const std::uint64_t LastFramePos{ static_cast<std::uint64_t>(*reinterpret_cast<std::uint64_t*>(const_cast<void*>(static_cast<const void*>(buffer.get()))) & 0xFFFFFFFFFF) };
			const std::uint64_t LastFrameSize{ static_cast<std::uint64_t>(*reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(&buffer[4]))) >> 8) };

			m_endpos				= LastFramePos + LastFrameSize;
		}
	}

	if (!bLastFrame) {
		m_endpos = m_pFile->GetLength();
	}

	if (m_startpos > m_endpos) {
		ASSERT(0);
		m_startpos = m_endpos;
	}

	m_pFile->Seek(m_startpos);

	return S_OK;
}

[[nodiscard]] REFERENCE_TIME CTAKFile::Seek(const REFERENCE_TIME rt) {
	REFERENCE_TIME seekTime{ rt };
#define BUFSIZE 32
#define BACKSTEP (12288 - BUFSIZE)

	if (seekTime <= 0) {
		m_pFile->Seek(m_startpos);
		return 0;
	}

	const int FrameNumber{ static_cast<int>(SCALE64(m_totalframes, seekTime, m_rtduration)) };
	__int64 pos{ static_cast<__int64>(m_startpos + SCALE64(m_endpos - m_startpos, seekTime , m_rtduration)) };
	__int64 start{ static_cast<__int64>(pos) };
	__int64 end{ static_cast<__int64>(m_endpos - BUFSIZE) };

	std::array<BYTE, BUFSIZE> buf{};
	int direction{ 0 };
	int CurFrmNum{ -1 };
	__int64 CurFrmPos{ static_cast<__int64>(m_endpos) };

	while ((pos >= m_startpos) && (pos < end)) {
		m_pFile->Seek(pos);
		WORD sync{ 0U };
		m_pFile->ByteRead(&sync, sizeof(sync));
		if (sync == 0xA0FF) {
			m_pFile->Seek(pos);
			m_pFile->ByteRead(buf.data(), BUFSIZE);

			const int ret{ static_cast<int>(GetTAKFrameNumber(buf.data(), (sizeof(buf[0]) * buf.size()))) };
			if (ret >= 0) {
				CurFrmNum = ret;
				CurFrmPos = pos;
				if ((direction <= 0) && (CurFrmNum > FrameNumber)) {
					direction = -1;
					end = start;
					start = std::max(m_startpos, start - BACKSTEP);
					pos = start;
					continue;
				}
				if ((direction >= 0) && (CurFrmNum < FrameNumber)) {
					direction = +1;
					pos = std::min(end, pos + 32 * (FrameNumber - CurFrmNum));
					continue;
				}
				break; // CurFrmNum == FrameNumber or direction changed
			}
		}
		++pos;
		if ((pos == end) && (direction == -1)) {
			end = start;
			start = std::max(m_startpos, start - BACKSTEP);
			pos = start;
		}
	}

	DLog(L"CTAKFile::Seek() : Seek to frame number %d (%d)", CurFrmNum, FrameNumber);

	m_pFile->Seek(CurFrmPos);

	seekTime = CurFrmNum < 0 ? m_rtduration : SCALE64(UNITS, CurFrmNum * m_framelen, m_samplerate);
	return seekTime;
}

[[nodiscard]] int CTAKFile::GetAudioFrame(CPacket* const packet, const REFERENCE_TIME rtStart) {
	if (m_pFile->GetPos() >= m_endpos) {
		return 0;
	}

	std::array<BYTE, 128 * KILOBYTE> buffer{};
	int size{ 0 };
	int pos{ 1 };
	bool syncfound{ false };

	while (!syncfound) {
		const int len{ static_cast<int>(std::min(1024LL, m_endpos - m_pFile->GetPos())) };

		if ((len <= 0) || (size + len >= static_cast<int>(std::size(buffer))) || (m_pFile->ByteRead(buffer.data() + size, len) != S_OK)) {
			break;
		}
		size += len;

		for (; pos < (size - 2); ++pos) {
			if (GETU16(buffer.data() + pos) == 0xA0FF) {
				syncfound = true;
				m_pFile->Seek(m_pFile->GetPos() + pos - size);
				size = pos;
				break;
			}
		}
	}

	if (!packet->SetCount(size)) {
		return 0;
	}

	std::memcpy(packet->data(), buffer.data(), size);

	packet->rtStart	= rtStart;
	packet->rtStop	= rtStart + UNITS * m_framelen / m_samplerate;

	return size;
}
