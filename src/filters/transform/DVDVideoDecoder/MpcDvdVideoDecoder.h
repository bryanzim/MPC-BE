/*
 * (C) 2003-2006 Gabest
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


#include "../DeCSSFilter/DeCSSFilter.h"
#include "../BaseVideoFilter/BaseVideoFilter.h"
#include "IMpcDvdVideoDec.h"
#include "SettingsWnd.h"

#define DvdVideoDecoderName L"MPC DVD Video Decoder"

class CSubpicInputPin;
class CClosedCaptionOutputPin;
class CMpeg2Dec;

class __declspec(uuid("39F81046-93AC-486D-882F-4ADD1CB068C6"))
	CMpeg2DecFilter
	: public CBaseVideoFilter
	, public IMpcDvdVideoDec
	, public ISpecifyPropertyPages2
{
	CSubpicInputPin* m_pSubpicInput;
	CClosedCaptionOutputPin* m_pClosedCaptionOutput;

	std::unique_ptr<CMpeg2Dec> m_dec;

	REFERENCE_TIME m_AvgTimePerFrame;
	bool m_fWaitForKeyFrame{ true };

	struct framebuf {
		int w{ 0 };
		int h{ 0 };
		int pitch{ 0 };
		BYTE* buf_base{ nullptr };;
		std::array<BYTE*, 3U> buf{};
		std::array<BYTE*, 3U> buf2{};
		REFERENCE_TIME rtStart{ 0 };
		REFERENCE_TIME rtStop{ 0 };
		std::uint32_t flags{ 0U };
		ditype di{ DIAuto };
		~framebuf() {
			Free();
		}
		void Alloc(const int _w, const int _h, const int _pitch) {
			Free();
			w = _w;
			h = _h;
			pitch = _pitch;
			const unsigned size{ static_cast<unsigned>(pitch*h) };
			buf_base = reinterpret_cast<BYTE*>(::_aligned_malloc(size * 3 + 6 * 32, 32));
			BYTE* p{ buf_base };
			buf[0] = p;
			p += (size + 31) & ~31;
			buf[1] = p;
			p += (size/4 + 31) & ~31;
			buf[2] = p;
			p += (size/4 + 31) & ~31;

			buf2[0] = p;
			p += (size + 31) & ~31;
			buf2[1] = p;
			p += (size/4 + 31) & ~31;
			buf2[2] = p;
			p += (size/4 + 31) & ~31;
		}
		void Free() {
			if (buf_base) {
				::_aligned_free(buf_base);
			}
			buf_base = nullptr;
		}
	} m_fb;

	bool m_fFilm;
	void SetDeinterlaceMethod();
	void SetTypeSpecificFlags(IMediaSample* const pMS);

	AM_SimpleRateChange m_rate { 0, 10000 };

	LONGLONG m_llLastDecodeTime{ 0 };

protected:
	void InputTypeChanged();

	virtual void GetOutputSize(int& w, int& h, int& arx, int& ary) const override;
	[[nodiscard]] virtual HRESULT Transform(IMediaSample* const pIn)override;
	[[nodiscard]] virtual bool IsVideoInterlaced()override   { return IsInterlacedEnabled(); }
	virtual void GetOutputFormats(int& nNumber, VFormatDesc** const ppFormats) override;

public:
	CMpeg2DecFilter(const LPUNKNOWN lpunk, HRESULT* const phr);
	virtual ~CMpeg2DecFilter();

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] HRESULT Deliver();
	[[nodiscard]] HRESULT DeliverToRenderer();

	[[nodiscard]] int GetPinCount();
	[[nodiscard]] CBasePin* GetPin(const int n);

	[[nodiscard]] HRESULT EndOfStream();
	[[nodiscard]] HRESULT BeginFlush();
	[[nodiscard]] HRESULT EndFlush();
	[[nodiscard]] HRESULT NewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);

	[[nodiscard]] HRESULT CheckConnect(const PIN_DIRECTION dir, IPin* const pPin);
	[[nodiscard]] HRESULT CheckInputType(const CMediaType* const mtIn);
	[[nodiscard]] HRESULT CheckTransform(const CMediaType* const mtIn, const CMediaType* const mtOut);

	[[nodiscard]] HRESULT StartStreaming();
	[[nodiscard]] HRESULT StopStreaming();

	bool m_fDropFrames;
	[[nodiscard]] HRESULT AlterQuality(const Quality q);

	[[nodiscard]] bool IsGraphRunning() const;
	[[nodiscard]] bool IsNeedDeliverToRenderer() const;
	[[nodiscard]] bool IsInterlaced() const;

protected:
	CCritSec m_csProps;
	ditype m_ditype{ DIAuto };
	int m_bright{ 0 };
	int m_cont{ 100 };
	int m_hue{ 0 };
	int m_sat{ 100 };
	std::array<BYTE, 256U> m_YTbl{};
	std::array<BYTE, 256U * 256U> m_UTbl{};
	std::array<BYTE, 256U * 256U> m_VTbl{};
	bool m_fForcedSubs{ true };
	bool m_fInterlaced{ true };

	void ApplyBrContHueSat(BYTE* const srcy, BYTE* const srcu, BYTE* const srcv, const int w, const int h, const int pitch);

public:

	// ISpecifyPropertyPages2

	[[nodiscard]] STDMETHODIMP GetPages(CAUUID* const pPages);
	[[nodiscard]] STDMETHODIMP CreatePage(const GUID& guid, IPropertyPage** const ppPage);

	// IMpcDvdVideoDec

	STDMETHODIMP SetDeinterlaceMethod(const ditype di);
	STDMETHODIMP_(ditype) GetDeinterlaceMethod();

	[[nodiscard]] STDMETHODIMP SetBrightness(const int bright);
	[[nodiscard]] STDMETHODIMP SetContrast(const int cont);
	[[nodiscard]] STDMETHODIMP SetHue(const int hue);
	[[nodiscard]] STDMETHODIMP SetSaturation(const int sat);
	STDMETHODIMP_(int) GetBrightness();
	STDMETHODIMP_(int) GetContrast();
	STDMETHODIMP_(int) GetHue();
	STDMETHODIMP_(int) GetSaturation();

	[[nodiscard]] STDMETHODIMP EnableForcedSubtitles(const bool fEnable);
	STDMETHODIMP_(bool) IsForcedSubtitlesEnabled();
	[[nodiscard]] STDMETHODIMP EnableInterlaced(const bool fEnable);
	STDMETHODIMP_(bool) IsInterlacedEnabled();

	[[nodiscard]] STDMETHODIMP Apply();

private:
	enum {
		CNTRL_EXIT,
		CNTRL_REDRAW
	};
	[[nodiscard]] HRESULT ControlCmd(const DWORD cmd) {
		return m_ControlThread->CallWorker(cmd);
	}

	friend class CMpeg2DecControlThread;
	friend class CSubpicInputPin;
	CAMThread *m_ControlThread = nullptr;
};

class CMpeg2DecInputPin : public CDeCSSInputPin
{
	LONG m_CorrectTS{ 0 };

public:
	CMpeg2DecInputPin(CTransformFilter* const pFilter, HRESULT* const phr, const LPCWSTR pName);

	CCritSec m_csRateLock;
	AM_SimpleRateChange m_ratechange { _I64_MAX, 10000 };

	// IKsPropertySet
	[[nodiscard]] STDMETHODIMP Set(REFGUID PropSet, const ULONG Id, const LPVOID InstanceData, const ULONG InstanceLength, const LPVOID PropertyData, const ULONG DataLength);
	[[nodiscard]] STDMETHODIMP Get(REFGUID PropSet, const ULONG Id, const LPVOID InstanceData, const ULONG InstanceLength, const LPVOID PropertyData, const ULONG DataLength, ULONG* const pBytesReturned);
	[[nodiscard]] STDMETHODIMP QuerySupported(REFGUID PropSet, const ULONG Id, ULONG* const pTypeSupport);
};

class CSubpicInputPin : public CMpeg2DecInputPin
{
	CCritSec m_csReceive;

	AM_PROPERTY_COMPOSIT_ON m_spon{ TRUE };
	std::array<AM_DVD_YUV, 16U> m_sppal{};
	bool m_fsppal{ false };
	std::unique_ptr<AM_PROPERTY_SPHLI> m_sphli; // from AM_PROPERTY_DVDSUBPIC_HLI

	class dvdspu final
	{
	public:
		bool m_fForced{ false };
		REFERENCE_TIME m_rtStart{ 0 };
		REFERENCE_TIME m_rtStop{ 0 };
		std::array<std::uint32_t, 2U> m_offset{};
		AM_PROPERTY_SPHLI m_sphli{}; // parsed

		struct offset_t {
			REFERENCE_TIME rt{ 0 };
			AM_PROPERTY_SPHLI sphli{};
		};
		std::list<offset_t> m_offsets;

		std::vector<BYTE> m_data;

		explicit dvdspu() = default;
		~dvdspu() = default;
		[[nodiscard]] bool Parse();
		void Render(const REFERENCE_TIME rt, BYTE** const p, const int w, const int h, AM_DVD_YUV* const sppal, const bool fsppal, const AM_PROPERTY_SPHLI* const psphli);
	};

	std::list<std::unique_ptr<dvdspu>> m_dvdspus;

protected:
	[[nodiscard]] HRESULT Transform(IMediaSample* const pSample)override;

public:
	CSubpicInputPin(CTransformFilter* const pFilter, HRESULT* const phr);

	[[nodiscard]] bool HasAnythingToRender(const REFERENCE_TIME rt);
	void RenderSubpics(const REFERENCE_TIME rt, BYTE** const p, const int w, const int h);

	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const mtIn);
	[[nodiscard]] HRESULT SetMediaType(const CMediaType* const mtIn);

	// we shouldn't pass these to the filter from this pin
	[[nodiscard]] STDMETHODIMP EndOfStream() {
		return S_OK;
	}
	[[nodiscard]] STDMETHODIMP BeginFlush() {
		return S_OK;
	}
	[[nodiscard]] STDMETHODIMP EndFlush();
	[[nodiscard]] STDMETHODIMP NewSegment([[maybe_unused]] const REFERENCE_TIME tStart, [[maybe_unused]] const REFERENCE_TIME tStop, [[maybe_unused]] const double dRate) {
		return S_OK;
	}

	// IKsPropertySet
	[[nodiscard]] STDMETHODIMP Set(REFGUID PropSet, const ULONG Id, const LPVOID InstanceData, const ULONG InstanceLength, const LPVOID PropertyData, const ULONG DataLength);
	[[nodiscard]] STDMETHODIMP QuerySupported(REFGUID PropSet, const ULONG Id, ULONG* const pTypeSupport);
};

class CClosedCaptionOutputPin : public CBaseOutputPin
{
public:
	CClosedCaptionOutputPin(CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);

	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const mtOut);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pmt);
	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties);

	[[nodiscard]] CMediaType& CurrentMediaType() {
		return m_mt;
	}

	[[nodiscard]] const CMediaType& CurrentMediaType() const {
		return m_mt;
	}

	[[nodiscard]] HRESULT Deliver(const void* const ptr, const int len);
};
