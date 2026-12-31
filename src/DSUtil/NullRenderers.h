/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2022 see Authors.txt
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

#include <ExtLib/BaseClasses/streams.h>

class CNullRenderer : public CBaseRenderer
{
protected:
	[[nodiscard]] virtual HRESULT DoRenderSample([[maybe_unused]] IMediaSample* const pSample) { return S_OK; }

public:
	CNullRenderer(REFCLSID clsid, const LPCWSTR pName, const LPUNKNOWN pUnk, HRESULT* const phr);
};

class __declspec(uuid("579883A0-4E2D-481F-9436-467AAFAB7DE8"))
	CNullVideoRenderer : public CNullRenderer
{
protected:
	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);

public:
	CNullVideoRenderer(const LPUNKNOWN pUnk, HRESULT* const phr);
	[[nodiscard]] virtual HRESULT DoRenderSample(IMediaSample * const pSample);
};

class __declspec(uuid("DD9ED57D-6ABF-42E8-89A2-11D04798DC58"))
	CNullUVideoRenderer : public CNullRenderer
{
	CMediaType m_mt;

protected:
	[[nodiscard]] HRESULT SetMediaType(const CMediaType* const pmt)override;
	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);

public:
	CNullUVideoRenderer(const LPUNKNOWN pUnk, HRESULT* const phr);
	[[nodiscard]] virtual HRESULT DoRenderSample(IMediaSample * const pSample);
};

class __declspec(uuid("0C38BDFD-8C17-4E00-A344-F89397D3E22A"))
	CNullAudioRenderer : public CNullRenderer
{
protected:
	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);

public:
	CNullAudioRenderer(const LPUNKNOWN pUnk, HRESULT* const phr);
};

class __declspec(uuid("64A45125-7343-4772-9DA4-179FAC9D462C"))
	CNullUAudioRenderer : public CNullRenderer
{
protected:
	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);
	[[nodiscard]] virtual HRESULT DoRenderSample(IMediaSample * const pSample);

public:
	CNullUAudioRenderer(const LPUNKNOWN pUnk, HRESULT* const phr);
};

class __declspec(uuid("655D7613-C26C-4A25-BBBD-3C9C516122CC"))
	CNullTextRenderer : public CBaseFilter, public CCritSec
{
	class CTextInputPin : public CBaseInputPin
	{
	public:
		CTextInputPin(CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr)
			: CBaseInputPin{L"CTextInputPin", pFilter, pLock, phr, L"In"} {}
		[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);
	};

	std::unique_ptr<CTextInputPin> m_pInput;

public:
	CNullTextRenderer(const LPUNKNOWN pUnk, HRESULT* const phr);
	[[nodiscard]] int GetPinCount() { return m_pInput.get() ? 1 : 0; }
	[[nodiscard]] CBasePin* GetPin(const int n) { return n == 0 ? reinterpret_cast<CBasePin*>(const_cast<void*>(static_cast<const void*>(m_pInput.get()))) : nullptr; }
};
