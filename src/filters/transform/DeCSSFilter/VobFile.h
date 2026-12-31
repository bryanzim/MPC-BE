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

#pragma once

#include <array>

#include <winddk/ntddcdvd.h>

// CDVDSession

class CDVDSession
{
protected:
	HANDLE m_hDrive;

	DVD_SESSION_ID m_session;
	[[nodiscard]] bool BeginSession();
	void EndSession();

	std::array<BYTE, 5U> m_SessionKey{};
	[[nodiscard]] bool Authenticate();

	std::array<BYTE, 6U> m_DiscKey{};
	std::array<BYTE, 6U> m_TitleKey{};
	[[nodiscard]] bool GetDiscKey();
	[[nodiscard]] bool GetTitleKey(const int lba, BYTE* const pKey);

public:
	explicit CDVDSession();
	virtual ~CDVDSession();

	[[nodiscard]] bool Open(const LPCWSTR path);
	void Close();

	[[nodiscard]] constexpr operator HANDLE() const noexcept { return m_hDrive; }
	[[nodiscard]] constexpr operator DVD_SESSION_ID() const noexcept { return m_session; }

	[[nodiscard]] bool SendKey(const DVD_KEY_TYPE KeyType, BYTE* const pKeyData);
	[[nodiscard]] bool ReadKey(const DVD_KEY_TYPE KeyType, BYTE* const pKeyData, const int lba = 0) const;
};

// CLBAFile

class CLBAFile : private CFile
{
public:
	explicit CLBAFile();
	virtual ~CLBAFile();

	[[nodiscard]] bool IsOpen() const;

	[[nodiscard]] bool Open(const LPCWSTR path);
	void Close();

	[[nodiscard]] int GetLengthLBA() const;
	[[nodiscard]] int GetPositionLBA() const;
	[[nodiscard]] int Seek(const int lba);
	[[nodiscard]] bool Read(BYTE* const buff);
};

// CVobFile

class CVobFile : public CDVDSession
{
	struct file_t {
		CStringW fn;
		int size;
	};

	// all files
	std::vector<file_t> m_files;	// group of vob files
	int m_offset;				// first sector for group of vob files
	int m_size;					// last sector for group of vob files
	int m_pos;					// current sector for group of vob files

	// currently opened file
	int m_iFile;				// current vob file index
	CLBAFile m_file;			// current vob file

	// attribs
	bool m_fDVD, m_fHasDiscKey, m_fHasTitleKey;

public:
	explicit CVobFile();
	virtual ~CVobFile();

	bool OpenVOBs(const std::vector<CStringW>& files); // vts vobs
	[[nodiscard]] bool SetOffsets(const int start_sector, const int end_sector = -1); // video vob offset in lba
	void Close();

	[[nodiscard]] int GetLength() const;
	[[nodiscard]] int GetPosition() const;
	[[nodiscard]] int Seek(const int pos);
	[[nodiscard]] bool Read(BYTE* const buff);

	[[nodiscard]] bool IsDVD() const;
	[[nodiscard]] bool HasDiscKey(BYTE* const key) const;
	[[nodiscard]] bool HasTitleKey(BYTE* const key) const;
};
