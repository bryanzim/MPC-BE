/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2024 see Authors.txt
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

#define WavDestName L"MPC WavDest"

class CWavDestOutputPin : public CTransformOutputPin
{
public:
	CWavDestOutputPin(CTransformFilter* const pFilter, HRESULT* const phr);

	[[nodiscard]] STDMETHODIMP EnumMediaTypes(IEnumMediaTypes** const ppEnum);
	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);
};

class __declspec(uuid("8685214E-4D32-4058-BE04-D01104F00B0C"))
	CWavDestFilter : public CTransformFilter
{
	ULONG m_cbWavData{ 0U };
	ULONG m_cbHeader{ 0U };

public:
	CWavDestFilter(const LPUNKNOWN pUnk, HRESULT* const pHr);
	~CWavDestFilter();

	DECLARE_IUNKNOWN;

	[[nodiscard]] HRESULT Transform(IMediaSample* const pIn, IMediaSample* const pOut);
	[[nodiscard]] HRESULT Receive(IMediaSample* const pSample);

	[[nodiscard]] HRESULT CheckInputType(const CMediaType* const mtIn);
	[[nodiscard]] HRESULT CheckTransform(const CMediaType* const mtIn, const CMediaType* const mtOut);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pMediaType);

	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAlloc, ALLOCATOR_PROPERTIES* const pProperties);

	[[nodiscard]] HRESULT StartStreaming();
	[[nodiscard]] HRESULT StopStreaming();

private:

	[[nodiscard]] HRESULT Copy(IMediaSample* const pSource, IMediaSample* const pDest) const;
	[[nodiscard]] HRESULT Transform(IMediaSample* const pMediaSample);
	[[nodiscard]] HRESULT Transform(AM_MEDIA_TYPE* const pType, const signed char ContrastLevel) const;
};
