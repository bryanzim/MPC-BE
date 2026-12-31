/*
 * (C) 2020-2026 see Authors.txt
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
#include <cmath>
#include <cstdint>
#include <cstddef>

#include "PixelUtils_AviSynth.h"
#include "PixelUtils_VirtualDub.h"
#include "PixelUtils.h"

#include "pixconv/yuv420_nv12_unscaled.h"

void CopyPlane(const UINT lines, BYTE* const dst, const UINT dst_pitch, const BYTE* const src, const int src_pitch){
	if (dst_pitch == src_pitch) {
		std::memcpy(dst, src, dst_pitch * lines);
		return;
	}

	const UINT linesize{ static_cast<UINT>(std::min<UINT>(std::abs(src_pitch), dst_pitch)) };

	BYTE* dstPtr{ dst };
	const BYTE* srcPtr{ src };
	for (UINT y{ 0U }; y < lines; ++y) {
		std::memcpy(dstPtr, srcPtr, linesize);
		srcPtr += src_pitch;
		dstPtr += dst_pitch;
	}
}

void CopyYUV420P(const UINT h, BYTE* const dst, const UINT dst_pitch, const BYTE* const src[3], const UINT src_pitch)
{
	CopyPlane(h, dst, dst_pitch, src[0], src_pitch); // Y
	BYTE* dstPtr{ dst + (dst_pitch * h) };

	const UINT chromaH{ h / 2 };
	const UINT chromaSrcPitch{ src_pitch / 2 };
	const UINT chromaDstPitch{ dst_pitch / 2 };

	CopyPlane(chromaH, dstPtr, chromaDstPitch, src[1], chromaSrcPitch);
	dstPtr += chromaDstPitch * chromaH;

	CopyPlane(chromaH, dstPtr, chromaDstPitch, src[2], chromaSrcPitch);
}

void CopyYUV420PSwapUV(const UINT h, BYTE* const dst, const UINT dst_pitch, const BYTE* const src[3], const UINT src_pitch)
{
	CopyPlane(h, dst, dst_pitch, src[0], src_pitch); // Y
	BYTE* dstPtr{ dst + (dst_pitch * h) };

	const UINT chromaH{ h / 2 };
	const UINT chromaSrcPitch{ src_pitch / 2 };
	const UINT chromaDstPitch{ dst_pitch / 2 };

	CopyPlane(chromaH, dstPtr, chromaDstPitch, src[2], chromaSrcPitch);
	dstPtr += chromaDstPitch * chromaH;

	CopyPlane(chromaH, dstPtr, chromaDstPitch, src[1], chromaSrcPitch);
}

void CopyYUV420PtoNV12(const UINT w, const UINT h, BYTE* const dst, const UINT dst_pitch, const BYTE* const src[3], const UINT src_pitch)
{
	if (!(dst_pitch % 32) && !(src_pitch % 16)) {
		const std::array<std::ptrdiff_t, 3U> srcStride{ src_pitch, src_pitch / 2, src_pitch / 2 };
		std::array<std::uint8_t*, 2U> dstData{ dst, dst + (dst_pitch * h) };
		const std::array<std::ptrdiff_t, 2U> dstStride{ dst_pitch, dst_pitch };

		convert_yuv420_nv12(src, srcStride.data(), dstData.data(), w, h, dstStride.data());

		return;
	}

	CopyPlane(h, dst, dst_pitch, src[0], src_pitch); // Y

	BYTE* dstPtr{ dst + (dst_pitch * h) };
	const UINT chromaH{ h / 2 };
	const UINT chromaSrcPitch{ src_pitch / 2 };
	const UINT linesize{ static_cast<UINT>(std::min(chromaSrcPitch, dst_pitch)) };

	const BYTE* srcU{ src[1] };
	const BYTE* srcV{ src[2] };

	for (UINT y{ 0U }; y < chromaH; ++y) {
		for (UINT x{ 0U }; x < linesize; ++x) {
			dstPtr[(2 * x) + 0] = srcU[x];
			dstPtr[(2 * x) + 1] = srcV[x];
		}
		dstPtr += dst_pitch;
		srcU += chromaSrcPitch;
		srcV += chromaSrcPitch;
	}
}

void ConvertYUV420PtoYUY2(const UINT h, BYTE* const dst, const UINT dst_pitch, const BYTE* const src[3], const UINT src_pitch, const bool bInterlaced)
{
	const int src_pitch_uv{ static_cast<int>(src_pitch / 2) };

	convert_yuv420p_to_yuy2(src[0], src[1], src[2], src_pitch, src_pitch, src_pitch_uv, dst, dst_pitch, h, bInterlaced);
}

void BlendPlane(BYTE* const dst, BYTE* const src, const UINT w, const UINT h, const UINT dstpitch, const UINT srcpitch){
	BlendPlane(dst, dstpitch, src, srcpitch, w, h);
}

void CopyOddLines(const UINT h, BYTE* const dst, const UINT dst_pitch, BYTE* const src, const UINT src_pitch){
	UINT lines{ h };
	UINT dstPitch{ dst_pitch };
	UINT srcPitch{ src_pitch };
	const UINT linesize{ static_cast<UINT>(std::min(srcPitch, dstPitch)) };

	lines /= 2;
	srcPitch *= 2;
	dstPitch *= 2;

	BYTE* dstPtr{ dst };
	BYTE* srcPtr{ src };
	for (UINT y{ 0U }; y < lines; ++y) {
		std::memcpy(dstPtr, srcPtr, linesize);
		srcPtr += srcPitch;
		dstPtr += dstPitch;
	}
}

void AvgLines8_(BYTE* const dst, const DWORD h, const DWORD pitch){
	if(h <= 1) { return; }

	BYTE* s{ dst };
	BYTE* const d{ dst + ((h - 2) * pitch) };

	for(; s < d; s += pitch*2) {
		BYTE* tmp{ s };

		for (int i{ static_cast<int>(pitch) }; --i; ++tmp) {
				tmp[pitch] = (tmp[0] + tmp[pitch<<1] + 1) >> 1;
		}
	}

	if(!(h&1)) {
		BYTE* const dstPtr{ dst + ((h - 2) * pitch) };
		std::memcpy(dstPtr + pitch, dstPtr, pitch);
	}
}

void BobPlane(BYTE* const dst, BYTE* const src, [[maybe_unused]] const UINT w, const UINT h, const UINT dstpitch, const UINT srcpitch, const bool topfield){
	if(topfield) {
		CopyOddLines(h, dst, dstpitch, src, srcpitch);
		AvgLines8_(dst, h, dstpitch);
	}
	else {
		CopyOddLines(h, dst + dstpitch, dstpitch, src + srcpitch, srcpitch);
		AvgLines8_(dst + dstpitch, h-1, dstpitch);
	}
}
