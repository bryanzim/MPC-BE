/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2023 see Authors.txt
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

#include <cstring>
#include <cstddef>


#include <mpc_defines.h>
#include <basestruct.h>
#include "BaseMuxerRelatedPin.h"
#include "DSUtil/DSMPropertyBag.h"

class CBaseMuxerInputPin;

struct MuxerPacket {
	CBaseMuxerInputPin* pPin;
	REFERENCE_TIME rtStart{ INVALID_TIME };
	REFERENCE_TIME rtStop{ INVALID_TIME };
	std::unique_ptr<BYTE[]> data;
	std::size_t size{ 0U };
	enum flag_t {
		empty = 0,
		timevalid = 1,
		syncpoint = 2,
		discontinuity = 4,
		eos = 8,
		bogus = 16
	};
	DWORD flags{ static_cast<DWORD>(empty) };
	int index{ -1 };

	MuxerPacket(CBaseMuxerInputPin* const pInputPin, const BYTE* const ptr, const long len)
		: pPin{pInputPin}
		, size{static_cast<std::size_t>(len)}
	{
		ASSERT(len >= 0);
		data.reset(new BYTE[size]);
		std::memcpy(data.get(), ptr, size);
	}

	[[nodiscard]] bool IsTimeValid() const   { return !!(flags & timevalid); }
	[[nodiscard]] bool IsSyncPoint() const   { return !!(flags & syncpoint); }
	[[nodiscard]] bool IsDiscontinuity() const   { return !!(flags & discontinuity); }
	[[nodiscard]] bool IsEOS() const   { return !!(flags & eos); }
	[[nodiscard]] bool IsBogus() const   { return !!(flags & bogus); }
};

class CBaseMuxerInputPin : public CBaseInputPin, public CBaseMuxerRelatedPin, public IDSMPropertyBagImpl
{
private:
	int m_iID;

	CCritSec m_csReceive;
	REFERENCE_TIME m_rtMaxStart, m_rtDuration;
	bool m_fEOS;
	int m_iPacketIndex;

	CCritSec m_csQueue;
	std::list<std::unique_ptr<MuxerPacket>> m_queue;
	void PushPacket(std::unique_ptr<MuxerPacket>& pPacket);
	std::unique_ptr<MuxerPacket> PopPacket();
	CAMEvent m_evAcceptPacket;

	friend class CBaseMuxerFilter;

public:
	CBaseMuxerInputPin(const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
	virtual ~CBaseMuxerInputPin();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] constexpr REFERENCE_TIME GetDuration() const noexcept { return m_rtDuration; }
	[[nodiscard]] constexpr int GetID() const noexcept { return m_iID; }
	[[nodiscard]] constexpr CMediaType& CurrentMediaType() noexcept { return m_mt; }
	[[nodiscard]] constexpr const CMediaType& CurrentMediaType() const noexcept { return m_mt; }
	[[nodiscard]] bool IsSubtitleStream() const;

	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);
	[[nodiscard]] HRESULT BreakConnect();
	[[nodiscard]] HRESULT CompleteConnect(IPin* const pReceivePin);

	[[nodiscard]] HRESULT Active();
	[[nodiscard]] HRESULT Inactive();

	[[nodiscard]] STDMETHODIMP NewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);
	[[nodiscard]] STDMETHODIMP Receive(IMediaSample* const pSample);
	[[nodiscard]] STDMETHODIMP EndOfStream();
};
