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

#pragma once

#include <memory>

class CGolombBuffer
{
public:
	CGolombBuffer(const BYTE* const pBuffer, const int nSize, const bool bRemoveMpegEscapes = false);
	~CGolombBuffer() = default;

	[[nodiscard]] UINT64 BitRead(const int nBits);
	[[nodiscard]] UINT64 BitPeak(const int nBits); // the data will be returned, and the buffer not advanced
	[[nodiscard]] UINT64 UExpGolombRead();
	unsigned int UintGolombRead();
	[[nodiscard]] INT64 SExpGolombRead();
	void BitByteAlign();

	[[nodiscard]] inline BYTE ReadByte() { return static_cast<BYTE>(BitRead(8)); }
	[[nodiscard]] inline SHORT ReadShort() { return static_cast<SHORT>(BitRead(16)); }
	[[nodiscard]] inline DWORD ReadDword() { return static_cast<DWORD>(BitRead(32)); }
	[[nodiscard]] inline SHORT ReadShortLE() { return _byteswap_ushort(static_cast<SHORT>(BitRead(16))); }
	[[nodiscard]] inline DWORD ReadDwordLE() { return _byteswap_ulong(static_cast<DWORD>(BitRead(32))); }

	void ReadBuffer(BYTE* const pDest, const int nSize);

	void Reset();
	void Reset(const BYTE* const pNewBuffer, const int nNewSize);

	void SetSize(const int nValue) noexcept { m_nSize = nValue; }
	[[nodiscard]] constexpr int GetSize() const noexcept { return m_nSize; }
	[[nodiscard]] constexpr int RemainingSize() const noexcept { return m_nSize - m_nPos; }
	[[nodiscard]] constexpr int BitsLeft() const noexcept { return 8 * RemainingSize() + m_bitlen; }
	[[nodiscard]] constexpr bool IsEOF() const noexcept { return !m_bitlen && (m_nPos >= m_nSize); }
	[[nodiscard]] constexpr int GetPos() const noexcept { return m_nPos - (m_bitlen >> 3); }
	[[nodiscard]] constexpr int GetBitsPos() const noexcept { return m_nPos * 8 - m_bitlen; }
	[[nodiscard]] const constexpr BYTE* GetBufferPos() const   noexcept { return m_pBuffer + m_nPos; }

	void SkipBytes(const int nCount);
	void Seek(const int nPos);

	[[nodiscard]] bool NextMpegStartCode(BYTE& code);

private :
	const BYTE*  m_pBuffer;
	int          m_nSize;
	int          m_nPos;

	INT64        m_bitbuff;
	int          m_bitlen;

	std::unique_ptr<BYTE[]> m_pTmpBuffer;
	bool         m_bRemoveMpegEscapes;
};
