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

#include <cstring>
#include <cstdint>
#include <cstddef>


#include <string>
#include <cwchar>

template<class T, typename SEP>
std::enable_if_t<(std::is_same_v<T, CStringW>) || (std::is_same_v<T, CStringA>), T>
Explode(const T& str, std::list<T>& sl, const SEP sep, const std::size_t limit = 0U)
{
	sl.clear();
	if (str.IsEmpty()) {
		return T();
	}

	const int sep_len{ static_cast<int>(T(sep).GetLength()) };
	for (int i{ 0 }, j{ 0 }; ; i = j + sep_len) {
		j = str.Find(sep, i);

		if ((j < 0) || (sl.size() == limit - 1)) {
			sl.push_back(str.Mid(i).Trim());
			break;
		} else {
			sl.push_back(str.Mid(i, j - i).Trim());
		}
	}

	return sl.front();
}

template<class T, typename SEP>
std::enable_if_t<(std::is_same_v<T, CStringW>) || (std::is_same_v<T, CStringA>), T>
ExplodeMin(const T& str, std::list<T>& sl, const SEP sep, const std::size_t limit = 0U)
{
	Explode(str, sl, sep, limit);
	for (auto it{ sl.cbegin() }; it != sl.cend(); ) {
		if ((*it).IsEmpty()) {
			sl.erase(it++);
		} else {
			++it;
		}
	}
	if (sl.empty()) {
		return T();
	}

	return sl.front();
}

template<class T, typename SEP>
std::enable_if_t<(std::is_same_v<T, CStringW>) || (std::is_same_v<T, CStringA>), T>
ExplodeEsc(T str,std::list<T>& sl, SEP sep, const std::size_t limit = 0U, SEP esc = '\\')
{
	sl.clear();
	if (str.IsEmpty()) {
		return T();
	}

	int split{ 0 };
	for (int i{ 0 }, j{ 0 }; ; i = j + 1) {
		j = str.Find(sep, i);
		if (j < 0) {
			break;
		}

		// Skip this separator if it is escaped
		if ((j > 0) && (str.GetAt(j - 1) == esc)) {
			// Delete the escape character
			str.Delete(j - 1);
			continue;
		}

		if (sl.size() < limit - 1) {
			sl.push_back(str.Mid(split, j - split).Trim());

			// Save new splitting position
			split = j + 1;
		}
	}
	sl.push_back(str.Mid(split).Trim());

	return sl.front();
}

template<class T, typename SEP>
std::enable_if_t<(std::is_same_v<T, CStringW>) || (std::is_same_v<T, CStringA>), T>
Implode(const std::list<T>& sl, const SEP sep)
{
	T ret;
	auto it{ sl.begin() };
	while (it != sl.end()) {
		ret += *it++;
		if (it != sl.end()) {
			ret += sep;
		}
	}
	return ret;
}

template<class T, typename SEP>
std::enable_if_t<(std::is_same_v<T, CStringW>) || (std::is_same_v<T, CStringA>), T>
ImplodeEsc(const std::list<T>& sl, const SEP sep, const SEP esc = '\\')
{
	T ret;
	T escsep{ T(esc) + T(sep) };
	auto it{ sl.begin() };
	while (it != sl.end()) {
		T str{ *it++ };
		str.Replace(T(sep), escsep);
		ret += str;
		if (it != sl.end()) {
			ret += sep;
		}
	}
	return ret;
}

[[nodiscard]] extern UINT CharSetToCodePage(const UINT charSet);
[[nodiscard]] extern UINT CodePageToCharSet(const UINT codePage);

// Returns the current Windows ANSI code page (ACP) identifier for the operating system.
// However, unlike GetACP(), it is not affected by the activeCodePage setting in the application manifest.
[[nodiscard]] extern UINT GetSystemCodePage();

[[nodiscard]] inline UINT ExpandCodePage(const UINT codePage) { return (codePage == CP_ACP) ? GetSystemCodePage() : codePage; }

[[nodiscard]] extern CStringA UrlEncode(const CStringA& str_in, const bool bArg = false);
[[nodiscard]] extern CStringA UrlDecode(const CStringA& str_in);

[[nodiscard]] bool Unescape(CStringW& str);

[[nodiscard]] extern CStringW ExtractTag(const CStringW tag, CMapStringToString& attribs, bool& fClosing);
[[nodiscard]] extern CStringA HtmlSpecialChars(const CStringA str, const bool bQuotes = false);

[[nodiscard]] extern CStringA WStrToUTF8(const LPCWSTR lpWideCharStr);

[[nodiscard]] extern CStringW ConvertToWStr(const LPCSTR lpMultiByteStr, const UINT CodePage);
[[nodiscard]] extern CStringW UTF8ToWStr(const LPCSTR lpUTF8Str);
[[nodiscard]] extern CStringW AltUTF8ToWStr(const LPCSTR lpUTF8Str);
[[nodiscard]] extern CStringW UTF8orLocalToWStr(const LPCSTR lpMultiByteStr, const UINT CodePage = CP_ACP);

void FixFilename(CStringW& str);
void EllipsisText(CStringW& text, const int maxlen);
void EllipsisURL(CStringW& url, const int maxlen);
void EllipsisPath(CStringW& path, const int maxlen);

[[nodiscard]] CStringW FormatNumber(const CStringW& szNumber, const bool bNoFractionalDigits = true);

[[nodiscard]] CStringW FourccToWStr(const std::uint32_t fourcc);

template<class T>
[[nodiscard]] T& FastTrimRight(T& str) {
	if (!str.IsEmpty()) {
		typename T::PCXSTR szStart{ str };
		typename T::PCXSTR szEnd   = szStart + str.GetLength() - 1;
		typename T::PCXSTR szCur{ szEnd };
		for (; szCur >= szStart; --szCur) {
			if (!T::StrTraits::IsSpace(*szCur) || (*szCur == 133)) { // allow ellipsis character
				break;
			}
		}

		if (szCur != szEnd) {
			str.Truncate(static_cast<int>(szCur - szStart + 1));
		}
	}

	return str;
}

template<class T>
[[nodiscard]] T& FastTrim(T& str) {
	return FastTrimRight(str).TrimLeft();
}

[[nodiscard]] inline bool StartsWith(const char* const str, const char* const prefix, const int pos = 0){
	return std::strncmp(str + pos, prefix, std::char_traits<char>::length(prefix)) == 0;
}

[[nodiscard]] inline bool StartsWith(const wchar_t* const str, const wchar_t* const prefix, const int pos = 0){
	return std::wcsncmp(str + pos, prefix, std::char_traits<wchar_t>::length(prefix)) == 0;
}

[[nodiscard]] inline bool StartsWithNoCase(const char* const str, const char* const prefix, const int pos = 0){
	return _strnicmp(str + pos, prefix, std::char_traits<char>::length(prefix)) == 0;
}

[[nodiscard]] inline bool StartsWithNoCase(const wchar_t* const str, const wchar_t* const prefix, const int pos = 0){
	return _wcsnicmp(str + pos, prefix, std::char_traits<wchar_t>::length(prefix)) == 0;
}

[[nodiscard]] inline bool StartsWithStep(const char*& str, const char* const prefix){
	const std::size_t len{ static_cast<std::size_t>(std::char_traits<char>::length(prefix)) };
	if (std::strncmp(str, prefix, len) == 0) {
		str += len;
		return true;
	}
	return false;
}

[[nodiscard]] inline bool StartsWithStep(const wchar_t*& str, const wchar_t* const prefix){
	const std::size_t len{ static_cast<std::size_t>(std::char_traits<wchar_t>::length(prefix)) };
	if (std::wcsncmp(str, prefix, len) == 0) {
		str += len;
		return true;
	}
	return false;
}

[[nodiscard]] inline bool EndsWith(const CStringA& str, const char* const suffix){
	const std::size_t len{ static_cast<std::size_t>(std::char_traits<char>::length(suffix)) };
	const int pos{ static_cast<int>(str.GetLength() - static_cast<int>(len)) };
	if (pos >= 0) {
		return std::strncmp(str.GetString() + pos, suffix, len) == 0;
	}
	return false;
}

[[nodiscard]] inline bool EndsWith(const CStringW& str, const wchar_t* const suffix){
	const std::size_t len{ static_cast<std::size_t>(std::char_traits<wchar_t>::length(suffix)) };
	const int pos{ static_cast<int>(str.GetLength() - static_cast<int>(len)) };
	if (pos >= 0) {
		return std::wcsncmp(str.GetString() + pos, suffix, len) == 0;
	}
	return false;
}

[[nodiscard]] inline bool EndsWithNoCase(const CStringA& str, const char* const suffix){
	const std::size_t len{ static_cast<std::size_t>(std::char_traits<char>::length(suffix)) };
	const int pos{ static_cast<int>(str.GetLength() - static_cast<int>(len)) };
	if (pos >= 0) {
		return _strnicmp(str.GetString() + pos, suffix, len) == 0;
	}
	return false;
}

[[nodiscard]] inline bool EndsWithNoCase(const CStringW& str, const wchar_t* const suffix){
	const std::size_t len{ static_cast<std::size_t>(std::char_traits<wchar_t>::length(suffix)) };
	const int pos{ static_cast<int>(str.GetLength() - static_cast<int>(len)) };
	if (pos >= 0) {
		return _wcsnicmp(str.GetString() + pos, suffix, len) == 0;
	}
	return false;
}
