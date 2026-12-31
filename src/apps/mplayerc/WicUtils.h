/*
 * (C) 2020-2025 see Authors.txt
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

#include <cstddef>


#include <wincodec.h>

// CWICImagingFactory

class CWICImagingFactory
{
// http://www.nuonsoft.com/blog/2011/10/17/introduction-to-wic-how-to-use-wic-to-load-an-image-and-draw-it-with-gdi/
public:
	[[nodiscard]] static CWICImagingFactory& GetInstance() {
		static CWICImagingFactory instance;
		return instance;
	}

	[[nodiscard]] IWICImagingFactory* GetFactory() const;

protected:
	CComPtr<IWICImagingFactory> m_pWICImagingFactory;

private:
	explicit CWICImagingFactory(); // Private because singleton
};

/////////////////////

struct WICCodecInfo_t {
	GUID containerFormat;
	std::wstring name;
	std::wstring fileExts;
	std::wstring mimeTypes;
	std::vector<WICPixelFormatGUID> pixelFmts;
};

HRESULT WicGetCodecs(std::vector<WICCodecInfo_t>& codecs, const bool bEncoder);

[[nodiscard]] bool WicMatchDecoderFileExtension(const std::wstring_view fileExt);
[[nodiscard]] HRESULT WicCheckComponent(const GUID guid);

[[nodiscard]] HRESULT WicLoadImage(IWICBitmap** const ppBitmap, const bool pma, const std::wstring_view filename);
[[nodiscard]] HRESULT WicLoadImage(IWICBitmap** const ppBitmap, const bool pma, BYTE* const input, const std::size_t size);
[[nodiscard]] HRESULT WicLoadImage(IWICBitmap** const ppBitmap, const bool pma, IStream* const pIStream);

[[nodiscard]] HRESULT WicCreateHBitmap(HBITMAP& hBitmap, IWICBitmapSource* const pBitmapSource);
[[nodiscard]] HRESULT WicCreateDibSecton(HBITMAP& hBitmap, BYTE** const ppData, BITMAPINFO& bminfo, IWICBitmapSource* const pBitmapSource);
[[nodiscard]] HRESULT WicCreateDibSecton(HBITMAP& hBitmap, IWICBitmapSource* const pBitmapSource);

[[nodiscard]] HRESULT WicCreateBitmap(IWICBitmap** const ppBitmap, IWICBitmapSource* const pBitmapSource);
[[nodiscard]] HRESULT WicCreateBitmapScaled(IWICBitmap** const ppBitmap, const UINT width, const UINT height, IWICBitmapSource* const pBitmapSource);

[[nodiscard]] HRESULT WicSaveImage(
	BYTE* const src, const UINT pitch,
	const UINT width, const UINT height,
	const WICPixelFormatGUID pixelFormat,
	const int quality, // for JPEG
	const std::wstring_view filename,
	BYTE* const output, std::size_t& outLen
);
