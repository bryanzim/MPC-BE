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

#include "stdafx.h"
#include <cmath>
#include <cstdint>
#include <cstddef>

#include "math.h"
#include "AudioTools.h"

#define INT8_PEAK       128
#define INT16_PEAK      32768
#define INT24_PEAK      8388608
#define INT32_PEAK      2147483648

#define limit(a, x, b) if ((x) < (a)) { x = a; } else if ((x) > (b)) { x = b;}

// gains

void gain_uint8(const double factor, const std::size_t allsamples, std::uint8_t* const pData){
    std::uint8_t* p{ pData };
    std::uint8_t* const end{ p + allsamples };
    for (; p < end; ++p) {
        double d{ static_cast<double>(factor * static_cast<std::int8_t>((*p ^ 0x80))) };
        limit(INT8_MIN, d, INT8_MAX);
        *p = static_cast<std::uint8_t>(static_cast<std::int8_t>(d)) ^ 0x80;
    }
}

void gain_int16(const double factor, const std::size_t allsamples, std::int16_t* const pData){
    std::int16_t* p{ pData };
    std::int16_t* const end{ p + allsamples };
    for (; p < end; ++p) {
        double d{ static_cast<double>(factor * (*p)) };
        limit(INT16_MIN, d, INT16_MAX);
        *p = static_cast<std::int16_t>(d);
    }
}

void gain_int24(const double factor, const std::size_t allsamples, BYTE* const pData){
    BYTE* pDataPtr{ pData };
    BYTE* const end{ pDataPtr + allsamples * 3 };
    while (pDataPtr < end) {
        std::int32_t i32{ 0 };
        BYTE* const p{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((&i32)))) };
        p[1] = *(pDataPtr);
        p[2] = *(pDataPtr + 1);
        p[3] = *(pDataPtr + 2);
        double d{ static_cast<double>(factor * i32) };
        limit(INT32_MIN, d, INT32_MAX);
        i32 = static_cast<std::int32_t>(d);
        *pDataPtr++ = p[1];
        *pDataPtr++ = p[2];
        *pDataPtr++ = p[3];
    }
}

void gain_int32(const double factor, const std::size_t allsamples, std::int32_t* const pData){
    std::int32_t* p{ pData };
    std::int32_t* const end{ p + allsamples };
    for (; p < end; ++p) {
        double d{ static_cast<double>(factor * (*p)) };
        limit(INT32_MIN, d, INT32_MAX);
        *p = static_cast<std::int32_t>(d);
    }
}

void gain_float(const double factor, const std::size_t allsamples, float* const pData){
    float* p{ pData };
    float* const end{ p + allsamples };
    for (; p < end; ++p) {
        double d{ static_cast<double>(factor * (*p)) };
        limit(-1.0, d, 1.0);
        *p = static_cast<float>(d);
    }
}

void gain_double(const double factor, const std::size_t allsamples, double* const pData){
    double* p{ pData };
    double* const end{ p + allsamples };
    for (; p < end; ++p) {
        double d{ static_cast<double>(factor * (*p)) };
        limit(-1.0, d, 1.0);
        *p = d;
    }
}

// get_peaks

[[nodiscard]] double get_max_peak_uint8(const std::uint8_t* const pData, const std::size_t allsamples){
    int max_peak{ 0 };
    const std::uint8_t* p{ pData };

    for (const std::uint8_t* end{ p + allsamples }; p < end; ++p) {
        const int peak{ static_cast<int>(std::abs(static_cast<std::int8_t>((*p ^ 0x80)))) };
        if (peak > max_peak) {
            max_peak = peak;
        }
    }

    return static_cast<double>(max_peak) / INT8_PEAK;
}

[[nodiscard]] double get_max_peak_int16(const std::int16_t* const pData, const std::size_t allsamples){
    int max_peak{ 0 };
    const std::int16_t* p{ pData };

    for (const std::int16_t* end{ p + allsamples }; p < end; ++p) {
        const int peak{ static_cast<int>(std::abs(*p)) };
        if (peak > max_peak) {
            max_peak = peak;
        }
    }

    return static_cast<double>(max_peak) / INT16_PEAK;
}

[[nodiscard]] double get_max_peak_int24(const BYTE* const pData, const std::size_t allsamples){
    int max_peak{ 0 };
    const BYTE* pDataPtr{ pData };

    const BYTE* const end{ pDataPtr + allsamples * 3 };
    while (pDataPtr < end) {
        std::int32_t i32{ 0 };
        BYTE* const p{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((&i32)))) };
        p[1] = *(pDataPtr++);
        p[2] = *(pDataPtr++);
        p[3] = *(pDataPtr++);
        const int peak{ static_cast<int>(std::abs(i32 >> 8)) };
        if (peak > max_peak) {
            max_peak = peak;
        }
    }

    return static_cast<double>(max_peak) / INT24_PEAK;
}

[[nodiscard]] double get_max_peak_int32(const std::int32_t* const pData, const std::size_t allsamples){
    int max_peak{ 0 };
    const std::int32_t* p{ pData };

    for (const std::int32_t* end{ p + allsamples }; p < end; ++p) {
        if ((*p) == INT32_MIN) {
            return 1.0;
        }
        const int peak{ static_cast<int>(std::abs(*p)) };
        if (peak > max_peak) {
            max_peak = peak;
        }
    }

    return static_cast<double>(max_peak) / INT32_PEAK;
}

[[nodiscard]] double get_max_peak_float(const float* const pData, const std::size_t allsamples){
    float max_peak{ 0.0f };
    const float* p{ pData };

    for (const float* end{ p + allsamples }; p < end; ++p) {
        const float peak{ static_cast<float>(std::fabs(*p)) };
        if (peak > max_peak) {
            max_peak = peak;
        }
    }

    return static_cast<double>(max_peak);
}

[[nodiscard]] double get_max_peak_double(const double* const pData, const std::size_t allsamples){
    double max_peak{ 0.0 };
    const double* p{ pData };

    for (const double* end{ p + allsamples }; p < end; ++p) {
        const double peak{ static_cast<double>(std::fabs(*p)) };
        if (peak > max_peak) {
            max_peak = peak;
        }
    }

    return max_peak;
}
