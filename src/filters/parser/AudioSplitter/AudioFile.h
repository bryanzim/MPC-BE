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

#pragma once

#include <cstdint>
#include <cstddef>


#include "../BaseSplitter/BaseSplitter.h"
#include "DSUtil/ApeTag.h"
#include "DSUtil/ID3Tag.h"
#include "DSUtil/SimpleBuffer.h"
#include <wmcodecdsp.h>
#include <moreuuids.h>
#include <stdint.h>

class CAudioFile
{
protected:
	CBaseSplitterFile* m_pFile{ nullptr };

	__int64 m_startpos{ 0 };
	__int64 m_endpos{ 0 };

	int   m_samplerate{ 0 };
	int   m_bitdepth{ 0 };
	int   m_channels{ 0 };
	DWORD m_layout{ 0U };

	int   m_block_align{ 0 };
	int   m_block_align_samples{ 1 };

	GUID  m_subtype{ GUID_NULL };
	WORD  m_wFormatTag{ 0U };

	REFERENCE_TIME m_rtduration{ 0 };

	CSimpleBlock<BYTE> m_extradata;

	DWORD m_nAvgBytesPerSec{ 0U };

	std::unique_ptr<CAPETag> m_pAPETag;
	std::unique_ptr<CID3Tag> m_pID3Tag;

public:
	explicit CAudioFile() = default;
	virtual ~CAudioFile();

	[[nodiscard]] static CAudioFile* CreateFilter(CBaseSplitterFile* const pFile);

	[[nodiscard]] constexpr __int64 GetStartPos() const noexcept { return m_startpos; }
	[[nodiscard]] constexpr __int64 GetEndPos() const noexcept { return m_endpos; }
	[[nodiscard]] constexpr REFERENCE_TIME GetDuration() const noexcept { return m_rtduration; }
	[[nodiscard]] virtual bool SetMediaType(CMediaType& mt);
	virtual void SetProperties(IBaseFilter* const pBF);

	virtual HRESULT Open(CBaseSplitterFile* const pFile, const int headerpos) PURE;
	virtual REFERENCE_TIME Seek(const REFERENCE_TIME rt) PURE;
	virtual int GetAudioFrame(CPacket* const packet, const REFERENCE_TIME rtStart) PURE;
	virtual LPCWSTR GetName() const PURE;

	[[nodiscard]] bool ReadApeTag(std::size_t& size);
	[[nodiscard]] bool ReadID3Tag(const std::int64_t size);
};
