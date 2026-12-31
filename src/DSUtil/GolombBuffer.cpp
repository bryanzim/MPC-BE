/*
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

#include "GolombBuffer.h"
#include <mpc_defines.h>

static void RemoveMpegEscapeCode(BYTE* const dst, const BYTE* const src, int& length){
	std::memset(dst, 0, length);
	int si{ 0 };
	int di{ 0 };
	while (si + 2 < length) {
		if (src[si + 2] > 3) {
			dst[di++] = src[si++];
			dst[di++] = src[si++];
		} else if ((src[si] == 0) && (src[si + 1] == 0)) {
			dst[di++] = 0;
			dst[di++] = 0;
			if (src[si + 2] == 3) { // escape
				si += 3;
			} else {
				si += 2;
			}
			continue;
		}

		dst[di++] = src[si++];
	}
	while (si < length) {
		dst[di++] = src[si++];
	}

	length = di;
}

CGolombBuffer::CGolombBuffer(const BYTE* const pBuffer, const int nSize, const bool bRemoveMpegEscapes/* = false*/)
	: m_bRemoveMpegEscapes{bRemoveMpegEscapes}
{
	Reset(pBuffer, nSize);
}

[[nodiscard]] UINT64 CGolombBuffer::BitRead(const int nBits) {
	//ASSERT(nBits >= 0 && nBits <= 64);

	while (m_bitlen < nBits) {
		m_bitbuff <<= 8;

		if (m_nPos >= m_nSize) {
			return 0;
		}

		*reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&m_bitbuff))) = m_pBuffer[m_nPos++];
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

	m_bitbuff &= ((1ui64 << bitlen) - 1);
	m_bitlen  = bitlen;

	return ret;
}

[[nodiscard]] UINT64 CGolombBuffer::BitPeak(const int nBits) {
	const INT64 tmp_bitbuff{ static_cast<INT64>(m_bitbuff) };
	const int tmp_nPos{ static_cast<int>(m_nPos) };
	const int tmp_bitlen{ static_cast<int>(m_bitlen) };

	const UINT64 ret{ static_cast<UINT64>(BitRead(nBits)) };

	m_bitbuff = tmp_bitbuff;
	m_nPos    = tmp_nPos;
	m_bitlen  = tmp_bitlen;

	return ret;
}

[[nodiscard]] UINT64 CGolombBuffer::UExpGolombRead() {
	int n{ -1 };
	for (BYTE b{ 0U }; !b && !IsEOF(); ++n) {
		b = static_cast<BYTE>(BitRead(1));
	}
	return (1ui64 << n) - 1 + BitRead(n);
}

unsigned int CGolombBuffer::UintGolombRead()
{
	unsigned int value{ 0U }, count{ 0 };
	while (!BitRead(1) && !IsEOF()) {
		++count;
		value <<= 1;
		value |= BitRead(1);
	}

	return (1 << count) - 1 + value;
}

[[nodiscard]] INT64 CGolombBuffer::SExpGolombRead() {
	const UINT64 k{ static_cast<UINT64>(UExpGolombRead()) };
	return ((k&1) ? 1 : -1) * ((k + 1) >> 1);
}

void CGolombBuffer::BitByteAlign() {
	m_bitlen &= ~7;
}

void CGolombBuffer::ReadBuffer(BYTE* const pDest, const int nSize){
	int remaining{ nSize };
	ASSERT(m_nPos + remaining <= m_nSize);
	ASSERT(m_bitlen == 0);
	remaining = std::min(remaining, m_nSize - m_nPos);

	std::memcpy(pDest, m_pBuffer + m_nPos, remaining);
	m_nPos += remaining;
}

void CGolombBuffer::Reset() {
	m_nPos    = 0;
	m_bitlen  = 0;
	m_bitbuff = 0;
}

void CGolombBuffer::Reset(const BYTE* const pNewBuffer, const int nNewSize){
	if (m_bRemoveMpegEscapes) {
		m_pTmpBuffer.reset(new BYTE[nNewSize]);

		int length{ nNewSize };
		RemoveMpegEscapeCode(m_pTmpBuffer.get(), pNewBuffer, length);
		m_pBuffer = m_pTmpBuffer.get();
		m_nSize   = length;
	} else {
		m_pBuffer = pNewBuffer;
		m_nSize   = nNewSize;
	}

	Reset();
}

void CGolombBuffer::SkipBytes(const int nCount) {
	m_nPos   += nCount;
	m_bitlen  = 0;
	m_bitbuff = 0;
}

void CGolombBuffer::Seek(const int nPos) {
	m_nPos    = nPos;
	m_bitlen  = 0;
	m_bitbuff = 0;
}

[[nodiscard]] bool CGolombBuffer::NextMpegStartCode(BYTE& code) {
	BitByteAlign();
	DWORD dw{ static_cast<DWORD>(DWORD_MAX) };
	do {
		if (IsEOF()) {
			return false;
		}
		dw = (dw << 8) | static_cast<BYTE>(BitRead(8));
	} while ((dw & 0xffffff00) != 0x00000100);
	code = static_cast<BYTE>((dw & 0xff));

	return true;
}
