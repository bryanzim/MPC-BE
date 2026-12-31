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

#define BufferFilterName L"MPC Buffer Filter"

interface __declspec(uuid("63EF0035-3FFE-4c41-9230-4346E028BE20"))
IBufferFilter :
public IUnknown {
	STDMETHOD(SetBuffers) (int nBuffers) PURE;
	STDMETHOD_(int, GetBuffers) () PURE;
	STDMETHOD_(int, GetFreeBuffers) () PURE;
	STDMETHOD(SetPriority) (DWORD dwPriority = THREAD_PRIORITY_NORMAL) PURE;
};

class __declspec(uuid("DA2B3D77-2F29-4fd2-AC99-DEE4A8A13BF0"))
	CBufferFilter : public CTransformFilter, public IBufferFilter
{
	int m_nSamplesToBuffer;

public:
	CBufferFilter(const LPUNKNOWN lpunk, HRESULT* const phr);
	virtual ~CBufferFilter();

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// IBufferFilter
	[[nodiscard]] STDMETHODIMP SetBuffers(const int nBuffers);
	STDMETHODIMP_(int) GetBuffers();
	STDMETHODIMP_(int) GetFreeBuffers();
	[[nodiscard]] STDMETHODIMP SetPriority(const DWORD dwPriority = THREAD_PRIORITY_NORMAL);

	[[nodiscard]] HRESULT Receive(IMediaSample* const pSample);
	[[nodiscard]] HRESULT Transform(IMediaSample* const pIn, IMediaSample* const pOut);
	[[nodiscard]] HRESULT CheckInputType(const CMediaType* const mtIn);
	[[nodiscard]] HRESULT CheckTransform(const CMediaType* const mtIn, const CMediaType* const mtOut);
	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pMediaType);
	[[nodiscard]] HRESULT StopStreaming();
};

class CBufferFilterOutputPin : public CTransformOutputPin
{
	class CBufferFilterOutputQueue : public COutputQueue
	{
	public:
		CBufferFilterOutputQueue(IPin* const pInputPin, HRESULT* const phr,
								 const DWORD dwPriority = THREAD_PRIORITY_NORMAL,
								 const BOOL bAuto = FALSE, const BOOL bQueue = TRUE,
								 const LONG lBatchSize = 1, const BOOL bBatchExact = FALSE,
								 const LONG lListSize = DEFAULTCACHE,
								 const bool bFlushingOpt = false)
			: COutputQueue{pInputPin, phr, bAuto, bQueue, lBatchSize, bBatchExact, lListSize, dwPriority, bFlushingOpt} {
		}

		[[nodiscard]] int GetQueueCount() const {
			return m_List ? m_List->GetCount() : -1;
		}

		[[nodiscard]] bool SetPriority(const DWORD dwPriority) const {
			return m_hThread ? !!::SetThreadPriority(m_hThread, dwPriority) : false;
		}
	};

public:
	CBufferFilterOutputPin(CTransformFilter* const pFilter, HRESULT* const phr);

	std::unique_ptr<CBufferFilterOutputQueue> m_pOutputQueue;

	[[nodiscard]] HRESULT Active();
	[[nodiscard]] HRESULT Inactive();

	[[nodiscard]] HRESULT Deliver(IMediaSample* const pMediaSample);
	[[nodiscard]] HRESULT DeliverEndOfStream();
	[[nodiscard]] HRESULT DeliverBeginFlush();
	[[nodiscard]] HRESULT DeliverEndFlush();
	[[nodiscard]] HRESULT DeliverNewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);
};
