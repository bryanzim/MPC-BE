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

#include "AudioFile.h"

class CWAVFile : public CAudioFile
{
protected:
	__int64  m_length{ 0 };

	std::unique_ptr<BYTE[]> m_fmtdata;
	DWORD    m_fmtsize{ 0U };

	WORD     m_nBlockAlign{ 0U };
	int      m_blocksize{ 0 };

	REFERENCE_TIME m_rtPrev{ 0 };
	REFERENCE_TIME m_frameDuration{ 0 };

	std::map<DWORD, CStringA> m_info;

	struct RiffChapters : public Chapters {
		DWORD id{ 0U };

		RiffChapters(const CStringW& _name, const REFERENCE_TIME _rt, const DWORD _id)
			: Chapters{_name, _rt}
			, id{_id}
		{}
	};
	std::vector<RiffChapters> m_chapters;

	[[nodiscard]] bool ProcessWAVEFORMATEX();
	[[nodiscard]] HRESULT ReadRIFFINFO(const DWORD chunk_size);

	[[nodiscard]] HRESULT ReadADTLTag(const DWORD chunk_size);
	[[nodiscard]] HRESULT ReadCueTag(const DWORD chunk_size);

	[[nodiscard]] bool CheckDTSAC3CD();

public:
	explicit CWAVFile() = default;
	virtual ~CWAVFile();

	[[nodiscard]] bool SetMediaType(CMediaType& mt)override;
	void SetProperties(IBaseFilter* const pBF)override;

	[[nodiscard]] HRESULT Open(CBaseSplitterFile* const pFile, const int headerpos)override;
	[[nodiscard]] REFERENCE_TIME Seek(const REFERENCE_TIME rt)override;
	[[nodiscard]] int GetAudioFrame(CPacket* const packet, const REFERENCE_TIME rtStart)override;
	[[nodiscard]] LPCWSTR GetName() const override   { return L"WAVE"; };
};
