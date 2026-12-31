/*
 * (C) 2012-2025 see Authors.txt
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


#include <variant>
#include "GolombBuffer.h"

#define APE_TAG_FOOTER_BYTES   32
#define APE_TAG_VERSION        2000

#define APE_TAG_FLAG_IS_HEADER (1 << 29)
#define APE_TAG_FLAG_IS_BINARY (1 << 1)

class CAPETag
{
public:
	using binary = std::vector<BYTE>;

protected:
	std::size_t m_TagSize{ 0U };
	std::size_t m_TagFields{ 0U };

	using values = std::variant<CString, binary>;
	using tagItem = std::tuple<CString, CString, values>;

	[[nodiscard]] bool LoadItems(CGolombBuffer &gb);
	void Clear();

public:
	explicit CAPETag() = default;
	~CAPETag() = default;

	[[nodiscard]] virtual bool ReadFooter(BYTE * const buf, const std::size_t len);
	[[nodiscard]] bool ReadTags(BYTE * const buf, const std::size_t len);

	[[nodiscard]] constexpr std::size_t GetTagSize() const noexcept { return m_TagSize; }

	std::list<tagItem> TagItems;
};

// additional functions
void SetAPETagProperties(IBaseFilter* const pBF, const CAPETag* const pAPETag);

class CAPEChapters : public CAPETag
{
public:
	[[nodiscard]] bool ReadFooter(BYTE * const buf, const std::size_t len)override;
};
