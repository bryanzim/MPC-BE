/*
 * (C) 2020-2021 see Authors.txt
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
#include <cstdint>
#include <cstddef>


#define NANOSVG_IMPLEMENTATION
#include "ExtLib/nanosvg/src/nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "ExtLib/nanosvg/src/nanosvgrast.h"

#include "SvgHelper.h"
#include "Misc.h"


void SwapRB(std::uint32_t* const data, const std::size_t pixcount) {
	for (std::size_t i{ 0U }; i < pixcount; ++i) {
		const std::uint32_t color{ static_cast<std::uint32_t>(data[i]) };
		data[i] = ((color & 0xff) << 16) | ((color & 0xff0000) >> 16) | (color & 0xff00ff00);
	}
}

CSvgImage::~CSvgImage()
{
	Clear();
}

[[nodiscard]] float CSvgImage::CalcScale(int& w, int& h) {
	float scale{ 1.0f };

	const auto svgimage{ (reinterpret_cast<NSVGimage*>(const_cast<void*>(static_cast<const void*>(m_pSvgImage)))) };

	if (!w && !h) {
		w = static_cast<int>(std::round(svgimage->width));
		h = static_cast<int>(std::round(svgimage->height));
	}
	else if (!w) {
		scale = h / svgimage->height;
		w = static_cast<int>(std::round(svgimage->width * scale));
	}
	else if (!h) {
		scale = w / svgimage->width;
		h = static_cast<int>(std::round(svgimage->height * scale));
	}
	else {
		scale = std::min(w / svgimage->width, h / svgimage->height);
	}

	return scale;
}

void CSvgImage::Clear() {
	if (m_pRasterizer) {
		nsvgDeleteRasterizer(reinterpret_cast<NSVGrasterizer*>(const_cast<void*>(static_cast<const void*>(m_pRasterizer))));
		m_pRasterizer = nullptr;
	}

	if (m_pSvgImage) {
		nsvgDelete(reinterpret_cast<NSVGimage*>(const_cast<void*>(static_cast<const void*>(m_pSvgImage))));
		m_pSvgImage = nullptr;
	}
}

[[nodiscard]] bool CSvgImage::Load(char* const svgData){
	Clear();

	m_pSvgImage = nsvgParse(svgData, "px", 96.0f);
	if (m_pSvgImage) {
		m_pRasterizer = nsvgCreateRasterizer();
	}

	if (!m_pSvgImage || !m_pRasterizer) {
		Clear();
		return false;
	}

	return true;
}

[[nodiscard]] bool CSvgImage::Load(const wchar_t* const filename){
	FILE* file{ nullptr };

	if (::_wfopen_s(&file, filename, L"rb") == 0) {
		std::fseek(file, 0, SEEK_END);
		const std::size_t len{ static_cast<std::size_t>(std::ftell(file)) };
		std::fseek(file, 0, SEEK_SET);

		const std::unique_ptr<char[]> svgData{new(std::nothrow) char[len + 1]};
		if (svgData) {
			const std::size_t ret{ static_cast<std::size_t>(std::fread(svgData.get(), 1, len, file)) };

			if (ret == len) {
				std::fclose(file);
				svgData.get()[len] = '\0'; // Must be null terminated.

				return Load(svgData.get());
			}
		}
		std::fclose(file);
	}

	return false;
}

[[nodiscard]] bool CSvgImage::Load(const UINT resid) {
	CStringA svgData;
	if (LoadResource(resid, svgData, L"FILE")) {
		return Load(svgData.GetBuffer());
	}

	return false;
}

[[nodiscard]] bool CSvgImage::GetOriginalSize(int& w, int& h) const {
	if (m_pSvgImage) {
		const auto svgimage{ (reinterpret_cast<NSVGimage*>(const_cast<void*>(static_cast<const void*>(m_pSvgImage)))) };
		w = static_cast<int>(std::round(svgimage->width));
		h = static_cast<int>(std::round(svgimage->height));
		return true;
	}
	return false;
}

[[nodiscard]] HBITMAP CSvgImage::Rasterize(int& w, int& h) {
	HBITMAP hBitmap{ nullptr };

	if (m_pSvgImage && m_pRasterizer) {
		const float scale{ static_cast<float>(CalcScale(w, h)) };
		const std::size_t pixcount{ static_cast<std::size_t>(w * h) };
		const std::unique_ptr<std::uint32_t[]> buffer{new(std::nothrow) std::uint32_t[pixcount]};

		if (buffer) {
			nsvgRasterize(reinterpret_cast<NSVGrasterizer*>(const_cast<void*>(static_cast<const void*>(m_pRasterizer))), reinterpret_cast<NSVGimage*>(const_cast<void*>(static_cast<const void*>(m_pSvgImage))), 0.0f, 0.0f, scale, reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(buffer.get()))), w, h, w * 4);
			SwapRB(buffer.get(), pixcount);
			hBitmap = ::CreateBitmap(w, h, 1, 32, buffer.get());
		}
	}

	return hBitmap;
}

bool CSvgImage::Rasterize(CBitmap& bitmap, int& w, int& h) // not tested
{
	if (m_pSvgImage && m_pRasterizer) {
		const float scale{ static_cast<float>(CalcScale(w, h)) };
		const std::size_t pixcount{ static_cast<std::size_t>(w * h) };
		const std::unique_ptr<std::uint32_t[]> buffer{new(std::nothrow) std::uint32_t[pixcount]};

		if (buffer) {
			nsvgRasterize(reinterpret_cast<NSVGrasterizer*>(const_cast<void*>(static_cast<const void*>(m_pRasterizer))), reinterpret_cast<NSVGimage*>(const_cast<void*>(static_cast<const void*>(m_pSvgImage))), 0.0f, 0.0f, scale, reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(buffer.get()))), w, h, w * 4);
			SwapRB(buffer.get(), pixcount);
			bitmap.CreateBitmap(w, h, 1, 32, buffer.get());

			return true;
		}
	}

	return false;
}
