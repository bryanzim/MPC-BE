/*
* (C) 2019-2025 see Authors.txt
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


#include "D3DCommon.h"

#define DUMP_BITMAP 0

#if _DEBUG && DUMP_BITMAP
#include "apps/mplayerc/WicUtils.h"
#endif

struct Grid_t {
	UINT stepX{ 0U };
	UINT stepY{ 0U };
	UINT columns{ 0U };
	UINT lines{ 0U };
};

[[nodiscard]] inline std::uint16_t A8R8G8B8toA8L8(const std::uint32_t pix) {
	const std::uint32_t a{ static_cast<std::uint32_t>((pix & 0xff000000) >> 24) };
	const std::uint32_t r{ static_cast<std::uint32_t>((pix & 0x00ff0000) >> 16) };
	const std::uint32_t g{ static_cast<std::uint32_t>((pix & 0x0000ff00) >> 8) };
	const std::uint32_t b{ static_cast<std::uint32_t>((pix & 0x000000ff)) };
	const std::uint32_t l{ static_cast<std::uint32_t>(((r * 1063 + g * 3576 + b * 361) / 5000)) };

	return static_cast<std::uint16_t>(((a << 8) + l));
}

class CFontBitmapGDI
{
private:
	HBITMAP m_hBitmap{ nullptr };
	DWORD* m_pBitmapBits{ nullptr };
	UINT m_bmWidth{ 0U };
	UINT m_bmHeight{ 0U };
	std::vector<RECT> m_charCoords;
	SIZE m_MaxCharMetric{};

public:
	explicit CFontBitmapGDI() = default;

	~CFontBitmapGDI()
	{
		DeleteObject(m_hBitmap);
	}

	[[nodiscard]] HRESULT Initialize(const WCHAR* const fontName, const int fontHeight, const int fontWidth, const UINT fontFlags, const WCHAR* const chars, const UINT lenght){
		DeleteObject(m_hBitmap);
		m_pBitmapBits = nullptr;
		m_charCoords.clear();

		HRESULT hr{ static_cast<HRESULT>(S_OK) };

		// Create a font. By specifying ANTIALIASED_QUALITY, we might get an
		// antialiased font, but this is not guaranteed.
		const HFONT hFont { CreateFontW(
			fontHeight, fontWidth,
			0, 0,
			(fontFlags & D3DFONT_BOLD)   ? FW_BOLD : FW_NORMAL,
			(fontFlags & D3DFONT_ITALIC) ? TRUE    : FALSE,
			FALSE, FALSE,
			DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
			CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
			DEFAULT_PITCH, fontName)};

		const HDC hDC{ ::CreateCompatibleDC(nullptr) };
		::SetMapMode(hDC, MM_TEXT);
		const HFONT hFontOld{ reinterpret_cast<HFONT>(const_cast<void*>(static_cast<const void*>(::SelectObject(hDC, hFont)))) };

		std::vector<SIZE> charSizes;
		charSizes.reserve(lenght);
		SIZE size;
		LONG maxWidth{ 0 };
		LONG maxHeight{ 0 };
		for (UINT i{ 0U }; i < lenght; ++i) {
			if (::GetTextExtentPoint32W(hDC, &chars[i], 1, &size) == FALSE) {
				hr = E_FAIL;
				break;
			}
			charSizes.emplace_back(size);

			if (size.cx > maxWidth) {
				maxWidth = size.cx;
			}
			if (size.cy > maxHeight) {
				maxHeight = size.cy;
			}
		}

		if (S_OK == hr) {
			m_MaxCharMetric = { maxWidth, maxHeight };
			const UINT stepX{ static_cast<UINT>(m_MaxCharMetric.cx + 2) };
			const UINT stepY{ static_cast<UINT>(m_MaxCharMetric.cy) };
			UINT bmWidth{ 128U };
			UINT bmHeight{ 128U };
			UINT columns{ static_cast<UINT>(bmWidth / stepX) };
			UINT lines{ static_cast<UINT>(bmHeight / stepY) };

			while (lenght > lines * columns) {
				if (bmWidth <= bmHeight) {
					bmWidth *= 2;
				} else {
					bmHeight += 128;
				}
				columns = bmWidth / stepX;
				lines = bmHeight / stepY;
			};

			// Prepare to create a bitmap
			BITMAPINFO bmi{};
			bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
			bmi.bmiHeader.biWidth       =  static_cast<LONG>(bmWidth);
			bmi.bmiHeader.biHeight      = -static_cast<LONG>(bmHeight);
			bmi.bmiHeader.biPlanes      = 1;
			bmi.bmiHeader.biCompression = BI_RGB;
			bmi.bmiHeader.biBitCount    = 32;

			// Create a bitmap for the font
			m_hBitmap = ::CreateDIBSection(hDC, &bmi, DIB_RGB_COLORS, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&m_pBitmapBits))), nullptr, 0);
			m_bmWidth = bmWidth;
			m_bmHeight = bmHeight;

			const HGDIOBJ m_hBitmapOld{ ::SelectObject(hDC, m_hBitmap) };

			SetTextColor(hDC, RGB(255, 255, 255));
			SetBkColor(hDC, 0x00000000);
			SetTextAlign(hDC, TA_TOP);

			UINT idx{ 0U };
			for (UINT y{ 0U }; y < lines; ++y) {
				for (UINT x{ 0U }; x < columns; ++x) {
					if (idx >= lenght) {
						break;
					}
					const UINT X{ static_cast<UINT>(x * stepX + 1) };
					const UINT Y{ static_cast<UINT>(y * stepY) };
					if (ExtTextOutW(hDC, X, Y, ETO_OPAQUE, nullptr, &chars[idx], 1, nullptr) == FALSE) {
						hr = E_FAIL;
						break;
					}
					RECT rect {
						X,
						Y,
						X + charSizes[idx].cx,
						Y + charSizes[idx].cy
					};
					m_charCoords.emplace_back(rect);
					++idx;
				}
			}
			GdiFlush();

			::SelectObject(hDC, m_hBitmapOld);
		}

		::SelectObject(hDC, hFontOld);
		DeleteObject(hFont);
		::DeleteDC(hDC);

		// set transparency
		const UINT nPixels{ static_cast<UINT>(m_bmWidth * m_bmHeight) };
		for (UINT i{ 0U }; i < nPixels; ++i) {
			const std::uint32_t pix{ static_cast<std::uint32_t>(m_pBitmapBits[i]) };
			const std::uint32_t r{ static_cast<std::uint32_t>((pix & 0x00ff0000) >> 16) };
			const std::uint32_t g{ static_cast<std::uint32_t>((pix & 0x0000ff00) >> 8) };
			const std::uint32_t b{ static_cast<std::uint32_t>((pix & 0x000000ff)) };
			const std::uint32_t l{ static_cast<std::uint32_t>(((r * 1063 + g * 3576 + b * 361) / 5000)) };
			m_pBitmapBits[i] = (l << 24) | (pix & 0x00ffffff); // the darker the more transparent
		}

#if _DEBUG && DUMP_BITMAP
		if (S_OK == hr) {
			const std::size_t outlen{ 0U };
			WicSaveImage(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(m_pBitmapBits))), m_bmWidth * 4,
				m_bmWidth, m_bmHeight, GUID_WICPixelFormat32bppPBGRA,
				0, L"c:\\temp\\font_gdi_bitmap.png",
				nullptr, outlen);
		}
#endif

		return hr;
	}

	[[nodiscard]] constexpr UINT GetWidth() const noexcept {
		return m_bmWidth;
	}

	[[nodiscard]] constexpr UINT GetHeight() const noexcept {
		return m_bmHeight;
	}

	[[nodiscard]] constexpr SIZE GetMaxCharMetric() const noexcept {
		return m_MaxCharMetric;
	}

	[[nodiscard]] HRESULT GetFloatCoords(FloatRect* const pTexCoords, const UINT lenght) const {
		ASSERT(pTexCoords);

		if (!m_hBitmap || !m_pBitmapBits || (lenght != m_charCoords.size())) {
			return E_ABORT;
		}

		FloatRect* pTexCoordsPtr{ pTexCoords };
		for (const auto coord : m_charCoords) {
			*pTexCoordsPtr++ = {
				static_cast<float>(coord.left)   / m_bmWidth,
				static_cast<float>(coord.top)    / m_bmHeight,
				static_cast<float>(coord.right)  / m_bmWidth,
				static_cast<float>(coord.bottom) / m_bmHeight,
			};
		}

		return S_OK;
	}

	[[nodiscard]] HRESULT Lock(BYTE** const ppData, UINT& uStride) {
		if (!m_hBitmap || !m_pBitmapBits) {
			return E_ABORT;
		}

		*ppData = reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(m_pBitmapBits)));
		uStride = m_bmWidth * 4;

		return S_OK;
	}

	void Unlock() {
		// nothing
	}
};

using CFontBitmap = CFontBitmapGDI;
