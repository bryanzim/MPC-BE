/*
 * (C) 2009-2018 see Authors.txt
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

#include "stdafx.h"
#include "SyncClock.h"


CSyncClockFilter::CSyncClockFilter([[maybe_unused]] const LPUNKNOWN pUnk, HRESULT * const phr)
	: CBaseFilter{L"SyncClock", nullptr, &m_Lock, CLSID_NULL}
	, m_Clock{static_cast<IBaseFilter*>(this), phr}
{
}

CSyncClockFilter::~CSyncClockFilter()
{
}

[[nodiscard]] STDMETHODIMP CSyncClockFilter::AdjustClock(const DOUBLE adjustment) {
	m_Clock.adjustment = adjustment;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncClockFilter::SetBias(const DOUBLE bias) {
	m_Clock.bias = bias;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncClockFilter::GetBias(DOUBLE * const bias) {
	*bias = m_Clock.bias;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncClockFilter::GetStartTime(REFERENCE_TIME * const startTime) {
	*startTime = m_tStart;
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CSyncClockFilter::NonDelegatingQueryInterface( REFIID riid, void ** const ppv ){
	CheckPointer(ppv, E_POINTER);

	if (riid == IID_IReferenceClock) {
		return GetInterface(static_cast<IReferenceClock*>(&m_Clock), ppv);
	} else if (riid == IID_ISyncClock) {
		return GetInterface(static_cast<ISyncClock*>(this), ppv);
	} else {
		return CBaseFilter::NonDelegatingQueryInterface(riid, ppv);
	}
}

[[nodiscard]] int CSyncClockFilter::GetPinCount() {
	return 0;
}

CBasePin *CSyncClockFilter::GetPin([[maybe_unused]] const int i)
{
	return nullptr;
}

// CSyncClock methods
CSyncClock::CSyncClock(const LPUNKNOWN pUnk, HRESULT * const phr)
	: CBaseReferenceClock{L"SyncClock", pUnk, phr}
	, m_pCurrentRefClock{0}, m_pPrevRefClock{0}
{
	::QueryPerformanceFrequency(reinterpret_cast<LARGE_INTEGER*>(const_cast<void*>(static_cast<const void*>(&m_llPerfFrequency))));
	m_rtPrivateTime = GetTicks100ns();
	m_rtPrevTime = m_rtPrivateTime;
	adjustment = 1.0;
	bias = 1.0;
}

[[nodiscard]] REFERENCE_TIME CSyncClock::GetPrivateTime() {
	CAutoLock cObjectLock(this);

	const REFERENCE_TIME rtTime{ GetTicks100ns() };

	REFERENCE_TIME delta{ rtTime - m_rtPrevTime };
	// We ignore that rtTime may wrap around. Not gonna happen too often
	m_rtPrevTime = rtTime;

	delta = static_cast<REFERENCE_TIME>((static_cast<DOUBLE>(delta) * adjustment * bias));
	m_rtPrivateTime = m_rtPrivateTime + delta;
	return m_rtPrivateTime;
}

[[nodiscard]] REFERENCE_TIME CSyncClock::GetTicks100ns() const {
	LONGLONG i64Ticks100ns;
	if (m_llPerfFrequency != 0) {
		::QueryPerformanceCounter(reinterpret_cast<LARGE_INTEGER*>(const_cast<void*>(static_cast<const void*>(&i64Ticks100ns))));
		i64Ticks100ns = static_cast<LONGLONG>((static_cast<double>(i64Ticks100ns) * 10000000) / static_cast<double>(m_llPerfFrequency) + 0.5);
		return static_cast<REFERENCE_TIME>(i64Ticks100ns);
	}
	return 0;
}
