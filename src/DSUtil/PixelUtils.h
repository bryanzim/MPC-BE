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

#pragma once

extern void CopyPlane(const UINT lines, BYTE* const dst, const UINT dst_pitch, const BYTE* const src, const int src_pitch);

extern void CopyYUV420P(const UINT h, BYTE* const dst, const UINT dst_pitch, const BYTE* const src[3], const UINT src_pitch);
extern void CopyYUV420PSwapUV(const UINT h, BYTE* const dst, const UINT dst_pitch, const BYTE* const src[3], const UINT src_pitch);
extern void CopyYUV420PtoNV12(const UINT w, const UINT h, BYTE* const dst, const UINT dst_pitch, const BYTE* const src[3], const UINT src_pitch);

extern void ConvertYUV420PtoYUY2(const UINT h, BYTE* const dst, const UINT dst_pitch, const BYTE* const src[3], const UINT src_pitch, const bool bInterlaced);

extern void BlendPlane(BYTE* const dst, BYTE* const src, const UINT w, const UINT h, const UINT dstpitch, const UINT srcpitch);
extern void BobPlane(BYTE* const dst, BYTE* const src, const UINT w, const UINT h, const UINT dstpitch, const UINT srcpitch, const bool topfield);
