/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2020 see Authors.txt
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

enum filetype_t {
	TVideo = 0,
	TAudio,
	TPlaylist,
	TScript
};

class CMediaFormatCategory
{
protected:
	CString m_label, m_description, m_specreqnote;
	std::list<CString> m_exts, m_backupexts;
	filetype_t m_filetype;

public:
	explicit CMediaFormatCategory();
	CMediaFormatCategory(
		const CString& label, const CString& description, std::list<CString>& exts, const filetype_t& filetype = TVideo,
		const CString& specreqnote = L"");
	CMediaFormatCategory(
		const CString& label, const CString& description, const CString& exts, const filetype_t& filetype = TVideo,
		const CString& specreqnote = L"");
	virtual ~CMediaFormatCategory();

	void UpdateData(const bool& bSave);

	CMediaFormatCategory(const CMediaFormatCategory& mfc);
	CMediaFormatCategory& operator = (const CMediaFormatCategory& mfc);

	void RestoreDefaultExts();
	void SetExts(std::list<CString>& exts);
	void SetExts(const CString& exts);

	[[nodiscard]] bool FindExt(const CString ext) const   {
	CString extValue{ ext };
		return std::find(m_exts.cbegin(), m_exts.cend(), extValue.TrimLeft('.').MakeLower()) != m_exts.cend();
	}

	[[nodiscard]] CString GetLabel() const noexcept { return m_label; }

	[[nodiscard]] CString GetDescription() const noexcept { return m_description; }
	[[nodiscard]] CString GetFilter() const;
	[[nodiscard]] CString GetExts() const;
	[[nodiscard]] CString GetExtsWithPeriod() const;
	[[nodiscard]] CString GetBackupExts() const;
	[[nodiscard]] CString GetSpecReqNote() const noexcept { return m_specreqnote; }
	[[nodiscard]] constexpr filetype_t GetFileType() const noexcept { return m_filetype; }
};

class CMediaFormats : public std::vector<CMediaFormatCategory>
{
public:
	explicit CMediaFormats() = default;
	virtual ~CMediaFormats() = default;

	void UpdateData(const bool bSave);

	[[nodiscard]] bool FindExt(const CString& ext) const;
	[[nodiscard]] bool FindAudioExt(const CString& ext) const;
	[[nodiscard]] const CMediaFormatCategory* FindMediaByExt(const CString ext) const;

	void GetFilter(CString& filter, std::vector<CString>& mask) const;
	void GetAudioFilter(CString& filter, std::vector<CString>& mask) const;
};
