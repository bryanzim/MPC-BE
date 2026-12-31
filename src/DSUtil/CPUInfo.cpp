/*
 * (C) 2016-2025 see Authors.txt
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
#include <array>

#include <cstring>

#include <intrin.h>
#include "CPUInfo.h"

#define CPUID_MMX      (1 << 23)
#define CPUID_SSE      (1 << 25)
#define CPUID_SSE2     (1 << 26)
#define CPUID_SSE3     (1 <<  0)
#define CPUID_SSSE3    (1 <<  9)
#define CPUID_SSE41    (1 << 19)
#define CPUID_SSE42    (1 << 20)
#define CPUID_AVX     ((1 << 27) | (1 << 28))
#define CPUID_AVX2    ((1 <<  5) | (1 <<  3) | (1 << 8))

// AMD specifics
#define CPUID_3DNOW    (1 << 31)
#define CPUID_3DNOWEXT (1 << 30)
#define CPUID_MMXEXT   (1 << 22)

static int nCPUType{ static_cast<int>(CPUInfo::PROCESSOR_UNKNOWN) };

[[nodiscard]] static int GetCPUFeatures() {
	unsigned nHighestFeature{ 0U };
	unsigned nHighestFeatureEx{ 0U };
	int      nCPUFeatures{ 0 };
	std::array<int, 4U> nBuff{};
	std::array<char, 13U> szMan{};

	__cpuid(nBuff.data(), 0);
	nHighestFeature   = static_cast<unsigned>(nBuff[0]);
	nHighestFeatureEx = static_cast<unsigned>(nBuff[0]);
	*reinterpret_cast<int*>(const_cast<void*>(static_cast<const void*>(&szMan[0])))  = nBuff[1];
	*reinterpret_cast<int*>(const_cast<void*>(static_cast<const void*>(&szMan[4])))  = nBuff[3];
	*reinterpret_cast<int*>(const_cast<void*>(static_cast<const void*>(&szMan[8])))  = nBuff[2];
	if (std::strcmp(szMan.data(), "GenuineIntel") == 0) {
		nCPUType = CPUInfo::PROCESSOR_INTEL;
	} else if (std::strcmp(szMan.data(), "AuthenticAMD") == 0) {
		nCPUType = CPUInfo::PROCESSOR_AMD;
	}

	if (nHighestFeature >= 1) {
		__cpuid(nBuff.data(), 1);
		if (nBuff[3] & CPUID_MMX)   { nCPUFeatures |= CPUInfo::CPU_MMX; }
		if (nBuff[3] & CPUID_SSE)   { nCPUFeatures |= CPUInfo::CPU_SSE; }
		if (nBuff[3] & CPUID_SSE2)  { nCPUFeatures |= CPUInfo::CPU_SSE2; }
		if (nBuff[2] & CPUID_SSE3)  { nCPUFeatures |= CPUInfo::CPU_SSE3; }
		if (nBuff[2] & CPUID_SSSE3) { nCPUFeatures |= CPUInfo::CPU_SSSE3; }
		if (nBuff[2] & CPUID_SSE41) { nCPUFeatures |= CPUInfo::CPU_SSE4; }
		if (nBuff[2] & CPUID_SSE42) { nCPUFeatures |= CPUInfo::CPU_SSE42; }

		if ((nBuff[2] & CPUID_AVX) == CPUID_AVX) {
			// Check for OS support
			const unsigned long long xcrFeatureMask = _xgetbv(_XCR_XFEATURE_ENABLED_MASK);
			if ((xcrFeatureMask & 0x6) == 0x6) {
				nCPUFeatures |= CPUInfo::CPU_AVX;

				if (nHighestFeature >= 7) {
					__cpuid(nBuff.data(), 7);
					if ((nBuff[1] & CPUID_AVX2) == CPUID_AVX2) {
						nCPUFeatures |= CPUInfo::CPU_AVX2;
					}
				}
			}
		}
	}

	if (nCPUType == CPUInfo::PROCESSOR_AMD) {
		if (nHighestFeatureEx >= 0x80000001) {
			__cpuid(nBuff.data(), 0x80000000);
			if (nBuff[3] & CPUID_3DNOW)    { nCPUFeatures |= CPUInfo::CPU_3DNOW; }
			if (nBuff[3] & CPUID_3DNOWEXT) { nCPUFeatures |= CPUInfo::CPU_3DNOWEXT; }
			if (nBuff[3] & CPUID_MMXEXT)   { nCPUFeatures |= CPUInfo::CPU_MMXEXT; }
		}
	}

	return nCPUFeatures;
}
static const int  nCPUFeatures { GetCPUFeatures() };
static const bool bSSSE3       { static_cast<bool>(nCPUFeatures & CPUInfo::CPU_SSSE3) };
static const bool bSSE4        { static_cast<bool>(nCPUFeatures & CPUInfo::CPU_SSE4) };
static const bool bAVX2        { static_cast<bool>(nCPUFeatures & CPUInfo::CPU_AVX2) };

[[nodiscard]] static DWORD GetProcessorNumber() {
	SYSTEM_INFO SystemInfo { 0 };
	::GetSystemInfo(&SystemInfo);

	return SystemInfo.dwNumberOfProcessors;
}
static const DWORD dwNumberOfProcessors { GetProcessorNumber() };

namespace CPUInfo {
	[[nodiscard]] const int GetType() noexcept { return nCPUType; }
	[[nodiscard]] const int GetFeatures() noexcept { return nCPUFeatures; }
	[[nodiscard]] const DWORD GetProcessorNumber() noexcept { return dwNumberOfProcessors; }

	[[nodiscard]] const bool HaveSSSE3() noexcept { return bSSSE3; }
	[[nodiscard]] const bool HaveSSE4() noexcept { return bSSE4; }
	[[nodiscard]] const bool HaveAVX2() noexcept { return bAVX2; }
} // namespace CPUInfo
