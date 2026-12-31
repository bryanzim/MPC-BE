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

#pragma once

#include <atlcoll.h>
#include "STS.h"

// metadata
struct author_t  {
	CStringW name, email, url;
};
struct language_t  {
	CStringW code, text;
};
struct metadata_t  {
	CStringW title, date, comment;
	author_t author;
	language_t language, languageext;
};
// style
struct posattriblist_t  {
	CStringW alignment, relativeto, horizontal_margin, vertical_margin, rotate[3];
};
struct fontstyle_t  {
	CStringW face, size, color[4], weight, italic, underline, alpha, outline, shadow, wrap;
};
struct style_t  {
	CStringW name;
	fontstyle_t fontstyle;
	posattriblist_t pal;
};
// effect
struct keyframe_t  {
	CStringW position;
	fontstyle_t fontstyle;
	posattriblist_t pal;
};
struct effect_t  {
	CStringW name;
	CAutoPtrList<keyframe_t> keyframes;
};
// subtitle/text
struct text_t  {
	int start, stop;
	CStringW effect, style, str;
	posattriblist_t pal;
};

class CUSFSubtitles
{
	bool ParseUSFSubtitles(const CComPtr<IXMLDOMNode> pNode);
	void ParseMetadata(const CComPtr<IXMLDOMNode> pNode, metadata_t& m);
	void ParseStyle(const CComPtr<IXMLDOMNode> pNode, style_t* const s);
	void ParseFontstyle(const CComPtr<IXMLDOMNode> pNode, fontstyle_t& fs);
	void ParsePal(const CComPtr<IXMLDOMNode> pNode, posattriblist_t& pal);
	void ParseEffect(const CComPtr<IXMLDOMNode> pNode, effect_t* const e);
	void ParseKeyframe(const CComPtr<IXMLDOMNode> pNode, keyframe_t* const k);
	void ParseSubtitle(const CComPtr<IXMLDOMNode> pNode, const int start, const int stop);
	void ParseText(const CComPtr<IXMLDOMNode> pNode, CStringW& assstr);
	void ParseShape(const CComPtr<IXMLDOMNode> pNode);

public:
	explicit CUSFSubtitles();
	virtual ~CUSFSubtitles();

	[[nodiscard]] bool Read(const LPCWSTR fn);
	//bool Write(LPCWSTR fn); // TODO

	metadata_t metadata;
	CAutoPtrList<style_t> styles;
	CAutoPtrList<effect_t> effects;
	CAutoPtrList<text_t> texts;

	[[nodiscard]] bool ConvertToSTS(CSimpleTextSubtitle& sts);
	//bool ConvertFromSTS(CSimpleTextSubtitle& sts); // TODO
};
