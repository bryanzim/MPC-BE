/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2020 see Authors.txt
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

#include "BitStream.h"
#include "BaseMuxerInputPin.h"
#include "BaseMuxerRelatedPin.h"

class CBaseMuxerOutputPin : public CBaseOutputPin
{
	CComPtr<IBitStream> m_pBitStream;

public:
	CBaseMuxerOutputPin(const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
	virtual ~CBaseMuxerOutputPin() {}

	[[nodiscard]] IBitStream* GetBitStream();

	[[nodiscard]] HRESULT BreakConnect();

	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAlloc, ALLOCATOR_PROPERTIES* const pProperties);

	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pmt);

	[[nodiscard]] HRESULT DeliverEndOfStream();

	[[nodiscard]] STDMETHODIMP Notify(IBaseFilter* const pSender, const Quality q);
};

class CBaseMuxerRawOutputPin : public CBaseMuxerOutputPin, public CBaseMuxerRelatedPin
{
	struct idx_t {
		REFERENCE_TIME rt;
		__int64 fp;
	};
	std::list<idx_t> m_idx;

public:
	CBaseMuxerRawOutputPin(const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
	virtual ~CBaseMuxerRawOutputPin() {}

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	virtual void MuxHeader(const CMediaType& mt);
	virtual void MuxPacket(const CMediaType& mt, const MuxerPacket* const pPacket);
	virtual void MuxFooter(const CMediaType& mt);
};
