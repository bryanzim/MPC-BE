/*
 * (C) 2012-2022 see Authors.txt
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

#include <cstddef>


#include <map>
#include <memory>
#include "CUE.h"
#include "GolombBuffer.h"

//
// ID3TagItem class
//

enum ID3Type {
	ID3_TYPE_STRING,
	ID3_TYPE_BINARY
};

class CID3TagItem
{
public:

	CID3TagItem(const DWORD tag, const CString& value)
		: m_type{ID3_TYPE_STRING}
		, m_tag{tag}
		, m_value{value} {}

	CID3TagItem(const DWORD tag, std::vector<BYTE>&& data, const CString& mime, const CString& value)
		: m_type{ID3_TYPE_BINARY}
		, m_tag{tag}
		, m_Mime{mime}
		, m_Data{std::move(data)}
		, m_value{value} {}

	[[nodiscard]] constexpr DWORD GetTag() const noexcept { return m_tag; }
	[[nodiscard]] CString GetValue() const noexcept { return m_value; }
	[[nodiscard]] CString GetMime() const noexcept { return m_Mime; }
	[[nodiscard]] const BYTE* GetData() const noexcept { return m_Data.data(); }
	[[nodiscard]] std::size_t GetDataLen() const noexcept { return m_Data.size(); }
	[[nodiscard]] constexpr ID3Type GetType() const noexcept { return m_type; }

protected:
	DWORD             m_tag;

	// text value
	CString           m_value;

	// binary value
	std::vector<BYTE> m_Data;
	CString           m_Mime;

	ID3Type           m_type;
};

//
// ID3Tag class
//

using pID3TagItem = std::unique_ptr<CID3TagItem>;

class CID3Tag
{
protected:
	BYTE m_major;
	BYTE m_flags;

	[[nodiscard]] CString ReadText(CGolombBuffer& gb, const DWORD size, const BYTE encoding);
	[[nodiscard]] CString ReadField(CGolombBuffer& gb, DWORD &size, const BYTE encoding);

	[[nodiscard]] pID3TagItem ReadTag(const DWORD tag, CGolombBuffer& gbData, DWORD &size);
	void ReadChapter(CGolombBuffer& gbData, DWORD &size);

public:
	std::map<DWORD, CString> Tags;
	std::list<pID3TagItem>   TagItems;
	std::list<Chapters>      ChaptersList;

	explicit CID3Tag(const BYTE major = 0U, const BYTE flags = 0U);
	~CID3Tag() = default;

	// tag reading
	[[nodiscard]] BOOL ReadTagsV2(BYTE * const buf, const std::size_t len);
	[[nodiscard]] BOOL ReadTagsV1(BYTE * const buf, const std::size_t len);
};

// additional functions
void SetID3TagProperties(IBaseFilter* const pBF, const CID3Tag* const pID3tag);

// ID3v2
static unsigned int hexdec2uint(const unsigned int size)
{
	return (((size & 0x7F000000) >> 3) |
			((size & 0x007F0000) >> 2) |
			((size & 0x00007F00) >> 1) |
			((size & 0x0000007F)));
}

#define ID3v2_HEADER_SIZE 10
[[nodiscard]] static int id3v2_match_len(const unsigned char * const buf) {
	if ((buf[0] == 'I') && (buf[1] == 'D') && (buf[2] == '3')
			&& (buf[3] != 0xff) && (buf[4] != 0xff)
			&& ((buf[6] & 0x80) == 0)
			&& ((buf[7] & 0x80) == 0)
			&& ((buf[8] & 0x80) == 0)
			&& ((buf[9] & 0x80) == 0)) {
		int len { ((buf[6] & 0x7f) << 21) +
			((buf[7] & 0x7f) << 14) +
			((buf[8] & 0x7f) << 7) +
			(buf[9] & 0x7f) + ID3v2_HEADER_SIZE};

		if (buf[5] & 0x10) {
			len += ID3v2_HEADER_SIZE;
		}
		return len;
	}
	return 0;
}
