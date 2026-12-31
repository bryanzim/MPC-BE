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

#include "stdafx.h"
#include <cstring>

#include "BaseSplitterFile.h"

//
// CBaseSplitterFile
//

CBaseSplitterFile::CBaseSplitterFile(IAsyncReader* const pAsyncReader, HRESULT& hr, const int fmode)
	: m_pAsyncReader{pAsyncReader}
{
	if (!m_pAsyncReader) {
		hr = E_UNEXPECTED;
		return;
	}

	LONGLONG total{ 0 }, available{ 0 };
	hr = m_pAsyncReader->Length(&total, &available);
	if (FAILED(hr)) {
		return;
	}

	if (!available && (fmode & FM_STREAM)) {
		DLog(L"BaseSplitter : no data available in streaming mode, wait and try again.");
		::Sleep(500);
		hr = m_pAsyncReader->Length(&total, &available);
		if (FAILED(hr)) {
			return;
		}
	}

	if ((total > 0) && (total == available)) {
		m_fmode = FM_FILE;
	}
	else if ((total > 0) && (available < total)) {
		m_fmode = FM_FILE_DL;
	}
	else if ((total == 0) && (available > 0)) {
		m_fmode = FM_STREAM;
	}

	if (!(m_fmode & (fmode^FM_FILE_VAR))) {
		hr = E_FAIL;
		return;
	}

	m_len		= m_fmode == FM_STREAM ? available : total;
	m_available	= available;

	int cachelen{ static_cast<int>(64 * KILOBYTE) }; // TODO: specify when streaming
	if (!SetCacheSize(cachelen)) {
		hr = E_OUTOFMEMORY;
		return;
	}

	if ((m_fmode == FM_FILE_DL)
			|| (m_fmode == FM_STREAM)
			|| ((m_fmode == FM_FILE) && (fmode & FM_FILE_VAR))) {
		m_evStopThreadLength.Reset();
		m_ThreadLength = std::thread([this] { ThreadUpdateLength(); });
		::SetThreadPriority(m_ThreadLength.native_handle(), THREAD_PRIORITY_LOWEST);
	}

	m_pSyncReader = m_pAsyncReader;

	hr = S_OK;
}

CBaseSplitterFile::~CBaseSplitterFile()
{
	if (m_ThreadLength.joinable()) {
		m_evStopThreadLength.Set();
		m_ThreadLength.join();
	}
}

[[nodiscard]] HRESULT CBaseSplitterFile::Refresh() {
	CheckPointer(m_pAsyncReader, E_FAIL);

	LONGLONG total{ 0 }, available{ 0 };
	const HRESULT hr{ static_cast<HRESULT>(m_pAsyncReader->Length(&total, &available)) };
	if (SUCCEEDED(hr)) {
		m_len = total;
		m_available = available;
	}

	return hr;
}

void CBaseSplitterFile::ThreadUpdateLength() {
	int count{ 0 };
	for (;;) {
		const DWORD dwObject{ static_cast<DWORD>(::WaitForSingleObject(m_evStopThreadLength, 1000)) };
		if ((dwObject == WAIT_OBJECT_0)
				|| ((m_fmode == FM_FILE) && (count >= 10))) {
			return;
		} else {
			LONGLONG total, available = 0;
			m_pAsyncReader->Length(&total, &available);
			if (m_fmode & (FM_FILE_VAR | FM_STREAM)) {
				m_len = available;
			} else if (m_fmode == FM_FILE) {
				if (m_available && (m_available < available)) {
					m_fmode = FM_FILE_VAR;
				}
				++count;
			} else {
				m_len = total;
				if (total == available) {
					m_fmode = FM_FILE;
					m_available = available;
					return;
				}
			}

			m_available = available;
		}
	}

	return;
}

[[nodiscard]] bool CBaseSplitterFile::SetCacheSize(const int cachelen) {
	m_cachetotal = 0;
	m_pCache.reset(new(std::nothrow) BYTE[cachelen]);
	if (!m_pCache) {
		return false;
	}
	m_cachetotalPrevious = 0;
	m_pCachePrevious.reset(new(std::nothrow) BYTE[cachelen]);
	if (!m_pCachePrevious) {
		return false;
	}
	m_cachetotal = m_cachetotalPrevious = cachelen;
	m_cachelen = m_cachelenPrevious = 0;
	return true;
}

[[nodiscard]] __int64 CBaseSplitterFile::GetPos() const {
	return m_pos - (m_bitlen >> 3);
}

[[nodiscard]] bool CBaseSplitterFile::WaitData(const __int64 pos) {
	int n{ 0 };
	while (pos > m_available) {
		const __int64 available{ static_cast<__int64>(m_available) };
		::Sleep(1000); // wait for 1 second until the data is loaded (TODO: specify size of the buffer when streaming)

		if (available == m_available) {
			if (++n >= 10) {
				DLog(L"BaseSplitter : no new data more than 10 seconds, most likely loss of connection.");
				m_bConnectionLost = true;
				return false;
			}
		} else {
			n = 0;
		}

		if (m_hBreak && (::WaitForSingleObject(m_hBreak, 0) == WAIT_OBJECT_0)) {
			return false;
		}
	}

	return true;
}

[[nodiscard]] __int64 CBaseSplitterFile::GetAvailable() const {
	return m_available;
}

[[nodiscard]] __int64 CBaseSplitterFile::GetLength() const {
	return m_len;
}

[[nodiscard]] __int64 CBaseSplitterFile::GetRemaining() const {
	return m_bConnectionLost ? 0 : m_len - GetPos();
}

void CBaseSplitterFile::Seek(const __int64 pos) {
	if (m_pos != pos) {
		if (IsStreaming()) {
			m_pos = pos;
		} else {
			m_pos = std::clamp(pos, 0LL, m_len);
		}
	}

	BitFlush();
}

void CBaseSplitterFile::Skip(const __int64 offset) {
	ASSERT(offset >= 0);
	if (offset > 0) {
		Seek(GetPos() + offset);
	}
}

[[nodiscard]] HRESULT CBaseSplitterFile::SyncRead(BYTE* const pData, int& len){
	HRESULT hr{ static_cast<HRESULT>(m_pAsyncReader->SyncRead(m_pos, len, pData)) };
	if (FAILED(hr)) {
		return hr;
	}

	if ((hr == S_FALSE) && IsStreaming()) {
		DLog(L"CBaseSplitterFile::SyncRead() - we reached the end of data (pos: %I64d), but the size of the data changes, trying reading manually", m_pos);

		int read{ 0 };
		__int64 pos{ static_cast<__int64>(m_pos) };
		do {
			hr = m_pAsyncReader->SyncRead(pos++, 1, pData + read);
		} while ((hr == S_OK) && ((++read) < len));
		DLog(L"    -> Read %d bytes", read);

		len = read;
	}

	return hr;
}

#define Exit(hr) { m_hrLastReadError = hr; return hr; }
[[nodiscard]] HRESULT CBaseSplitterFile::Read(BYTE* const pData, const int len){
	int remaining{ len };
	BYTE* pDataPtr{ pData };
	CheckPointer(m_pAsyncReader, E_NOINTERFACE);

	const __int64 new_pos{ static_cast<__int64>(m_pos + remaining) };
	if (!IsStreaming() && ((new_pos > m_len) || m_bConnectionLost)) {
		Exit(E_FAIL);
	}
	if ((m_fmode == FM_FILE_DL) && (new_pos > m_available) && !WaitData(new_pos)) {
		Exit(E_FAIL);
	}

	HRESULT hr{ static_cast<HRESULT>(S_OK) };
	if ((m_cachetotal == 0) || !m_pCache) {
		hr = SyncRead(pDataPtr, remaining);
		m_pos += remaining;
		Exit(hr);
	}

	if ((m_cacheposPrevious <= m_pos) && (m_pos < m_cacheposPrevious + m_cachelenPrevious)) {
		const int minlen{ static_cast<int>(std::min<int>(remaining, m_cachelenPrevious - (m_pos - m_cacheposPrevious))) };

		std::memcpy(pDataPtr, &m_pCachePrevious.get()[m_pos - m_cacheposPrevious], minlen);

		remaining -= minlen;
		m_pos += minlen;
		pDataPtr += minlen;
	}

	BYTE* pCache{ m_pCache.get() };
	if ((m_cachepos <= m_pos) && (m_pos < m_cachepos + m_cachelen)) {
		const int minlen{ static_cast<int>(std::min<int>(remaining, m_cachelen - (m_pos - m_cachepos))) };

		std::memcpy(pDataPtr, &pCache[m_pos - m_cachepos], minlen);

		remaining -= minlen;
		m_pos += minlen;
		pDataPtr += minlen;
	}

	while (remaining > m_cachetotal) {
		hr = SyncRead(pDataPtr, m_cachetotal);
		if (S_OK != hr) {
			Exit(hr);
		}

		remaining -= m_cachetotal;
		m_pos += m_cachetotal;
		pDataPtr += m_cachetotal;
	}

	if (remaining) {
		m_cacheposPrevious = m_cachelenPrevious = 0;
	}

	while (remaining > 0) {
		const __int64 tmplen{ static_cast<__int64>(IsStreaming() ? m_cachetotal: m_available - m_pos) };
		int maxlen{ static_cast<int>(std::min<__int64>(tmplen, m_cachetotal)) };
		const int minlen{ static_cast<int>(std::min(remaining, maxlen)) };
		if (minlen <= 0) {
			Exit(S_FALSE);
		}

		if ((remaining == minlen) && (m_pos > m_cachepos)) {
			std::memcpy(m_pCachePrevious.get(), pCache, m_cachelen);
			m_cacheposPrevious = m_cachepos;
			m_cachelenPrevious = m_cachelen;
		}

		hr = SyncRead(pCache, maxlen);
		if (S_OK != hr) {
			Exit(hr);
		}

		m_cachepos = m_pos;
		m_cachelen = maxlen;

		std::memcpy(pDataPtr, pCache, minlen);

		remaining -= minlen;
		m_pos += minlen;
		pDataPtr += minlen;
	}

	Exit(hr);
}

[[nodiscard]] UINT64 CBaseSplitterFile::BitRead(const int nBits, const bool fPeek) {
	ASSERT((nBits >= 0) && (nBits <= 64));

	while (m_bitlen < nBits) {
		m_bitbuff <<= 8;
		if (S_OK != Read(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&m_bitbuff))), 1)) {
			return 0;   // EOF? // ASSERT(0);
		}
		m_bitlen += 8;
	}

	const int bitlen{ static_cast<int>(m_bitlen - nBits) };

	UINT64 ret;
	// The shift to 64 bits can give incorrect results.
	// "The behavior is undefined if the right operand is negative, or greater than or equal to the length in bits of the promoted left operand."
	if (nBits == 64) {
		ret = m_bitbuff;
	} else {
		ret = (m_bitbuff >> bitlen) & ((1ui64 << nBits) - 1);
	}

	if (!fPeek) {
		m_bitbuff &= ((1ui64 << bitlen) - 1);
		m_bitlen = bitlen;
	}

	return ret;
}

void CBaseSplitterFile::BitByteAlign() {
	m_bitlen &= ~7;
}

void CBaseSplitterFile::BitFlush() {
	m_bitlen = 0;
}

[[nodiscard]] HRESULT CBaseSplitterFile::ByteRead(void* const pData, const __int64 len){
	Seek(GetPos());
	return Read(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(pData))), static_cast<int>(len));
}

[[nodiscard]] UINT64 CBaseSplitterFile::UExpGolombRead() {
	int n{ -1 };
	for (BYTE b{ 0U }; !b; ++n) {
		b = static_cast<BYTE>(BitRead(1));
	}
	return (1ui64 << n) - 1 + BitRead(n);
}

[[nodiscard]] INT64 CBaseSplitterFile::SExpGolombRead() {
	const UINT64 k{ static_cast<UINT64>(UExpGolombRead()) };
	return ((k & 1) ? 1 : -1) * ((k + 1) >> 1);
}
