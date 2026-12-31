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
#include <cstddef>

#include "WicUtils.h"

 // CWICImagingFactory

CWICImagingFactory::CWICImagingFactory()
{
	[[maybe_unused]] const HRESULT hr { ::CoCreateInstance(
		CLSID_WICImagingFactory1, // we use CLSID_WICImagingFactory1 to support Windows 7 without Platform Update
		nullptr,
		CLSCTX_INPROC_SERVER,
		IID_IWICImagingFactory,
		reinterpret_cast<LPVOID*>(const_cast<void*>(static_cast<const void*>(&m_pWICImagingFactory)))
	)};
	ASSERT(SUCCEEDED(hr));
}

[[nodiscard]] IWICImagingFactory* CWICImagingFactory::GetFactory() const   {
	ASSERT(m_pWICImagingFactory);
	return m_pWICImagingFactory;
}

/////////////////////

enum ColorSystem_t {
	CS_YUV,
	CS_RGB,
	CS_GRAY,
	CS_IDX,
};

struct PixelFormatDesc {
	WICPixelFormatGUID wicpfguid{ GUID_NULL };
	int                cdepth{ 0 };
	int                depth{ 0 };
	ColorSystem_t      cstype{ CS_RGB };
	int                alpha{ 0 };
};

static const PixelFormatDesc s_UnknownPixelFormatDesc{};

static const std::array<PixelFormatDesc, 26U> s_PixelFormatDescs{{
	{ GUID_WICPixelFormat1bppIndexed,  8,  1, CS_IDX,  1 },
	{ GUID_WICPixelFormat2bppIndexed,  8,  2, CS_IDX,  1 },
	{ GUID_WICPixelFormat4bppIndexed,  8,  4, CS_IDX,  1 },
	{ GUID_WICPixelFormat8bppIndexed,  8,  8, CS_IDX,  1 },
	{ GUID_WICPixelFormatBlackWhite ,  1,  1, CS_GRAY, 0 },
	{ GUID_WICPixelFormat2bppGray,     2,  2, CS_GRAY, 0 },
	{ GUID_WICPixelFormat4bppGray,     4,  4, CS_GRAY, 0 },
	{ GUID_WICPixelFormat8bppGray,     8,  8, CS_GRAY, 0 },
	{ GUID_WICPixelFormat16bppBGR555,  5, 16, CS_RGB,  0 },
	{ GUID_WICPixelFormat16bppBGR565,  6, 16, CS_RGB,  0 },
	{ GUID_WICPixelFormat16bppGray,   16, 16, CS_GRAY, 0 },
	{ GUID_WICPixelFormat24bppBGR,     8, 24, CS_RGB,  0 },
	{ GUID_WICPixelFormat24bppRGB,     8, 24, CS_RGB,  0 },
	{ GUID_WICPixelFormat32bppBGR,     8, 32, CS_RGB,  0 },
	{ GUID_WICPixelFormat32bppBGRA,    8, 32, CS_RGB,  1 },
	{ GUID_WICPixelFormat32bppPBGRA,   8, 32, CS_RGB,  2 },
	{ GUID_WICPixelFormat32bppRGB,     8, 32, CS_RGB,  0 },
	{ GUID_WICPixelFormat32bppRGBA,    8, 32, CS_RGB,  1 },
	{ GUID_WICPixelFormat32bppPRGBA,   8, 32, CS_RGB,  2 },
	{ GUID_WICPixelFormat48bppRGB,    16, 48, CS_RGB,  0 },
	{ GUID_WICPixelFormat48bppBGR,    16, 48, CS_RGB,  0 },
	{ GUID_WICPixelFormat64bppRGB,    16, 64, CS_RGB,  0 },
	{ GUID_WICPixelFormat64bppRGBA,   16, 64, CS_RGB,  1 },
	{ GUID_WICPixelFormat64bppBGRA,   16, 64, CS_RGB,  1 },
	{ GUID_WICPixelFormat64bppPRGBA,  16, 64, CS_RGB,  2 },
	{ GUID_WICPixelFormat64bppPBGRA,  16, 64, CS_RGB,  2 },
}};

[[nodiscard]] static const PixelFormatDesc* GetPixelFormatDesc(const WICPixelFormatGUID guid) {
	for (const auto& pfd : s_PixelFormatDescs) {
		if (pfd.wicpfguid == guid) {
			return &pfd;
		}
	}
	return &s_UnknownPixelFormatDesc;
}

HRESULT WicGetCodecs(std::vector<WICCodecInfo_t>& codecs, const bool bEncoder)
{
	IWICImagingFactory* const pWICFactory{ CWICImagingFactory::GetInstance().GetFactory() };
	if (!pWICFactory) {
		return E_NOINTERFACE;
	}

	codecs.clear();
	CComPtr<IEnumUnknown> pEnum;

	const HRESULT hr{ static_cast<HRESULT>(pWICFactory->CreateComponentEnumerator(bEncoder ? WICEncoder : WICDecoder, WICComponentEnumerateDefault, &pEnum)) };

	if (SUCCEEDED(hr)) {
		GUID containerFormat{};
		ULONG cbFetched{ 0U };
		CComPtr<IUnknown> pElement;

		while (S_OK == pEnum->Next(1, &pElement, &cbFetched)) {
			const CComQIPtr<IWICBitmapCodecInfo> pCodecInfo{pElement};

			HRESULT hr2{ static_cast<HRESULT>(pCodecInfo->GetContainerFormat(&containerFormat)) };
			if (SUCCEEDED(hr2)) {
				UINT cbActual{ 0U };
				WICCodecInfo_t codecInfo { containerFormat };

				hr2 = pCodecInfo->GetFriendlyName(0, nullptr, &cbActual);
				if (SUCCEEDED(hr2) && cbActual) {
					codecInfo.name.resize(cbActual-1);
					hr2 = pCodecInfo->GetFriendlyName(cbActual, codecInfo.name.data(), &cbActual);
				}

				hr2 = pCodecInfo->GetFileExtensions(0, nullptr, &cbActual);
				if (SUCCEEDED(hr2) && cbActual) {
					codecInfo.fileExts.resize(cbActual-1);
					hr2 = pCodecInfo->GetFileExtensions(cbActual, codecInfo.fileExts.data(), &cbActual);
				}

				hr2 = pCodecInfo->GetMimeTypes(0, nullptr, &cbActual);
				if (SUCCEEDED(hr2) && cbActual) {
					codecInfo.mimeTypes.resize(cbActual-1);
					hr2 = pCodecInfo->GetMimeTypes(cbActual, codecInfo.mimeTypes.data(), &cbActual);
				}

				hr2 = pCodecInfo->GetPixelFormats(0, nullptr, &cbActual);
				if (SUCCEEDED(hr2) && cbActual) {
					codecInfo.pixelFmts.resize(cbActual);
					hr2 = pCodecInfo->GetPixelFormats(cbActual, codecInfo.pixelFmts.data(), &cbActual);
				}

				codecs.emplace_back(codecInfo);
			}
			pElement.Release();
		}
	}

	return hr;
}

// Get a list of all file extensions supported by the WIC decoder or encoder.
// Extensions are separated by a comma. The list ends with a comma.
// Extensions can be repeated.
[[nodiscard]] std::wstring WicGetAllFileExtensions(const bool bEncoder) {
	std::wstring fileExts;

	IWICImagingFactory* const pWICFactory{ CWICImagingFactory::GetInstance().GetFactory() };
	if (!pWICFactory) {
		return fileExts;
	}

	fileExts.clear();
	CComPtr<IEnumUnknown> pEnum;

	const HRESULT hr{ static_cast<HRESULT>(pWICFactory->CreateComponentEnumerator(bEncoder ? WICEncoder : WICDecoder, WICComponentEnumerateDefault, &pEnum)) };

	if (SUCCEEDED(hr)) {
		[[maybe_unused]] const GUID containerFormat{};
		ULONG cbFetched{ 0U };
		CComPtr<IUnknown> pElement;

		while (S_OK == pEnum->Next(1, &pElement, &cbFetched)) {
			const CComQIPtr<IWICBitmapCodecInfo> pCodecInfo{pElement};

			UINT cbActual{ 0U };
			HRESULT hr2{ static_cast<HRESULT>(pCodecInfo->GetFileExtensions(0, nullptr, &cbActual)) };
			if (SUCCEEDED(hr2) && cbActual) {
				const std::size_t len{ static_cast<std::size_t>(fileExts.length()) };
				fileExts.resize(len + cbActual);
				hr2 = pCodecInfo->GetFileExtensions(cbActual, fileExts.data() + len, &cbActual);
				fileExts[len + cbActual - 1] = L',';
			}

			pElement.Release();
		}

		std::transform(fileExts.begin(), fileExts.end(), fileExts.begin(), ::tolower);
	}

	return fileExts;
}

[[nodiscard]] bool WicMatchDecoderFileExtension(const std::wstring_view fileExt) {
	static const std::wstring fileExts { WicGetAllFileExtensions(false) };

	const auto n{ fileExts.find(std::wstring(fileExt) + L',') };

	return n != std::string::npos;
}

[[nodiscard]] HRESULT WicCheckComponent(const GUID guid) {
	IWICImagingFactory* const pWICFactory{ CWICImagingFactory::GetInstance().GetFactory() };
	if (!pWICFactory) {
		return E_NOINTERFACE;
	}

	CComPtr<IWICComponentInfo> pComponentInfo;
	const HRESULT hr{ static_cast<HRESULT>(pWICFactory->CreateComponentInfo(guid, &pComponentInfo)) };

#if _DEBUG && 0
	std::wstring name;
	UINT cbActual{ 0U };
	HRESULT hr2{ static_cast<HRESULT>(pComponentInfo->GetFriendlyName(0, nullptr, &cbActual)) };
	if (SUCCEEDED(hr2) && cbActual) {
		name.resize(cbActual);
		hr2 = pComponentInfo->GetFriendlyName(name.size(), name.data(), &cbActual);
	}
#endif // _DEBUG

	return hr;
}

#if 0
// Workaround when IWICImagingFactory::CreateDecoderFromStream fails with WINCODEC_ERR_PROPERTYUNEXPECTEDTYPE error for some JPEGs.
[[nodiscard]] HRESULT WicDecodeImageOle(IWICImagingFactory* const pWICFactory, IWICBitmap** const ppBitmap, const bool pma, IStream* const pIStream){
	const WICPixelFormatGUID dstPixelFormat{ pma ? GUID_WICPixelFormat32bppPBGRA : GUID_WICPixelFormat32bppBGRA };
	CComPtr<IWICBitmap> pTempBitmap;

	LPPICTURE pPicture{ nullptr };
	HRESULT hr{ static_cast<HRESULT>(::OleLoadPicture(pIStream, 0, TRUE, IID_IPicture, reinterpret_cast<LPVOID*>(const_cast<void*>(static_cast<const void*>(&pPicture))))) };
	if (SUCCEEDED(hr)) {
		HBITMAP hBitmap{ nullptr };
		hr = pPicture->get_Handle(reinterpret_cast<OLE_HANDLE*>(const_cast<void*>(static_cast<const void*>(&hBitmap))));
		if (SUCCEEDED(hr)) {
			hr = pWICFactory->CreateBitmapFromHBITMAP(hBitmap, nullptr, WICBitmapIgnoreAlpha, &pTempBitmap);
		}
		pPicture->Release();
	}

	WICPixelFormatGUID pixelFormat{};
	if (SUCCEEDED(hr)) {
		hr = pTempBitmap->GetPixelFormat(&pixelFormat);
		if (SUCCEEDED(hr)) {
			if (IsEqualGUID(pixelFormat, dstPixelFormat)) {
				*ppBitmap = pTempBitmap.Detach();

				return hr;
			}
		}
	}

	CComPtr<IWICBitmapSource> pBitmapSource;
	if (SUCCEEDED(hr)) {
		hr = WICConvertBitmapSource(dstPixelFormat, pTempBitmap, &pBitmapSource);
	}

	if (SUCCEEDED(hr)) {
		hr = pWICFactory->CreateBitmapFromSource(pBitmapSource, WICBitmapCacheOnLoad, ppBitmap);
	}

	return hr;
}
#endif

[[nodiscard]] HRESULT WicDecodeImage(IWICImagingFactory* const pWICFactory, IWICBitmap** const ppBitmap, const bool pma, IWICBitmapDecoder* const pDecoder){
	CComPtr<IWICBitmapFrameDecode> pFrameDecode;

	const WICPixelFormatGUID dstPixelFormat{ pma ? GUID_WICPixelFormat32bppPBGRA : GUID_WICPixelFormat32bppBGRA };
	WICPixelFormatGUID pixelFormat{};
	CComPtr<IWICBitmapSource> pBitmapSource;

	HRESULT hr{ static_cast<HRESULT>(pDecoder->GetFrame(0, &pFrameDecode)) };
	if (SUCCEEDED(hr)) {
		hr = pFrameDecode->GetPixelFormat(&pixelFormat);
	}
	if (SUCCEEDED(hr)) {
		// need premultiplied alpha
		if (IsEqualGUID(pixelFormat, dstPixelFormat)) {
			pBitmapSource = pFrameDecode;
		}
		else {
			hr = WICConvertBitmapSource(dstPixelFormat, pFrameDecode, &pBitmapSource);
		}
	}
	if (SUCCEEDED(hr)) {
		hr = pWICFactory->CreateBitmapFromSource(pBitmapSource, WICBitmapCacheOnLoad, ppBitmap);
	}

	return hr;
}

[[nodiscard]] HRESULT WicLoadImage(IWICBitmap** const ppBitmap, const bool pma, const std::wstring_view filename){
	IWICImagingFactory* const pWICFactory{ CWICImagingFactory::GetInstance().GetFactory() };
	if (!pWICFactory) {
		return E_NOINTERFACE;
	}

	if (filename.empty()) {
		return E_INVALIDARG;
	}

	CComPtr<IWICBitmapDecoder> pDecoder;

	HRESULT hr { pWICFactory->CreateDecoderFromFilename(
		filename.data(),
		nullptr,
		GENERIC_READ,
		// Specify WICDecodeMetadataCacheOnDemand or some JPEGs will fail to load with a WINCODEC_ERR_PROPERTYUNEXPECTEDTYPE error.
		WICDecodeMetadataCacheOnDemand,
		&pDecoder
	)};

	if (SUCCEEDED(hr)) {
		hr = WicDecodeImage(pWICFactory, ppBitmap, pma, pDecoder);
	}

	return hr;
}

[[nodiscard]] HRESULT WicLoadImage(IWICBitmap** const ppBitmap, const bool pma, BYTE* const input, const std::size_t size){
	IWICImagingFactory* const pWICFactory{ CWICImagingFactory::GetInstance().GetFactory() };
	if (!pWICFactory) {
		return E_NOINTERFACE;
	}

	if (!input || !size) {
		return E_INVALIDARG;
	}

	CComPtr<IWICStream> pStream;
	CComPtr<IWICBitmapDecoder> pDecoder;

	HRESULT hr{ static_cast<HRESULT>(pWICFactory->CreateStream(&pStream)) };
	if (SUCCEEDED(hr)) {
		hr = pStream->InitializeFromMemory(input, size);
	}

	if (SUCCEEDED(hr)) {
		// Specify WICDecodeMetadataCacheOnDemand or some JPEGs will fail to load with a WINCODEC_ERR_PROPERTYUNEXPECTEDTYPE error.
		hr = pWICFactory->CreateDecoderFromStream(pStream, nullptr, WICDecodeMetadataCacheOnDemand, &pDecoder);
		if (SUCCEEDED(hr)) {
			hr = WicDecodeImage(pWICFactory, ppBitmap, pma, pDecoder);
		}
	}

	return hr;
}

[[nodiscard]] HRESULT WicLoadImage(IWICBitmap** const ppBitmap, const bool pma, IStream* const pIStream){
	IWICImagingFactory* const pWICFactory{ CWICImagingFactory::GetInstance().GetFactory() };
	if (!pWICFactory) {
		return E_NOINTERFACE;
	}

	if (!pIStream) {
		return E_POINTER;
	}

	CComPtr <IWICStream> pStream;
	CComPtr<IWICBitmapDecoder> pDecoder;

	HRESULT hr{ static_cast<HRESULT>(pWICFactory->CreateStream(&pStream)) };
	if (SUCCEEDED(hr)) {
		hr = pStream->InitializeFromIStream(pIStream);
	}

	if (SUCCEEDED(hr)) {
		// Specify WICDecodeMetadataCacheOnDemand or some JPEGs will fail to load with a WINCODEC_ERR_PROPERTYUNEXPECTEDTYPE error
		hr = pWICFactory->CreateDecoderFromStream(pStream, nullptr, WICDecodeMetadataCacheOnDemand, &pDecoder);
		if (SUCCEEDED(hr)) {
			hr = WicDecodeImage(pWICFactory, ppBitmap, pma, pDecoder);
		}
	}

	return hr;
}

[[nodiscard]] HRESULT WicCreateHBitmap(HBITMAP& hBitmap, IWICBitmapSource* const pBitmapSource) {
	if ((hBitmap != nullptr) || !pBitmapSource) {
		return E_INVALIDARG;
	}

	UINT width{ 0U };
	UINT height{ 0U };

	HRESULT hr{ static_cast<HRESULT>(pBitmapSource->GetSize(&width, &height)) };
	if (SUCCEEDED(hr)) {
		const UINT bitmapsize{ static_cast<UINT>(width * height * 4) };

		const std::unique_ptr<BYTE[]> buffer{new(std::nothrow) BYTE[bitmapsize]};
		if (!buffer) {
			return E_OUTOFMEMORY;
		}

		hr = pBitmapSource->CopyPixels(nullptr, width * 4, bitmapsize, buffer.get());

		if (SUCCEEDED(hr)) {
			hBitmap = ::CreateBitmap(width, height, 1, 32, buffer.get());
			if (!hBitmap) {
				return E_FAIL;
			}
		}
	}

	return hr;
}

[[nodiscard]] HRESULT WicCreateDibSecton(HBITMAP& hBitmap, BYTE** const ppData, BITMAPINFO& bminfo, IWICBitmapSource* const pBitmapSource){
	if ((hBitmap != nullptr) || !pBitmapSource) {
		return E_INVALIDARG;
	}

	UINT width{ 0U };
	UINT height{ 0U };

	HRESULT hr{ static_cast<HRESULT>(pBitmapSource->GetSize(&width, &height)) };
	if (SUCCEEDED(hr)) {
		const UINT bitmapsize{ static_cast<UINT>(width * height * 4) };

		bminfo = { sizeof(BITMAPINFOHEADER), static_cast<LONG>(width), -static_cast<LONG>(height), 1, 32, BI_RGB };
		// the "hdc" parameter is not needed for DIB_RGB_COLORS
		hBitmap = ::CreateDIBSection(nullptr, &bminfo, DIB_RGB_COLORS, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(ppData))), nullptr, 0);
		if (!hBitmap) {
			return E_FAIL;
		}
		hr = pBitmapSource->CopyPixels(nullptr, width * 4, bitmapsize, *ppData);
	}

	return hr;
}

[[nodiscard]] HRESULT WicCreateDibSecton(HBITMAP& hBitmap, IWICBitmapSource* const pBitmapSource){
	BYTE* pData{ nullptr };
	BITMAPINFO bminfo;

	return WicCreateDibSecton(hBitmap, &pData, bminfo, pBitmapSource);
}

[[nodiscard]] HRESULT WicCreateBitmap(IWICBitmap** const ppBitmap, IWICBitmapSource* const pBitmapSource){
	IWICImagingFactory* const pWICFactory{ CWICImagingFactory::GetInstance().GetFactory() };
	if (!pWICFactory) {
		return E_NOINTERFACE;
	}

	const HRESULT hr{ static_cast<HRESULT>(pWICFactory->CreateBitmapFromSource(pBitmapSource, WICBitmapCacheOnLoad, ppBitmap)) };

	return hr;
}

[[nodiscard]] HRESULT WicCreateBitmapScaled(IWICBitmap** const ppBitmap, const UINT width, const UINT height, IWICBitmapSource* const pBitmapSource){
	IWICImagingFactory* const pWICFactory{ CWICImagingFactory::GetInstance().GetFactory() };
	if (!pWICFactory) {
		return E_NOINTERFACE;
	}

	CComPtr<IWICBitmapScaler> pScaler;
	HRESULT hr{ static_cast<HRESULT>(pWICFactory->CreateBitmapScaler(&pScaler)) };
	if (SUCCEEDED(hr)) {
		hr = pScaler->Initialize(pBitmapSource, width, height, WICBitmapInterpolationModeFant);
	}
	if (SUCCEEDED(hr)) {
		hr = pWICFactory->CreateBitmapFromSource(pScaler, WICBitmapCacheOnLoad, ppBitmap);
	}

	return hr;
}

[[nodiscard]] HRESULT WicSaveImage(
	BYTE* const src, const UINT pitch,
	const UINT width, const UINT height,
	const WICPixelFormatGUID pixelFormat,
	const int quality,
	const std::wstring_view filename,
	BYTE* const output, std::size_t& outLen){
	IWICImagingFactory* const pWICFactory{ CWICImagingFactory::GetInstance().GetFactory() };
	if (!pWICFactory) {
		return E_NOINTERFACE;
	}

	if (!src) {
		return E_POINTER;
	}
	if (!pitch || !width || !height) {
		return E_INVALIDARG;
	}

	CComPtr<IWICStream> pStream;
	CComPtr<IWICBitmapEncoder> pEncoder;
	CComPtr<IWICBitmapFrameEncode> pFrame;
	CComPtr<IPropertyBag2> pPropertyBag2;
	WICPixelFormatGUID convertFormat{};
	GUID containerFormat{};

	const auto pixFmtDesc{ GetPixelFormatDesc(pixelFormat) };

	std::wstring ext;
	ext.assign(filename, filename.find_last_of(L'.'));
	std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

	if (ext == L".bmp") {
		containerFormat = GUID_ContainerFormatBmp;
		if ((pixFmtDesc->cstype == CS_GRAY) || (pixFmtDesc->cstype == CS_IDX)) {
			convertFormat =
				(pixFmtDesc->depth == 1) ? GUID_WICPixelFormat1bppIndexed :
				(pixFmtDesc->depth <= 4) ? GUID_WICPixelFormat4bppIndexed :
				GUID_WICPixelFormat8bppIndexed;
		}
		else if (pixFmtDesc->alpha) {
			convertFormat = GUID_WICPixelFormat32bppBGRA;
		}
		else {
			// convert 32bppBGR to 24bppBGR for better compatibility and smaller size
			convertFormat = GUID_WICPixelFormat24bppBGR;
		}
	}
	else if (ext == L".png") {
		containerFormat = GUID_ContainerFormatPng;
		if ((pixFmtDesc->cstype == CS_GRAY) || (pixFmtDesc->cstype == CS_IDX)) {
			convertFormat = pixelFormat;
		}
		else if (pixFmtDesc->alpha) {
			convertFormat = (pixFmtDesc->depth >= 64) ? GUID_WICPixelFormat64bppBGRA : GUID_WICPixelFormat32bppBGRA;
		}
		else {
			convertFormat = (pixFmtDesc->depth >= 48) ? GUID_WICPixelFormat48bppBGR : GUID_WICPixelFormat24bppBGR;
		}
	}
	else if ((ext == L".jpg") || (ext == L".jpeg")) {
		containerFormat = GUID_ContainerFormatJpeg;
		if (pixFmtDesc->cstype == CS_GRAY) {
			convertFormat = GUID_WICPixelFormat8bppGray;
		} else {
			convertFormat = GUID_WICPixelFormat24bppBGR;
		}
	}
	else {
		return E_INVALIDARG;
	}

	HRESULT hr{ static_cast<HRESULT>(pWICFactory->CreateStream(&pStream)) };
	if (SUCCEEDED(hr)) {
		if (filename.length() > ext.length()) {
			hr = pStream->InitializeFromFilename(filename.data(), GENERIC_WRITE);
		}
		else if (output && outLen) {
			hr = pStream->InitializeFromMemory(output, outLen);
		}
		else {
			return E_INVALIDARG;
		}
	}
	if (SUCCEEDED(hr)) {
		hr = pWICFactory->CreateEncoder(containerFormat, nullptr, &pEncoder);
	}
	if (SUCCEEDED(hr)) {
		hr = pEncoder->Initialize(pStream, WICBitmapEncoderNoCache);
	}
	if (SUCCEEDED(hr)) {
		hr = pEncoder->CreateNewFrame(&pFrame, &pPropertyBag2);
	}
	if (SUCCEEDED(hr)) {
		if (containerFormat == GUID_ContainerFormatJpeg) {
			PROPBAG2 option{};
			option.pstrName = const_cast<LPOLESTR>(L"ImageQuality");
			VARIANT varValue;
			VariantInit(&varValue);
			varValue.vt = VT_R4;
			varValue.fltVal = quality / 100.0f;
			hr = pPropertyBag2->Write(1, &option, &varValue);
#if 0
			if (1/*jpegSubsamplingOff*/) {
				option.pstrName = L"JpegYCrCbSubsampling";
				varValue.vt = VT_UI1;
				varValue.bVal = WICJpegYCrCbSubsampling444;
				hr = pPropertyBag2->Write(1, &option, &varValue);
			}
#endif
		}
		hr = pFrame->Initialize(pPropertyBag2);
	}
	if (SUCCEEDED(hr)) {
		hr = pFrame->SetSize(width, height);
	}
	if (SUCCEEDED(hr)) {
		hr = pFrame->SetPixelFormat(&convertFormat);
	}
	if (SUCCEEDED(hr)) {
		if (IsEqualGUID(pixelFormat, convertFormat)) {
			hr = pFrame->WritePixels(height, pitch, pitch * height, src);
		}
		else {
			CComPtr<IWICBitmap> pBitmap;
			CComPtr<IWICBitmapSource> pConvertBitmapSource;

			hr = pWICFactory->CreateBitmapFromMemory(width, height, pixelFormat, pitch, pitch * height, src, &pBitmap);
			if (SUCCEEDED(hr)) {
				hr = WICConvertBitmapSource(convertFormat, pBitmap, &pConvertBitmapSource);
			}
			if (SUCCEEDED(hr)) {
				hr = pFrame->WriteSource(pConvertBitmapSource, nullptr);
			}
		}
	}
	if (SUCCEEDED(hr)) {
		hr = pFrame->Commit();
	}
	if (SUCCEEDED(hr)) {
		hr = pEncoder->Commit();
	}
	if (SUCCEEDED(hr)) {
		// get the real size of data for IWICStream, which can be placed in memory
		LARGE_INTEGER li{};
		ULARGE_INTEGER uli{};
		hr = pStream->Seek(li, STREAM_SEEK_CUR, &uli); // look at the current position, not the end
		outLen = static_cast<std::size_t>(uli.QuadPart);
	}

	return hr;
}
