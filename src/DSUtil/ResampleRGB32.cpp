/*
* (C) 2017-2022 see Authors.txt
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
#include <cmath>

#include <ppl.h>
#include "ResampleRGB32.h"

// based on https://github.com/uploadcare/pillow-simd/blob/3.4.x/libImaging/Resample.c
// and use same fixes from https://github.com/uploadcare/pillow-simd/blob/4.3-demo/libImaging/Resample.c

#define MAKE_UINT32(u0, u1, u2, u3) (u0 | (u1<<8) | (u2<<16) | (u3<<24))

struct filter_t {
	double (*pfilter)(double x);
	double support;
};

[[nodiscard]] static inline double box_filter(const double x) {
	if ((x >= -0.5) && (x < 0.5))
		{ return 1.0; }
	return 0.0;
}

[[nodiscard]] static inline double bilinear_filter(const double x) {
	double value{ x };
	if (value < 0.0)
		{ value = -value; }
	if (value < 1.0)
		{ return 1.0-value; }
	return 0.0;
}

[[nodiscard]] static inline double hamming_filter(const double x) {
	double value{ x };
	if (value < 0.0)
		{ value = -value; }
	if (value == 0.0)
		{ return 1.0; }
	if (value >= 1.0)
		{ return 0.0; }
	value = value * M_PI;
	return std::sin(value) / value * (0.54f + 0.46f * std::cos(value));
}

[[nodiscard]] static inline double bicubic_filter(const double x) {
	double value{ x };
	// https://en.wikipedia.org/wiki/Bicubic_interpolation#Bicubic_convolution_algorithm
#define a -0.5
	if (value < 0.0)
		{ value = -value; }
	if (value < 1.0)
		{ return ((a + 2.0) * value - (a + 3.0)) * value*value + 1; }
	if (value < 2.0)
		{ return (((value - 5) * value + 8) * value - 4) * a; }
	return 0.0;
#undef a
}

[[nodiscard]] static inline double sinc_filter(const double x) {
	double value{ x };
	if (value == 0.0)
		{ return 1.0; }
	value = value * M_PI;
	return std::sin(value) / value;
}

[[nodiscard]] static inline double lanczos_filter(const double x) {
	// truncated sinc
	if ((-3.0 <= x) && (x < 3.0))
		{ return sinc_filter(x) * sinc_filter(x/3); }
	return 0.0;
}

static filter_t BOX      { box_filter,      0.5 };
static filter_t BILINEAR { bilinear_filter, 1.0 };
static filter_t HAMMING  { hamming_filter,  1.0 };
static filter_t BICUBIC  { bicubic_filter,  2.0 };
static filter_t LANCZOS  { lanczos_filter,  3.0 };

// 8 bits for result. Filter can have negative areas.
// In one cases the sum of the coefficients will be negative,
// in the other it will be more than 1.0. That is why we need
// two extra bits for overflow and int type.
#define PRECISION_BITS (32 - 8 - 2)

std::array<UINT8, 512U> _lookups{
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
	16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
	32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
	48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63,
	64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79,
	80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95,
	96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111,
	112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127,
	128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143,
	144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, 159,
	160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175,
	176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191,
	192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207,
	208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223,
	224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239,
	240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255
};

UINT8 *lookups = &_lookups[128];

[[nodiscard]] static inline UINT8 clip8(const int in) {
	return lookups[in >> PRECISION_BITS];
}

[[nodiscard]] int precompute_coeffs(const int inSize, const int outSize, filter_t* const filterp, int ** const boundsp, double ** const kkp) {
	double support, scale, filterscale;
	double center, ww, ss;
	int xx, x, kmax, xmin, xmax;
	int *bounds;
	double *kk, *k;

	// prepare for horizontal stretch
	filterscale = scale = static_cast<double>(inSize) / outSize;
	if (filterscale < 1.0) {
		filterscale = 1.0;
	}

	// determine support size (length of resampling filter)
	support = filterp->support * filterscale;

	// maximum number of coeffs
	kmax = static_cast<int>(std::ceil(support)) * 2 + 1;

	// check for overflow
	if (outSize > INT_MAX / (kmax * static_cast<int>(sizeof(double)))) {
		return 0;
	}

	// coefficient buffer
	// malloc check ok, overflow checked above
	kk = reinterpret_cast<double*>(const_cast<void*>(static_cast<const void*>(std::malloc(outSize * kmax * sizeof(double)))));
	if (!kk) {
		return 0;
	}

	// malloc check ok, kmax*sizeof(double) > 2*sizeof(int)
	bounds = reinterpret_cast<int*>(const_cast<void*>(static_cast<const void*>(std::malloc(outSize * 2 * sizeof(int)))));
	if (!bounds) {
		std::free(kk);
		return 0;
	}

	for (xx = 0; xx < outSize; ++xx) {
		center = (xx + 0.5) * scale;
		ww = 0.0;
		ss = 1.0 / filterscale;
		// Round the value
		xmin = static_cast<int>((center - support + 0.5));
		if (xmin < 0)
			{ xmin = 0; }
		// Round the value
		xmax = static_cast<int>((center + support + 0.5));
		if (xmax > inSize)
			{ xmax = inSize; }
		xmax -= xmin;
		k = &kk[xx * kmax];
		for (x = 0; x < xmax; ++x) {
			const double w{ static_cast<double>(filterp->pfilter((x + xmin - center + 0.5) * ss)) };
			k[x] = w;
			ww += w;
		}
		for (x = 0; x < xmax; ++x) {
			if (ww != 0.0)
				{ k[x] /= ww; }
		}
		// Remaining values should stay empty if they are used despite of xmax.
		for (; x < kmax; ++x) {
			k[x] = 0;
		}
		bounds[xx * 2 + 0] = xmin;
		bounds[xx * 2 + 1] = xmax;
	}
	*boundsp = bounds;
	*kkp = kk;
	return kmax;
}

[[nodiscard]] int normalize_coeffs_8bpc(const int outSize, const int kmax, double * const prekk, INT32 ** const kkp) {
	int x;
	INT32 *kk;

	// malloc check ok, overflow checked in precompute_coeffs
	kk = reinterpret_cast<INT32*>(const_cast<void*>(static_cast<const void*>(std::malloc(outSize * kmax * sizeof(INT32)))));
	if (!kk) {
		return 0;
	}

	for (x = 0; x < outSize * kmax; ++x) {
		if (prekk[x] < 0) {
			kk[x] = static_cast<int>((-0.5 + prekk[x] * (1 << PRECISION_BITS)));
		} else {
			kk[x] = static_cast<int>((0.5 + prekk[x] * (1 << PRECISION_BITS)));
		}
	}

	*kkp = kk;
	return kmax;
}

void CResampleRGB32::ResampleHorizontal(BYTE* const dest, const int destW, const int H, const BYTE* const src, const int srcW){
	if (m_alpha) {
		concurrency::parallel_for(0, H, [&](int yy) {
			const BYTE* const lineIn{ src + yy * srcW * 4 };
			UINT32* const lineOut = reinterpret_cast<UINT32*>(const_cast<void*>(static_cast<const void*>(dest))) + yy * destW;

			int ss0, ss1, ss2, ss3;
			for (int xx{ 0 }; xx < destW; ++xx) {
				const INT32* const k{ &m_kkHor[xx * m_kmaxHor] };
				const int xmin{ static_cast<int>(m_boundsHor[xx * 2 + 0]) };
				const int xmax{ static_cast<int>(m_boundsHor[xx * 2 + 1]) };
				ss0 = ss1 = ss2 = ss3 = 1 << (PRECISION_BITS - 1);

				for (int x{ 0 }; x < xmax; ++x) {
					ss0 += lineIn[(x + xmin) * 4 + 0] * k[x];
					ss1 += lineIn[(x + xmin) * 4 + 1] * k[x];
					ss2 += lineIn[(x + xmin) * 4 + 2] * k[x];
					ss3 += lineIn[(x + xmin) * 4 + 3] * k[x];
				}

				lineOut[xx] = MAKE_UINT32(clip8(ss0), clip8(ss1), clip8(ss2), clip8(ss3));
			}
		});
	}
	else {
		concurrency::parallel_for(0, H, [&](int yy) {
			const BYTE* const lineIn{ src + yy * srcW * 4 };
			UINT32* const lineOut = reinterpret_cast<UINT32*>(const_cast<void*>(static_cast<const void*>(dest))) + yy * destW;

			int ss0, ss1, ss2;
			for (int xx{ 0 }; xx < destW; ++xx) {
				const INT32* const k{ &m_kkHor[xx * m_kmaxHor] };
				const int xmin{ static_cast<int>(m_boundsHor[xx * 2 + 0]) };
				const int xmax{ static_cast<int>(m_boundsHor[xx * 2 + 1]) };
				ss0 = ss1 = ss2 = 1 << (PRECISION_BITS - 1);

				for (int x{ 0 }; x < xmax; ++x) {
					ss0 += lineIn[(x + xmin) * 4 + 0] * k[x];
					ss1 += lineIn[(x + xmin) * 4 + 1] * k[x];
					ss2 += lineIn[(x + xmin) * 4 + 2] * k[x];
				}

				lineOut[xx] = MAKE_UINT32(clip8(ss0), clip8(ss1), clip8(ss2), 0);
			}
		});
	}
}

void CResampleRGB32::ResampleVertical(BYTE* const dest, const int W, const int destH, const BYTE* const src, [[maybe_unused]] const int srcH){
	if (m_alpha) {
		concurrency::parallel_for(0, destH, [&](int yy) {
			UINT32* const lineOut = reinterpret_cast<UINT32*>(const_cast<void*>(static_cast<const void*>(dest))) + yy * W;
			const INT32* const k{ &m_kkVer[yy * m_kmaxVer] };
			const int ymin{ static_cast<int>(m_boundsVer[yy * 2 + 0]) };
			const int ymax{ static_cast<int>(m_boundsVer[yy * 2 + 1]) };
			int ss0, ss1, ss2, ss3;
			for (int xx{ 0 }; xx < W; ++xx) {
				ss0 = ss1 = ss2 = ss3 = 1 << (PRECISION_BITS - 1);
				for (int y{ 0 }; y < ymax; ++y) {
					const BYTE* const lineIn{ src + (y + ymin) * W * 4 };
					ss0 += lineIn[xx * 4 + 0] * k[y];
					ss1 += lineIn[xx * 4 + 1] * k[y];
					ss2 += lineIn[xx * 4 + 2] * k[y];
					ss3 += lineIn[xx * 4 + 3] * k[y];
				}

				lineOut[xx] = MAKE_UINT32(clip8(ss0), clip8(ss1), clip8(ss2), clip8(ss3));
			}
		});
	}
	else {
		concurrency::parallel_for(0, destH, [&](int yy) {
			UINT32* const lineOut = reinterpret_cast<UINT32*>(const_cast<void*>(static_cast<const void*>(dest))) + yy * W;
			const INT32* const k{ &m_kkVer[yy * m_kmaxVer] };
			const int ymin{ static_cast<int>(m_boundsVer[yy * 2 + 0]) };
			const int ymax{ static_cast<int>(m_boundsVer[yy * 2 + 1]) };
			int ss0, ss1, ss2;
			for (int xx{ 0 }; xx < W; ++xx) {
				ss0 = ss1 = ss2 = 1 << (PRECISION_BITS - 1);
				for (int y{ 0 }; y < ymax; ++y) {
					const BYTE* const lineIn{ src + (y + ymin) * W * 4 };
					ss0 += lineIn[xx * 4 + 0] * k[y];
					ss1 += lineIn[xx * 4 + 1] * k[y];
					ss2 += lineIn[xx * 4 + 2] * k[y];
				}

				lineOut[xx] = MAKE_UINT32(clip8(ss0), clip8(ss1), clip8(ss2), 0);
			}
		});
	}
}

void CResampleRGB32::FreeData() {
	std::free(m_pTemp);
	m_pTemp = nullptr;

	std::free(m_boundsHor);
	m_boundsHor = nullptr;
	std::free(m_kkHor);
	m_kkHor  = nullptr;

	std::free(m_boundsVer);
	m_boundsVer = nullptr;
	std::free(m_kkVer);
	m_kkVer = nullptr;
}

[[nodiscard]] HRESULT CResampleRGB32::Init() {
	FreeData();

	if ((m_srcW <= 0) || (m_srcH <= 0) || (m_destW <= 0) || (m_destH <= 0)) {
		return E_INVALIDARG;
	}

	switch (m_filter) {
	case FILTER_BOX:      m_pFilter = &BOX;      break;
	case FILTER_BILINEAR: m_pFilter = &BILINEAR; break;
	case FILTER_HAMMING:  m_pFilter = &HAMMING;  break;
	case FILTER_BICUBIC:  m_pFilter = &BICUBIC;  break;
	case FILTER_LANCZOS:  m_pFilter = &LANCZOS;  break;
	default:
		return E_INVALIDARG;
	}

	m_bResampleHor = (m_srcW != m_destW);
	m_bResampleVer = (m_srcH != m_destH);

	if (m_bResampleHor && m_bResampleVer) {
		m_pTemp = reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(std::malloc(m_destW * m_srcH * 4))));
		if (!m_pTemp) {
			FreeData();
			return E_OUTOFMEMORY;
		}
	}

	if (m_bResampleHor) {
		double *prekk;
		m_kmaxHor = precompute_coeffs(m_srcW, m_destW, m_pFilter, &m_boundsHor, &prekk);
		if (!m_kmaxHor) {
			FreeData();
			return E_OUTOFMEMORY;
		}
		m_kmaxHor = normalize_coeffs_8bpc(m_destW, m_kmaxHor, prekk, &m_kkHor);
		std::free(prekk);
		if (!m_kmaxHor) {
			FreeData();
			return E_OUTOFMEMORY;
		}
	}

	if (m_bResampleVer) {
		double *prekk;
		m_kmaxVer = precompute_coeffs(m_srcH, m_destH, m_pFilter, &m_boundsVer, &prekk);
		if (!m_kmaxVer) {
			FreeData();
			return E_OUTOFMEMORY;
		}
		m_kmaxVer = normalize_coeffs_8bpc(m_destH, m_kmaxVer, prekk, &m_kkVer);
		std::free(prekk);
		if (!m_kmaxVer) {
			FreeData();
			return E_OUTOFMEMORY;
		}
	}

	m_actual = true;

	return S_OK;
}

CResampleRGB32::~CResampleRGB32()
{
	FreeData();
}

[[nodiscard]] HRESULT CResampleRGB32::SetParameters(const int destW, const int destH, const int srcW, const int srcH, const int filter, const bool alpha) {
	m_alpha = alpha; // does not affect initialization

	if (m_actual && (m_srcW == srcW) && (m_srcH == srcH) && (m_destW == destW) && (m_destH == destH) && (m_filter == filter)) {
		return S_OK;
	}

	m_actual = false;
	m_srcW   = srcW;
	m_srcH   = srcH;
	m_destW  = destW;
	m_destH  = destH;
	m_filter = filter;

	return Init();
}

[[nodiscard]] HRESULT CResampleRGB32::Process(BYTE* const dest, const BYTE* const src){
	if (!m_actual) {
		return E_ABORT;
	}

	if ((m_srcW == m_destW) && (m_srcH == m_destH)) {
		std::memcpy(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(dest))), src, m_srcW * m_srcH * 4);

		return S_OK;
	}

	// two-pass resize, first pass
	if (m_bResampleHor) {
		ResampleHorizontal(m_pTemp ? m_pTemp : dest, m_destW, m_srcH, src, m_srcW);
	}

	// second pass
	if (m_bResampleVer) {
		// can be the original image or horizontally resampled one
		ResampleVertical(dest, m_destW, m_destH, m_pTemp ? m_pTemp : src, m_srcH);
	}

	return S_OK;
}
