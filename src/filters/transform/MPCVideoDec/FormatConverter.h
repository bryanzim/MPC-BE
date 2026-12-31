/*
 * (C) 2014-2026 see Authors.txt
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

#include <array>

#include <cstdint>
#include <cstddef>


#include "IMPCVideoDec.h"
#include <stdint.h>
#include <mfobjects.h>
#include "../BaseVideoFilter/VideoFormats.h"

inline constexpr std::array<MPCPixelFormat, 14U> YUV420_8{PixFmt_NV12, PixFmt_YV12, PixFmt_YUY2, PixFmt_YV16, PixFmt_YV24, PixFmt_AYUV, PixFmt_P010, PixFmt_P016, PixFmt_P210, PixFmt_P216, PixFmt_Y410, PixFmt_YUV444P16, PixFmt_Y416, PixFmt_None};
inline constexpr std::array<MPCPixelFormat, 14U> YUV420_10{PixFmt_P010, PixFmt_P016, PixFmt_P210, PixFmt_P216, PixFmt_Y410, PixFmt_YUV444P16, PixFmt_Y416, PixFmt_NV12, PixFmt_YV12, PixFmt_YUY2, PixFmt_YV16, PixFmt_YV24, PixFmt_AYUV, PixFmt_None};
inline constexpr std::array<MPCPixelFormat, 14U> YUV420_16{PixFmt_P016, PixFmt_P010, PixFmt_P216, PixFmt_YUV444P16, PixFmt_Y416, PixFmt_P210, PixFmt_Y410, PixFmt_NV12, PixFmt_YV12, PixFmt_YUY2, PixFmt_YV16, PixFmt_YV24, PixFmt_AYUV, PixFmt_None};

inline constexpr std::array<MPCPixelFormat, 14U> YUV422_8{PixFmt_YUY2, PixFmt_YV16, PixFmt_YV24, PixFmt_AYUV, PixFmt_NV12, PixFmt_YV12, PixFmt_P210, PixFmt_P216, PixFmt_Y410, PixFmt_P010, PixFmt_P016, PixFmt_YUV444P16, PixFmt_Y416, PixFmt_None};
inline constexpr std::array<MPCPixelFormat, 14U> YUV422_10{PixFmt_P210, PixFmt_P216, PixFmt_YUY2, PixFmt_YV16, PixFmt_Y410, PixFmt_P010, PixFmt_P016, PixFmt_YUV444P16, PixFmt_Y416, PixFmt_YV24, PixFmt_AYUV, PixFmt_NV12, PixFmt_YV12, PixFmt_None};
inline constexpr std::array<MPCPixelFormat, 14U> YUV422_16{PixFmt_P216, PixFmt_P210, PixFmt_YUY2, PixFmt_YV16, PixFmt_YUV444P16, PixFmt_Y416, PixFmt_P016, PixFmt_Y410, PixFmt_P010, PixFmt_YV24, PixFmt_AYUV, PixFmt_NV12, PixFmt_YV12, PixFmt_None};

inline constexpr std::array<MPCPixelFormat, 14U> YUV444_8{PixFmt_YV24, PixFmt_AYUV, PixFmt_YUY2, PixFmt_YV16, PixFmt_NV12, PixFmt_YV12, PixFmt_Y410, PixFmt_P210, PixFmt_P216, PixFmt_P010, PixFmt_P016, PixFmt_YUV444P16, PixFmt_Y416, PixFmt_None};
inline constexpr std::array<MPCPixelFormat, 14U> YUV444_10{PixFmt_Y410, PixFmt_YUV444P16, PixFmt_Y416, PixFmt_YV24, PixFmt_AYUV, PixFmt_P210, PixFmt_P216, PixFmt_P010, PixFmt_P016, PixFmt_YUY2, PixFmt_YV16, PixFmt_NV12, PixFmt_YV12, PixFmt_None};
inline constexpr std::array<MPCPixelFormat, 14U> YUV444_16{PixFmt_YUV444P16, PixFmt_Y416, PixFmt_Y410, PixFmt_YV24, PixFmt_AYUV, PixFmt_P216, PixFmt_P016, PixFmt_P210, PixFmt_P010, PixFmt_YUY2, PixFmt_YV16, PixFmt_NV12, PixFmt_YV12, PixFmt_None};

inline constexpr std::array<MPCPixelFormat, 3U> RGB_8{PixFmt_RGB32, PixFmt_RGB48, PixFmt_None};
inline constexpr std::array<MPCPixelFormat, 3U> RGB_16{PixFmt_RGB48, PixFmt_RGB32, PixFmt_None};

struct OutputFormatDesc {
	VFormatDesc					vdesc;
	const std::array<int, 4U>	planeWidth;
	const std::array<int, 4U>	planeHeight;
	const enum AVPixelFormat	av_pix_fmt;
	const int					bpp;
};

extern const std::array<OutputFormatDesc, 15U> s_outputFormats;

[[nodiscard]] const OutputFormatDesc* GetOutputFormatDesc(const int pixfmt);

[[nodiscard]] LPCWSTR GetChromaSubsamplingStr(const enum AVPixelFormat av_pix_fmt);
[[nodiscard]] int GetLumaBits(const enum AVPixelFormat av_pix_fmt);

// CFormatConverter

struct AVFrame;
struct SwsContext;
struct AVPixFmtDescriptor;

enum MPCPixFmtType {
	PFType_unspecified,
	PFType_RGB,

	PFType_YUV420,   // YUV 4:2:0, 8 bit, planar
	PFType_YUV422,   // YUV 4:2:2, 8 bit, planar
	PFType_YUV444,   // YUV 4:2:2, 8 bit, planar
	PFType_YUV420Px, // YUV 4:2:0, 9-16 bit, planar
	PFType_YUV422Px, // YUV 4:2:2, 9-16 bit, planar
	PFType_YUV444Px, // YUV 4:4:4, 9-16 bit, planar

	PFType_NV12,     // YUV 4:2:0, U/V interleaved
	PFType_P01x,     // YUV 4:2:0, 10/12/16-bit, U/V interleaved, MSB aligned
	PFType_P21x,     // YUV 4:2:2, 10/12/16-bit, U/V interleaved, MSB aligned
	PFType_P41x,     // YUV 4:4:4, 10/12/16-bit, U/V interleaved, MSB aligned

	PFType_Y21x,     // YUV 4:2:0, 10/12/16-bit, packed
};

struct FrameProps {
	// basic properties
	enum AVPixelFormat        avpixfmt;
	int                       width{ 0 };
	int                       height{ 0 };
	// additional properties
	const AVPixFmtDescriptor* avpfdesc{ nullptr };
	int                       lumabits{ 0 };
	MPCPixFmtType             pftype{ PFType_unspecified };
	enum AVColorSpace         colorspace;
	enum AVColorRange         colorrange;

	explicit FrameProps();
};

[[nodiscard]] MPCPixFmtType GetPixFmtType(const enum AVPixelFormat av_pix_fmt);

struct _RGBCoeffs  {
	__m128i Ysub;
	__m128i CbCr_center;
	__m128i rgb_add;
	__m128i cy;
	__m128i cR_Cr;
	__m128i cG_Cb_cG_Cr;
	__m128i cB_Cb;
};
using RGBCoeffs = _RGBCoeffs;

using YUVRGBConversionFunc = int (__stdcall *)(const std::uint8_t *srcY, const std::uint8_t *srcU, const std::uint8_t *srcV, std::uint8_t *dst, int width, int height, std::ptrdiff_t srcStrideY, std::ptrdiff_t srcStrideUV, std::ptrdiff_t dstStride, std::ptrdiff_t sliceYStart, std::ptrdiff_t sliceYEnd, const RGBCoeffs *coeffs, const std::uint16_t *dithers);

#define CONV_FUNC_PARAMS const std::uint8_t* const src[4], const std::ptrdiff_t srcStride[4], std::uint8_t* dst[], const int width, const int height, const std::ptrdiff_t dstStride[]

class CFormatConverter
{
private:
	SwsContext* m_pSwsContext{ nullptr };
	FrameProps		m_FProps;

	MPCPixelFormat m_out_pixfmt{ PixFmt_None };

	int			 m_dstRGBRange{ 0 };

	std::array<unsigned, 4U> m_dstStrides{};
	std::array<unsigned, 4U> m_dstHeights{};
	bool		 m_dstBottomUp{ false };

	void* m_pTempBuffer{ nullptr };
	std::size_t		 m_nTempBufferSize{ 0U };

	int			 m_nCPUFlag{ 0 };

	unsigned	 m_RequiredAlignment{ 0U }; // in bytes

	int			 m_NumThreads{ 1 };

	// allocates an aligned buffer with padding
	[[nodiscard]] void* GetTempBuffer(const std::size_t size);

	[[nodiscard]] bool InitSWSContext();
	void UpdateSWSContext();

	int m_swsWidth{ 0 };
	int m_swsHeight{ 0 };

	RGBCoeffs *m_rgbCoeffs = nullptr;
	BOOL m_bRGBConvInit{ static_cast<BOOL>(FALSE) };

	// [out32][dithermode][ycgco][format][shift]
	std::array<std::array<std::array<std::array<std::array<YUVRGBConversionFunc, 9U>, PixFmt_count>, 2U>, 1U>, 2U> m_RGBConvFuncs{};

	void SetConvertFunc();

	// Conversion function pointer
	using ConverterFn = HRESULT (CFormatConverter::*)(CONV_FUNC_PARAMS);
	ConverterFn m_pConvertFn{ nullptr };
	BOOL m_bDirect{ static_cast<BOOL>(FALSE) };

	// from LAV Filters
	[[nodiscard]] HRESULT ConvertGeneric(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT ConvertToAYUV(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT ConvertToPX1X(CONV_FUNC_PARAMS, const int chromaVertical);
	[[nodiscard]] HRESULT ConvertToY410(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT ConvertToY416(CONV_FUNC_PARAMS);

	// optimized function
	[[nodiscard]] HRESULT plane_copy_sse2(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT convert_p010_nv12_sse2(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT convert_y210_p210_sse4(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT convert_yuy2_yv16_sse2(CONV_FUNC_PARAMS);

	// optimized direct function
	[[nodiscard]] HRESULT plane_copy_direct_sse4(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT plane_copy_direct_nv12_sse4(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT convert_nv12_yv12_direct_sse4(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT convert_p010_nv12_direct_sse4(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT convert_y210_p210_direct_sse4(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT convert_yuy2_yv16_direct_sse4(CONV_FUNC_PARAMS);

	[[nodiscard]] HRESULT convert_yuv_yv_nv12_dither_le(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT convert_yuv420_px1x_le(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT convert_yuv_yv(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT convert_yuv420_nv12(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT convert_yuv422_yuy2_uyvy_dither_le(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT convert_nv12_yv12(CONV_FUNC_PARAMS);

	[[nodiscard]] HRESULT convert_yuv444_y410(CONV_FUNC_PARAMS);

	[[nodiscard]] HRESULT convert_yuv444_ayuv(CONV_FUNC_PARAMS);
	[[nodiscard]] HRESULT convert_yuv444_ayuv_dither_le(CONV_FUNC_PARAMS);

	[[nodiscard]] HRESULT convert_yuv420_yuy2(CONV_FUNC_PARAMS);

	[[nodiscard]] HRESULT convert_yuv_rgb(CONV_FUNC_PARAMS);

	void InitRGBConvDispatcher();
	[[nodiscard]] const RGBCoeffs* getRGBCoeffs(const int width, const int height);

public:
	explicit CFormatConverter();
	~CFormatConverter();

	void UpdateInput(const AVFrame* const pFrame);
	void UpdateOutput(const GUID& subtype, const BITMAPINFOHEADER* const pBIH);
	void SetOptions(const int rgblevels);

	[[nodiscard]] constexpr MPCPixelFormat GetOutPixFormat() const noexcept { return m_out_pixfmt; }

	[[nodiscard]] bool Converting(BYTE* const dst, const AVFrame* const pFrame);
	bool Converting(BYTE* const dst, const std::uint8_t* const srcData[4], const std::ptrdiff_t srcStride[4]);

	void SetDirect(const BOOL bDirect) noexcept { m_bDirect = bDirect; }

	void Cleanup();

	void Clear();
};
