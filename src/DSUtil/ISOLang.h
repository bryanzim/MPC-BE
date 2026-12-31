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

[[nodiscard]] extern CStringW ISO6391ToLanguage(const LPCSTR code);
[[nodiscard]] extern CStringW ISO6392ToLanguage(const LPCSTR code);
					
[[nodiscard]] extern bool IsISO639Language(const LPCSTR code);
[[nodiscard]] extern CStringW ISO639XToLanguage(const LPCSTR code, const bool bCheckForFullLangName = false);
[[nodiscard]] extern LCID ISO6391ToLcid(const LPCSTR code);
[[nodiscard]] extern LCID ISO6392ToLcid(const LPCSTR code);
[[nodiscard]] extern LPCSTR ISO6391To6392(const LPCSTR code);
[[nodiscard]] extern LPCSTR ISO6392To6391(const LPCSTR code);
[[nodiscard]] extern CStringW LanguageToISO6392(const LPCWSTR lang);
