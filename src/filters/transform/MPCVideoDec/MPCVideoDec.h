/*
 * (C) 2006-2026 see Authors.txt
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


#include "../BaseVideoFilter/BaseVideoFilter.h"
#include "filters/filters/FilterInterfacesImpl.h"
#include "IMPCVideoDec.h"
#include "MPCVideoDecSettingsWnd.h"
#include "./DXVADecoder/DXVA2Decoder.h"
#include "FormatConverter.h"
#include "apps/mplayerc/FilterEnum.h"

#include <IMediaSideData.h>
#include <basestruct.h>
#include <mpc_defines.h>
#include <d3d11.h>

#include "./MSDKDecoder/MSDKDecoder.h"

#define MPCVideoDecName L"MPC Video Decoder"
#define MPCVideoConvName L"MPC Video Converter"

struct AVCodec;
struct AVCodecContext;
struct AVCodecParserContext;
struct AVFrame;
struct AVPacket;
struct AVBufferRef;
class CD3D11Decoder;

class __declspec(uuid("008BAC12-FBAF-497b-9670-BC6F6FBAE2C4"))
	CMPCVideoDecFilter
	: public CBaseVideoFilter
	, public IMPCVideoDecFilter
	, public CExFilterConfigImpl
	, public ISpecifyPropertyPages2
{
private:
	enum class HwType {
		None,
		DXVA2,
		D3D11,
		D3D11CopyBack,
		D3D12CopyBack,
		NVDEC
	};

	CCritSec								m_csInitDec;
	CCritSec								m_csProps;
	// === Persistants parameters (registry)
	int									 m_nThreadNumber{ 0 };
	MPC_SCAN_TYPE						 m_nScanType{ SCAN_AUTO };
	int									 m_nARMode{ 2 };
	int										m_nDiscardMode;
	MPCHwDecoder							m_nHwDecoder;
	MPC_ADAPTER_ID m_HwAdapter{};
	std::array<bool, HWCodec_count> m_bHwCodecs{};
	int									 m_nDXVACheckCompatibility{ 1 };
	int									 m_nDXVA_SD{ 0 };
	std::array<bool, PixFmt_count> m_fPixFmts{};
	bool								 m_bSwConvertToRGB{ false };
	int									 m_nSwRGBLevels{ 0 };
	//
	std::array<bool, VDEC_COUNT> m_VideoFilters{};

	bool								 m_bEnableHwDecoding{ true }; // internal (not saved)
	bool								 m_bDXVACompatible{ true };
	unsigned __int64 m_nActiveCodecs{ static_cast<unsigned __int64>(CODECS_ALL & ~CODEC_H264_MVC) };

	// === FFMpeg variables
	const AVCodec* m_pAVCodec{ nullptr };
	AVCodecContext* m_pAVCtx{ nullptr };
	AVCodecParserContext* m_pParser{ nullptr };
	AVFrame* m_pFrame{ nullptr };
	AVFrame* m_pHWFrame{ nullptr };
	AVPacket* m_pPacket{ nullptr };
	enum AVCodecID							m_CodecId;
	REFERENCE_TIME						 m_rtAvrTimePerFrame{ 0 };
	bool								 m_bCalculateStopTime{ false };

	BYTE* m_pFFBuffer{ nullptr };
	unsigned int						 m_nFFBufferSize{ 0U };

	bool								 m_bReorderBFrame{ false };
	struct Timings {
		REFERENCE_TIME rtStart;
		REFERENCE_TIME rtStop;
	} m_tBFrameDelay[2];
	int									 m_nBFramePos{ 0 };

	bool								 m_bWaitKeyFrame{ false };

	int										m_nARX{ 0 }, m_nARY{ 0 };

	REFERENCE_TIME m_rtLastStart{ INVALID_TIME }; // rtStart for last delivered frame
	REFERENCE_TIME						 m_rtLastStop{ 0 };            // rtStop for last delivered frame
	double								 m_dRate{ 1.0 };

	bool								 m_bUseFFmpeg{ true };
	CFormatConverter						m_FormatConverter;
	CSize									m_pOutSize; // Picture size on output pin

	HwType m_hwType{};

	AVPixelFormat							m_HWPixFmt;
	AVBufferRef* m_HWDeviceCtx{ nullptr };
	CComPtr<ID3D11Texture2D>				m_pStagingD3D11Texture2D;

	// === common variables
	std::vector<VFormatDesc>				m_VideoOutputFormats;
	std::unique_ptr<CDXVA2Decoder>			m_pDXVADecoder;
	GUID								 m_DXVADecoderGUID{ GUID_NULL };
	D3DFORMAT							 m_DXVASurfaceFormat{ D3DFMT_UNKNOWN };

	UINT									m_nPCIVendor;
	UINT									m_nPCIDevice;
	UINT64									m_VideoDriverVersion;
	CString									m_strDeviceDescription;

	// === DXVA2 variables
	CComPtr<IDirect3DDeviceManager9>		m_pDeviceManager;
	CComPtr<IDirectXVideoDecoderService>	m_pDecoderService;
	DXVA2_ConfigPictureDecode				m_DXVA2Config;
	HANDLE								 m_hDevice{ INVALID_HANDLE_VALUE };
	DXVA2_VideoDesc							m_VideoDesc;

	BOOL								 m_bFailDXVA2Decode{ static_cast<BOOL>(FALSE) };
	BOOL								 m_bFailD3D11Decode{ static_cast<BOOL>(FALSE) };

	bool								 m_bReinit{ false };

	BOOL								 m_bWaitingForKeyFrame{ static_cast<BOOL>(TRUE) };
	BOOL								 m_bRVDropBFrameTimings{ static_cast<BOOL>(FALSE) };

	REFERENCE_TIME m_rtStartCache{ INVALID_TIME };

	DWORD								 m_dwSYNC{ 0U };
	DWORD								 m_dwSYNC2{ 0U };

	CMediaType								m_pCurrentMediaType;
	DXVA2_ExtendedFormat m_inputDxvaExtFormat{};
	DWORD								 m_outputFourcc{ 0U };
	int									 m_outputWidth{ 0 };

	BOOL								 m_bDecodingStart{ static_cast<BOOL>(FALSE) };
	BOOL								 m_bDecoderAcceptFormat{ static_cast<BOOL>(FALSE) };

	AVPixelFormat							m_swPixFormat;

	std::unique_ptr<CMSDKDecoder>			m_pMSDKDecoder;
	int m_iMvcOutputMode{ static_cast<int>(MVC_OUTPUT_Auto) };
	bool								 m_bMvcSwapLR{ false };

	BOOL								 m_MVC_Base_View_R_flag{ static_cast<BOOL>(FALSE) };

	CLSID								 m_OutputFilterClsid{ GUID_NULL };

	struct {
		MediaSideDataHDR* masterDataHDR{ nullptr };
		MediaSideDataHDRContentLightLevel* HDRContentLightLevel{ nullptr };
		int profile{ -1 };
		int pix_fmt{ -1 };

		int interlaced{ -1 }; // 0 - Progressive, 1 - Interlaced TFF, 2 - Interlaced BFF

		int color_primaries{ -1 };
		int colorspace{ -1 };
		int color_trc{ -1 };
		int chroma_sample_location{ -1 };
		int color_range{ -1 };

		void Clear() {
			SAFE_DELETE(masterDataHDR);
			SAFE_DELETE(HDRContentLightLevel)
			profile = -1;
			pix_fmt = -1;

			interlaced = -1;

			color_primaries        = -1;
			colorspace             = -1;
			color_trc              = -1;
			chroma_sample_location = -1;
			color_range            = -1;
		}

	} m_FilterInfo;

	bool m_bHasPalette{ false };
	std::array<std::uint32_t, 256U> m_Palette{};

	std::unique_ptr<CD3D11Decoder> m_pD3D11Decoder;

	// === Private functions
	void Cleanup();
	void CleanupD3DResources();
	void CleanupDXVAVariables();
	void CleanupFFmpeg();
	[[nodiscard]] int FindCodec(const CMediaType* const mtIn, const BOOL bForced = FALSE);
	void AllocExtradata(const CMediaType* const mt);
	void GetOutputFormats(int& nNumber, VFormatDesc** const ppFormats) override;
	void DetectVideoCard(const HWND hWnd);
	void BuildOutputFormat();

	[[nodiscard]] HRESULT FillAVPacket(const BYTE* const buffer, const int buflen);
	[[nodiscard]] HRESULT DecodeInternal(AVPacket * const avpkt, const REFERENCE_TIME rtStartIn, const REFERENCE_TIME rtStopIn, const BOOL bPreroll = FALSE);
	[[nodiscard]] HRESULT ParseInternal(const BYTE * const buffer, const int buflen, const REFERENCE_TIME rtStartIn, const REFERENCE_TIME rtStopIn, const BOOL bPreroll);
	[[nodiscard]] HRESULT Decode(const BYTE * const buffer, const int buflen, const REFERENCE_TIME rtStartIn, const REFERENCE_TIME rtStopIn, const BOOL bSyncPoint = FALSE, const BOOL bPreroll = FALSE);
	[[nodiscard]] HRESULT ChangeOutputMediaFormat(const int nType);
	void SetDXVAState();

	void SetThreadCount();
	[[nodiscard]] HRESULT FindDecoderConfiguration();

	[[nodiscard]] HRESULT InitDecoder(const CMediaType * const pmt);

	int			 m_nAlign{ 16 };
	int			 m_nSurfaceWidth{ 0 };
	int			 m_nSurfaceHeight{ 0 };

	AVPixelFormat	m_dxva_pix_fmt;

	[[nodiscard]] HRESULT CheckDXVA2Decoder(AVCodecContext * const c);

	[[nodiscard]] static int av_get_buffer(struct AVCodecContext * const c, AVFrame * const pic, const int flags);
	[[nodiscard]] static AVPixelFormat av_get_format(struct AVCodecContext * const c, const enum AVPixelFormat* const pix_fmts);

	[[nodiscard]] bool CheckDXVACompatible(const enum AVCodecID codec, const enum AVPixelFormat pix_fmt, const int profile);
	[[nodiscard]] bool DirectCopyPossible(const AVPixelFormat avformat) const;

public:
	CMPCVideoDecFilter(const LPUNKNOWN lpunk, HRESULT* const phr);
	virtual ~CMPCVideoDecFilter();

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] constexpr CTransformOutputPin* GetOutputPin() const noexcept { return m_pOutput; }

	[[nodiscard]] REFERENCE_TIME GetFrameDuration() const;
	void UpdateFrameTime(REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop);
	void GetFrameTimeStamp(AVFrame* const pFrame, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop) const;
	[[nodiscard]] bool AddFrameSideData(IMediaSample* const pSample, AVFrame* const pFrame);

	// === Overriden DirectShow functions
	[[nodiscard]] HRESULT SetMediaType(const PIN_DIRECTION direction, const CMediaType * const pmt);
	[[nodiscard]] HRESULT CheckInputType(const CMediaType* const mtIn);
	[[nodiscard]] HRESULT CheckTransform(const CMediaType* const mtIn, const CMediaType* const mtOut);
	[[nodiscard]] HRESULT Transform(IMediaSample* const pIn);
	[[nodiscard]] HRESULT CompleteConnect(const PIN_DIRECTION direction, IPin* const pReceivePin);
	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties);
	[[nodiscard]] HRESULT BeginFlush();
	[[nodiscard]] HRESULT EndFlush();
	[[nodiscard]] HRESULT NewSegment(const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop, const double dRate);
	[[nodiscard]] HRESULT EndOfStream();

	[[nodiscard]] HRESULT BreakConnect(const PIN_DIRECTION dir);

	// === ISpecifyPropertyPages2

	[[nodiscard]] STDMETHODIMP GetPages(CAUUID* const pPages);
	[[nodiscard]] STDMETHODIMP CreatePage(const GUID& guid, IPropertyPage** const ppPage);

	// === IMPCVideoDecFilter
	[[nodiscard]] STDMETHODIMP SetThreadNumber(const int nValue);
	STDMETHODIMP_(int) GetThreadNumber();
	[[nodiscard]] STDMETHODIMP SetDiscardMode(const int nValue);
	STDMETHODIMP_(int) GetDiscardMode();
	[[nodiscard]] STDMETHODIMP SetScanType(const MPC_SCAN_TYPE nValue);
	STDMETHODIMP_(MPC_SCAN_TYPE) GetScanType();
	[[nodiscard]] STDMETHODIMP SetARMode(const int nValue);
	STDMETHODIMP_(int) GetARMode();

	[[nodiscard]] STDMETHODIMP SetHwCodec(const MPCHwCodec hwcodec, const bool enable);
	STDMETHODIMP_(bool) GetHwCodec(const MPCHwCodec hwcodec);
	[[nodiscard]] STDMETHODIMP SetHwDecoder(const int value);
	STDMETHODIMP_(int) GetHwDecoder();
	[[nodiscard]] STDMETHODIMP SetDXVACheckCompatibility(const int nValue);
	STDMETHODIMP_(int) GetDXVACheckCompatibility();
	[[nodiscard]] STDMETHODIMP SetDXVA_SD(const int nValue);
	STDMETHODIMP_(int) GetDXVA_SD();

	[[nodiscard]] STDMETHODIMP SetSwRefresh(const int nValue);
	[[nodiscard]] STDMETHODIMP SetSwPixelFormat(const MPCPixelFormat pf, const bool enable);
	STDMETHODIMP_(bool) GetSwPixelFormat(const MPCPixelFormat pf);
	[[nodiscard]] STDMETHODIMP SetSwConvertToRGB(const bool enable);
	STDMETHODIMP_(bool) GetSwConvertToRGB();
	[[nodiscard]] STDMETHODIMP SetSwRGBLevels(const int nValue);
	STDMETHODIMP_(int) GetSwRGBLevels();

	[[nodiscard]] STDMETHODIMP SetActiveCodecs(const ULONGLONG nValue);
	STDMETHODIMP_(ULONGLONG) GetActiveCodecs();

	[[nodiscard]] STDMETHODIMP SaveSettings();

	STDMETHODIMP_(CString) GetInformation(const MPCInfo index);

	STDMETHODIMP_(GUID*) GetDXVADecoderGuid();
	STDMETHODIMP_(int) GetColorSpaceConversion();

	[[nodiscard]] STDMETHODIMP GetD3D11Adapter(MPC_ADAPTER_ID* const pAdapterId);
	[[nodiscard]] STDMETHODIMP SetD3D11Adapter(const UINT VendorId, const UINT DeviceId);

	// IExFilterConfig
	[[nodiscard]] STDMETHODIMP Flt_GetInt(const LPCSTR field, int* const value)override;
	[[nodiscard]] STDMETHODIMP Flt_GetInt64(const LPCSTR field, __int64 * const value)override;
	[[nodiscard]] STDMETHODIMP Flt_GetString(const LPCSTR field, LPWSTR* const value, unsigned* const chars);
	[[nodiscard]] STDMETHODIMP Flt_SetBool(const LPCSTR field, const bool value)override;
	[[nodiscard]] STDMETHODIMP Flt_SetInt(const LPCSTR field, const int value)override;

	// === common functions
	[[nodiscard]] BOOL IsSupportedDecoderConfig(const D3DFORMAT& nD3DFormat, const DXVA2_ConfigPictureDecode& config, bool& bIsPrefered) const;
	[[nodiscard]] BOOL IsSupportedDecoderMode(const GUID& decoderGUID) const;
	void GetPictSize(int& width, int& height) const;

	[[nodiscard]] DXVA2_ExtendedFormat GetDXVA2ExtendedFormat(const AVCodecContext * const ctx, const AVFrame * const frame) const;

	[[nodiscard]] constexpr inline bool UseDXVA2() const   noexcept { return m_nDecoderMode == MODE_DXVA2; }
	[[nodiscard]] constexpr inline bool UseD3D11() const   noexcept { return m_nDecoderMode == MODE_D3D11; }

	[[nodiscard]] bool IsDXVASupported(const bool bMode) const;
	void UpdateAspectRatio();
	void FlushDXVADecoder();
	void SetTypeSpecificFlags(IMediaSample* const pMS);

	// === DXVA2 functions
	void FillInVideoDescription(DXVA2_VideoDesc& videoDesc, const D3DFORMAT Format = D3DFMT_A8R8G8B8);
	[[nodiscard]] HRESULT ConfigureDXVA2(IPin * const pPin);
	[[nodiscard]] HRESULT SetEVRForDXVA2(IPin * const pPin);
	[[nodiscard]] HRESULT FindDXVA2DecoderConfiguration(IDirectXVideoDecoderService * const pDecoderService,
															  const GUID& guidDecoder,
															  DXVA2_ConfigPictureDecode& selectedConfig,
															  D3DFORMAT& surfaceFormat,
															  BOOL& bFoundDXVA2Configuration);
	[[nodiscard]] HRESULT CreateDXVA2Decoder(LPDIRECT3DSURFACE9* const ppDecoderRenderTargets, const UINT nNumRenderTargets);
	[[nodiscard]] HRESULT ReinitDXVA2Decoder();

	[[nodiscard]] HRESULT InitAllocator(IMemAllocator ** const ppAlloc);

	// === EVR functions
	[[nodiscard]] HRESULT DetectVideoCard_EVR(IPin * const pPin);

	// === Codec functions
	[[nodiscard]] HRESULT SetFFMpegCodec(const int nCodec, const bool bEnabled);

	[[nodiscard]] static AVPixelFormat NonJPixelFmt(const AVPixelFormat format);

private:
	friend class CVideoDecDXVAAllocator;
	friend class CDXVA2Decoder;
	friend class CMSDKDecoder;
	friend class CD3D11Decoder;

	BOOL m_bInInit{ static_cast<BOOL>(FALSE) };

	CVideoDecDXVAAllocator* m_pDXVA2Allocator{ nullptr };

	// *** from LAV
	// *** Re-Commit the allocator (creates surfaces and new decoder)
	[[nodiscard]] HRESULT RecommitAllocator();
};

//
// CVideoDecOutputPin
//

class CVideoDecOutputPin : public CBaseVideoOutputPin
{
	CMPCVideoDecFilter* m_pVideoDecFilter;
public:
	CVideoDecOutputPin(const LPCWSTR pObjectName, CBaseVideoFilter* const pFilter, HRESULT* const phr, const LPCWSTR pName);
	~CVideoDecOutputPin();

	[[nodiscard]] HRESULT InitAllocator(IMemAllocator ** const ppAlloc);

	DECLARE_IUNKNOWN
};

namespace MPCVideoDec {
	struct FORMAT {
		const CLSID* clsMajorType;
		const CLSID* clsMinorType;

		const int    FFMPEGCode;
	};
	using FORMATS = std::list<FORMAT>;

	void GetSupportedFormatList(FORMATS& fmts);
} // namespace MPCVideoDec
