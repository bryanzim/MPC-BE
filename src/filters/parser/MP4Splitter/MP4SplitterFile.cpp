/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2019 see Authors.txt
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
#include "MP4SplitterFile.h"
#include "Ap4AsyncReaderStream.h"

CMP4SplitterFile::CMP4SplitterFile(IAsyncReader* const pReader, HRESULT& hr)
	: CBaseSplitterFileEx{pReader, hr, FM_FILE | FM_FILE_DL | FM_STREAM}
	, m_pPlayback{nullptr}
{
	if (FAILED(hr)) {
		return;
	}

	hr = Init();
}

CMP4SplitterFile::~CMP4SplitterFile()
{
	SAFE_DELETE(m_pID3Tag);
	delete m_pPlayback;
}

[[nodiscard]] AP4_Movie* CMP4SplitterFile::GetMovie() const {
	ASSERT(m_pPlayback);
	return m_pPlayback ? m_pPlayback->GetMovie() : nullptr;
}

[[nodiscard]] HRESULT CMP4SplitterFile::Init() {
	Seek(0);

	delete m_pPlayback;
	m_pPlayback = nullptr;

	AP4_ByteStream* const stream{ DNew AP4_AsyncReaderStream(this) };

	AP4_Offset pos{ 0 };
	if (BitRead(24) == 'ID3') {
		const BYTE major{ static_cast<BYTE>(BitRead(8)) };
		[[maybe_unused]] const BYTE revision{ static_cast<BYTE>(BitRead(8)) };

		const BYTE flags{ static_cast<BYTE>(BitRead(8)) };

		DWORD size{ static_cast<DWORD>(BitRead(32)) };
		size = hexdec2uint(size);

		if (major <= 4) {
			BYTE* const buf{ DNew BYTE[size] };
			if (SUCCEEDED(ByteRead(buf, size))) {
				m_pID3Tag = DNew CID3Tag(major, flags);
				m_pID3Tag->ReadTagsV2(buf, size);
			}
			delete[] buf;
		}

		pos = size + 10;
	}

	stream->Seek(pos);
	m_pPlayback = DNew AP4_MpcPlayback(*stream, m_AtomFactory, IsURL(), pos);

	AP4_Movie* const movie{ m_pPlayback->GetMovie() };

	stream->Release();

	return movie ? S_OK : E_FAIL;
}
