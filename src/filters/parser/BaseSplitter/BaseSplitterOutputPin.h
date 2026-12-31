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

#include <cstddef>


#include <IKeyFrameInfo.h>
#include <IBufferInfo.h>
#include <IBitRateInfo.h>
#include "DSUtil/Packet.h"
#include "DSUtil/DSMPropertyBag.h"

#define QUEUE_DURATION_MIN    100
#define QUEUE_DURATION_DEF   3000
#define QUEUE_DURATION_MAX  15000

#define NETWORK_TIMEOUT_MIN  2000
#define NETWORK_TIMEOUT_DEF 10000
#define NETWORK_TIMEOUT_MAX 20000

class CBaseSplitterFilter;

class CBaseSplitterOutputPin
	: public CBaseOutputPin
	, public IDSMPropertyBagImpl
	, protected CAMThread
	, public IMediaSeeking
	, public IBitRateInfo
{
private:
	bool		 m_fFlushing{ false };
	bool		 m_fFlushed{ false };
	CAMEvent	 m_eEndFlush{ TRUE };

	REFERENCE_TIME m_maxQueueDuration{ QUEUE_DURATION_DEF * 10000 };
	std::size_t m_maxQueueCount{ static_cast<std::size_t>(QUEUE_DURATION_DEF * 12 / 10) };

	REFERENCE_TIME m_rtPrev{ INVALID_TIME };

	enum {
		CMD_EXIT
	};
	[[nodiscard]] DWORD ThreadProc();

	void MakeISCRHappy();

	// please only use DeliverPacket from the derived class
	[[nodiscard]] HRESULT GetDeliveryBuffer(IMediaSample** const ppSample, REFERENCE_TIME* const pStartTime, REFERENCE_TIME* const pEndTime, const DWORD dwFlags);
	[[nodiscard]] HRESULT Deliver(IMediaSample* const pSample);

	// bitrate stats

	struct {
		UINT64 nTotalBytesDelivered;
		REFERENCE_TIME rtTotalTimeDelivered;
		UINT64 nBytesSinceLastDeliverTime;
		REFERENCE_TIME rtLastDeliverTime;
		DWORD nCurrentBitRate;
		DWORD nAverageBitRate;
	} m_brs;

protected:
	CBaseSplitterFilter* m_pSplitter;
	std::vector<CMediaType> m_mts;
	CPacketQueue m_queue;

	HRESULT m_hrDeliver{ static_cast<HRESULT>(S_OK) };
	REFERENCE_TIME m_rtStart{ 0 };

	// override this if you need some second level stream specific demuxing (optional)
	// the default implementation will send the sample as is
	virtual HRESULT DeliverPacket(std::unique_ptr<CPacket> p);

	// IMediaSeeking

	[[nodiscard]] STDMETHODIMP GetCapabilities(DWORD* const pCapabilities);
	[[nodiscard]] STDMETHODIMP CheckCapabilities(DWORD* const pCapabilities);
	[[nodiscard]] STDMETHODIMP IsFormatSupported(const GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP QueryPreferredFormat(GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP GetTimeFormat(GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP IsUsingTimeFormat(const GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP SetTimeFormat(const GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP GetDuration(LONGLONG* const pDuration);
	[[nodiscard]] STDMETHODIMP GetStopPosition(LONGLONG* const pStop);
	[[nodiscard]] STDMETHODIMP GetCurrentPosition(LONGLONG* const pCurrent);
	[[nodiscard]] STDMETHODIMP ConvertTimeFormat(LONGLONG* const pTarget, const GUID* const pTargetFormat, const LONGLONG Source, const GUID* const pSourceFormat);
	[[nodiscard]] STDMETHODIMP SetPositions(LONGLONG* const pCurrent, const DWORD dwCurrentFlags, LONGLONG* const pStop, const DWORD dwStopFlags);
	[[nodiscard]] STDMETHODIMP GetPositions(LONGLONG* const pCurrent, LONGLONG* const pStop);
	[[nodiscard]] STDMETHODIMP GetAvailable(LONGLONG* const pEarliest, LONGLONG* const pLatest);
	[[nodiscard]] STDMETHODIMP SetRate(const double dRate);
	[[nodiscard]] STDMETHODIMP GetRate(double* const pdRate);
	[[nodiscard]] STDMETHODIMP GetPreroll(LONGLONG* const pllPreroll);

public:
	CBaseSplitterOutputPin(std::vector<CMediaType>& mts, const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
	CBaseSplitterOutputPin(const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
	virtual ~CBaseSplitterOutputPin();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] HRESULT SetName(const LPCWSTR pName);

	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAlloc, ALLOCATOR_PROPERTIES* const pProperties);
	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pmt);
	[[nodiscard]] constexpr CMediaType& CurrentMediaType() noexcept {return m_mt;}
	[[nodiscard]] constexpr const CMediaType& CurrentMediaType() const noexcept {return m_mt;}

	[[nodiscard]] STDMETHODIMP Notify([[maybe_unused]] IBaseFilter* const pSender, [[maybe_unused]] const Quality q) { return E_NOTIMPL; }

	// Queueing

	[[nodiscard]] HANDLE GetThreadHandle() const {
		ASSERT(m_hThread != nullptr);
		return m_hThread;
	}
	void SetThreadPriority(const int nPriority) {
		if (m_hThread) {
			::SetThreadPriority(m_hThread, nPriority);
		}
	}

	[[nodiscard]] HRESULT Active();
	[[nodiscard]] HRESULT Inactive();

	[[nodiscard]] HRESULT DeliverBeginFlush();
	[[nodiscard]] HRESULT DeliverEndFlush();
	[[nodiscard]] virtual HRESULT DeliverNewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);

	[[nodiscard]] std::size_t QueueCount() const;
	[[nodiscard]] std::size_t QueueSize() const;
	[[nodiscard]] HRESULT QueueEndOfStream();
	virtual HRESULT QueuePacket(std::unique_ptr<CPacket> p);

	// returns true for everything which (the lack of) would not block other streams (subtitle streams, basically)
	[[nodiscard]] virtual bool IsDiscontinuous() const;

	// returns IStreamsSwitcherInputPin::IsActive(), when it can find one downstream
	[[nodiscard]] bool IsActive();

	// IBitRateInfo

	STDMETHODIMP_(DWORD) GetCurrentBitRate() { return m_brs.nCurrentBitRate; }
	STDMETHODIMP_(DWORD) GetAverageBitRate() { return m_brs.nAverageBitRate; }
};

class CSubtitleStatus
{
protected:
	enum subtitletype_t {
		not_hdmv_dvbsub = 0,
		hdmvsub,
		dvbsub,
	};

	subtitletype_t m_SubtitleType{ not_hdmv_dvbsub };
	bool m_bNeedNextSubtitle{ false };

public:
	[[nodiscard]] constexpr bool NeedNextSubtitle() const noexcept { return m_bNeedNextSubtitle; }
};
