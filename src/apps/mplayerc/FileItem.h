/*
 * (C) 2023-2026 see Authors.txt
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

#include <cstddef>


#include "DSUtil/CUE.h"
#include "DSUtil/FileHandle.h"

using ChaptersList = std::vector<Chapters>;

class CFileItem
{
	CStringW m_fpath;
	CStringW m_title;
	ChaptersList m_chapters;

	REFERENCE_TIME m_duration{ 0 };

public:
	explicit CFileItem() = default;
	~CFileItem() = default;

	explicit CFileItem(const CStringW& fpath)
		: m_fpath{fpath} {}
	CFileItem(const CStringW& fpath, const CStringW& title, const REFERENCE_TIME duration = 0)
		: m_fpath{fpath}
		, m_title{title}
		, m_duration{duration}
	{}
	explicit CFileItem(const WCHAR* const fpath)
		: m_fpath{fpath} {}

	const CFileItem& operator = (const CFileItem& fi) {
		m_fpath = fi.m_fpath;
		m_chapters.assign(fi.m_chapters.begin(), fi.m_chapters.end());

		return *this;
	}

	const CFileItem& operator = (const CStringW& str) {
		m_fpath = str;

		return *this;
	}

	[[nodiscard]] operator CStringW() const noexcept { return m_fpath; }

	[[nodiscard]] operator LPCWSTR() const noexcept { return m_fpath; }

	[[nodiscard]] const CStringW& GetPath() const noexcept { return m_fpath; };

	[[nodiscard]] CStringW GetExt() const   {
		return GetFileExt(m_fpath);
	};

	[[nodiscard]] bool Valid() const   {
		return m_fpath.GetLength() > 0;
	};

	[[nodiscard]] constexpr REFERENCE_TIME GetDuration() const noexcept { return m_duration; };

	// Title
	void SetTitle(const CStringW& title) {
		m_title = title;
	}

	[[nodiscard]] const CStringW& GetTitle() const noexcept { return m_title; };

	// Chapters
	template<class... Args>
	void AddChapter(Args&&... args) {
		m_chapters.emplace_back(std::forward<Args>(args)...);
	}

	void ClearChapter() {
		m_chapters.clear();
	}

	[[nodiscard]] std::size_t GetChapterCount() const   {
		return m_chapters.size();
	}

	void GetChapters(ChaptersList& chaplist) const   {
		chaplist = m_chapters;
	}

	void Clear() {
		m_fpath.Empty();
		m_title.Empty();
		m_chapters.clear();
		m_duration = 0;
	}
};

using CFileItemList = std::list<CFileItem>;

class CExtraFileItem
{
	CStringW m_fpath;
	CStringW m_title;
	CStringA m_lang;

public:
	explicit CExtraFileItem() = default;
	explicit CExtraFileItem(const CStringW& fpath, const CStringW& title = L"", const CStringA& lang = "")
		: m_fpath{fpath}
		, m_title{title}
		, m_lang{lang}
	{}
	explicit CExtraFileItem(const WCHAR* const fpath, const WCHAR* const title = L"", const CHAR* const lang = "")
		: m_fpath{fpath}
		, m_title{title}
		, m_lang{lang}
	{}

	const CExtraFileItem& operator = (const CStringW& fpath) {
		m_fpath = fpath;

		return *this;
	}

	[[nodiscard]] operator CStringW() const noexcept { return m_fpath; }

	[[nodiscard]] operator LPCWSTR() const noexcept { return m_fpath; }

	[[nodiscard]] const CStringW& GetPath() const noexcept { return m_fpath; };

	[[nodiscard]] bool IsEmpty() const   {
		return m_fpath.IsEmpty();
	};

	[[nodiscard]] const CStringW& GetTitle() const noexcept { return m_title; };

	[[nodiscard]] const CStringA& GetLang() const noexcept { return m_lang; };
};

using CAudioItemList = std::list<CExtraFileItem>;
using CSubtitleItemList = std::list<CExtraFileItem>;
