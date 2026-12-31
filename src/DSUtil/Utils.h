/*
 * (C) 2016-2026 see Authors.txt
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


#include <stdint.h>
#include <numeric>

// If the specified value is out of range, set to default values.
template <typename T>
[[nodiscard]] constexpr T discard(const T& val, const T& def, const T& lo, const T& hi) {
	return ((val > hi) || (val < lo)) ? def : val;
}

// If the specified value is out of set, set to default values.
template <typename T, typename Container>
[[nodiscard]] constexpr T discard(const T& val, const T& def, const Container& vars) {
	static_assert(std::is_same_v<typename Container::value_type, T>,
				  "Container elements must be of type T");

	if (val != def) {
		for (const auto& v : vars) {
			if (val == v) {
				return val;
			}
		}
	}
	return def;
}

// for initializer_list
template <typename T>
[[nodiscard]] constexpr T discard(const T& val, const T& def, const std::initializer_list<T> vars)
{
	if (val != def) {
		for (const auto& v : vars) {
			if (val == v) {
				return val;
			}
		}
	}
	return def;
}

// If the specified value is out of range, update lo or hi values.
template <typename T>
inline void expand_range(const T& val, T& lo, T& hi) {
	if (val > hi) {
		hi = val;
	}
	if (val < lo) { // do not use "else if" because at the beginning 'lo' may be greater than 'hi'
		lo = val;
	}
}

[[nodiscard]] std::uint32_t CountBits(const std::uint32_t v);
[[nodiscard]] std::uint32_t BitNum(const std::uint32_t v, const std::uint32_t b);

void fill_u32(void* const dst, const std::uint32_t c, const std::size_t count);
void memset_u32(void* const dst, const std::uint32_t c, const std::size_t nbytes);
void memset_u16(void* const dst, const std::uint16_t c, const std::size_t nbytes);

// a * b / c
[[nodiscard]] std::uint64_t RescaleU64x32(const std::uint64_t a, const std::uint32_t b, const std::uint32_t c);
// a * b / c
[[nodiscard]] std::int64_t RescaleI64x32(const std::int64_t a, const std::uint32_t b, const std::uint32_t c);
// a * b / c
[[nodiscard]] std::int64_t RescaleI64(const std::int64_t a, const std::int64_t b, const std::int64_t c);

template <typename T>
inline void ReduceDim(T &num, T &den) {
	if ((den > 0) && (num > 0)) {
		const auto gcd{ std::gcd(num, den) };
		num /= gcd;
		den /= gcd;
	}
}

inline void ReduceDim(SIZE &dim) {
	ReduceDim(dim.cx, dim.cy);
}

[[nodiscard]] SIZE ReduceDim(const double value);

[[nodiscard]] unsigned RoundUp(const unsigned value, const unsigned base);

[[nodiscard]] int IncreaseByGrid(const int value, const int step);
[[nodiscard]] int DecreaseByGrid(const int value, const int step);

// steps < 0  mean 1.0/(-step)
[[nodiscard]] double IncreaseFloatByGrid(const double value, const int step);
// steps < 0  mean 1.0/(-step)
[[nodiscard]] double DecreaseFloatByGrid(const double value, const int step);

// checks the multiplicity of the angle of 90 degrees and brings it to the values of 0, 90, 270
[[nodiscard]] bool AngleStep90(int& angle);

// Functions to convert strings to numeric values. On error, the current value does not change and false is returned.

[[nodiscard]] bool StrToInt32(const wchar_t* const str, std::int32_t& value);
[[nodiscard]] bool StrToInt32(const char* const str, std::int32_t& value);
[[nodiscard]] bool StrToUInt32(const wchar_t* const str, std::uint32_t& value);
[[nodiscard]] bool StrToInt64(const wchar_t* const str, std::int64_t& value);
[[nodiscard]] bool StrToUInt64(const wchar_t* const str, std::uint64_t& value);
[[nodiscard]] bool StrHexToUInt32(const wchar_t* const str, std::uint32_t& value);
[[nodiscard]] bool StrHexToUInt64(const wchar_t* const str, std::uint64_t& value);
[[nodiscard]] bool StrToDouble(const wchar_t* const str, double& value);

[[nodiscard]] CStringW HR2Str(const HRESULT hr);

// Usage: SetThreadName ((DWORD)-1, "MainThread");
void SetThreadName(const DWORD dwThreadID, const char* const threadName);
