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

#include <memory>
#include <mutex>
#include <condition_variable>

#include "ISubPic.h"

class CSubPicQueueImpl : public CUnknown, public ISubPicQueue
{
	static const double DEFAULT_FPS;

protected:
	struct SubPicProviderWithSharedLock {
	private:
		unsigned int m_nRef{ 0U };
		std::mutex m_mutex;

	public:
		const CComPtr<ISubPicProvider> pSubPicProvider;

		explicit SubPicProviderWithSharedLock(const CComPtr<ISubPicProvider>& pSubPicProvider)
			: pSubPicProvider{pSubPicProvider} {
		}

		[[nodiscard]] HRESULT Lock() {
			HRESULT hr;

			if (pSubPicProvider) {
				std::lock_guard<std::mutex> lock(m_mutex);

				hr = S_OK;
				if (((m_nRef == 0) && SUCCEEDED(hr = pSubPicProvider->Lock()))
						|| (m_nRef > 0)) {
					++m_nRef;
				}
			} else {
				hr = E_POINTER;
			}

			return hr;
		}

		[[nodiscard]] HRESULT Unlock() {
			HRESULT hr;

			if (pSubPicProvider) {
				std::lock_guard<std::mutex> lock(m_mutex);

				hr = S_OK;
				if (((m_nRef == 1) && SUCCEEDED(hr = pSubPicProvider->Unlock()))
						|| (m_nRef > 1)) {
					--m_nRef;
				}
			} else {
				hr = E_POINTER;
			}

			return hr;
		}
	};

private:
	CCritSec m_csSubPicProvider;
	std::shared_ptr<SubPicProviderWithSharedLock> m_pSubPicProviderWithSharedLock;

protected:
	double m_fps{ static_cast<double>(DEFAULT_FPS) };
	REFERENCE_TIME m_rtTimePerFrame{ std::llround(10000000.0 / DEFAULT_FPS) };
	REFERENCE_TIME m_rtNow{ 0 };

	CComPtr<ISubPicAllocator> m_pAllocator;

	[[nodiscard]] std::shared_ptr<SubPicProviderWithSharedLock> GetSubPicProviderWithSharedLock() {
		CAutoLock cAutoLock(&m_csSubPicProvider);
		return m_pSubPicProviderWithSharedLock;
	}

	[[nodiscard]] HRESULT RenderTo(ISubPic* const pSubPic, const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop, const double fps, const BOOL bIsAnimated);

public:
	CSubPicQueueImpl(ISubPicAllocator* const pAllocator, HRESULT* const phr);
	virtual ~CSubPicQueueImpl();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// ISubPicQueue

	[[nodiscard]] STDMETHODIMP SetSubPicProvider(ISubPicProvider* const pSubPicProvider);
	[[nodiscard]] STDMETHODIMP GetSubPicProvider(ISubPicProvider** const pSubPicProvider);

	[[nodiscard]] STDMETHODIMP SetFPS(const double fps);
	[[nodiscard]] STDMETHODIMP SetTime(const REFERENCE_TIME rtNow);

	/*
	STDMETHODIMP Invalidate(REFERENCE_TIME rtInvalidate = -1) PURE;
	STDMETHODIMP_(bool) LookupSubPic(REFERENCE_TIME rtNow, ISubPic** ppSubPic) PURE;
	STDMETHODIMP_(bool) LookupSubPic(REFERENCE_TIME rtNow, bool bAdviseBlocking, CComPtr<ISubPic>& pSubPic);

	STDMETHODIMP GetStats(int& nSubPics, REFERENCE_TIME& rtNow, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop) PURE;
	STDMETHODIMP GetStats(int nSubPics, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop) PURE;
	*/
};

class CSubPicQueue : public CSubPicQueueImpl, protected CAMThread
{
protected:
	int  m_nMaxSubPic;
	bool m_bDisableAnim;
	bool m_bAllowDropSubPic;

	bool m_bExitThread{ false };

	CComPtr<ISubPic> m_pSubPic;
	std::deque<CComQIPtr<ISubPic>> m_queue;

	std::mutex m_mutexSubpic; // to protect m_pSubPic
	std::mutex m_mutexQueue; // to protect m_queue
	std::condition_variable m_condQueueFull;
	std::condition_variable m_condQueueReady;

	CAMEvent m_runQueueEvent;

	REFERENCE_TIME m_rtNowLast{ LONGLONG_ERROR };

	bool m_bInvalidate{ false };
	REFERENCE_TIME m_rtInvalidate{ 0 };

	bool EnqueueSubPic(CComPtr<ISubPic>& pSubPic, const bool bBlocking);
	[[nodiscard]] REFERENCE_TIME GetCurrentRenderingTime();

	// CAMThread
	[[nodiscard]] virtual DWORD ThreadProc();

public:
	CSubPicQueue(const int nMaxSubPic, const bool bDisableAnim, const bool bAllowDropSubPic, ISubPicAllocator* const pAllocator, HRESULT* const phr);
	virtual ~CSubPicQueue();

	// ISubPicQueue

	[[nodiscard]] STDMETHODIMP SetFPS(const double fps);
	[[nodiscard]] STDMETHODIMP SetTime(const REFERENCE_TIME rtNow);

	[[nodiscard]] STDMETHODIMP Invalidate(const REFERENCE_TIME rtInvalidate = -1);
	STDMETHODIMP_(bool) LookupSubPic(const REFERENCE_TIME rtNow, CComPtr<ISubPic> &pSubPic);
	STDMETHODIMP_(bool) LookupSubPic(const REFERENCE_TIME rtNow, const bool bAdviseBlocking, CComPtr<ISubPic>& pSubPic);

	[[nodiscard]] STDMETHODIMP GetStats(int& nSubPics, REFERENCE_TIME& rtNow, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop);
	[[nodiscard]] STDMETHODIMP GetStats(const int nSubPic, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop);
};

class CSubPicQueueNoThread : public CSubPicQueueImpl
{
protected:
	bool m_bDisableAnim;

	CCritSec m_csLock;
	CComPtr<ISubPic> m_pSubPic;

public:
	CSubPicQueueNoThread(const bool bDisableAnim, ISubPicAllocator* const pAllocator, HRESULT* const phr);
	virtual ~CSubPicQueueNoThread();

	// ISubPicQueue

	[[nodiscard]] STDMETHODIMP Invalidate(const REFERENCE_TIME rtInvalidate = -1);
	STDMETHODIMP_(bool) LookupSubPic(const REFERENCE_TIME rtNow, CComPtr<ISubPic> &pSubPic);
	STDMETHODIMP_(bool) LookupSubPic(const REFERENCE_TIME rtNow, const bool bAdviseBlocking, CComPtr<ISubPic>& pSubPic);

	[[nodiscard]] STDMETHODIMP GetStats(int& nSubPics, REFERENCE_TIME& rtNow, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop);
	[[nodiscard]] STDMETHODIMP GetStats(const int nSubPic, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop);
};
