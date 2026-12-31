/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2018 see Authors.txt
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
#include "BitStream.h"

//
// CBitStream
//

CBitStream::CBitStream(IStream* const pStream, const bool fThrowError)
	: CUnknown{L"CBitStream", nullptr}
	, m_pStream{pStream}
	, m_fThrowError{fThrowError}
	, m_bitlen{0}
	, m_bitbuff{0}
{
	ASSERT(m_pStream);

	LARGE_INTEGER li {0};
	m_pStream->Seek(li, STREAM_SEEK_SET, nullptr);

	ULARGE_INTEGER uli {0};
	m_pStream->SetSize(uli); // not that it worked...

	m_pStream->Commit(S_OK); // also seems to have no effect, but maybe in the future...
}

CBitStream::~CBitStream()
{
	BitFlush();
}

[[nodiscard]] STDMETHODIMP CBitStream::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	CheckPointer(ppv, E_POINTER);

	*ppv = nullptr;

	return
		QI(IBitStream)
		__super::NonDelegatingQueryInterface(riid, ppv);
}

// IBitStream

STDMETHODIMP_(UINT64) CBitStream::GetPos()
{
	ULARGE_INTEGER pos {0, 0};
	m_pStream->Seek(*reinterpret_cast<LARGE_INTEGER*>(const_cast<void*>(static_cast<const void*>(&pos))), STREAM_SEEK_CUR, &pos);
	return pos.QuadPart;
}

STDMETHODIMP_(UINT64) CBitStream::Seek(const UINT64 pos)
{
	BitFlush();

	LARGE_INTEGER li;
	li.QuadPart = pos;
	ULARGE_INTEGER linew;
	linew.QuadPart = static_cast<ULONGLONG>(- 1);
	m_pStream->Seek(li, STREAM_SEEK_SET, &linew);
	ASSERT(li.QuadPart == static_cast<LONGLONG>(linew.QuadPart));
	return linew.QuadPart;
}

[[nodiscard]] STDMETHODIMP CBitStream::ByteWrite(const void* const pData, const int len){
	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	BitFlush();

	if (len > 0) {
		ULONG cbWritten{ 0U };
		hr = m_pStream->Write(pData, len, &cbWritten);

		ASSERT(SUCCEEDED(hr));
		if (m_fThrowError && FAILED(hr)) {
			throw hr;
		}
	}

	return hr;
}

[[nodiscard]] STDMETHODIMP CBitStream::BitWrite(const UINT64 data, const int len) {
	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	ASSERT((len >= 0) && (len <= 64));

	int remaining{ len };
	if (remaining > 56) {
		BitWrite(data >> 56, remaining - 56);
		remaining = 56;
	}

	m_bitbuff <<= remaining;
	m_bitbuff |= data & ((1ui64 << remaining) - 1);
	m_bitlen += remaining;

	while (m_bitlen >= 8) {
		BYTE b{ static_cast<BYTE>((m_bitbuff >> (m_bitlen - 8))) };
		hr = m_pStream->Write(&b, 1, nullptr);
		m_bitlen -= 8;

		ASSERT(SUCCEEDED(hr));
		if (m_fThrowError && FAILED(hr)) {
			throw E_FAIL;
		}
	}

	return hr;
}

[[nodiscard]] STDMETHODIMP CBitStream::BitFlush() {
	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	if (m_bitlen > 0) {
		ASSERT(m_bitlen < 8);
		BYTE b{ static_cast<BYTE>((m_bitbuff << (8 - m_bitlen))) };
		hr = m_pStream->Write(&b, 1, nullptr);
		m_bitlen = 0;

		ASSERT(SUCCEEDED(hr));
		if (m_fThrowError && FAILED(hr)) {
			throw E_FAIL;
		}
	}

	return hr;
}

[[nodiscard]] STDMETHODIMP CBitStream::StrWrite(const LPCSTR pData, const BOOL bFixNewLine) {
	CStringA str{ pData };

	if (bFixNewLine) {
		str.Replace("\r", "");
		str.Replace("\n", "\r\n");
	}

	return ByteWrite(static_cast<LPCSTR>(str), str.GetLength());
}
