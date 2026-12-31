/*
 * (C) 2013-2016 see Authors.txt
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

#define INT24_MAX       8388607
#define INT24_MIN     (-8388608)

void gain_uint8(const double factor, const std::size_t allsamples, std::uint8_t* const pData);
void gain_int16(const double factor, const std::size_t allsamples, std::int16_t* const pData);
void gain_int24(const double factor, const std::size_t allsamples, BYTE* const pData);
void gain_int32(const double factor, const std::size_t allsamples, std::int32_t* const pData);
void gain_float(const double factor, const std::size_t allsamples, float* const pData);
void gain_double(const double factor, const std::size_t allsamples, double* const pData);

[[nodiscard]] double get_max_peak_uint8(const std::uint8_t* const pData, const std::size_t allsamples);
[[nodiscard]] double get_max_peak_int16(const std::int16_t* const pData, const std::size_t allsamples);
[[nodiscard]] double get_max_peak_int24(const BYTE* const pData, const std::size_t allsamples);
[[nodiscard]] double get_max_peak_int32(const std::int32_t* const pData, const std::size_t allsamples);
[[nodiscard]] double get_max_peak_float(const float* const pData, const std::size_t allsamples);
[[nodiscard]] double get_max_peak_double(const double* const pData, const std::size_t allsamples);
