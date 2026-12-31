/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2021 see Authors.txt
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

#define DeCSSFilterName L"MPC DeCSSFilter"

class __declspec(uuid("7B3BD419-FE03-4820-BE94-A22A4F844895"))
	CDeCSSFilter : public CTransformFilter
{
	friend class CKsPSInputPin;

public:
	CDeCSSFilter(const LPUNKNOWN lpunk, HRESULT* const phr);
	virtual ~CDeCSSFilter();

	[[nodiscard]] HRESULT Transform(IMediaSample* const pIn, IMediaSample* const pOut);
	[[nodiscard]] HRESULT CheckInputType(const CMediaType* const mtIn);
	[[nodiscard]] HRESULT CheckTransform(const CMediaType* const mtIn, const CMediaType* const mtOut);
	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pmt);
};

class CDeCSSInputPin : public CTransformInputPin, public IKsPropertySet
{
	int m_varient;
	std::array<BYTE, 10U> m_Challenge{};
	std::array<BYTE, 5U> m_KeyCheck{};
	std::array<BYTE, 10U> m_Key{};
	std::array<BYTE, 6U> m_DiscKey{};
	std::array<BYTE, 6U> m_TitleKey{};

protected:
	// return S_FALSE here if you don't want the base class
	// to call CTransformFilter::Receive with this sample
	[[nodiscard]] virtual HRESULT Transform([[maybe_unused]] IMediaSample* const pSample) {
		return S_OK;
	}

public:
	CDeCSSInputPin(const LPCWSTR pObjectName, CTransformFilter* const pFilter, HRESULT* const phr, const LPCWSTR pName);

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	void StripPacket(BYTE*& p, long& len);

	// IMemInputPin
	[[nodiscard]] STDMETHODIMP Receive(IMediaSample* const pSample);

	// IKsPropertySet
	[[nodiscard]] STDMETHODIMP Set(REFGUID PropSet, const ULONG Id, const LPVOID InstanceData, const ULONG InstanceLength, const LPVOID PropertyData, const ULONG DataLength);
	[[nodiscard]] STDMETHODIMP Get(REFGUID PropSet, const ULONG Id, const LPVOID InstanceData, const ULONG InstanceLength, const LPVOID PropertyData, const ULONG DataLength, ULONG* const pBytesReturned);
	[[nodiscard]] STDMETHODIMP QuerySupported(REFGUID PropSet, const ULONG Id, ULONG* const pTypeSupport);
};
