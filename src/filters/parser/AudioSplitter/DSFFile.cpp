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

#include "DSFFile.h"

//
// CDSFFile
//

[[nodiscard]] HRESULT CDSFFile::Open(CBaseSplitterFile* const pFile, const int headerpos) {
	m_pFile = pFile;
	m_pFile->Seek(headerpos);

	UINT32 type32{ 0U };
	UINT64 type64{ 0U };
	if ((m_pFile->ByteRead(&type32, 4) != S_OK) || (type32 != FCC('DSD '))) {
		return E_FAIL;
	}
	if ((m_pFile->ByteRead(&type64, 8) != S_OK) || (type64 != 0x1C)) {
		return E_FAIL;
	}

	m_pFile->Skip(8);

	type64 = 0;
	if (m_pFile->ByteRead(&type64, 8) != S_OK) {
		return E_FAIL;
	}
	const UINT64 id3pos{ static_cast<UINT64>(type64) };
	if (id3pos && (m_pFile->IsRandomAccess())) {
		const __int64 pos{ static_cast<__int64>(m_pFile->GetPos()) };
		m_pFile->Seek(id3pos);
		ReadID3Tag(m_pFile->GetRemaining());

		m_pFile->Seek(pos);
	}

	type32 = 0;
	if ((m_pFile->ByteRead(&type32, 4) != S_OK) || (type32 != FCC('fmt '))) {
		return E_FAIL;
	}

	type64 = 0;
	if ((m_pFile->ByteRead(&type64, 8) != S_OK) || (type64 != 0x34)) {
		return E_FAIL;
	}

	type32 = 0;
	if ((m_pFile->ByteRead(&type32, 4) != S_OK) || (type32 != 1)) {
		return E_FAIL;
	}

	type32 = 0;
	if ((m_pFile->ByteRead(&type32, 4) != S_OK) || type32) {
		return E_FAIL;
	}

	type32 = 0;
	if (m_pFile->ByteRead(&type32, 4) != S_OK) {
		return E_FAIL;
	}

	[[maybe_unused]] const UINT32 channel_type{ static_cast<UINT32>(type32) };

	type32 = 0;
	if ((m_pFile->ByteRead(&type32, 4) != S_OK) || (type32 == 0)) {
		return E_FAIL;
	}
	m_channels = type32;

	type32 = 0;
	if ((m_pFile->ByteRead(&type32, 4) != S_OK) || (type32 < 8)) {
		return E_FAIL;
	}
	m_samplerate = type32 / 8; // hack for ffmpeg decoder
	m_bitdepth = 8; // hack for ffmpeg decoder

	type32 = 0;
	if (m_pFile->ByteRead(&type32, 4) != S_OK) {
		return E_FAIL;
	}

	const UINT32 codec{ static_cast<UINT32>(type32) };
	switch(codec) {
		case 1:
			m_subtype = MEDIASUBTYPE_DSD1;
			break;
		case 8:
			m_subtype = MEDIASUBTYPE_DSD8;
			break;
		default:
			return E_FAIL;
	}

	m_pFile->Skip(8);

	type32 = 0;
	if ((m_pFile->ByteRead(&type32, 4) != S_OK) || (type32 == 0) || (type32 > INT_MAX / static_cast<UINT32>(m_channels))) {
		return E_FAIL;
	}
	m_block_size = type32 * m_channels;
	m_nAvgBytesPerSec = m_samplerate * m_channels;

	m_pFile->Skip(4);

	type32 = 0;
	if ((m_pFile->ByteRead(&type32, 4) != S_OK) || (type32 != FCC('data'))) {
		return E_FAIL;
	}

	type64 = 0;
	if (m_pFile->ByteRead(&type64, 8) != S_OK) {
		return E_FAIL;
	}
	m_length = type64;

	m_length		-= m_length % m_block_size;
	m_startpos		= m_pFile->GetPos();
	m_endpos		= m_startpos + m_length;
	m_rtduration	= 10000000i64 * m_length / m_nAvgBytesPerSec;

	return S_OK;
}

[[nodiscard]] bool CDSFFile::SetMediaType(CMediaType& mt) {
	mt.majortype			= MEDIATYPE_Audio;
	mt.formattype			= FORMAT_WaveFormatEx;
	mt.subtype				= m_subtype;
	mt.SetSampleSize(256000);

	WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(mt.AllocFormatBuffer(sizeof(WAVEFORMATEX))))) };
	std::memset(wfe, 0, sizeof(WAVEFORMATEX));
	//wfe->wFormatTag			= m_wFormatTag;
	wfe->nChannels			= m_channels;
	wfe->nSamplesPerSec		= m_samplerate;
	wfe->wBitsPerSample		= m_bitdepth;
	wfe->nBlockAlign		= m_block_size;
	wfe->nAvgBytesPerSec	= m_nAvgBytesPerSec;

	return true;
}

[[nodiscard]] REFERENCE_TIME CDSFFile::Seek(const REFERENCE_TIME rt) {
	REFERENCE_TIME seekTime{ rt };
	if (seekTime <= 0) {
		m_pFile->Seek(m_startpos);
		return 0;
	}

	__int64 len{ static_cast<__int64>(SCALE64(m_length, seekTime , m_rtduration)) };
	len -= len % m_block_size;
	m_pFile->Seek(m_startpos + len);

	seekTime = 10000000i64 * len / m_nAvgBytesPerSec;

	return seekTime;
}

[[nodiscard]] int CDSFFile::GetAudioFrame(CPacket* const packet, const REFERENCE_TIME rtStart) {
	const __int64 start{ static_cast<__int64>(m_pFile->GetPos()) };

	if (start + m_block_size > m_endpos) {
		return 0;
	}

	const int size{ static_cast<int>(std::min(static_cast<__int64>(m_block_size), m_endpos - start)) };
	if ((!packet->SetCount(size)) || (m_pFile->ByteRead(packet->data(), size) != S_OK)) {
		return 0;
	}

	const __int64 len{ static_cast<__int64>(start - m_startpos) };
	packet->rtStart = SCALE64(m_rtduration, len, m_length);
	packet->rtStop  = SCALE64(m_rtduration, (len + size), m_length);

	return size;
}
