/*
 * (C) 2021 see Authors.txt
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


class CBitsWriter
{
	std::uint8_t* m_buffer{ nullptr };
	std::size_t m_bufferSize{ 0U };

	std::size_t m_bitPosition{ 0U };
public:
	CBitsWriter(std::uint8_t* const buf, const std::size_t size)
		: m_buffer{buf}
		, m_bufferSize{size}
	{}

	[[nodiscard]] bool writeBits(const std::size_t numBits, const std::uint64_t value) {
	std::size_t remainingBits{ numBits };
		if ((remainingBits > 64) || ((m_bitPosition + remainingBits) > m_bufferSize * 8)) {
			return false;
		}

		auto bytePos{ m_bitPosition >> 3 };
		auto bitOffset{ 8 - (m_bitPosition & 7) };

		m_bitPosition += remainingBits;

		for (; remainingBits > bitOffset; bitOffset = 8) {
			auto bitMask{ (1ull << bitOffset) - 1 };
			m_buffer[bytePos] &= ~bitMask;
			m_buffer[bytePos++] |= (value >> (remainingBits - bitOffset)) & bitMask;

			remainingBits -= bitOffset;
		}
		if (remainingBits == bitOffset) {
			auto bitMask{ (1ull << bitOffset) - 1 };
			m_buffer[bytePos] &= ~bitMask;
			m_buffer[bytePos] |= value & bitMask;
		} else {
			auto bitMask{ (1ull << remainingBits) - 1 };
			m_buffer[bytePos] &= ~(bitMask << (bitOffset - remainingBits));
			m_buffer[bytePos] |= (value & bitMask) << (bitOffset - remainingBits);
		}

		return true;
	}
};
