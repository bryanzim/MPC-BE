/*
 * (C) 2014-2024 see Authors.txt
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

#include <cstring>
#include <cstdint>
#include <cstddef>


#include <mpc_defines.h>

// A dynamic buffer with a guaranteed padded block at the end and no member initialization.
class CPaddedBuffer
{
private:
	std::uint8_t* m_data{ nullptr };
	std::size_t   m_size{ 0U };
	std::size_t   m_capacity{ 0U };
	const std::size_t m_padsize;
	const std::size_t m_alignment;

public:
	explicit CPaddedBuffer(const std::size_t padsize, const std::size_t alignment = 16U)
		: m_padsize{padsize}
		, m_alignment{alignment}
	{
	}
	~CPaddedBuffer()
	{
		Clear();
	}

private:
	[[nodiscard]] bool Reallocate(const std::size_t size) {
		std::size_t capacity{ static_cast<std::size_t>(size + m_padsize) };
		capacity = ALIGN(capacity, 256);

		if (capacity <= m_capacity) {
			return true;
		}

		std::uint8_t* const ptr{ reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(_aligned_realloc(m_data, capacity, m_alignment)))) };
		if (ptr) {
			m_data = ptr;
			m_capacity = capacity;
			return true;
		}

		return false;
	}

public:
	[[nodiscard]] std::uint8_t* Data() {
		return m_data;
	}

	[[nodiscard]] const std::uint8_t* Data() const {
		return m_data;
	}

	[[nodiscard]] constexpr std::size_t Size() const noexcept {
		return m_size;
	}

	[[nodiscard]] bool Resize(const std::size_t size) {
		const bool ok{ static_cast<bool>(Reallocate(size)) };
		if (ok) {
			m_size = size;
			std::memset(m_data + m_size, 0, m_padsize);
		}

		return ok;
	}

	void Clear() {
		::_aligned_free(m_data);
		m_data = nullptr;
		m_size = 0;
		m_capacity = 0;
	}

	[[nodiscard]] bool Append(std::uint8_t* const p, const std::size_t count){
		const std::size_t newsize{ static_cast<std::size_t>(m_size + count) };
		const bool ok{ static_cast<bool>(Reallocate(newsize)) };
		if (ok) {
			std::memcpy(m_data + m_size, p, count);
			m_size = newsize;
			std::memset(m_data + m_size, 0, m_padsize);
		}
		return ok;
	}

	void RemoveHead(const std::size_t count) {
		if (count < m_size) {
			const std::size_t newsize{ static_cast<std::size_t>(m_size - count) };
			std::memmove(m_data, m_data + count, newsize);
			m_size = newsize;
			std::memset(m_data + m_size, 0, m_padsize);
		}
		else {
			m_size = 0;
		}
	}
};
