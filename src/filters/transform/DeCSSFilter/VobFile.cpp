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
#include <array>

#include <cstring>
#include <cstddef>

#include "CSSauth.h"
#include "CSSscramble.h"
#include "udf.h"

#include "VobFile.h"

//
// CDVDSession
//

CDVDSession::CDVDSession()
	: m_session{DVD_END_ALL_SESSIONS}
	, m_hDrive{INVALID_HANDLE_VALUE}
{
	std::memset(m_SessionKey.data(), 0, sizeof(m_SessionKey));
	std::memset(m_DiscKey.data(), 0, sizeof(m_DiscKey));
	std::memset(m_TitleKey.data(), 0, sizeof(m_TitleKey));
}

CDVDSession::~CDVDSession()
{
	EndSession();
}

[[nodiscard]] bool CDVDSession::Open(const LPCWSTR path) {
	Close();

	const CStringW fn{ path };
	const CStringW drive{ L"\\\\.\\" + fn.Left(fn.Find(':')+1) };

	m_hDrive = ::CreateFileW(drive, GENERIC_READ, FILE_SHARE_READ, nullptr,
						  OPEN_EXISTING, FILE_ATTRIBUTE_READONLY | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
	if (m_hDrive == INVALID_HANDLE_VALUE) {
		return false;
	}

	return true;
}

void CDVDSession::Close() {
	if (m_hDrive != INVALID_HANDLE_VALUE) {
		::CloseHandle(m_hDrive);
		m_hDrive = INVALID_HANDLE_VALUE;
	}
}

[[nodiscard]] bool CDVDSession::BeginSession() {
	EndSession();

	if (m_hDrive == INVALID_HANDLE_VALUE) {
		return false;
	}

	DWORD BytesReturned;
	if (!::DeviceIoControl(m_hDrive, IOCTL_DVD_START_SESSION, nullptr, 0, &m_session, sizeof(m_session), &BytesReturned, nullptr)) {
		m_session = DVD_END_ALL_SESSIONS;
		if (!::DeviceIoControl(m_hDrive, IOCTL_DVD_END_SESSION, &m_session, sizeof(m_session), nullptr, 0, &BytesReturned, nullptr)
				|| !::DeviceIoControl(m_hDrive, IOCTL_DVD_START_SESSION, nullptr, 0, &m_session, sizeof(m_session), &BytesReturned, nullptr)) {
			Close();
			[[maybe_unused]] const DWORD err{ static_cast<DWORD>(::GetLastError()) };
			return false;
		}
	}

	return true;
}

void CDVDSession::EndSession() {
	if (m_session != DVD_END_ALL_SESSIONS) {
		DWORD BytesReturned;
		::DeviceIoControl(m_hDrive, IOCTL_DVD_END_SESSION, &m_session, sizeof(m_session), nullptr, 0, &BytesReturned, nullptr);
		m_session = DVD_END_ALL_SESSIONS;
	}
}

[[nodiscard]] bool CDVDSession::Authenticate() {
	if (m_session == DVD_END_ALL_SESSIONS) {
		return false;
	}

	std::array<BYTE, 10U> Challenge{};
	std::array<BYTE, 10U> Key{};

	for (int i{ 0 }; i < 10; ++i) {
		Challenge[i] = i;
	}

	if (!SendKey(DvdChallengeKey, Challenge.data())) {
		return false;
	}

	if (!ReadKey(DvdBusKey1, Key.data())) {
		return false;
	}

	int varient{ -1 };

	for (int i{ 31 }; i >= 0; --i) {
		std::array<BYTE, 5U> KeyCheck{};
		CSSkey1(i, Challenge.data(), KeyCheck.data());
		if (!std::memcmp(KeyCheck.data(), Key.data(), 5)) {
			varient = i;
		}
	}

	if (!ReadKey(DvdChallengeKey, Challenge.data())) {
		return false;
	}

	CSSkey2(varient, Challenge.data(), &Key[5]);

	if (!SendKey(DvdBusKey2, &Key[5])) {
		return false;
	}

	CSSbuskey(varient, Key.data(), m_SessionKey.data());

	return true;
}

[[nodiscard]] bool CDVDSession::GetDiscKey() {
	if (m_session == DVD_END_ALL_SESSIONS) {
		return false;
	}

	std::array<BYTE, 2048U> DiscKeys{};
	if (!ReadKey(DvdDiskKey, DiscKeys.data())) {
		return false;
	}

	for (int i{ 0 }; i < g_nPlayerKeys; ++i) {
		for (int j{ 1 }; j < 409; ++j) {
			std::array<BYTE, 6U> DiscKey{};
			std::memcpy(DiscKey.data(), &DiscKeys[j*5], 5);
			DiscKey[5] = 0;

			CSSdisckey(DiscKey.data(), g_PlayerKeys[i].data());

			std::array<BYTE, 6U> Hash{};
			std::memcpy(Hash.data(), &DiscKeys[0], 5);
			Hash[5] = 0;

			CSSdisckey(Hash.data(), DiscKey.data());

			if (!std::memcmp(Hash.data(), DiscKey.data(), 6)) {
				std::memcpy(m_DiscKey.data(), DiscKey.data(), 6);
				return true;
			}
		}
	}

	return false;
}

[[nodiscard]] bool CDVDSession::GetTitleKey(const int lba, BYTE* const pKey) {
	if (m_session == DVD_END_ALL_SESSIONS) {
		return false;
	}

	if (!ReadKey(DvdTitleKey, pKey, lba)) {
		return false;
	}

	if (!(pKey[0]|pKey[1]|pKey[2]|pKey[3]|pKey[4])) {
		return false;
	}

	pKey[5] = 0;

	CSStitlekey(pKey, m_DiscKey.data());

	return true;
}

static void Reverse(BYTE* const d, BYTE* const s, const int len){
	BYTE* dPtr{ d };
	BYTE* sPtr{ s };
	if (dPtr == sPtr) {
		for(sPtr += len-1; dPtr < sPtr; ++dPtr, --sPtr) {
			*dPtr ^= *sPtr, *sPtr ^= *dPtr, *dPtr ^= *sPtr;
		}
	} else {
		for (int i{ 0 }; i < len; ++i) {
			dPtr[i] = sPtr[len-1 - i];
		}
	}
}

[[nodiscard]] bool CDVDSession::SendKey(const DVD_KEY_TYPE KeyType, BYTE* const pKeyData){
	std::unique_ptr<BYTE[]> buf;
	DVD_COPY_PROTECT_KEY* key{ nullptr };

	switch(KeyType) {
		case DvdChallengeKey:
			buf.reset(DNew BYTE[DVD_CHALLENGE_KEY_LENGTH]);
			key = reinterpret_cast<DVD_COPY_PROTECT_KEY*>(const_cast<void*>(static_cast<const void*>(buf.get())));
			key->KeyLength = DVD_CHALLENGE_KEY_LENGTH;
			Reverse(key->KeyData, pKeyData, 10);
			break;
		case DvdBusKey2:
			buf.reset(DNew BYTE[DVD_BUS_KEY_LENGTH]);
			key = reinterpret_cast<DVD_COPY_PROTECT_KEY*>(const_cast<void*>(static_cast<const void*>(buf.get())));
			key->KeyLength = DVD_BUS_KEY_LENGTH;
			Reverse(key->KeyData, pKeyData, 5);
			break;
		default:
			return false;
	}

	key->SessionId = m_session;
	key->KeyType = KeyType;
	key->KeyFlags = 0;

	DWORD BytesReturned;
	return(!!::DeviceIoControl(m_hDrive, IOCTL_DVD_SEND_KEY, key, key->KeyLength, nullptr, 0, &BytesReturned, nullptr));
}

[[nodiscard]] bool CDVDSession::ReadKey(const DVD_KEY_TYPE KeyType, BYTE* const pKeyData, const int lba) const {
	ULONG keyLength;

	switch (KeyType) {
	case DvdChallengeKey:
		keyLength = DVD_CHALLENGE_KEY_LENGTH;
		break;
	case DvdBusKey1:
		keyLength = DVD_BUS_KEY_LENGTH;
		break;
	case DvdDiskKey:
		keyLength = DVD_DISK_KEY_LENGTH;
		break;
	case DvdTitleKey:
		keyLength = DVD_TITLE_KEY_LENGTH;
		break;
	default:
		return false;
	}

	const std::unique_ptr<BYTE[]> buf{ std::make_unique<BYTE[]>(keyLength) };

	DVD_COPY_PROTECT_KEY* const key{ reinterpret_cast<DVD_COPY_PROTECT_KEY*>(const_cast<void*>(static_cast<const void*>(buf.get()))) };

	key->KeyLength = keyLength;
	key->SessionId = m_session;
	key->KeyType = KeyType;
	key->KeyFlags = 0;
	if (KeyType == DvdTitleKey) {
		key->Parameters.TitleOffset.QuadPart = 2048i64 * lba;
	} else {
		key->Parameters.TitleOffset.QuadPart = 0;
	}

	DWORD BytesReturned;
	if (!::DeviceIoControl(m_hDrive, IOCTL_DVD_READ_KEY, key, key->KeyLength, key, key->KeyLength, &BytesReturned, nullptr)) {
		[[maybe_unused]] const DWORD err{ static_cast<DWORD>(::GetLastError()) };
		return false;
	}

	switch(KeyType) {
		case DvdChallengeKey:
			Reverse(pKeyData, key->KeyData, 10);
			break;
		case DvdBusKey1:
			Reverse(pKeyData, key->KeyData, 5);
			break;
		case DvdDiskKey:
			std::memcpy(pKeyData, key->KeyData, 2048);
			for (int i{ 0 }; i < 2048/5; ++i) {
				pKeyData[i] ^= m_SessionKey[4-(i%5)];
			}
			break;
		case DvdTitleKey:
			std::memcpy(pKeyData, key->KeyData, 5);
			for (int i{ 0 }; i < 5; ++i) {
				pKeyData[i] ^= m_SessionKey[4-(i%5)];
			}
			break;
	}

	return true;
}

//
// CLBAFile
//

CLBAFile::CLBAFile()
{
}

CLBAFile::~CLBAFile()
{
}

[[nodiscard]] bool CLBAFile::IsOpen() const   {
	return(m_hFile != hFileNull);
}

[[nodiscard]] bool CLBAFile::Open(const LPCWSTR path) {
	Close();

	return !!CFile::Open(path, CFile::modeRead | CFile::typeBinary | CFile::shareDenyNone | CFile::osSequentialScan);
}

void CLBAFile::Close() {
	if (m_hFile != hFileNull) {
		CFile::Close();
	}
}

[[nodiscard]] int CLBAFile::GetLengthLBA() const   {
	return static_cast<int>((CFile::GetLength() / 2048));
}

[[nodiscard]] int CLBAFile::GetPositionLBA() const   {
	return static_cast<int>((CFile::GetPosition() / 2048));
}

[[nodiscard]] int CLBAFile::Seek(const int lba) {
	return static_cast<int>((CFile::Seek(2048i64 * lba, CFile::begin) / 2048));
}

[[nodiscard]] bool CLBAFile::Read(BYTE* const buff){
	return CFile::Read(buff, 2048) == 2048;
}

//
// CVobFile
//

CVobFile::CVobFile()
{
	Close();
}

CVobFile::~CVobFile()
{
	Close();
}

bool CVobFile::OpenVOBs(const std::vector<CStringW>& vobs)
{
	Close();

	if (vobs.empty()) {
		return false;
	}

	for (const auto& fn : vobs) {

		WIN32_FIND_DATA fd;
		const HANDLE h{ ::FindFirstFileW(fn, &fd) };
		if (h == INVALID_HANDLE_VALUE) {
			m_files.clear();
			return false;
		}
		::FindClose(h);

		file_t f;
		f.fn = fn;
		f.size = static_cast<int>((((static_cast<__int64>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow) / 2048));
		m_files.push_back(f);

		m_size += f.size;
	}

	if ((m_files.size() > 0U) && CDVDSession::Open(m_files[0].fn)) {
		for (std::size_t i{ 0U }; !m_fHasTitleKey && (i < m_files.size()); ++i) {
			if (BeginSession()) {
				m_fDVD = true;
				Authenticate();
				m_fHasDiscKey = GetDiscKey();
				EndSession();
			} else {
				CStringW fn{ m_files[0].fn };
				fn.MakeLower();

				if ((fn.Find(L":\\video_ts") == 1) && (::GetDriveTypeW(fn.Left(3)) == DRIVE_CDROM)) {
					m_fDVD = true;
				}

				break;
			}

			if (tp_udf_file f{ udf_find_file(m_hDrive, 0, CStringA(m_files[i].fn.Mid(m_files[i].fn.Find(L':')+1))) }) {
				DWORD start, end;
				if (udf_get_lba(m_hDrive, f, &start, &end)) {
					if (BeginSession()) {
						Authenticate();
						m_fHasTitleKey = GetTitleKey(start + f->partition_lba, m_TitleKey.data());
						EndSession();
					}
				}

				udf_free(f);
			}

			std::array<BYTE, 5U> key{};
			if (HasTitleKey(key.data()) && (i == 0)) {
				++i;

				if (BeginSession()) {
					m_fDVD = true;
					Authenticate();
					m_fHasDiscKey = GetDiscKey();
					EndSession();
				} else {
					break;
				}

				if (tp_udf_file f{ udf_find_file(m_hDrive, 0, CStringA(m_files[i].fn.Mid(m_files[i].fn.Find(L':')+1))) }) {
					DWORD start, end;
					if (udf_get_lba(m_hDrive, f, &start, &end)) {
						if (BeginSession()) {
							Authenticate();
							m_fHasTitleKey = GetTitleKey(start + f->partition_lba, m_TitleKey.data());
							EndSession();
						}
					}

					udf_free(f);
				}

				if (!m_fHasTitleKey) {
					std::memcpy(m_TitleKey.data(), key.data(), 5);
					m_fHasTitleKey = true;
				}
			}
		}
	}

	return true;
}

[[nodiscard]] bool CVobFile::SetOffsets(const int start_sector, const int end_sector) {
	int length{ 0 };
	for (std::size_t i{ 0U }; i < m_files.size(); ++i) {
		length += m_files[i].size;
	}

	m_offset = std::max(0, start_sector);
	m_size = end_sector > 0 ? std::min(end_sector, length) : length;

	if ((start_sector < 0) || (start_sector >= length) || (end_sector > length)) {
		return false; // offset assigned, but there were problems.
	}

	return true;
}

void CVobFile::Close() {
	CDVDSession::Close();
	m_files.clear();
	m_iFile = -1;
	m_pos = m_size = m_offset = 0;
	m_file.Close();
	m_fDVD = m_fHasDiscKey = m_fHasTitleKey = false;
}

[[nodiscard]] int CVobFile::GetLength() const   {
	return (m_size - m_offset);
}

[[nodiscard]] int CVobFile::GetPosition() const   {
	return (m_pos - m_offset);
}

[[nodiscard]] int CVobFile::Seek(const int pos) {
	int seekPos{ pos };
	seekPos = std::min(std::max(seekPos + m_offset, m_offset), m_size - 1);

	int i{ -1 };
	int size{ 0 };

	// this suxx, but won't take long
	do {
		size += m_files[++i].size;
	} while((i < static_cast<int>(m_files.size())) && (seekPos >= size));

	if ((i != m_iFile) && (i < static_cast<int>(m_files.size()))) {
		if (!m_file.Open(m_files[i].fn)) {
			return(m_pos);
		}

		m_iFile = i;
	}

	m_pos = seekPos;

	seekPos -= (size - m_files[i].size);
	m_file.Seek(seekPos);

	return GetPosition();
}

[[nodiscard]] bool CVobFile::Read(BYTE* const buff){
	if (m_pos >= m_size) {
		return false;
	}

	if (m_file.IsOpen() && (m_file.GetPositionLBA() == m_file.GetLengthLBA())) {
		m_file.Close();
	}

	if (!m_file.IsOpen()) {
		if (m_iFile >= static_cast<int>(m_files.size()) - 1) {
			return false;
		}

		if (!m_file.Open(m_files[++m_iFile].fn)) {
			m_iFile = -1;
			return false;
		}
	}

	if (!m_file.Read(buff)) {
		// dvd still locked?
		return false;
	}

	++m_pos;

	if (buff[0x14] & 0x30) {
		if (m_fHasTitleKey) {
			CSSdescramble(buff, m_TitleKey.data());
			buff[0x14] &= ~0x30;
		} else {
			// under win9x this is normal, but I'm not developing under win9x :P
			ASSERT(0);
		}
	}

	return true;
}

[[nodiscard]] bool CVobFile::IsDVD() const   {
	return m_fDVD;
}

[[nodiscard]] bool CVobFile::HasDiscKey(BYTE* const key) const   {
	if (key) {
		std::memcpy(key, m_DiscKey.data(), 5);
	}
	return m_fHasDiscKey;
}

[[nodiscard]] bool CVobFile::HasTitleKey(BYTE* const key) const   {
	if (key) {
		std::memcpy(key, m_TitleKey.data(), 5);
	}
	return m_fHasTitleKey;
}
