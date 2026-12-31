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

#include "stdafx.h"
#include <cmath>
#include <cstdint>
#include <cstddef>

#include <basestruct.h>
#include <d3d9.h>
#include <Mferror.h>
#include "Utils.h"

[[nodiscard]] std::uint32_t CountBits(const std::uint32_t v) {
	std::uint32_t bits{ v };
	// used code from \VirtualDub\h\vd2\system\bitmath.h (VDCountBits)
	bits -= (bits >> 1) & 0x55555555;
	bits = ((bits & 0xcccccccc) >> 2) + (bits & 0x33333333);
	bits = (bits + (bits >> 4)) & 0x0f0f0f0f;
	return (bits * 0x01010101) >> 24;
}

[[nodiscard]] std::uint32_t BitNum(const std::uint32_t v, const std::uint32_t b) {
	ASSERT((b != 0) && ((b & (b - 1)) == 0));
	ASSERT(v & b);

	return CountBits(v & (b - 1));
}

void fill_u32(void* const dst, const std::uint32_t c, const std::size_t count){
#ifndef _WIN64
	__asm {
		mov eax, c
		mov ecx, count
		mov edi, dst
		cld
		rep stosd
	}
#else
	const std::size_t count4{ static_cast<std::size_t>(count & ~static_cast<std::size_t>((4 - 1))) };
	std::size_t i{ 0U };

	__m128i val{ _mm_set1_epi32(static_cast<int>(c)) };
	if ((reinterpret_cast<std::uintptr_t>(dst) & 0x0F) == 0) { // 16-byte aligned
		for (; i < count4; i += 4) {
			_mm_store_si128(reinterpret_cast<__m128i*>(const_cast<void*>(static_cast<const void*>(& ((reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(dst))))[i])))), val);
		}
	}
	else {
		for (; i < count4; i += 4) {
			_mm_storeu_si128(reinterpret_cast<__m128i*>(const_cast<void*>(static_cast<const void*>(& ((reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(dst))))[i])))), val);
		}
	}

	for (; i < count; ++i) {
		(reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(dst))))[i] = c;
	}
#endif
}

void memset_u32(void* const dst, const std::uint32_t c, const std::size_t nbytes){
	fill_u32(dst, c, nbytes / 4);
}

void memset_u16(void* const dst, const std::uint16_t c, const std::size_t nbytes){
	memset_u32(dst, c << 16 | c, nbytes);

	const std::size_t n{ static_cast<std::size_t>(nbytes / 2) };
	const std::size_t o{ static_cast<std::size_t>((n / 2) * 2) };
	if ((n - o) == 1) {
		(reinterpret_cast<WORD*>(const_cast<void*>(static_cast<const void*>(dst))))[o] = c;
	}
}

[[nodiscard]] std::uint64_t RescaleU64x32(const std::uint64_t a, const std::uint32_t b, const std::uint32_t c) {
	// used code from \VirtualDub\system\source\math.cpp (VDFractionScale64)
	const std::uint32_t a0{ static_cast<std::uint32_t>(a) };
	const std::uint32_t a1{ static_cast<std::uint32_t>((a >> 32)) };

	const std::uint64_t m0{ static_cast<std::uint64_t>(static_cast<std::uint64_t>(a0) * b) };
	const std::uint64_t m1{ static_cast<std::uint64_t>(static_cast<std::uint64_t>(a1) * b) };

	// collect all multiplier terms
	const std::uint32_t s0{ static_cast<std::uint32_t>(m0) };
	const std::uint32_t s1a{ static_cast<std::uint32_t>((m0 >> 32)) };
	const std::uint32_t s1b{ static_cast<std::uint32_t>(m1) };
	const std::uint32_t s2{ static_cast<std::uint32_t>((m1 >> 32)) };

	// form 96-bit intermediate product
	const std::uint32_t acc0{ static_cast<std::uint32_t>(s0) };
	const std::uint32_t acc1{ static_cast<std::uint32_t>(s1a + s1b) };
	const std::uint32_t acc2{ static_cast<std::uint32_t>(s2 + (acc1 < s1b)) };

	// check for overflow (or divide by zero)
	if (acc2 >= c)
		{ return 0xFFFFFFFFFFFFFFFFULL; }

	// do divide
	const std::uint64_t div1{ static_cast<std::uint64_t>((static_cast<std::uint64_t>(acc2) << 32) + acc1) };
	const std::uint64_t q1{ static_cast<std::uint64_t>(div1 / c) };
	const std::uint64_t div0{ static_cast<std::uint64_t>(((div1 % c) << 32) + acc0) };
	const std::uint32_t q0{ static_cast<std::uint32_t>((div0 / c)) };

	return (q1 << 32) + q0;
}

[[nodiscard]] std::int64_t RescaleI64x32(const std::int64_t a, const std::uint32_t b, const std::uint32_t c) {
	return a < 0 ? -static_cast<std::int64_t>(RescaleU64x32(-a, b, c)) : RescaleU64x32(a, b, c);
}

[[nodiscard]] std::int64_t RescaleI64(const std::int64_t a, const std::int64_t b, const std::int64_t c) {
	return llMulDiv(a, b, c, 0);
}

// code from ffmpeg
[[nodiscard]] std::int64_t av_gcd(const std::int64_t a, const std::int64_t b) {
	if (b) { return av_gcd(b, a%b); }
	else  { return a; }
}

[[nodiscard]] int av_reduce(int * const dst_num, int * const dst_den,
	const std::int64_t num, const std::int64_t den, const std::int64_t max) {
	std::int64_t numerator{ num };
	std::int64_t denominator{ den };
	fraction_t a0{ 0, 1 }, a1{ 1, 0 };
	const int sign{ static_cast<int>((numerator < 0) ^ (denominator < 0)) };
	const std::int64_t gcd{ static_cast<std::int64_t>(av_gcd(std::abs(numerator), std::abs(denominator))) };

	if (gcd) {
		numerator = std::abs(numerator) / gcd;
		denominator = std::abs(denominator) / gcd;
	}
	if ((numerator <= max) && (denominator <= max)) {
		a1 = { static_cast<int>(numerator), static_cast<int>(denominator) };
		denominator = 0;
	}

	while (denominator) {
		std::int64_t x{ static_cast<std::int64_t>(numerator / denominator) };
		const std::int64_t next_den{ static_cast<std::int64_t>(numerator - denominator * x) };
		const std::int64_t a2n{ static_cast<std::int64_t>(x * a1.num + a0.num) };
		const std::int64_t a2d{ static_cast<std::int64_t>(x * a1.den + a0.den) };

		if ((a2n > max) || (a2d > max)) {
			if (a1.num) { x =             (max - a0.num) / a1.num; }
			if (a1.den) { x = std::min(x, (max - a0.den) / a1.den); }

			if (denominator * (2 * x * a1.den + a0.den) > numerator * a1.den)
				{ a1 = { static_cast<int>(x * a1.num + a0.num), static_cast<int>(x * a1.den + a0.den) }; }
			break;
		}

		a0 = a1;
		a1 = { static_cast<int>(a2n), static_cast<int>(a2d) };
		numerator = denominator;
		denominator = next_den;
	}
	ASSERT(av_gcd(a1.num, a1.den) <= 1U);

	*dst_num = sign ? -a1.num : a1.num;
	*dst_den = a1.den;

	return denominator == 0;
}

[[nodiscard]] fraction_t av_d2q(const double d, const int max) {
#define LOG2  0.69314718055994530941723212145817656807550013436025
	fraction_t a;
	int exponent;
	INT64 den;
	if (isnan(d))
		{ return { 0,0 }; }
	if (std::fabs(d) > INT_MAX + 3LL)
		{ return{ d < 0 ? -1 : 1, 0 }; }
	exponent = std::max(static_cast<int>((std::log(std::fabs(d) + 1e-20) / LOG2)), 0);
	den = 1LL << (61 - exponent);
	// (int64_t)rint() and llrint() do not work with gcc on ia64 and sparc64
	av_reduce(&a.num, &a.den, std::floor(d * den + 0.5), den, max);
	if ((!a.num || !a.den) && d && (max>0) && (max<INT_MAX))
		{ av_reduce(&a.num, &a.den, std::floor(d * den + 0.5), den, INT_MAX); }

	return a;
}
//

[[nodiscard]] SIZE ReduceDim(const double value) {
	const fraction_t a{ av_d2q(value, INT_MAX) };
	return{ a.num, a.den };
}

[[nodiscard]] unsigned RoundUp(const unsigned value, const unsigned base) {
	const auto rem{ value % base };
	return rem ? value - rem + base : value;
}

[[nodiscard]] int IncreaseByGrid(const int value, const int step) {
	int snapped{ value };
	const auto r{ snapped % step };
	snapped -= r;
	return r<0 ? snapped : snapped + step;
}

[[nodiscard]] int DecreaseByGrid(const int value, const int step) {
	int snapped{ value };
	const auto r{ snapped % step };
	snapped -= r;
	return r>0 ? snapped : snapped - step;
}

[[nodiscard]] double IncreaseFloatByGrid(const double value, const int step) {
	double snapped{ value };
	if (step > 0) {
		snapped /= step;
	} else {
		snapped *= -step;
	}

	snapped = std::floor(snapped + 0.0625) + 1;

	if (step < 0) {
		snapped /= -step;
	} else {
		snapped *= step;
	}

	return snapped;
}

[[nodiscard]] double DecreaseFloatByGrid(const double value, const int step) {
	double snapped{ value };
	if (step > 0) {
		snapped /= step;
	} else {
		snapped *= -step;
	}

	snapped = std::ceil(snapped - 0.0625) - 1;

	if (step < 0) {
		snapped /= -step;
	} else {
		snapped *= step;
	}

	return snapped;
}

[[nodiscard]] bool AngleStep90(int& angle) {
	if (angle % 90 == 0) {
		angle %= 360;
		if (angle < 0) {
			angle += 360;
		}
		return true;
	}
	return false;
}

[[nodiscard]] bool StrToInt32(const wchar_t* const str, std::int32_t& value){
	wchar_t* end;
	const std::int32_t v{ static_cast<std::int32_t>(std::wcstol(str, &end, 10)) };
	if (end > str) {
		value = v;
		return true;
	}
	return false;
}

[[nodiscard]] bool StrToInt32(const char* const str, std::int32_t& value){
	char* end;
	const std::int32_t v{ static_cast<std::int32_t>(std::strtol(str, &end, 10)) };
	if (end > str) {
		value = v;
		return true;
	}
	return false;
}

[[nodiscard]] bool StrToUInt32(const wchar_t* const str, std::uint32_t& value){
	wchar_t* end;
	const std::uint32_t v{ static_cast<std::uint32_t>(std::wcstoul(str, &end, 10)) };
	if (end > str) {
		value = v;
		return true;
	}
	return false;
}

[[nodiscard]] bool StrToInt64(const wchar_t* const str, std::int64_t& value){
	wchar_t* end;
	const std::int64_t v{ static_cast<std::int64_t>(std::wcstoll(str, &end, 10)) };
	if (end > str) {
		value = v;
		return true;
	}
	return false;
}

[[nodiscard]] bool StrToUInt64(const wchar_t* const str, std::uint64_t& value){
	wchar_t* end;
	const std::uint64_t v{ static_cast<std::uint64_t>(std::wcstoull(str, &end, 10)) };
	if (end > str) {
		value = v;
		return true;
	}
	return false;
}

[[nodiscard]] bool StrHexToUInt32(const wchar_t* const str, std::uint32_t& value){
	wchar_t* end;
	const std::uint32_t v{ static_cast<std::uint32_t>(std::wcstoul(str, &end, 16)) };
	if (end > str) {
		value = v;
		return true;
	}
	return false;
}

[[nodiscard]] bool StrHexToUInt64(const wchar_t* const str, std::uint64_t& value){
	wchar_t* end;
	const std::uint64_t v{ static_cast<std::uint64_t>(std::wcstoull(str, &end, 16)) };
	if (end > str) {
		value = v;
		return true;
	}
	return false;
}

[[nodiscard]] bool StrToDouble(const wchar_t* const str, double& value){
	wchar_t* end;
	const double v{ static_cast<double>(std::wcstod(str, &end)) };
	if (end > str) {
		value = v;
		return true;
	}
	return false;
}

[[nodiscard]] CStringW HR2Str(const HRESULT hr) {
	CStringW str;
#define UNPACK_VALUE(VALUE) case VALUE: str = L#VALUE; break;
#define UNPACK_HR_WIN32(VALUE) case (((VALUE) & 0x0000FFFF) | (FACILITY_WIN32 << 16) | 0x80000000): str = L#VALUE; break;
	switch (hr) {
		// Common HRESULT Values https://learn.microsoft.com/en-us/windows/win32/seccrypto/common-hresult-values
		UNPACK_VALUE(S_OK);
#ifdef _WINERROR_
		UNPACK_VALUE(S_FALSE);
		UNPACK_VALUE(E_NOTIMPL);
		UNPACK_VALUE(E_NOINTERFACE);
		UNPACK_VALUE(E_POINTER);
		UNPACK_VALUE(E_ABORT);
		UNPACK_VALUE(E_FAIL);
		UNPACK_VALUE(E_UNEXPECTED);
		UNPACK_VALUE(E_ACCESSDENIED);
		UNPACK_VALUE(E_HANDLE);
		UNPACK_VALUE(E_OUTOFMEMORY);
		UNPACK_VALUE(E_INVALIDARG);
		// some COM Error Codes (Generic) https://learn.microsoft.com/en-us/windows/win32/com/com-error-codes-1
		UNPACK_VALUE(REGDB_E_CLASSNOTREG);
		// some COM Error Codes (UI, Audio, DirectX, Codec) https://learn.microsoft.com/en-us/windows/win32/com/com-error-codes-10
		UNPACK_VALUE(WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT);
		UNPACK_VALUE(WINCODEC_ERR_PROPERTYUNEXPECTEDTYPE);
		// some System Error Codes https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes
		UNPACK_HR_WIN32(ERROR_FILE_NOT_FOUND)
		UNPACK_HR_WIN32(ERROR_MOD_NOT_FOUND);
		UNPACK_HR_WIN32(ERROR_INVALID_WINDOW_HANDLE);
		UNPACK_HR_WIN32(ERROR_CLASS_ALREADY_EXISTS);
#endif
#ifdef __ERRORS__
		// some DirectShow Error and Success Codes https://learn.microsoft.com/en-us/windows/win32/directshow/error-and-success-codes
		UNPACK_VALUE(VFW_E_ENUM_OUT_OF_SYNC);
		UNPACK_VALUE(VFW_E_NOT_COMMITTED);
#endif
#ifdef _D3D9_H_
		// some D3DERR values https://learn.microsoft.com/en-us/windows/win32/direct3d9/d3derr
		UNPACK_VALUE(S_PRESENT_OCCLUDED);
		UNPACK_VALUE(S_PRESENT_MODE_CHANGED);
		UNPACK_VALUE(D3DERR_DEVICEHUNG);
		UNPACK_VALUE(D3DERR_DEVICELOST);
		UNPACK_VALUE(D3DERR_DEVICENOTRESET);
		UNPACK_VALUE(D3DERR_DEVICEREMOVED);
		UNPACK_VALUE(D3DERR_DRIVERINTERNALERROR);
		UNPACK_VALUE(D3DERR_INVALIDCALL);
		UNPACK_VALUE(D3DERR_OUTOFVIDEOMEMORY);
		UNPACK_VALUE(D3DERR_WASSTILLDRAWING);
		UNPACK_VALUE(D3DERR_NOTAVAILABLE);
#endif
#ifdef _MFERROR_H
		// some MF_E values
		UNPACK_VALUE(MF_E_INVALIDSTREAMNUMBER);
		UNPACK_VALUE(MF_E_INVALIDMEDIATYPE);
		UNPACK_VALUE(MF_E_NOTACCEPTING);
		UNPACK_VALUE(MF_E_NO_MORE_TYPES);
		UNPACK_VALUE(MF_E_INVALID_FORMAT);
		UNPACK_VALUE(MF_E_TRANSFORM_NEED_MORE_INPUT);
		UNPACK_VALUE(MF_E_TRANSFORM_STREAM_CHANGE);
		UNPACK_VALUE(MF_E_TRANSFORM_TYPE_NOT_SET);
#endif
	default:
		str.Format(L"0x%08x", hr);
	};
#undef UNPACK_VALUE
#undef UNPACK_HR_WIN32
	return str;
}

// https://learn.microsoft.com/en-us/visualstudio/debugger/how-to-set-a-thread-name-in-native-code
//
// Usage: SetThreadName ((DWORD)-1, "MainThread");
//
const DWORD MS_VC_EXCEPTION{ 0x406D1388U };
#pragma pack(push,8)
struct tagTHREADNAME_INFO
{
	DWORD dwType;     // Must be 0x1000.
	LPCSTR szName;    // Pointer to name (in user addr space).
	DWORD dwThreadID; // Thread ID (-1=caller thread).
	DWORD dwFlags;    // Reserved for future use, must be zero.
};
using THREADNAME_INFO = tagTHREADNAME_INFO;
#pragma pack(pop)
void SetThreadName(const DWORD dwThreadID, const char* const threadName) {
	THREADNAME_INFO info;
	info.dwType = 0x1000;
	info.szName = threadName;
	info.dwThreadID = dwThreadID;
	info.dwFlags = 0;
#pragma warning(push)
#pragma warning(disable: 6320 6322)
	__try {
		RaiseException(MS_VC_EXCEPTION, 0, sizeof(info) / sizeof(ULONG_PTR), reinterpret_cast<ULONG_PTR*>(const_cast<void*>(static_cast<const void*>(&info))));
	}
	__except (EXCEPTION_EXECUTE_HANDLER) {
	}
#pragma warning(pop)
}
