/*
 * (C) 2014-2026 see Authors.txt.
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
#include <cstring>
#include <cstdint>
#include <cstddef>

#include <MMReg.h>
#include "AudioHelper.h"

#define limit(a, x, b) if (x < a) { x = a; } else if (x > b) { x = b; }

static const __m128  __32bitScalar    { _mm_set_ps1(INT32_PEAK) };
static const __m128  __32bitScalarDiv { _mm_set_ps1(1.0f / INT32_PEAK) };
static const __m128  __32bitMax       { _mm_set_ps1(-1.0f) };
static const __m128  __32bitMin       { _mm_set_ps1(static_cast<float>(INT24_MAX) / INT24_PEAK) };
static const __m128i __shift          { _mm_set_epi32(0, 0, 0, 8) };

inline static void convert_float_to_int32_sse2(std::int32_t* const pOut, const float* const pIn, const std::size_t allsamples) {
	std::size_t k{ 0U };
	if (allsamples > 3) {
		__m128 __tmpIn{ _mm_setzero_ps() };
		__m128i __tmpOut{ _mm_setzero_si128() };

		for (; k < allsamples - 3; k += 4) {
			__tmpIn  = _mm_loadu_ps(&pIn[k]);                                   // in = pIn
			__tmpIn  = _mm_min_ps(_mm_max_ps(__tmpIn, __32bitMax), __32bitMin); // in = min(max(in, -1.0f), 24MAX)
			__tmpIn  = _mm_mul_ps(__tmpIn, __32bitScalar);                      // in = in * INT32_PEAK

			__tmpOut = _mm_cvtps_epi32(__tmpIn);                                // out = in
			_mm_storeu_si128(reinterpret_cast<__m128i*>(const_cast<void*>(static_cast<const void*>(&pOut[k]))), __tmpOut);                     // pOut = out
		}
	}

	for (; k < allsamples; ++k) {
		pOut[k] = SAMPLE_float_to_int32(pIn[k]);
	}
}

inline static void convert_int32_to_float_sse2(float* const pOut, const std::int32_t* const pIn, const std::size_t allsamples) {
	std::size_t k{ 0U };
	if (allsamples > 3) {
		__m128i __tmpIn{ _mm_setzero_si128() };
		__m128 __tmpOut{ _mm_setzero_ps() };

		for (; k < allsamples - 3; k += 4) {
			__tmpIn  = _mm_loadu_si128(reinterpret_cast<const __m128i*>(const_cast<void*>(static_cast<const void*>(&pIn[k])))); // in = pIn

			__tmpOut = _mm_cvtepi32_ps(__tmpIn);                 // out = in
			__tmpOut = _mm_mul_ps(__tmpOut, __32bitScalarDiv);   // out = out / INT32_PEAK;
			_mm_storeu_ps(&pOut[k], __tmpOut);                   // pOut = out
		}
	}

	for (; k < allsamples; ++k) {
		pOut[k] = SAMPLE_int32_to_float(pIn[k]);
	}
}

inline static void convert_float_to_int24_sse2(BYTE* const pOut, const float* const pIn, const std::size_t allsamples){
	BYTE* pOutPtr{ pOut };
	std::size_t k{ 0U };
	if (allsamples > 3) {
		__m128 __tmpIn{ _mm_setzero_ps() };
		__m128i __tmpOut{ _mm_setzero_si128() };

		for (; k < allsamples - 3; k += 4) {
			__tmpIn  = _mm_loadu_ps(&pIn[k]);                                   // in = pIn
			__tmpIn  = _mm_min_ps(_mm_max_ps(__tmpIn, __32bitMax), __32bitMin); // in = min(max(in, -1.0f), 24MAX)
			__tmpIn  = _mm_mul_ps(__tmpIn, __32bitScalar);                      // in = in * INT32_PEAK

			__tmpOut = _mm_cvtps_epi32(__tmpIn);                                // out = in
			__tmpOut = _mm_srl_epi32(__tmpOut, __shift);                        // out >> 8

			*reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>((pOutPtr))))= _mm_extract_epi32(__tmpOut, 0);                 // pOutPtr = out
			pOutPtr += 3;
			*reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>((pOutPtr))))= _mm_extract_epi32(__tmpOut, 1);
			pOutPtr += 3;
			*reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>((pOutPtr))))= _mm_extract_epi32(__tmpOut, 2);
			pOutPtr += 3;
			*reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>((pOutPtr))))= _mm_extract_epi32(__tmpOut, 3);
			pOutPtr += 3;
		}
	}

	for (; k < allsamples; ++k) {
		const std::int32_t i32{ static_cast<std::int32_t>(SAMPLE_float_to_int32(pIn[k])) };
		INT32_TO_INT24(i32, pOutPtr);
	}
}

#define GETINT(pos) *reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>(pIn + 3 * (k + pos))))
inline static void convert_int24_to_float_sse2(float* const pOut, const BYTE* const pIn, const std::size_t allsamples){
	std::size_t k{ 0U };
	if (allsamples > 3) {
		__m128i __tmpIn{ _mm_setzero_si128() };
		__m128 __tmpOut{ _mm_setzero_ps() };

		for (; k < allsamples - 3; k += 4) {
			__tmpIn = _mm_setr_epi32(GETINT(0), GETINT(1),     // in = pIn
									 GETINT(2), GETINT(3));
			__tmpIn = _mm_sll_epi32(__tmpIn, __shift);         // in << 8

			__tmpOut = _mm_cvtepi32_ps(__tmpIn);               // out = in
			__tmpOut = _mm_mul_ps(__tmpOut, __32bitScalarDiv); // out = out / INT32_PEAK;
			_mm_storeu_ps(&pOut[k], __tmpOut);                 // pOut = out
		}
	}

	for (; k < allsamples; ++k) {
		const std::int32_t i32{ static_cast<std::int32_t>(SAMPLE_int24_to_int32(pIn + 3 * k)) };
		pOut[k] = SAMPLE_int32_to_float(i32);
	}
}

static const __m128  __16bitScalar { _mm_set_ps1(INT16_PEAK) };
static const __m128  __16bitMax{ __32bitMax };
static const __m128  __16bitMin    { _mm_set_ps1(F16MAX) };
static const __m128i __zero        { _mm_setzero_si128() };

inline static void convert_float_to_int16_sse2(std::int16_t* const pOut, const float* const pIn, const std::size_t allsamples) {
	std::size_t k{ 0U };
	if (allsamples > 7) {
		__m128 __tmpInLo{ _mm_setzero_ps() };
		__m128 __tmpInHi{ _mm_setzero_ps() };
		__m128i __tmpOut{ _mm_setzero_si128() };

		for (; k < allsamples - 7; k += 8) {
			__tmpInLo = _mm_loadu_ps(&pIn[k]);                                                   // in = pIn
			__tmpInLo = _mm_min_ps(_mm_max_ps(__tmpInLo, __16bitMax), __16bitMin);               // in = min(max(in, -1.0f), 16MAX)
			__tmpInLo = _mm_mul_ps(__tmpInLo, __16bitScalar);                                    // in = in * INT16_PEAK

			__tmpInHi = _mm_loadu_ps(&pIn[k + 4]);                                               // in = pIn
			__tmpInHi = _mm_min_ps(_mm_max_ps(__tmpInHi, __16bitMax), __16bitMin);               // in = min(max(in, -1.0f), 16MAX)
			__tmpInHi = _mm_mul_ps(__tmpInHi, __16bitScalar);                                    // in = in * INT16_PEAK

			__tmpOut  = _mm_packs_epi32(_mm_cvtps_epi32(__tmpInLo), _mm_cvtps_epi32(__tmpInHi)); // out = in
			_mm_storeu_si128(reinterpret_cast<__m128i*>(const_cast<void*>(static_cast<const void*>(&pOut[k]))), __tmpOut);                                      // pOut = out
		}
	}

	for (; k < allsamples; ++k) {
		pOut[k] = SAMPLE_float_to_int16(pIn[k]);
	}
}

inline static void convert_int16_to_float_sse2(float* const pOut, const std::int16_t* const pIn, const std::size_t allsamples) {
	std::size_t k{ 0U };
	if (allsamples > 7) {
		__m128i __tmpIn{ _mm_setzero_si128() };
		__m128 __tmpOutLo{ _mm_setzero_ps() };
		__m128 __tmpOutHi{ _mm_setzero_ps() };

		for (; k < allsamples - 7; k += 8) {
			__tmpIn    = _mm_loadu_si128(reinterpret_cast<const __m128i*>(const_cast<void*>(static_cast<const void*>(&pIn[k]))));             // in = pIn

			__tmpOutLo = _mm_cvtepi32_ps(_mm_unpacklo_epi16(__zero, __tmpIn)); // out = in
			__tmpOutLo = _mm_mul_ps(__tmpOutLo, __32bitScalarDiv);             // out = out / INT32_PEAK;

			__tmpOutHi = _mm_cvtepi32_ps(_mm_unpackhi_epi16(__zero, __tmpIn)); // out = in
			__tmpOutHi = _mm_mul_ps(__tmpOutHi, __32bitScalarDiv);             // out = out / INT32_PEAK;

			_mm_storeu_ps(&pOut[k], __tmpOutLo);                               // pOut = out
			_mm_storeu_ps(&pOut[k + 4], __tmpOutHi);                           // pOut = out
		}
	}

	for (; k < allsamples; ++k) {
		pOut[k] = SAMPLE_int16_to_float(pIn[k]);
	}
}

[[nodiscard]] SampleFormat GetSampleFormat(const WAVEFORMATEX* const wfe){
	SampleFormat sample_format{ SAMPLE_FMT_NONE };

	const WAVEFORMATEXTENSIBLE* const wfex{ reinterpret_cast<WAVEFORMATEXTENSIBLE*>(const_cast<void*>(static_cast<const void*>(wfe))) };
	const WORD tag{ static_cast<WORD>(wfe->wFormatTag) };

	if ((tag == WAVE_FORMAT_PCM) || ((tag == WAVE_FORMAT_EXTENSIBLE) && (wfex->SubFormat == KSDATAFORMAT_SUBTYPE_PCM))) {
		switch (wfe->wBitsPerSample) {
		case 8:
			sample_format = SAMPLE_FMT_U8;
			break;
		case 16:
			sample_format = SAMPLE_FMT_S16;
			break;
		case 24:
			sample_format = SAMPLE_FMT_S24;
			break;
		case 32:
			sample_format = SAMPLE_FMT_S32;
			break;
		}
	} else if ((tag == WAVE_FORMAT_IEEE_FLOAT) || ((tag == WAVE_FORMAT_EXTENSIBLE) && (wfex->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT))) {
		switch (wfe->wBitsPerSample) {
		case 32:
			sample_format = SAMPLE_FMT_FLT;
			break;
		case 64:
			sample_format = SAMPLE_FMT_DBL;
			break;
		}
	}

	return sample_format;
}

[[nodiscard]] HRESULT convert_to_int16(const SampleFormat sfmt, const unsigned nChannels, const unsigned nSamples, const BYTE* const pIn, std::int16_t* const pOut){
	const BYTE* pInPtr{ pIn };
	std::int16_t* pOutPtr{ pOut };
	const std::size_t allsamples{ static_cast<std::size_t>(nSamples * nChannels) };

	switch (sfmt) {
		case SAMPLE_FMT_U8:
			convert_uint8_to_int16(pOutPtr, reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		case SAMPLE_FMT_S16:
			std::memcpy(pOutPtr, pInPtr, allsamples * sizeof(std::int16_t));
			break;
		case SAMPLE_FMT_S24:
			for (std::size_t i{ 0U }; i < allsamples; ++i) {
				*pOutPtr++ = *reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>((pInPtr + 1)))); // read the high bits only
				pInPtr += 3;
			}
			break;
		case SAMPLE_FMT_S32:
			convert_int32_to_int16(pOutPtr, reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		case SAMPLE_FMT_FLT:
			convert_float_to_int16_sse2(pOutPtr, reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		case SAMPLE_FMT_DBL:
			convert_double_to_int16(pOutPtr, reinterpret_cast<double*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		// planar
		case SAMPLE_FMT_U8P:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				std::uint8_t* const p{ reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + i };
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = SAMPLE_uint8_to_int16(p[nSamples * ch]);
				}
			}
			break;
		case SAMPLE_FMT_S16P:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				std::int16_t* const p{ reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + i };
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = p[nSamples * ch];
				}
			}
			break;
		case SAMPLE_FMT_S32P:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				std::int32_t* const p{ reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + i };
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = SAMPLE_int32_to_int16(p[nSamples * ch]);
				}
			}
			break;
		case SAMPLE_FMT_FLTP:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				float* const p{ reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + i };
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = SAMPLE_float_to_int16(p[nSamples * ch]);
				}
			}
			break;
		case SAMPLE_FMT_DBLP:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				double* const p{ reinterpret_cast<double*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + i };
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = SAMPLE_double_to_int16(p[nSamples * ch]);
				}
			}
			break;
		default:
			return E_INVALIDARG;
	}
	return S_OK;
}

[[nodiscard]] HRESULT convert_to_int24(const SampleFormat sfmt, const unsigned nChannels, const unsigned nSamples, const BYTE* const pIn, BYTE* const pOut){
	const BYTE* pInPtr{ pIn };
	BYTE* pOutPtr{ pOut };
	const std::size_t allsamples{ static_cast<std::size_t>(nSamples * nChannels) };

	switch (sfmt) {
		case SAMPLE_FMT_U8:
			for (std::size_t i{ 0U }; i < allsamples; ++i) {
				*pOutPtr++ = 0;
				*pOutPtr++ = 0;
				*pOutPtr++ = (*pInPtr++) ^ 0x80;
			}
			break;
		case SAMPLE_FMT_S16:
			for (std::size_t i{ 0U }; i < allsamples; ++i) {
				*pOutPtr++ = 0;
				*pOutPtr++ = *pInPtr++;
				*pOutPtr++ = *pInPtr++;
			}
			break;
		case SAMPLE_FMT_S24:
			std::memcpy(pOutPtr, pInPtr, allsamples * 3);
			break;
		case SAMPLE_FMT_S32:
			for (std::size_t i{ 0U }; i < allsamples; ++i) {
				++pInPtr;
				*pOutPtr++ = *pInPtr++;
				*pOutPtr++ = *pInPtr++;
				*pOutPtr++ = *pInPtr++;
			}
			break;
		case SAMPLE_FMT_FLT:
			for (std::size_t i{ 0U }; i < allsamples; ++i) {
				double d{ static_cast<double>((*reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(pInPtr))))) };
				limit(-1, d, D32MAX);
				const std::uint32_t u32{ static_cast<std::uint32_t>(static_cast<std::int32_t>(round_d(d * INT32_PEAK))) };
				INT32_TO_INT24(u32, pOutPtr);
				pInPtr += sizeof(float);
			}
			break;
		case SAMPLE_FMT_DBL:
			for (std::size_t i{ 0U }; i < allsamples; ++i) {
				double d{ static_cast<double>(*reinterpret_cast<double*>(const_cast<void*>(static_cast<const void*>(pInPtr)))) };
				limit(-1, d, D32MAX);
				const std::uint32_t u32{ static_cast<std::uint32_t>(static_cast<std::int32_t>(round_d(d * INT32_PEAK))) };
				INT32_TO_INT24(u32, pOutPtr);
				pInPtr += sizeof(double);
			}
			break;
		// planar
		case SAMPLE_FMT_U8P:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = 0;
					*pOutPtr++ = 0;
					*pOutPtr++ = pInPtr[nSamples * ch + i] ^ 0x80;
				}
			}
			break;
		case SAMPLE_FMT_S16P:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					const std::uint16_t u16{ static_cast<std::uint16_t>((reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))))[nSamples * ch + i]) };
					*pOutPtr++ = 0;
					*pOutPtr++ = static_cast<BYTE>((u16));
					*pOutPtr++ = static_cast<BYTE>((u16 >> 8));
				}
			}
			break;
		case SAMPLE_FMT_S32P:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					const std::uint32_t u32{ static_cast<std::uint32_t>((reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))))[nSamples * ch + i]) };
					INT32_TO_INT24(u32, pOutPtr);
				}
			}
			break;
		case SAMPLE_FMT_FLTP:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					double d{ static_cast<double>((reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(pInPtr))))[nSamples * ch + i]) };
					limit(-1, d, D32MAX);
					const std::uint32_t u32{ static_cast<std::uint32_t>(static_cast<std::int32_t>(round_d(d * INT32_PEAK))) };
					INT32_TO_INT24(u32, pOutPtr);
				}
			}
			break;
		case SAMPLE_FMT_DBLP:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					double d{ static_cast<double>((reinterpret_cast<double*>(const_cast<void*>(static_cast<const void*>(pInPtr))))[nSamples * ch + i]) };
					limit(-1, d, D32MAX);
					const std::uint32_t u32{ static_cast<std::uint32_t>(static_cast<std::int32_t>(round_d(d * INT32_PEAK))) };
					INT32_TO_INT24(u32, pOutPtr);
				}
			}
			break;
		default:
			return E_INVALIDARG;
	}
	return S_OK;
}

[[nodiscard]] HRESULT convert_to_int32(const SampleFormat sfmt, const unsigned nChannels, const unsigned nSamples, const BYTE* const pIn, std::int32_t* const pOut){
	const BYTE* pInPtr{ pIn };
	std::int32_t* pOutPtr{ pOut };
	const std::size_t allsamples{ static_cast<std::size_t>(nSamples * nChannels) };

	switch (sfmt) {
		case SAMPLE_FMT_U8:
			convert_uint8_to_int32(pOutPtr, reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		case SAMPLE_FMT_S16:
			convert_int16_to_int32(pOutPtr, reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		case SAMPLE_FMT_S24:
			convert_int24_to_int32(pOutPtr, pInPtr, allsamples);
			break;
		case SAMPLE_FMT_S32:
			std::memcpy(pOutPtr, pInPtr, nSamples * nChannels * sizeof(std::int32_t));
			break;
		case SAMPLE_FMT_FLT:
			convert_float_to_int32_sse2(pOutPtr, reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		case SAMPLE_FMT_DBL:
			convert_double_to_int32(pOutPtr, reinterpret_cast<double*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		// planar
		case SAMPLE_FMT_U8P:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				std::uint8_t* const p{ reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + i };
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = SAMPLE_uint8_to_int32(p[nSamples * ch]);
				}
			}
			break;
		case SAMPLE_FMT_S16P:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				std::int16_t* const p{ reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + i };
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = SAMPLE_int16_to_int32(p[nSamples * ch]);
				}
			}
			break;
		case SAMPLE_FMT_S32P:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				std::int32_t* const p{ reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + i };
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = p[nSamples * ch];
				}
			}
			break;
		case SAMPLE_FMT_FLTP:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				float* const p{ reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + i };
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = SAMPLE_float_to_int32(p[nSamples * ch]);
				}
			}
			break;
		case SAMPLE_FMT_DBLP:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				double* const p{ reinterpret_cast<double*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + i };
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = SAMPLE_double_to_int32(p[nSamples * ch]);
				}
			}
			break;
		default:
			return E_INVALIDARG;
	}
	return S_OK;
}

[[nodiscard]] HRESULT convert_to_float(const SampleFormat sfmt, const unsigned nChannels, const unsigned nSamples, const BYTE* const pIn, float* const pOut){
	const BYTE* pInPtr{ pIn };
	float* pOutPtr{ pOut };
	const std::size_t allsamples{ static_cast<std::size_t>(nSamples * nChannels) };

	switch (sfmt) {
		case SAMPLE_FMT_U8:
			convert_uint8_to_float(pOutPtr, reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		case SAMPLE_FMT_S16:
			convert_int16_to_float_sse2(pOutPtr, reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		case SAMPLE_FMT_S24:
			convert_int24_to_float_sse2(pOutPtr, pInPtr, allsamples);
			break;
		case SAMPLE_FMT_S32:
			convert_int32_to_float_sse2(pOutPtr, reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		case SAMPLE_FMT_FLT:
			std::memcpy(pOutPtr, pInPtr, allsamples * sizeof(float));
			break;
		case SAMPLE_FMT_DBL:
			convert_double_to_float(pOutPtr, reinterpret_cast<double*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		// planar
		case SAMPLE_FMT_U8P:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				std::uint8_t* const p{ reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + i };
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = SAMPLE_uint8_to_float(p[nSamples * ch]);
				}
			}
			break;
		case SAMPLE_FMT_S16P:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				std::int16_t* const p{ reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + i };
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = SAMPLE_int16_to_float(p[nSamples * ch]);
				}
			}
			break;
		case SAMPLE_FMT_S32P:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				std::int32_t* const p{ reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + i };
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = SAMPLE_int32_to_float(p[nSamples * ch]);
				}
			}
			break;
		case SAMPLE_FMT_FLTP:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				float* const p{ reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + i };
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = p[nSamples * ch];
				}
			}
			break;
		case SAMPLE_FMT_DBLP:
			for (std::size_t i{ 0U }; i < nSamples; ++i) {
				double* const p{ reinterpret_cast<double*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + i };
				for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
					*pOutPtr++ = static_cast<float>(p[nSamples * ch]);
				}
			}
			break;
		default:
			return E_INVALIDARG;
	}
	return S_OK;
}

[[nodiscard]] HRESULT convert_to_planar_float(const SampleFormat sfmt, const unsigned nChannels, const unsigned nSamples, const BYTE* const pIn, float* const pOut){
	const BYTE* pInPtr{ pIn };
	float* pOutPtr{ pOut };
	const std::size_t allsamples{ static_cast<std::size_t>(nSamples * nChannels) };

	switch (sfmt) {
		case SAMPLE_FMT_U8:
			for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
				std::uint8_t* const p{ reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + ch };
				for (std::size_t i{ 0U }; i < nSamples; ++i) {
					*pOutPtr++ = SAMPLE_uint8_to_float(p[nChannels * i]);
				}
			}
			break;
		case SAMPLE_FMT_S16:
			for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
				std::int16_t* const p{ reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + ch };
				for (std::size_t i{ 0U }; i < nSamples; ++i) {
					*pOutPtr++ = SAMPLE_int16_to_float(p[nChannels * i]);
				}
			}
			break;
		case SAMPLE_FMT_S32:
			for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
				std::int32_t* const p{ reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + ch };
				for (std::size_t i{ 0U }; i < nSamples; ++i) {
					*pOutPtr++ = SAMPLE_int32_to_float(p[nChannels * i]);
				}
			}
			break;
		case SAMPLE_FMT_FLT:
			for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
				float* const p{ reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + ch };
				for (std::size_t i{ 0U }; i < nSamples; ++i) {
					*pOutPtr++ = p[nChannels * i];
				}
			}
			break;
		case SAMPLE_FMT_DBL:
			for (unsigned ch{ 0U }; ch < nChannels; ++ch) {
				double* const p{ reinterpret_cast<double*>(const_cast<void*>(static_cast<const void*>(pInPtr))) + ch };
				for (std::size_t i{ 0U }; i < nSamples; ++i) {
					*pOutPtr++ = static_cast<float>(p[nChannels * i]);
				}
			}
			break;
		// planar
		case SAMPLE_FMT_U8P:
			convert_uint8_to_float(pOutPtr, reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		case SAMPLE_FMT_S16P:
			convert_int16_to_float_sse2(pOutPtr, reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		case SAMPLE_FMT_S32P:
			convert_int32_to_float_sse2(pOutPtr, reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		case SAMPLE_FMT_FLTP:
			std::memcpy(pOutPtr, pInPtr, allsamples * sizeof(float));
			break;
		case SAMPLE_FMT_DBLP:
			convert_double_to_float(pOutPtr, reinterpret_cast<double*>(const_cast<void*>(static_cast<const void*>(pInPtr))), allsamples);
			break;
		default:
			return E_INVALIDARG;
	}
	return S_OK;
}

[[nodiscard]] HRESULT convert_float_to(const SampleFormat sfmt, const unsigned nChannels, const unsigned nSamples, const float* const pIn, BYTE* const pOut){
	const std::size_t allsamples{ static_cast<std::size_t>(nSamples * nChannels) };

	switch (sfmt) {
		case SAMPLE_FMT_U8:
			convert_float_to_uint8(reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(pOut))), pIn, allsamples);
			break;
		case SAMPLE_FMT_S16:
			convert_float_to_int16_sse2(reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>(pOut))), reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(pIn))), allsamples);
			break;
		case SAMPLE_FMT_S24:
			convert_float_to_int24_sse2(pOut, pIn, allsamples);
			break;
		case SAMPLE_FMT_S32:
			convert_float_to_int32_sse2(reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>(pOut))), pIn, allsamples);
			break;
		case SAMPLE_FMT_FLT:
			std::memcpy(pOut, pIn, allsamples * sizeof(float));
			break;
		case SAMPLE_FMT_DBL:
			convert_float_to_double(reinterpret_cast<double*>(const_cast<void*>(static_cast<const void*>(pOut))), pIn, allsamples);
			break;
		default:
			return E_INVALIDARG;
	}
	return S_OK;
}
