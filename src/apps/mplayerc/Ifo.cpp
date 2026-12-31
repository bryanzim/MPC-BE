/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2021 see Authors.txt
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
#include <cstdint>

#include "Ifo.h"

#ifdef _MSC_VER
[[nodiscard]] inline std::uint16_t bswap_16(const std::uint16_t value) { return static_cast<std::uint16_t>(_byteswap_ushort(static_cast<unsigned short>(value))); }
[[nodiscard]] inline std::uint32_t bswap_32(const std::uint32_t value) { return static_cast<std::uint32_t>(_byteswap_ulong(static_cast<unsigned long>(value))); }
[[nodiscard]] inline std::uint64_t bswap_64(const std::uint64_t value) { return static_cast<std::uint64_t>(_byteswap_uint64(static_cast<unsigned __int64>(value))); }
#else
[[nodiscard]] constexpr std::uint16_t bswap_16(const std::uint16_t value) {
	return (value >> 8) + (value << 8);
}

[[nodiscard]] constexpr std::uint32_t bswap_32(const std::uint32_t value) {
	return (value >> 24) + (value << 24) + ((value & 0xff00) << 8) + ((value & 0xff0000) >> 8);
}

[[nodiscard]] constexpr std::uint64_t bswap_64(const std::uint64_t value) {
	return	((value & 0xFF00000000000000) >> 56) +
			((value & 0x00FF000000000000) >> 40) +
			((value & 0x0000FF0000000000) >> 24) +
			((value & 0x000000FF00000000) >>  8) +
			((value & 0x00000000FF000000) <<  8) +
			((value & 0x0000000000FF0000) << 24) +
			((value & 0x000000000000FF00) << 40) +
			((value & 0x00000000000000FF) << 56);
}
#endif

#define DVD_VIDEO_LB_LEN 2048
#define IFO_HDR_LEN         8
#define LU_SUB_LEN          8

extern HANDLE (__stdcall * Real_CreateFileW)(LPCWSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode, LPSECURITY_ATTRIBUTES lpSecurityAttributes, DWORD dwCreationDisposition, DWORD dwFlagsAndAttributes, HANDLE hTemplateFile);

[[nodiscard]] std::uint32_t get4bytes(const BYTE* const buf){
	return bswap_32(*reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(buf))));
}

// VMG files
#define OFF_VMGM_PGCI_UT(buf) get4bytes (buf + 200)

// VTS files
#define OFF_VTSM_PGCI_UT(buf) get4bytes (buf + 208)
#define OFF_VTS_PGCIT(buf)    get4bytes (buf + 204)

CIfo::CIfo()
{
	m_pBuffer = nullptr;
	m_pPGCI   = nullptr;
	m_pPGCIT  = nullptr;
	m_dwSize  = 0;
}

[[nodiscard]] int CIfo::GetMiscPGCI(CIfo::ifo_hdr_t* const hdr, const int title, std::uint8_t** const ptr) const {
	pgci_sub_t *pgci_sub;

	*ptr  = reinterpret_cast<std::uint8_t *>(const_cast<void*>(static_cast<const void*>(hdr)));
	*ptr += IFO_HDR_LEN;
	pgci_sub = reinterpret_cast<pgci_sub_t*>(const_cast<void*>(static_cast<const void*>(*ptr))) + title;

	*ptr = reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(hdr))) + bswap_32(pgci_sub->start);

	return 0;
}

void CIfo::RemovePgciUOPs(std::uint8_t* const ptr){
	ifo_hdr_t* const hdr{ reinterpret_cast<ifo_hdr_t *>(const_cast<void*>(static_cast<const void*>(ptr))) };

	std::uint8_t* p{ ptr + IFO_HDR_LEN };
	const int num{ static_cast<int>(bswap_16(hdr->num)) };

	for (int i{ 1 }; i <= num; ++i) {
		[[maybe_unused]] lu_sub_t* const lu_sub{ reinterpret_cast<lu_sub_t*>(const_cast<void*>(static_cast<const void*>(p))) };
		p += LU_SUB_LEN;
	}

	for (int i{ 0 }; i < num; ++i) {
		std::uint8_t *ptr;
		if (GetMiscPGCI(hdr, i, &ptr) >= 0) {
			pgc_t* const pgc{ reinterpret_cast<pgc_t*>(const_cast<void*>(static_cast<const void*>(ptr))) };
			pgc->prohibited_ops = 0;
		}
	}
}

[[nodiscard]] CIfo::pgc_t* CIfo::GetFirstPGC() const {
	if (m_pBuffer) {
		return reinterpret_cast<pgc_t*>(const_cast<void*>(static_cast<const void*>((m_pBuffer + 0x0400))));
	} else {
		return nullptr;
	}
}

[[nodiscard]] CIfo::pgc_t* CIfo::GetPGCI(const int title, const ifo_hdr_t* const hdr) const {
	CIfo::pgci_sub_t *pgci_sub;
	std::uint8_t *ptr;

	ptr = reinterpret_cast<std::uint8_t *>(const_cast<void*>(static_cast<const void*>(hdr)));
	ptr += IFO_HDR_LEN;

	pgci_sub = reinterpret_cast<pgci_sub_t *>(const_cast<void*>(static_cast<const void*>(ptr))) + title;

	ptr = reinterpret_cast<std::uint8_t *>(const_cast<void*>(static_cast<const void*>(hdr))) + bswap_32(pgci_sub->start);

	/* jdw */
	if ( ptr >= ( reinterpret_cast<std::uint8_t *>(const_cast<void*>(static_cast<const void*>(hdr))) + bswap_32( hdr->len ))) {
		return nullptr ;
	}
	/* /jdw */

	return reinterpret_cast<pgc_t *>(const_cast<void*>(static_cast<const void*>(ptr)));
}

[[nodiscard]] bool CIfo::IsVTS() const {
	if ((m_dwSize<12) || (std::strncmp(reinterpret_cast<char*>(const_cast<void*>(static_cast<const void*>(m_pBuffer))), "DVDVIDEO-VTS", 12)!=0)) {
		return false;
	}

	return true;
}

[[nodiscard]] bool CIfo::IsVMG() const {
	if ((m_dwSize<12) || (std::strncmp(reinterpret_cast<char*>(const_cast<void*>(static_cast<const void*>(m_pBuffer))), "DVDVIDEO-VMG", 12)!=0)) {
		return false;
	}

	return true;
}

[[nodiscard]] bool CIfo::OpenFile(const LPCWSTR strFile) {
	bool bRet{ false };
	HANDLE hFile;
	LARGE_INTEGER size;

	hFile = Real_CreateFileW(strFile, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	ASSERT (hFile != INVALID_HANDLE_VALUE);

	if ((hFile != INVALID_HANDLE_VALUE) && ::GetFileSizeEx(hFile, &size) &&
			(size.QuadPart <= 0x800000)) { // max size of the ifo file = 8 MB (taken with reserve. need a more correct info)
		m_pBuffer = DNew BYTE [size.QuadPart];
		::ReadFile(hFile, m_pBuffer, size.QuadPart, &m_dwSize, nullptr);
		::CloseHandle (hFile);

		if (IsVTS() && (OFF_VTSM_PGCI_UT(m_pBuffer)!=0)) {
			m_pPGCI  = reinterpret_cast<ifo_hdr_t*>(const_cast<void*>(static_cast<const void*>((m_pBuffer + OFF_VTSM_PGCI_UT(m_pBuffer) * DVD_VIDEO_LB_LEN))));
			m_pPGCIT = reinterpret_cast<ifo_hdr_t*>(const_cast<void*>(static_cast<const void*>((m_pBuffer + OFF_VTS_PGCIT(m_pBuffer)    * DVD_VIDEO_LB_LEN))));
		} else if (IsVMG() && (OFF_VMGM_PGCI_UT(m_pBuffer)!=0)) {
			m_pPGCI = reinterpret_cast<ifo_hdr_t*>(const_cast<void*>(static_cast<const void*>((m_pBuffer + OFF_VMGM_PGCI_UT(m_pBuffer) * DVD_VIDEO_LB_LEN))));
		}

		bRet = (m_pPGCI != nullptr);
	}

	return bRet;
}

[[nodiscard]] bool CIfo::RemoveUOPs() {
	pgc_t* pgc;

	if (m_pPGCI) {
		pgc = GetFirstPGC();
		pgc->prohibited_ops = 0;
		const int num{ static_cast<int>(bswap_16(m_pPGCI->num)) };

		for (int i{ 0 }; i < num; ++i) {
			pgc = GetPGCI(i, m_pPGCI);
			if (pgc) {
				RemovePgciUOPs(reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(pgc))));
			}
		}
	}

	if (m_pPGCIT) {
		const int num{ static_cast<int>(bswap_16(m_pPGCIT->num)) };

		for (int i{ 0 }; i < num; ++i) {
			pgc = GetPGCI(i, m_pPGCIT);
			if (pgc) {
				pgc->prohibited_ops = 0;
			}
		}
	}

	return true;
}

[[nodiscard]] bool CIfo::SaveFile(const LPCWSTR strFile) {
	bool bRet{ false };
	HANDLE hFile;

	if (m_pBuffer) {
		hFile = Real_CreateFileW(strFile, GENERIC_WRITE|GENERIC_READ, FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
									nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		ASSERT(hFile != INVALID_HANDLE_VALUE);

		if (hFile != INVALID_HANDLE_VALUE) {
			DWORD dwSize;
			WriteFile(hFile, m_pBuffer, m_dwSize, &dwSize, nullptr);
			::CloseHandle(hFile);
			bRet = true;
		}
	}

	return bRet;
}

CIfo::~CIfo(void)
{
	delete[] m_pBuffer;
}
