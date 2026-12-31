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

#include <d3d9.h>
#include <dxva2api.h>
#include "VideoFormats.h"

enum DECODER_MODE {
	MODE_NONE = 0,
	MODE_SOFTWARE,
	MODE_DXVA2,
	MODE_D3D11
};

class CBaseVideoFilter : public CTransformFilter
{
protected:
	int m_win{ 0 };
	int m_hin{ 0 };
	int m_arxin{ 0 };
	int m_aryin{ 0 };

	int m_wout{ 0 };
	int m_hout{ 0 };
	int m_arxout{ 0 };
	int m_aryout{ 0 };

	int m_arx{ 0 };
	int m_ary{ 0 };

	DECODER_MODE m_nDecoderMode{ MODE_NONE };
	DXVA2_ExtendedFormat m_dxvaExtFormat{};

	BOOL m_bMVC_Output_TopBottom{ static_cast<BOOL>(FALSE) };
	bool m_bSendMediaType{ false };

	long m_cBuffers;

	[[nodiscard]] HRESULT Receive(IMediaSample* const pIn);
	[[nodiscard]] HRESULT GetDeliveryBuffer(const int w, const int h, IMediaSample** const ppOut, const REFERENCE_TIME AvgTimePerFrame = 0, DXVA2_ExtendedFormat* const dxvaExtFormat = nullptr);

	virtual void GetOutputSize([[maybe_unused]] int& w, [[maybe_unused]] int& h, [[maybe_unused]] int& arx, [[maybe_unused]] int& ary) const {}
	virtual HRESULT Transform(IMediaSample* const pIn) PURE;
	[[nodiscard]] virtual bool IsVideoInterlaced() { return true; }
	virtual void GetOutputFormats(int& nNumber, VFormatDesc** const ppFormats) PURE;

public:
	CBaseVideoFilter(const LPCWSTR pName, const LPUNKNOWN lpunk, HRESULT* const phr, REFCLSID clsid, const long cBuffers = 1);
	virtual ~CBaseVideoFilter();

	[[nodiscard]] HRESULT ReconnectOutput(const int width, const int height, const bool bForce = false, const REFERENCE_TIME AvgTimePerFrame = 0, DXVA2_ExtendedFormat* const dxvaExtFormat = nullptr);
	[[nodiscard]] int GetPinCount();
	[[nodiscard]] CBasePin* GetPin(const int n);

	[[nodiscard]] HRESULT CheckInputType(const CMediaType* const mtIn)override;
	[[nodiscard]] HRESULT CheckOutputType(const CMediaType& mtOut);
	[[nodiscard]] HRESULT CheckTransform(const CMediaType* const mtIn, const CMediaType* const mtOut)override;
	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties)override;
	[[nodiscard]] virtual HRESULT GetMediaType(const int iPosition, CMediaType* const pmt)override;
	[[nodiscard]] HRESULT SetMediaType(const PIN_DIRECTION dir, const CMediaType * const pmt)override;

	void SetAspect(const CSize aspect);
};

class CBaseVideoInputAllocator : public CMemAllocator
{
	CMediaType m_mt;

public:
	explicit CBaseVideoInputAllocator(HRESULT* const phr);
	void SetMediaType(const CMediaType& mt);
	[[nodiscard]] STDMETHODIMP GetBuffer(IMediaSample** const ppBuffer, REFERENCE_TIME* const pStartTime, REFERENCE_TIME* const pEndTime, const DWORD dwFlags);
};

class CBaseVideoInputPin : public CTransformInputPin
{
	CBaseVideoInputAllocator* m_pAllocator;

public:
	CBaseVideoInputPin(const LPCWSTR pObjectName, CBaseVideoFilter* const pFilter, HRESULT* const phr, const LPCWSTR pName);
	~CBaseVideoInputPin();

	[[nodiscard]] STDMETHODIMP GetAllocator(IMemAllocator** const ppAllocator);
	[[nodiscard]] STDMETHODIMP ReceiveConnection(IPin* const pConnector, const AM_MEDIA_TYPE* const pmt);
};

class CBaseVideoOutputPin : public CTransformOutputPin
{
public:
	CBaseVideoOutputPin(const LPCWSTR pObjectName, CBaseVideoFilter* const pFilter, HRESULT* const phr, const LPCWSTR pName);

	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const mtOut);
};
