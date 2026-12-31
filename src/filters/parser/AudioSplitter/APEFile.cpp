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

#include "APEFile.h"

/* The earliest and latest file formats supported */
#define APE_MIN_VERSION 3800
#define APE_MAX_VERSION 3990

#define MAC_FORMAT_FLAG_8_BIT                 1 // is 8-bit [OBSOLETE]
#define MAC_FORMAT_FLAG_CRC                   2 // uses the new CRC32 error detection [OBSOLETE]
#define MAC_FORMAT_FLAG_HAS_PEAK_LEVEL        4 // uint32 nPeakLevel after the header [OBSOLETE]
#define MAC_FORMAT_FLAG_24_BIT                8 // is 24-bit [OBSOLETE]
#define MAC_FORMAT_FLAG_HAS_SEEK_ELEMENTS    16 // has the number of seek elements after the peak level
#define MAC_FORMAT_FLAG_CREATE_WAV_HEADER    32 // create the wave header on decompression (not stored)

#define APE_EXTRADATA_SIZE 6

struct APEContext {
	/* Derived fields */
	std::uint32_t junklength;
	std::uint32_t firstframe;
	std::uint32_t totalsamples;
	int currentframe;

	/* Info from Descriptor Block */
	std::int16_t fileversion;
	std::int16_t padding1;
	std::uint32_t descriptorlength;
	std::uint32_t headerlength;
	std::uint32_t seektablelength;
	std::uint32_t wavheaderlength;
	std::uint32_t audiodatalength;
	std::uint32_t audiodatalength_high;
	std::uint32_t wavtaillength;
	std::array<std::uint8_t, 16U> md5;

	/* Info from Header Block */
	std::uint16_t compressiontype;
	std::uint16_t formatflags;
	std::uint32_t blocksperframe;
	std::uint32_t finalframeblocks;
	std::uint32_t totalframes;
	std::uint16_t bps;
	std::uint16_t channels;
	std::uint32_t samplerate;

	/* Seektable */
	std::unique_ptr<std::uint32_t[]> seektable;
	std::unique_ptr<std::uint8_t[]> bittable;
};

//
// CAPEFile
//

CAPEFile::CAPEFile()
	: CAudioFile{}
{
	m_subtype = MEDIASUBTYPE_APE;
	m_wFormatTag = 0x5041;
}

[[nodiscard]] HRESULT CAPEFile::Open(CBaseSplitterFile* const pFile, const int headerpos) {
	m_pFile = pFile;
	m_pFile->Seek(headerpos);

	DWORD id{ 0U };
	if ((m_pFile->ByteRead(&id, 4) != S_OK) || (id != FCC('MAC '))) {
		return E_FAIL;
	}

	int version{ 0 };
	m_pFile->ByteRead(&version, 2);
	if (version < APE_MIN_VERSION) {
		DLog(L"CAPEFile::Open() : Attempting to open an APE file with unsupported version. APE file version : %d, MIN Supported version : %d", version, APE_MIN_VERSION);
		return E_FAIL;
	}
	if (version > APE_MAX_VERSION) {
		DLog(L"CAPEFile::Open() : Attempting to open an APE file that was encoded with a version of Monkey's Audio which is newer than filter is supported. APE file version : %d, MAX Supported version : %d", version, APE_MAX_VERSION);
	}

	APEContext ape;
	std::memset(&ape, 0, sizeof(APEContext));
	ape.junklength  = headerpos;
	ape.fileversion = version;

	if (ape.fileversion >= 3980) {
		m_pFile->ByteRead(&ape.padding1            , 2);
		m_pFile->ByteRead(&ape.descriptorlength    , 4);
		m_pFile->ByteRead(&ape.headerlength        , 4);
		m_pFile->ByteRead(&ape.seektablelength     , 4);
		m_pFile->ByteRead(&ape.wavheaderlength     , 4);
		m_pFile->ByteRead(&ape.audiodatalength     , 4);
		m_pFile->ByteRead(&ape.audiodatalength_high, 4);
		m_pFile->ByteRead(&ape.wavtaillength       , 4);
		m_pFile->ByteRead(ape.md5.data()                 , 16);

		// Skip any unknown bytes at the end of the descriptor. This is for future compatibility
		if (ape.descriptorlength > 52) {
			m_pFile->Seek(m_pFile->GetPos() + ape.descriptorlength - 52);
		}

		// Read header data
		m_pFile->ByteRead(&ape.compressiontype , 2);
		m_pFile->ByteRead(&ape.formatflags     , 2);
		m_pFile->ByteRead(&ape.blocksperframe  , 4);
		m_pFile->ByteRead(&ape.finalframeblocks, 4);
		m_pFile->ByteRead(&ape.totalframes     , 4);
		m_pFile->ByteRead(&ape.bps             , 2);
		m_pFile->ByteRead(&ape.channels        , 2);
		m_pFile->ByteRead(&ape.samplerate      , 4);
	} else {
		ape.descriptorlength = 0;
		ape.headerlength = 32;

		m_pFile->ByteRead(&ape.compressiontype , 2);
		m_pFile->ByteRead(&ape.formatflags     , 2);
		m_pFile->ByteRead(&ape.channels        , 2);
		m_pFile->ByteRead(&ape.samplerate      , 4);
		m_pFile->ByteRead(&ape.wavheaderlength , 4);
		m_pFile->ByteRead(&ape.wavtaillength   , 4);
		m_pFile->ByteRead(&ape.totalframes     , 4);
		m_pFile->ByteRead(&ape.finalframeblocks, 4);

		if (ape.formatflags & MAC_FORMAT_FLAG_HAS_PEAK_LEVEL) {
			m_pFile->Seek(m_pFile->GetPos() + 4);
			ape.headerlength += 4;
		}

		if (ape.formatflags & MAC_FORMAT_FLAG_HAS_SEEK_ELEMENTS) {
			m_pFile->ByteRead(&ape.seektablelength, 4);
			ape.headerlength += 4;
			ape.seektablelength *= sizeof(std::int32_t);
		} else {
			ape.seektablelength = ape.totalframes * sizeof(std::int32_t);
		}

		if (ape.formatflags & MAC_FORMAT_FLAG_8_BIT) {
			ape.bps = 8;
		} else if (ape.formatflags & MAC_FORMAT_FLAG_24_BIT) {
			ape.bps = 24;
		} else {
			ape.bps = 16;
		}

		if (ape.fileversion >= 3950) {
			ape.blocksperframe = 73728 * 4;
		} else if ((ape.fileversion >= 3900) || ((ape.fileversion >= 3800)  && (ape.compressiontype >= 4000))) {
			ape.blocksperframe = 73728;
		} else {
			ape.blocksperframe = 9216;
		}

		// Skip any stored wav header
		if (!(ape.formatflags & MAC_FORMAT_FLAG_CREATE_WAV_HEADER)) {
			m_pFile->Seek(m_pFile->GetPos() + ape.wavheaderlength);
		}
	}

	if(!ape.totalframes){
		DLog(L"CAPEFile::Open() : No frames in the file!");
		return E_FAIL;
	}
	if (!ape.samplerate) {
		DLog(L"CAPEFile::Open() : Invalid sample rate");
		return E_FAIL;
	}
	if(ape.totalframes > UINT_MAX / sizeof(APEFrame)){
		DLog(L"CAPEFile::Open() : Too many frames: %u", ape.totalframes);
		return E_FAIL;
	}
	if (ape.seektablelength / static_cast<std::uint32_t>(sizeof(std::uint32_t)) < ape.totalframes) {
		DLog(L"CAPEFile::Open() : Number of seek entries is less than number of frames: %u vs. %u", ape.seektablelength / static_cast<std::uint32_t>(sizeof(std::uint32_t)), ape.totalframes);
		return E_FAIL;
	}

	ape.firstframe = ape.junklength + ape.descriptorlength + ape.headerlength + ape.seektablelength + ape.wavheaderlength;
	if (ape.fileversion < 3810)
		{ ape.firstframe += ape.totalframes; }
	ape.currentframe = 0;

	ape.totalsamples = ape.finalframeblocks;
	if (ape.totalframes > 1) {
		ape.totalsamples += ape.blocksperframe * (ape.totalframes - 1);
	}

	if (ape.seektablelength > 0) {
		ape.seektable.reset(new(std::nothrow) std::uint32_t[ape.seektablelength]);
		if (!ape.seektable) {
			return E_OUTOFMEMORY;
		}
		std::memset(ape.seektable.get(), 0, ape.seektablelength);
		for (std::size_t i{ 0U }; (i < ape.seektablelength / sizeof(std::uint32_t)) && (m_pFile->GetRemaining() >= 4); ++i) {
			m_pFile->ByteRead(&ape.seektable[i], 4);
		}
		if (ape.fileversion < 3810) {
			ape.bittable.reset(new(std::nothrow) std::uint8_t[ape.totalframes]);

			if (!ape.bittable) {
				ape.seektable.reset();
				return E_OUTOFMEMORY;
			}
			std::memset(ape.bittable.get(), 0, ape.totalframes);
			for (std::size_t i{ 0U }; (i < ape.totalframes) && (m_pFile->GetRemaining()); ++i) {
				m_pFile->ByteRead(&ape.bittable[i], 1);
			}
		}
		if (!m_pFile->GetRemaining()) {
			DLog(L"CAPEFile::Open() : File truncated");
		}
	}

	try {
		m_frames.resize(ape.totalframes);
	} catch(...) {
		return E_OUTOFMEMORY;
	}

	m_frames[0].pos     = ape.firstframe;
	m_frames[0].nblocks = ape.blocksperframe;
	m_frames[0].skip    = 0;
	for (std::size_t i{ 1U }; i < ape.totalframes; ++i) {
		m_frames[i].pos      = ape.seektable[i] + ape.junklength;
		m_frames[i].nblocks  = ape.blocksperframe;
		m_frames[i - 1].size = m_frames[i].pos - m_frames[i - 1].pos;
		m_frames[i].skip     = (m_frames[i].pos - m_frames[0].pos) & 3;
	}
	m_frames[ape.totalframes - 1].nblocks = ape.finalframeblocks;
	/* calculate final packet size from total file size, if available */
	const __int64 file_size{ static_cast<__int64>(m_pFile->GetLength()) };
	int final_size{ 0 };
	if (file_size > 0) {
		final_size = file_size - m_frames[ape.totalframes - 1].pos - ape.wavtaillength;
		final_size -= final_size & 3;
	}
	if ((file_size <= 0) || (final_size <= 0)) {
		final_size = ape.finalframeblocks * 8;
	}
	m_frames[ape.totalframes - 1].size = final_size;

	for (std::size_t i{ 0U }; i < ape.totalframes; ++i) {
		if(m_frames[i].skip){
			m_frames[i].pos  -= m_frames[i].skip;
			m_frames[i].size += m_frames[i].skip;
		}
		m_frames[i].size = (m_frames[i].size + 3) & ~3;
	}
	if (ape.fileversion < 3810) {
		for (std::size_t i{ 0U }; i < ape.totalframes; ++i) {
			if ((i < ape.totalframes - 1) && ape.bittable[i + 1]) {
				m_frames[i].size += 4;
			}
			m_frames[i].skip <<= 3;
			m_frames[i].skip  += ape.bittable[i];
		}
	}

	if (ape.seektable) {
		ape.seektable.reset();
	}
	if (ape.bittable) {
		ape.bittable.reset();
	}

	const int total_blocks{ static_cast<int>(((ape.totalframes - 1) * ape.blocksperframe) + ape.finalframeblocks) };

	std::int64_t pts{ 0 };
	for (std::size_t i{ 0U }; i < ape.totalframes; ++i) {
		m_frames[i].pts = pts;
		pts += ape.blocksperframe;
	}

	m_samplerate	= ape.samplerate;
	m_bitdepth		= ape.bps;
	m_channels		= ape.channels;
	if (m_channels == 1) {
		m_layout = SPEAKER_FRONT_CENTER;
	} else if (m_channels == 2) {
		m_layout = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
	}
	m_rtduration	= 10000000i64 * total_blocks / m_samplerate;

	m_extradata.SetSize(APE_EXTRADATA_SIZE);
	std::memcpy(m_extradata.Data() + 0, &ape.fileversion, 2);
	std::memcpy(m_extradata.Data() + 2, &ape.compressiontype, 2);
	std::memcpy(m_extradata.Data() + 4, &ape.formatflags, 2);

	m_startpos = m_pFile->GetPos();
	m_endpos   = file_size;

	if (m_pFile->IsRandomAccess()) {
		if (m_frames[ape.totalframes - 1].pos + 128 <= m_endpos) {
			m_pFile->Seek(m_endpos - 128);
			std::array<BYTE, 128U> buf{};
			if ((m_pFile->ByteRead(buf.data(), 128) == S_OK)
				&& (std::memcmp(buf.data() + 96, "APETAGEX", 8) || std::memcmp(buf.data() + 120, "\0\0\0\0\0\0\0\0", 8))
				&& (std::memcmp(buf.data(), "TAG", 3) == 0)) {
				// ignore ID3v1/1.1 tag
				m_endpos -= 128;
			}
		}

		if (m_frames[ape.totalframes - 1].pos + APE_TAG_FOOTER_BYTES < m_endpos) {
			std::size_t tag_size;
			if (ReadApeTag(tag_size) && (m_frames[ape.totalframes - 1].size > static_cast<int>(tag_size))) {
				m_endpos -= tag_size;
			}
		}
	}

	if (m_frames[ape.totalframes - 1].pos + 128 <= m_endpos) {
		m_frames[ape.totalframes - 1].size = m_endpos - m_frames[ape.totalframes - 1].pos;
	}

	m_pFile->Seek(m_startpos);

	return S_OK;
}

[[nodiscard]] REFERENCE_TIME CAPEFile::Seek(const REFERENCE_TIME rt) {
	REFERENCE_TIME seekTime{ rt };
	if (seekTime <= 0) {
		m_curentframe = 0;
		m_pFile->Seek(m_frames[0].pos);
		return 0;
	}

	const std::int64_t pts{ static_cast<std::int64_t>(seekTime * m_samplerate / 10000000) };

	std::size_t i;
	for (i = 1; i < m_frames.size(); ++i) {
		if (m_frames[i].pts > pts) {
			break;
		}
	}
	m_curentframe = i - 1;

	m_pFile->Seek(m_frames[m_curentframe].pos);
	seekTime = m_frames[m_curentframe].pts * 10000000 / m_samplerate;

	return seekTime;
}

[[nodiscard]] int CAPEFile::GetAudioFrame(CPacket* const packet, const REFERENCE_TIME rtStart) {
	if (m_curentframe >= m_frames.size()) {
		return 0;
	}
	const int size{ static_cast<int>(m_frames[m_curentframe].size + 8) };
	packet->SetCount(size);

	std::memcpy(packet->data(), &m_frames[m_curentframe].nblocks, 4);
	std::memcpy(packet->data() + 4, &m_frames[m_curentframe].skip, 4);

	m_pFile->Seek(m_frames[m_curentframe].pos);
	m_pFile->ByteRead(packet->data() + 8, size - 8);

	packet->rtStart = m_frames[m_curentframe].pts * 10000000 / m_samplerate;
	packet->rtStop  = (m_frames[m_curentframe].pts + m_frames[m_curentframe].nblocks) * 10000000 / m_samplerate;

	++m_curentframe;

	return size;
}
