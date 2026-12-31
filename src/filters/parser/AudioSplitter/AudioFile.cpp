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

#include "AudioFile.h"
#include "AIFFFile.h"
#include "AMRFile.h"
#include "APEFile.h"
#include "DFFFile.h"
#include "DSFFile.h"
#include "DTSHDFile.h"
#include "FLACFile.h"
#include "MPC7File.h"
#include "MPC8File.h"
#include "TAKFile.h"
#include "TTAFile.h"
#include "WavPackFile.h"
#include "WAVFile.h"
#include "Wave64File.h"
#include "RF64File.h"

//
// CAudioFile
//

CAudioFile::~CAudioFile()
{
	m_pFile = nullptr;
}

[[nodiscard]] CAudioFile* CAudioFile::CreateFilter(CBaseSplitterFile* const pFile){
	CAudioFile* pAudioFile{ nullptr };
	pFile->Seek(0);

	union {
		DWORD dw[10];
		BYTE b[40];
	} data;
	if (pFile->ByteRead(&data, sizeof(data)) != S_OK) {
		return nullptr;
	}

	const int id3v2_size{ static_cast<int>(id3v2_match_len(data.b)) };
	if (id3v2_size) {
		// skip ID3V2 metadata
		pFile->Seek(id3v2_size);
		if (pFile->ByteRead(&data, sizeof(data)) != S_OK) {
			return nullptr;
		}
	}

	const DWORD& id{ data.dw[0] };

	if (id == FCC('MAC ')) {
		pAudioFile = DNew CAPEFile();
	}
	else if (id == FCC('tBaK')) {
		pAudioFile = DNew CTAKFile();
	}
	else if (id == FCC('TTA1')) {
		pAudioFile = DNew CTTAFile();
	}
	else if (id == FCC('wvpk')) {
		pAudioFile = DNew CWavPackFile();
	}
	else if ((std::memcmp(&data, AMR_header.data(), AMR_header.size()) == 0) || (std::memcmp(&data, AMRWB_header.data(), AMRWB_header.size()) == 0)) {
		pAudioFile = DNew CAMRFile();
	}
	else if ((id == FCC('RIFF')) && (data.dw[2] == FCC('WAVE'))) {
		pAudioFile = DNew CWAVFile();
	}
	else if ((std::memcmp(&data, w64_guid_riff.data(), w64_guid_riff.size()) == 0) && (std::memcmp(&data.b[24], w64_guid_wave.data(), w64_guid_wave.size()) == 0)) {
		pAudioFile = DNew CWave64File();
	}
	else if ((id == FCC('RF64')) && (data.dw[2] == FCC('WAVE')) && (data.dw[3] == FCC('ds64'))) {
		pAudioFile = DNew CRF64File();
	}
	else if (std::memcmp(&data, chk_DTSHDHDR.data(), chk_DTSHDHDR.size()) == 0) {
		pAudioFile = DNew CDTSHDFile();
	}
	else if ((id == FCC('FRM8')) && (data.dw[3] == FCC('DSD '))) {
		pAudioFile = DNew CDFFFile();
	}
	else if ((id == FCC('DSD ')) && (data.b[4] == 0x1C)) {
		pAudioFile = DNew CDSFFile();
	}
	else if (id == FCC('MPCK')) {
		pAudioFile = DNew CMPC8File();
	}
	else if ((id & 0x0fffffff) == MAKEFOURCC('M','P','+',7)) {
		pAudioFile = DNew CMPC7File();
	}
	else if (id == FCC('fLaC')) {
		pAudioFile = DNew CFLACFile();
	}
	else if ((id == FCC('FORM')) && ((data.dw[2] == FCC('AIFF')) || (data.dw[2] == FCC('AIFC')))) {
		pAudioFile = DNew CAIFFFile();
	}
	else {
		return nullptr;
	}

	if (FAILED(pAudioFile->Open(pFile, id3v2_size))) {
		SAFE_DELETE(pAudioFile);
		return nullptr;
	}

	if (pFile->IsStreaming()) {
		const auto wavFile{ dynamic_cast<CWAVFile*>(pAudioFile) };
		if (!wavFile) {
			SAFE_DELETE(pAudioFile);
			return nullptr;
		}
	}

	if (id3v2_size && (pFile->IsRandomAccess())) {
		pFile->Seek(0);
		pAudioFile->ReadID3Tag(id3v2_size);
	}

	return pAudioFile;
}

[[nodiscard]] bool CAudioFile::SetMediaType(CMediaType& mt) {
	mt.majortype			= MEDIATYPE_Audio;
	mt.formattype			= FORMAT_WaveFormatEx;
	mt.subtype				= m_subtype;
	mt.SetSampleSize(256000);

	if (!m_block_align) {
		m_block_align = m_channels * m_bitdepth / 8;
		m_block_align_samples = 1;
	}

	WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(mt.AllocFormatBuffer(sizeof(WAVEFORMATEX) + m_extradata.Bytes())) };
	wfe->wFormatTag			= m_wFormatTag;
	wfe->nChannels			= m_channels;
	wfe->nSamplesPerSec		= m_samplerate;
	wfe->wBitsPerSample		= m_bitdepth;
	wfe->nBlockAlign		= m_block_align;
	wfe->nAvgBytesPerSec	= m_block_align * m_samplerate / m_block_align_samples;
	wfe->cbSize				= static_cast<WORD>(m_extradata.Bytes());
	std::memcpy(wfe + 1, m_extradata.Data(), m_extradata.Bytes());

	if (!m_nAvgBytesPerSec) {
		m_nAvgBytesPerSec	= wfe->nAvgBytesPerSec;
	}

	return true;
}

void CAudioFile::SetProperties(IBaseFilter* const pBF){
	if (m_pAPETag) {
		SetAPETagProperties(pBF, m_pAPETag.get());
	}

	if (m_pID3Tag) {
		SetID3TagProperties(pBF, m_pID3Tag.get());
	}
}

[[nodiscard]] bool CAudioFile::ReadApeTag(std::size_t& size) {
	size = 0;
	const auto end_pos{ m_endpos ? m_endpos : m_pFile->GetLength() };

	if (end_pos > APE_TAG_FOOTER_BYTES) {
		std::array<BYTE, APE_TAG_FOOTER_BYTES> buf{};
		m_pFile->Seek(end_pos - APE_TAG_FOOTER_BYTES);
		if (m_pFile->ByteRead(buf.data(), APE_TAG_FOOTER_BYTES) == S_OK) {
			m_pAPETag.reset(DNew CAPETag);

			if ((m_pAPETag->ReadFooter(buf.data(), APE_TAG_FOOTER_BYTES)) && (m_pAPETag->GetTagSize())) {
				size = m_pAPETag->GetTagSize();
				if (size < static_cast<std::size_t>(end_pos)) {
					m_pFile->Seek(end_pos - size);
					const std::unique_ptr<BYTE[]> ptr{new(std::nothrow) BYTE[size]};
					if (ptr && (m_pFile->ByteRead(ptr.get(), size) == S_OK)) {
						m_pAPETag->ReadTags(ptr.get(), size);
					}
				}
			}

			if (m_pAPETag->TagItems.empty()) {
				m_pAPETag.reset();
			} else {
				return true;
			}
		}
	}

	return false;
}

[[nodiscard]] bool CAudioFile::ReadID3Tag(const std::int64_t size) {
	if (size < 10) {
		return false;
	}

	struct {
		char tag[3];
		std::uint8_t major;
		std::uint8_t revision;
		std::uint8_t flags;
		std::uint8_t tagsize[4];
	} h;

	if (m_pFile->ByteRead(&h, sizeof(h)) != S_OK) {
		return false;
	}

	if ((h.tag[0] == 'I') && (h.tag[1] == 'D') && (h.tag[2] == '3') && (h.major <= 4)) {
		const int tagsize{ static_cast<int>(hexdec2uint(_byteswap_ulong(GETU32(h.tagsize)))) };

		if (size >= tagsize + 10) {
			const std::unique_ptr<BYTE[]> ptr{new(std::nothrow) BYTE[tagsize]};
			if (ptr && (m_pFile->ByteRead(ptr.get(), tagsize) == S_OK)) {
				m_pID3Tag.reset(DNew CID3Tag(h.major, h.flags));
				m_pID3Tag->ReadTagsV2(ptr.get(), tagsize);

				return true;
			}
		}
	}

	return false;
}
