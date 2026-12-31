/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2025 see Authors.txt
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
#include <cstddef>


#include <atlcoll.h>

struct COutline {
	CAtlArray<CPoint> pa;
	CAtlArray<int> da;
	void RemoveAll() {
		pa.RemoveAll();
		da.RemoveAll();
	}
	void Add(const CPoint p, const int d) {
		pa.Add(p);
		da.Add(d);
	}
};

class CVobSubImage
{
	friend class CVobSubFile;

private:
	CSize org;
	RGBQUAD* lpTemp1;
	RGBQUAD* lpTemp2;

	std::array<WORD, 2U> nOffset{};
	WORD nPlane;
	bool bCustomPal;
	char bAligned; // we are also using this for calculations, that's why it is char instead of bool...
	int tridx;
	RGBQUAD* orgpal /*[16]*/,* cuspal /*[4]*/;

	[[nodiscard]] bool Alloc(const int w, const int h);
	void Free();

	[[nodiscard]] BYTE GetNibble(const BYTE* const lpData);
	void DrawPixels(const CPoint p, const int length, const int colorId);
	void TrimSubImage();

public:
	int nLang;
	std::size_t nIdx;
	bool bForced, bAnimated;
	int tCurrent;
	__int64 start, delay;
	CRect rect;
	struct SubPal {
		BYTE pal: 4, tr: 4;
	};
	std::array<SubPal, 4U> pal{};
	RGBQUAD* lpPixels;

	explicit CVobSubImage();
	virtual ~CVobSubImage();

	void Invalidate();

	void GetPacketInfo(const BYTE* const lpData, const int packetSize, const int dataSize, const int t = INT_MAX);
	bool Decode(BYTE* const lpData, const int packetSize, const int dataSize, const int t,
				const bool bCustomPal,
				const int tridx,
				RGBQUAD* const orgpal /*[16]*/, RGBQUAD* const cuspal /*[4]*/,
				const bool bTrim);

private:
	[[nodiscard]] CAutoPtrList<COutline>* GetOutlineList(CPoint& topleft) const;
	[[nodiscard]] int GrabSegment(const int start, const COutline& o, COutline& ret);
	void SplitOutline(const COutline& o, COutline& o1, COutline& o2);
	void AddSegment(COutline& o, CAtlArray<BYTE>& pathTypes, CAtlArray<CPoint>& pathPoints);

public:
	bool Polygonize(CAtlArray<BYTE>& pathTypes, CAtlArray<CPoint>& pathPoints, const bool bSmooth, const int scale);
	[[nodiscard]] bool Polygonize(CStringW& assstr, const bool bSmooth = true, const int scale = 3);

	void Scale2x();
};
