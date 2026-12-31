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
#include <cmath>
#include <cstddef>

#include <intrin.h>
#include "Rasterizer.h"
#include "SeparableFilter.h"
#include "SubPic/ISubPic.h"
#include "DSUtil/CPUInfo.h"

[[nodiscard]] int Rasterizer::getOverlayWidth() const   {
	return m_pOverlayData ? m_pOverlayData->mOverlayWidth * 8 : 0;
}

Rasterizer::Rasterizer()
	: fFirstSet{false}
	, mpPathTypes{nullptr}
	, mpPathPoints{nullptr}
	, mPathPoints{0}
	, mpEdgeBuffer{nullptr}
	, mEdgeHeapSize{0}
	, mEdgeNext{0}
	, mpScanBuffer{nullptr}
{
	m_bUseAVX2 = CPUInfo::HaveAVX2();
}

Rasterizer::~Rasterizer()
{
	_TrashPath();
}

void Rasterizer::_TrashPath() {
	SAFE_DELETE_ARRAY(mpPathTypes);
	SAFE_DELETE_ARRAY(mpPathPoints);
	mPathPoints = 0;
}

void Rasterizer::_ReallocEdgeBuffer(const unsigned int edges) {
	Edge* const pNewEdgeBuffer{ reinterpret_cast<Edge*>(const_cast<void*>(static_cast<const void*>(std::realloc(mpEdgeBuffer, sizeof(Edge) * edges)))) };
	if (pNewEdgeBuffer) {
		mpEdgeBuffer = pNewEdgeBuffer;
		mEdgeHeapSize = edges;
	} else {
		AfxThrowMemoryException();
	}
}

void Rasterizer::_EvaluateBezier(const int ptbase, const bool fBSpline) {
	const POINT* const pt0{ mpPathPoints + ptbase };
	const POINT* const pt1{ mpPathPoints + ptbase + 1 };
	const POINT* const pt2{ mpPathPoints + ptbase + 2 };
	const POINT* const pt3{ mpPathPoints + ptbase + 3 };

	const double x0{ static_cast<double>(pt0->x) };
	const double x1{ static_cast<double>(pt1->x) };
	const double x2{ static_cast<double>(pt2->x) };
	const double x3{ static_cast<double>(pt3->x) };
	const double y0{ static_cast<double>(pt0->y) };
	const double y1{ static_cast<double>(pt1->y) };
	const double y2{ static_cast<double>(pt2->y) };
	const double y3{ static_cast<double>(pt3->y) };

	double cx3, cx2, cx1, cx0, cy3, cy2, cy1, cy0;

	if (fBSpline) {
		// 1   [-1 +3 -3 +1]
		// - * [+3 -6 +3  0]
		// 6   [-3  0 +3  0]
		//	   [+1 +4 +1  0]

		const double _1div6{ static_cast<double>(1.0/6.0) };

		cx3 = _1div6*(-x0+3*x1-3*x2+x3);
		cx2 = _1div6*( 3*x0-6*x1+3*x2);
		cx1 = _1div6*(-3*x0+3*x2);
		cx0 = _1div6*( x0+4*x1+1*x2);

		cy3 = _1div6*(-y0+3*y1-3*y2+y3);
		cy2 = _1div6*( 3*y0-6*y1+3*y2);
		cy1 = _1div6*(-3*y0	 +3*y2);
		cy0 = _1div6*( y0+4*y1+1*y2);
	} else { // bezier
		// [-1 +3 -3 +1]
		// [+3 -6 +3  0]
		// [-3 +3  0  0]
		// [+1  0  0  0]

		cx3 = -x0+3*x1-3*x2+x3;
		cx2 =  3*x0-6*x1+3*x2;
		cx1 = -3*x0+3*x1;
		cx0 =  x0;

		cy3 = -y0+3*y1-3*y2+y3;
		cy2 =  3*y0-6*y1+3*y2;
		cy1 = -3*y0+3*y1;
		cy0 =  y0;
	}

	//
	// This equation is from Graphics Gems I.
	//
	// The idea is that since we're approximating a cubic curve with lines,
	// any error we incur is due to the curvature of the line, which we can
	// estimate by calculating the maximum acceleration of the curve.  For
	// a cubic, the acceleration (second derivative) is a line, meaning that
	// the absolute maximum acceleration must occur at either the beginning
	// (|c2|) or the end (|c2+c3|).  Our bounds here are a little more
	// conservative than that, but that's okay.
	//
	// If the acceleration of the parametric formula is zero (c2 = c3 = 0),
	// that component of the curve is linear and does not incur any error.
	// If a=0 for both X and Y, the curve is a line segment and we can
	// use a step size of 1.

	const double maxaccel1{ static_cast<double>(std::fabs(2*cy2) + std::fabs(6*cy3)) };
	const double maxaccel2{ static_cast<double>(std::fabs(2*cx2) + std::fabs(6*cx3)) };

	const double maxaccel{ static_cast<double>(maxaccel1 > maxaccel2 ? maxaccel1 : maxaccel2) };
	double h{ 1.0 };

	if (maxaccel > 8.0) {
		h = std::sqrt(8.0 / maxaccel);
	}

	if (!fFirstSet) {
		firstp.x = static_cast<LONG>(cx0);
		firstp.y = static_cast<LONG>(cy0);
		lastp = firstp;
		fFirstSet = true;
	}

	for (double t{ 0 }; t < 1.0; t += h) {
		const double x{ static_cast<double>(cx0 + t*(cx1 + t*(cx2 + t*cx3))) };
		const double y{ static_cast<double>(cy0 + t*(cy1 + t*(cy2 + t*cy3))) };
		_EvaluateLine(lastp.x, lastp.y, static_cast<int>(x), static_cast<int>(y));
	}

	const double x{ static_cast<double>(cx0 + cx1 + cx2 + cx3) };
	const double y{ static_cast<double>(cy0 + cy1 + cy2 + cy3) };
	_EvaluateLine(lastp.x, lastp.y, static_cast<int>(x), static_cast<int>(y));
}

void Rasterizer::_EvaluateLine(const int pt1idx, const int pt2idx) {
	const POINT* const pt1{ mpPathPoints + pt1idx };
	const POINT* const pt2{ mpPathPoints + pt2idx };

	_EvaluateLine(pt1->x, pt1->y, pt2->x, pt2->y);
}

void Rasterizer::_EvaluateLine(const int x0, const int y0, const int x1, const int y1) {
	if ((lastp.x != x0) || (lastp.y != y0)) {
		_EvaluateLine(lastp.x, lastp.y, x0, y0);
	}

	if (!fFirstSet) {
		firstp.x = x0;
		firstp.y = y0;
		fFirstSet = true;
	}
	lastp.x = x1;
	lastp.y = y1;

	if (y1 > y0) {
		_EvaluateLine<LINE_UP>(x0, y0, x1, y1);
	} else if (y1 < y0) {
		_EvaluateLine<LINE_DOWN>(x1, y1, x0, y0);
	}
}

template<int flag>
void Rasterizer::_EvaluateLine(const int x0, const int y0, const int x1, const int y1) {
		int yEnd{ y1 };
		__int64 xacc{ static_cast<__int64>(static_cast<__int64>(x0) << 13) };

		// prestep

		const int dy{ static_cast<int>(yEnd - y0) };
		const int y{ static_cast<int>(((y0 + 3)&~7) + 4) };
		int iy{ static_cast<int>(y >> 3) };

		yEnd = (yEnd - 5) >> 3;

		if (iy <= yEnd) {
			const __int64 invslope{ static_cast<__int64>((static_cast<__int64>(x1 - x0) << 16) / dy) };

			if (mEdgeNext + yEnd + 1 - iy > mEdgeHeapSize) {
				unsigned int nSize{ static_cast<unsigned int>(mEdgeHeapSize * 2) };
				while (mEdgeNext + yEnd + 1 - iy > nSize) {
					nSize *= 2;
				}
				_ReallocEdgeBuffer(nSize);
			}

			xacc += (invslope * (y - y0)) >> 3;

			while (iy <= yEnd) {
				const int ix{ static_cast<int>(((xacc + 32768) >> 16)) };

				mpEdgeBuffer[mEdgeNext].next = mpScanBuffer[iy];
				mpEdgeBuffer[mEdgeNext].posandflag = (ix << 1) | flag;

				mpScanBuffer[iy] = ++mEdgeNext;

				++iy;
				xacc += invslope;
		}
	}
}

[[nodiscard]] bool Rasterizer::BeginPath(const HDC hdc) {
	_TrashPath();

	return !!::BeginPath(hdc);
}

[[nodiscard]] bool Rasterizer::EndPath(const HDC hdc) {
	::CloseFigure(hdc);

	if (::EndPath(hdc)) {
		mPathPoints = GetPath(hdc, nullptr, nullptr, 0);

		if (!mPathPoints) {
			return true;
		}

		mpPathTypes = reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(std::malloc(sizeof(BYTE) * mPathPoints))));
		mpPathPoints = reinterpret_cast<POINT*>(const_cast<void*>(static_cast<const void*>(std::malloc(sizeof(POINT) * mPathPoints))));

		if (mPathPoints == GetPath(hdc, mpPathPoints, mpPathTypes, mPathPoints)) {
			return true;
		}
	}

	::AbortPath(hdc);

	return false;
}

[[nodiscard]] bool Rasterizer::PartialBeginPath(const HDC hdc, const bool bClearPath) {
	if (bClearPath) {
		_TrashPath();
	}

	return !!::BeginPath(hdc);
}

[[nodiscard]] bool Rasterizer::PartialEndPath(const HDC hdc, const long dx, const long dy) {
	::CloseFigure(hdc);

	if (::EndPath(hdc)) {
		int nPoints;
		BYTE* pNewTypes;
		POINT* pNewPoints;

		nPoints = GetPath(hdc, nullptr, nullptr, 0);

		if (nPoints < 1) {
			return true;
		}

		pNewTypes = reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(std::realloc(mpPathTypes, (mPathPoints + nPoints) * sizeof(BYTE)))));
		pNewPoints = reinterpret_cast<POINT*>(const_cast<void*>(static_cast<const void*>(std::realloc(mpPathPoints, (mPathPoints + nPoints) * sizeof(POINT)))));

		if (pNewTypes) {
			mpPathTypes = pNewTypes;
		}

		if (pNewPoints) {
			mpPathPoints = pNewPoints;
		}

		BYTE* const pTypes{ DNew BYTE[nPoints] };
		POINT* const pPoints{ DNew POINT[nPoints] };

		if (pNewTypes && pNewPoints && (nPoints == GetPath(hdc, pPoints, pTypes, nPoints))) {
			for (std::ptrdiff_t i{ 0 }; i < nPoints; ++i) {
				mpPathPoints[mPathPoints + i].x = pPoints[i].x + dx;
				mpPathPoints[mPathPoints + i].y = pPoints[i].y + dy;
				mpPathTypes[mPathPoints + i] = pTypes[i];
			}

			mPathPoints += nPoints;

			delete[] pTypes;
			delete[] pPoints;
			return true;
		} else {
			DebugBreak();
		}

		delete[] pTypes;
		delete[] pPoints;
	}

	::AbortPath(hdc);

	return false;
}

[[nodiscard]] bool Rasterizer::ScanConvert() {
	try {
		int lastmoveto{ static_cast<int>(INT_MAX) };
		int i;

		// Drop any outlines we may have.

		m_pOutlineData = std::make_shared<COutlineData>();

		// Determine bounding box

		if (!mPathPoints) {
			return false;
		}

		int minx{ static_cast<int>(INT_MAX) };
		int miny{ static_cast<int>(INT_MAX) };
		int maxx{ static_cast<int>(INT_MIN) };
		int maxy{ static_cast<int>(INT_MIN) };

		for (i=0; i<mPathPoints; ++i) {
			const int ix{ static_cast<int>(mpPathPoints[i].x) };
			const int iy{ static_cast<int>(mpPathPoints[i].y) };

			if (ix < minx) {
				minx = ix;
			}
			if (ix > maxx) {
				maxx = ix;
			}
			if (iy < miny) {
				miny = iy;
			}
			if (iy > maxy) {
				maxy = iy;
			}
		}

		minx = (minx >> 3) & ~7;
		miny = (miny >> 3) & ~7;
		maxx = (maxx + 7) >> 3;
		maxy = (maxy + 7) >> 3;

		for (i=0; i<mPathPoints; ++i) {
			mpPathPoints[i].x -= minx*8;
			mpPathPoints[i].y -= miny*8;
		}

		if ((minx > maxx) || (miny > maxy)) {
			_TrashPath();
			return true;
		}

		m_pOutlineData->mWidth  = maxx + 1 - minx;
		m_pOutlineData->mHeight = maxy + 1 - miny;
		m_pOutlineData->mPathOffsetX = minx;
		m_pOutlineData->mPathOffsetY = miny;

		// Initialize edge buffer.  We use edge 0 as a sentinel.

		mEdgeNext = 1;
		mEdgeHeapSize = 2048;
		mpEdgeBuffer = reinterpret_cast<Edge*>(const_cast<void*>(static_cast<const void*>(std::malloc(sizeof(Edge)*mEdgeHeapSize))));
		if (!mpEdgeBuffer) {
			DLog(L"Rasterizer::ScanConvert() : Failed to allocate mpEdgeBuffer");
			return false;
		}

		// Initialize scanline list.
		mpScanBuffer = DNew unsigned int[m_pOutlineData->mHeight];
		std::memset(mpScanBuffer, 0, m_pOutlineData->mHeight * sizeof(unsigned int));

		// Scan convert the outline.  Yuck, Bezier curves....

		// Unfortunately, Windows 95/98 GDI has a bad habit of giving us text
		// paths with all but the first figure left open, so we can't rely
		// on the PT_CLOSEFIGURE flag being used appropriately.

		fFirstSet = false;
		firstp.x = firstp.y = 0;
		lastp.x = lastp.y = 0;

		for (i = 0; i < mPathPoints; ++i) {
			const BYTE t{ static_cast<BYTE>(mpPathTypes[i] & ~PT_CLOSEFIGURE) };

			switch (t) {
				case PT_MOVETO:
					if ((lastmoveto >= 0) && (firstp != lastp)) {
						_EvaluateLine(lastp.x, lastp.y, firstp.x, firstp.y);
					}
					lastmoveto = i;
					fFirstSet = false;
					lastp = mpPathPoints[i];
					break;
				case PT_MOVETONC:
					break;
				case PT_LINETO:
					if (mPathPoints - (i-1) >= 2) {
						_EvaluateLine(i-1, i);
					}
					break;
				case PT_BEZIERTO:
					if (mPathPoints - (i-1) >= 4) {
						_EvaluateBezier(i-1, false);
					}
					i += 2;
					break;
				case PT_BSPLINETO:
					if (mPathPoints - (i-1) >= 4) {
						_EvaluateBezier(i-1, true);
					}
					i += 2;
					break;
				case PT_BSPLINEPATCHTO:
					if (mPathPoints - (i-3) >= 4) {
						_EvaluateBezier(i-3, true);
					}
					break;
			}
		}

		if ((lastmoveto >= 0) && (firstp != lastp)) {
			_EvaluateLine(lastp.x, lastp.y, firstp.x, firstp.y);
		}

		// Free the path since we don't need it anymore.

		_TrashPath();

		// Convert the edges to spans.  We couldn't do this before because some of
		// the regions may have winding numbers >+1 and it would have been a pain
		// to try to adjust the spans on the fly.  We use one heap to detangle
		// a scanline's worth of edges from the singly-linked lists, and another
		// to collect the actual scans.

		std::vector<int> heap;

		m_pOutlineData->mOutline.reserve(mEdgeNext / 2);

		for (__int64 y{ 0 }; y < m_pOutlineData->mHeight; ++y) {
			int count{ 0 };

			// Detangle scanline into edge heap.

			for (std::size_t ptr{ static_cast<std::size_t>((mpScanBuffer[y]&static_cast<unsigned int>((-1)))) }; ptr; ptr = mpEdgeBuffer[ptr].next) {
				heap.emplace_back(mpEdgeBuffer[ptr].posandflag);
			}

			// Sort edge heap.  Note that we conveniently made the opening edges
			// one more than closing edges at the same spot, so we won't have any
			// problems with abutting spans.

			std::sort(heap.begin(), heap.end()/*begin() + heap.size()*/);

			// Process edges and add spans.  Since we only check for a non-zero
			// winding number, it doesn't matter which way the outlines go!

			auto itX1{ heap.cbegin() };
			const auto itX2{ heap.cend() }; // begin() + heap.size();

			std::size_t x1{ 0U };
			std::size_t x2;

			for (; itX1 != itX2; ++itX1) {
				const std::size_t x{ static_cast<std::size_t>(*itX1) };

				if (!count) {
					x1 = (x >> 1);
				}

				if (x & LINE_UP) {
					++count;
				} else {
					--count;
				}

				if (!count) {
					x2 = (x >> 1);

					if (x2 > x1) {
						m_pOutlineData->mOutline.emplace_back((y << 32) + x1 + 0x4000000040000000i64, (y << 32) + x2 + 0x4000000040000000i64); // G: damn Avery, this is evil! :)
					}
				}
			}

			heap.clear();
		}

		// Dump the edge and scan buffers, since we no longer need them.
		std::free(mpEdgeBuffer);
		delete [] mpScanBuffer;

		// All done!
		return true;
	} catch (CMemoryException* e) {
		DLog(L"Rasterizer::ScanConvert() : Memory allocation failed");
		std::free(mpEdgeBuffer);
		delete[] mpScanBuffer;
		e->Delete();
		return false;
	}
}

void Rasterizer::_OverlapRegion(tSpanBuffer& dst, const tSpanBuffer& src, const int dx, const int dy) {
	tSpanBuffer temp;

	temp.reserve(dst.size() + src.size());

	dst.swap(temp);

	auto itA{ temp.cbegin() };
	const auto itAE{ temp.cend() };
	auto itB{ src.cbegin() };
	const auto itBE{ src.cend() };

	// Don't worry -- even if dy<0 this will still work! // G: hehe, the evil twin :)

	const unsigned __int64 offset1{ static_cast<unsigned __int64>(((static_cast<__int64>(dy))<<32) - dx) };
	const unsigned __int64 offset2{ static_cast<unsigned __int64>(((static_cast<__int64>(dy))<<32) + dx) };

	while ((itA != itAE) && (itB != itBE)) {
		if (itB->first + offset1 < itA->first) {
			// B span is earlier.  Use it.

			unsigned __int64 x1{ static_cast<unsigned __int64>(itB->first + offset1) };
			unsigned __int64 x2{ static_cast<unsigned __int64>(itB->second + offset2) };

			++itB;

			// B spans don't overlap, so begin merge loop with A first.

			for (;;) {
				while ((itA != itAE) && (itA->first <= x2)) {
					x2 = std::max(x2, itA->second);
					++itA;
				}

				// If we run out of B spans or the B span doesn't overlap,
				// then the next A span can't either (because A spans don't
				// overlap) and we exit.

				if ((itB == itBE) || (itB->first + offset1 > x2)) {
					break;
				}

				do {
					x2 = std::max(x2, itB->second + offset2);
					++itB;
				} while ((itB != itBE) && (itB->first + offset1 <= x2));

				// If we run out of A spans or the A span doesn't overlap,
				// then the next B span can't either (because B spans don't
				// overlap) and we exit.

				if ((itA == itAE) || (itA->first > x2)) {
					break;
				}
			}

			// Flush span.

			dst.emplace_back(x1, x2);
		} else {
			// A span is earlier.  Use it.

			unsigned __int64 x1{ static_cast<unsigned __int64>(itA->first) };
			unsigned __int64 x2{ static_cast<unsigned __int64>(itA->second) };

			++itA;

			// A spans don't overlap, so begin merge loop with B first.

			for (;;) {
				while ((itB != itBE) && (itB->first + offset1 <= x2)) {
					x2 = std::max(x2, itB->second + offset2);
					++itB;
				}

				// If we run out of A spans or the A span doesn't overlap,
				// then the next B span can't either (because B spans don't
				// overlap) and we exit.

				if ((itA == itAE) || (itA->first > x2)) {
					break;
				}

				do {
					x2 = std::max(x2, itA->second);
					++itA;
				} while ((itA != itAE) && (itA->first <= x2));

				// If we run out of B spans or the B span doesn't overlap,
				// then the next A span can't either (because A spans don't
				// overlap) and we exit.

				if ((itB == itBE) || (itB->first + offset1 > x2)) {
					break;
				}
			}

			// Flush span.

			dst.emplace_back(x1, x2);
		}
	}

	// Copy over leftover spans.

	while (itA != itAE) {
		dst.emplace_back(*itA);
		++itA;
	}

	while (itB != itBE) {
		unsigned __int64 x1{ static_cast<unsigned __int64>(itB->first + offset1) };
		unsigned __int64 x2{ static_cast<unsigned __int64>(itB->second + offset2) };
		++itB;
		while ((itB != itBE) && (itB->first + offset1 <= x2)) {
			x2 = std::max(x2, itB->second + offset2);
			++itB;
		}
		dst.emplace_back(x1, x2);
	}
}

[[nodiscard]] bool Rasterizer::CreateWidenedRegion(const int rx, const int ry) {
	int borderX{ rx };
	int borderY{ ry };
	if (m_pOutlineData->mOutline.empty()) {
		return true;
	}

	if (borderX < 0) {
		borderX = 0;
	}
	if (borderY < 0) {
		borderY = 0;
	}

	m_pOutlineData->mWideBorder = std::max(borderX, borderY);

	if (m_pEllipse) {
		CreateWidenedRegionFast(borderY);
	} else if (borderY > 0) {
		// Do a half circle.
		// _OverlapRegion mirrors this so both halves are done.
		for (int dy{ static_cast<int>(-borderY) }; dy <= borderY; ++dy) {
			const int dx{ static_cast<int>(std::lround(std::sqrt(static_cast<float>(borderY * borderY - dy * dy)) * static_cast<float>(borderX) / static_cast<float>(borderY))) };

			_OverlapRegion(m_pOutlineData->mWideOutline, m_pOutlineData->mOutline, dx, dy);
		}
	} else if (borderX > 0) {
		// There are artifacts if we don't make at least two overlaps of the line, even at same Y coord
		_OverlapRegion(m_pOutlineData->mWideOutline, m_pOutlineData->mOutline, borderX, 0);
		_OverlapRegion(m_pOutlineData->mWideOutline, m_pOutlineData->mOutline, borderX, 0);
	} else { // if (borderY == 0 && borderX == 0)
		_OverlapRegion(m_pOutlineData->mWideOutline, m_pOutlineData->mOutline, 0, 0);
	}

	return true;
}

void Rasterizer::CreateWidenedRegionFast(const int ry) {
	CAtlList<CEllipseCenterGroup> centerGroups;
	std::vector<SpanEndPoint> wideSpanEndPoints;

	wideSpanEndPoints.reserve(10);
	m_pOutlineData->mWideOutline.reserve(m_pOutlineData->mOutline.size() + m_pOutlineData->mOutline.size() / 2);

	auto flushLines { [&](int yStart, int yStop, tSpanBuffer & dst) {
		for (int y{ static_cast<int>(yStart) }; y < yStop; ++y) {
			POSITION pos{ centerGroups.GetHeadPosition() };
			while (pos) {
				POSITION curPos{ pos };
				auto& group{ centerGroups.GetNext(pos) };
				group.FlushLine(y, wideSpanEndPoints);
				if (group.IsEmpty()) {
					centerGroups.RemoveAt(curPos);
				}
			}

			if (!wideSpanEndPoints.empty()) {
				ASSERT(wideSpanEndPoints.size() % 2 == 0);
				std::sort(wideSpanEndPoints.begin(), wideSpanEndPoints.end());

				for (auto it{ wideSpanEndPoints.cbegin() }; it != wideSpanEndPoints.cend(); ++it) {
					const int xLeft{ static_cast<int>(it->x) };

					int count{ 1 };
					do {
						++it;
						if (it->bEnd) {
							--count;
						} else {
							++count;
						}
					} while (count > 0);

					const int xRight{ static_cast<int>(it->x) };

					if (xLeft < xRight) {
						dst.emplace_back(static_cast<unsigned __int64>(y) << 32 | xLeft, static_cast<unsigned __int64>(y) << 32 | xRight);
					}
				}

				wideSpanEndPoints.clear();
			}
		}
	}};

	int yPrec{ static_cast<int>(static_cast<unsigned int>(m_pOutlineData->mOutline.front().first >> 32)) };
	POSITION pos{ centerGroups.GetHeadPosition() };
	for (const auto& span : m_pOutlineData->mOutline) {
		const int y{ static_cast<int>(span.first >> 32) };
		const int xLeft{ static_cast<int>(span.first) };
		const int xRight{ static_cast<int>(span.second) };

		if (y != yPrec) {
			flushLines(yPrec - ry, y - ry, m_pOutlineData->mWideOutline);
			yPrec = y;
			pos = centerGroups.GetHeadPosition();
		}

		while (pos) {
			const int position{ static_cast<int>(centerGroups.GetAt(pos).GetRelativePosition(xLeft, y)) };
			if (position == CEllipseCenterGroup::INSIDE) {
				break;
			} else if (position == CEllipseCenterGroup::BEFORE) {
				pos = centerGroups.InsertBefore(pos, CEllipseCenterGroup(m_pEllipse));
				break;
			} else {
				centerGroups.GetNext(pos);
			}
		}
		if (!pos) {
			pos = centerGroups.AddTail(CEllipseCenterGroup(m_pEllipse));
		}
		centerGroups.GetNext(pos).AddSpan(y, xLeft, xRight);
	}
	// Flush the remaining of the lines
	flushLines(yPrec - ry, yPrec + ry + 1, m_pOutlineData->mWideOutline);
}

[[nodiscard]] bool Rasterizer::Rasterize(const int xsub, const int ysub, const int fBlur, const double fGaussianBlur) {
	int xShift{ xsub };
	int yShift{ ysub };
	m_pOverlayData = std::make_shared<COverlayData>();

	if (!m_pOutlineData || (!m_pOutlineData->mWidth) || (!m_pOutlineData->mHeight)) {
		return true;
	}

	xShift &= 7;
	yShift &= 7;

	int width{ static_cast<int>(m_pOutlineData->mWidth + xShift) };
	int height{ static_cast<int>(m_pOutlineData->mHeight) };// + yShift

	m_pOverlayData->mOffsetX = m_pOutlineData->mPathOffsetX - xShift;
	m_pOverlayData->mOffsetY = m_pOutlineData->mPathOffsetY - yShift;

	m_pOutlineData->mWideBorder = (m_pOutlineData->mWideBorder + 7) &~ 7;

	if ((!m_pOutlineData->mWideOutline.empty()) || fBlur || (fGaussianBlur > 0)) {
		int bluradjust{ 0 };
		if (fGaussianBlur > 0) {
			bluradjust += static_cast<int>((fGaussianBlur*3*8 + 0.5))| 1;
		}
		if (fBlur) {
			bluradjust += 8;
		}

		// Expand the buffer a bit when we're blurring, since that can also widen the borders a bit
		bluradjust = (bluradjust+7)&~7;

		width  += 2 * m_pOutlineData->mWideBorder + bluradjust*2;
		height += 2 * m_pOutlineData->mWideBorder + bluradjust*2;

		xShift += m_pOutlineData->mWideBorder + bluradjust;
		yShift += m_pOutlineData->mWideBorder + bluradjust;

		m_pOverlayData->mOffsetX -= m_pOutlineData->mWideBorder + bluradjust;
		m_pOverlayData->mOffsetY -= m_pOutlineData->mWideBorder + bluradjust;
	}

	m_pOverlayData->mOverlayWidth = ((width+7)>>3) + 1;
	// fixed image height
	m_pOverlayData->mOverlayHeight = ((height + 14) >> 3) + 1;
	m_pOverlayData->mOverlayPitch  = (m_pOverlayData->mOverlayWidth + 15) & ~15; // Round the next multiple of 16

	m_pOverlayData->mpOverlayBufferBody	= reinterpret_cast<byte*>(const_cast<void*>(static_cast<const void*>(::_aligned_malloc(m_pOverlayData->mOverlayPitch * m_pOverlayData->mOverlayHeight, 16))));
	m_pOverlayData->mpOverlayBufferBorder = reinterpret_cast<byte*>(const_cast<void*>(static_cast<const void*>(::_aligned_malloc(m_pOverlayData->mOverlayPitch * m_pOverlayData->mOverlayHeight, 16))));
	if ((!m_pOverlayData->mpOverlayBufferBody) || (!m_pOverlayData->mpOverlayBufferBorder)) {
		m_pOverlayData = nullptr;
		return false;
	}

	std::memset(m_pOverlayData->mpOverlayBufferBody, 0, m_pOverlayData->mOverlayPitch * m_pOverlayData->mOverlayHeight);
	std::memset(m_pOverlayData->mpOverlayBufferBorder, 0, m_pOverlayData->mOverlayPitch * m_pOverlayData->mOverlayHeight);

	// Are we doing a border?

	const std::array<tSpanBuffer*, 2U> pOutline{&m_pOutlineData->mOutline, &m_pOutlineData->mWideOutline};

	for (std::ptrdiff_t i{ static_cast<std::ptrdiff_t>(std::size(pOutline)-1) }; i >= 0; --i) {
		auto it{ pOutline[i]->cbegin() };
		const auto itEnd{ pOutline[i]->cend() };
		byte* const buffer{ (i == 0) ? m_pOverlayData->mpOverlayBufferBody : m_pOverlayData->mpOverlayBufferBorder };

		for (; it != itEnd; ++it) {
			const unsigned __int64 f{ static_cast<unsigned __int64>((*it).first) };
			const unsigned int y{ static_cast<unsigned int>((f >> 32) - 0x40000000 + yShift) };
			const unsigned int x1{ static_cast<unsigned int>((f & 0xffffffff) - 0x40000000 + xShift) };

			const unsigned __int64 s{ static_cast<unsigned __int64>((*it).second) };
			const unsigned int x2{ static_cast<unsigned int>((s & 0xffffffff) - 0x40000000 + xShift) };

			if (x2 > x1) {
				unsigned int first{ static_cast<unsigned int>(x1 >> 3) };
				const unsigned int last{ static_cast<unsigned int>((x2-1) >> 3) };
				byte* dst{ buffer + m_pOverlayData->mOverlayPitch * (y >> 3) + first };

				if (first == last) {
					*dst += byte(x2-x1);
				} else {
					*dst += byte(((first+1)<<3) - x1);
					++dst;

					while (++first < last) {
						*dst += 0x08;
						++dst;
					}

					*dst += byte(x2 - (last<<3));
				}
			}
		}
	}

	// Do some gaussian blur magic
	if (fGaussianBlur > 0) {
		GaussianKernel filter(fGaussianBlur);
		if ((m_pOverlayData->mOverlayWidth >= filter.width) && (m_pOverlayData->mOverlayHeight >= filter.width)) {
			const std::size_t pitch{ static_cast<std::size_t>(m_pOverlayData->mOverlayPitch) };

			byte *tmp = reinterpret_cast<byte*>(const_cast<void*>(static_cast<const void*>(::_aligned_malloc(pitch * m_pOverlayData->mOverlayHeight * sizeof(byte), 16))));
			if (!tmp) {
				return false;
			}

			byte* const src{ m_pOutlineData->mWideOutline.empty() ? m_pOverlayData->mpOverlayBufferBody : m_pOverlayData->mpOverlayBufferBorder };

			SeparableFilterX_SSE2(src, tmp, m_pOverlayData->mOverlayWidth, m_pOverlayData->mOverlayHeight, pitch,
								  filter.kernel, filter.width, filter.divisor);
			SeparableFilterY_SSE2(tmp, src, m_pOverlayData->mOverlayWidth, m_pOverlayData->mOverlayHeight, pitch,
								  filter.kernel, filter.width, filter.divisor);

			::_aligned_free(tmp);
		}
	}

	// If we're blurring, do a 3x3 box blur
	// Can't do it on subpictures smaller than 3x3 pixels
	for (int pass{ 0 }; pass < fBlur; ++pass) {
		if ((m_pOverlayData->mOverlayWidth >= 3) && (m_pOverlayData->mOverlayHeight >= 3)) {
			const int pitch{ static_cast<int>(m_pOverlayData->mOverlayPitch) };

			byte* const tmp{ DNew byte[pitch * m_pOverlayData->mOverlayHeight] };
			if (!tmp) {
				return false;
			}

			byte* const buffer{ m_pOutlineData->mWideOutline.empty() ? m_pOverlayData->mpOverlayBufferBody : m_pOverlayData->mpOverlayBufferBorder };
			std::memcpy(tmp, buffer, pitch * m_pOverlayData->mOverlayHeight);

			// This could be done in a separated way and win some speed
			for (std::ptrdiff_t j{ 1 }; j < m_pOverlayData->mOverlayHeight-1; ++j) {
				byte* src{ tmp + pitch*j + 1 };
				byte* dst{ buffer + pitch * j + 1 };

				for (std::ptrdiff_t i{ 1 }; i < m_pOverlayData->mOverlayWidth-1; ++i, ++src, ++dst) {
					*dst = (src[-1-pitch] + (src[-pitch] << 1) + src[+1 - pitch]
							+ (src[-1] << 1) + (src[0] << 2) + (src[+1] << 1)
							+ src[-1 +pitch] + (src[+pitch] << 1) + src[+1 +pitch]) >> 4;
				}
			}

			delete [] tmp;
		}
	}

	return true;
}

namespace
{
	struct C {

		static __forceinline DWORD safe_subtract(const DWORD a, const DWORD b) {
			return a > b ? a - b : 0;
		}

		static __forceinline void pix_mix(DWORD* const dst, const DWORD color, const DWORD alpha) {
			const int ROUNDING_ERR{ static_cast<int>(1 << (6 - 1)) };
			DWORD a{ static_cast<DWORD>((alpha * (color >> 24) + ROUNDING_ERR) >> 6) };
			const DWORD ia{ static_cast<DWORD>(256U - a) };
			a += 1;

			*dst = ((((*dst & 0x00ff00ff) * ia + (color & 0x00ff00ff) * a) & 0xff00ff00) >> 8) |
				   ((((*dst & 0x0000ff00) * ia + (color & 0x0000ff00) * a) & 0x00ff0000) >> 8) |
				   ((((*dst >> 8) & 0x00ff0000) * ia) & 0xff000000);
		}

		static __forceinline void pix_mix(DWORD* const dst, const DWORD color, const DWORD shapealpha, const DWORD clipalpha) {
			const int ROUNDING_ERR{ static_cast<int>(1 << (12 - 1)) };
			DWORD a{ static_cast<DWORD>((shapealpha * clipalpha * (color >> 24) + ROUNDING_ERR) >> 12) };
			const DWORD ia{ static_cast<DWORD>(256U - a) };
			a += 1;

			*dst = ((((*dst & 0x00ff00ff) * ia + (color & 0x00ff00ff) * a) & 0xff00ff00) >> 8) |
				   ((((*dst & 0x0000ff00) * ia + (color & 0x0000ff00) * a) & 0x00ff0000) >> 8) |
				   ((((*dst >> 8) & 0x00ff0000) * ia) & 0xff000000);
		}

		template <typename... Args>
		static __forceinline void pix_mix_row(BYTE* const __restrict dst, const BYTE* const __restrict alpha, const int w, const DWORD color,
											  Args... args) {
			DWORD* __restrict dst_w = reinterpret_cast<DWORD* __restrict>(dst);
			for (int wt{ 0 }; wt < w; ++wt) {
				pix_mix(&dst_w[wt], color, alpha[wt], args[wt]...);
			}
		}

		template <typename... Args>
		static __forceinline void pix_mix_row(BYTE* const __restrict dst, const BYTE alpha, const int w, const DWORD color, Args... args) {
			DWORD* __restrict dst_w = reinterpret_cast<DWORD* __restrict>(dst);
			for (int wt{ 0 }; wt < w; ++wt) {
				pix_mix(&dst_w[wt], color, alpha, args[wt]...);
			}
		}

		static __forceinline void pix_mix(DWORD* const __restrict dst, const DWORD color, const DWORD border, [[maybe_unused]] const DWORD alpha, const DWORD body) {
			pix_mix(dst, color, safe_subtract(border, body));
		}

		static __forceinline void pix_mix(DWORD* const __restrict dst, const DWORD color, const DWORD border, [[maybe_unused]] const DWORD alpha, const DWORD body,
										  const DWORD clipalpha) {
			pix_mix(dst, color, safe_subtract(border, body), clipalpha);
		}
	};

	struct SSE2 {

		static __forceinline DWORD safe_subtract(const DWORD a, const DWORD b) {
			__m128i ap{ _mm_cvtsi32_si128(a) };
			__m128i bp{ _mm_cvtsi32_si128(b) };
			__m128i rp{ _mm_subs_epu16(ap, bp) };

			return static_cast<DWORD>(_mm_cvtsi128_si32(rp));
		}

		// Calculate alpha value SSE2
		static __forceinline __m128i calc_alpha_value(const __m128i alpha, const DWORD color, [[maybe_unused]] const std::size_t unusedIndex) {
			const int ROUNDING_ERR{ static_cast<int>(1 << (6 - 1)) };

			const __m128i zero{ _mm_setzero_si128() };
			const __m128i color_alpha_128{ _mm_set1_epi16(color >> 24) };
			const __m128i round_err_128{ _mm_set1_epi16(ROUNDING_ERR) };

			__m128i srchi{ alpha };
			__m128i packed{ alpha };
			packed = _mm_unpacklo_epi8(packed, zero);
			srchi = _mm_unpackhi_epi8(srchi, zero);
			packed = _mm_mullo_epi16(packed, color_alpha_128);
			srchi = _mm_mullo_epi16(srchi, color_alpha_128);
			packed = _mm_adds_epu16(packed, round_err_128);
			packed = _mm_srli_epi16(packed, 6);
			srchi = _mm_adds_epu16(srchi, round_err_128);
			srchi = _mm_srli_epi16(srchi, 6);
			packed = _mm_packus_epi16(packed, srchi);

			return packed;
		}

		static __forceinline __m128i calc_alpha_value(const __m128i border, const DWORD color, [[maybe_unused]] const BYTE* const __restrict unusedAm,
													  const BYTE* const __restrict body, const std::size_t i) {
			return calc_alpha_value(_mm_subs_epu8(border, _mm_loadu_si128(reinterpret_cast<const __m128i*>(body + i))),
									color, 0);
		}

		static __forceinline __m128i calc_alpha_value(const __m128i alpha, const DWORD color, const BYTE* const __restrict am, const std::size_t i) {
			const int ROUNDING_ERR{ static_cast<int>(1 << (12 - 1)) };

			const __m128i color_alpha_128{ _mm_set1_epi16(color >> 24) };
			const __m128i round_err_128{ _mm_set1_epi16(ROUNDING_ERR >> 8) };

			const __m128i zero{ _mm_setzero_si128() };

			__m128i mask{ _mm_loadu_si128(reinterpret_cast<const __m128i*>(am + i)) };
			__m128i src1hi{ alpha };
			__m128i packed{ alpha };
			__m128i maskhi{ mask };

			packed = _mm_unpacklo_epi8(packed, zero);
			src1hi = _mm_unpackhi_epi8(src1hi, zero);
			mask = _mm_unpacklo_epi8(zero, mask);
			maskhi = _mm_unpackhi_epi8(zero, maskhi);
			packed = _mm_mullo_epi16(packed, color_alpha_128);
			src1hi = _mm_mullo_epi16(src1hi, color_alpha_128);
			packed = _mm_mulhi_epu16(packed, mask);
			src1hi = _mm_mulhi_epu16(src1hi, maskhi);
			packed = _mm_adds_epu16(packed, round_err_128);
			src1hi = _mm_adds_epu16(src1hi, round_err_128);
			packed = _mm_srli_epi16(packed, 12 + 8 - 16);
			src1hi = _mm_srli_epi16(src1hi, 12 + 8 - 16);
			packed = _mm_packus_epi16(packed, src1hi);

			return packed;
		}

		static __forceinline __m128i calc_alpha_value(const __m128i border, const DWORD color, [[maybe_unused]] const BYTE* const __restrict unusedAm,
													  const BYTE* const __restrict body, const BYTE* const __restrict am, const std::size_t i) {
			return calc_alpha_value(_mm_subs_epu8(border, _mm_loadu_si128(reinterpret_cast<const __m128i*>(body + i))),
									color, am, i);
		}

		static __forceinline void pix_mix(DWORD* const __restrict dst, const DWORD color, const DWORD alpha) {
			const int ROUNDING_ERR{ static_cast<int>(1 << (6 - 1)) };
			const DWORD mixedAlpha{ static_cast<DWORD>(((alpha * (color >> 24) + ROUNDING_ERR) >> 6) & 0xff) };
			const DWORD rgb{ color & 0xffffff };

			__m128i zero{ _mm_setzero_si128() };
			__m128i a{ _mm_set1_epi32(((mixedAlpha + 1) << 16) | (0x100 - mixedAlpha)) };
			__m128i d{ _mm_unpacklo_epi8(_mm_cvtsi32_si128(*dst), zero) };
			__m128i s{ _mm_unpacklo_epi8(_mm_cvtsi32_si128(rgb), zero) };
			__m128i r{ _mm_unpacklo_epi16(d, s) };

			r = _mm_madd_epi16(r, a);
			r = _mm_srli_epi32(r, 8);
			r = _mm_packs_epi32(r, r);
			r = _mm_packus_epi16(r, r);

			*dst = static_cast<DWORD>(_mm_cvtsi128_si32(r));
		}

		static __forceinline void pix_mix(DWORD* const __restrict dst, const DWORD color, const DWORD shapealpha, const DWORD clipalpha) {
			const int ROUNDING_ERR{ static_cast<int>(1 << (12 - 1)) };
			const DWORD alpha{ static_cast<DWORD>(((shapealpha * clipalpha * (color >> 24) + ROUNDING_ERR) >> 12) & 0xff) };
			const DWORD rgb{ color & 0xffffff };

			__m128i zero{ _mm_setzero_si128() };
			__m128i a{ _mm_set1_epi32(((alpha + 1) << 16) | (0x100 - alpha)) };
			__m128i d{ _mm_unpacklo_epi8(_mm_cvtsi32_si128(*dst), zero) };
			__m128i s{ _mm_unpacklo_epi8(_mm_cvtsi32_si128(rgb), zero) };
			__m128i r{ _mm_unpacklo_epi16(d, s) };

			r = _mm_madd_epi16(r, a);
			r = _mm_srli_epi32(r, 8);
			r = _mm_packs_epi32(r, r);
			r = _mm_packus_epi16(r, r);

			*dst = static_cast<DWORD>(_mm_cvtsi128_si32(r));
		}

		static __forceinline void pix_mix(DWORD* const __restrict dst, const DWORD color, const DWORD border, [[maybe_unused]] const DWORD alpha, const DWORD body) {
			pix_mix(dst, color, safe_subtract(border, body));
		}

		static __forceinline void pix_mix(DWORD* const __restrict dst, const DWORD color, const DWORD border, [[maybe_unused]] const DWORD alpha, const DWORD body,
										  const DWORD clipalpha) {
			pix_mix(dst, color, safe_subtract(border, body), clipalpha);
		}

		static __forceinline __m128i pix_mix_row(const __m128i& dst, const __m128i& c_r, const __m128i& c_g,
												 const __m128i& c_b, const __m128i& a) {
			__m128i d_a, d_r, d_g, d_b;

			d_a = _mm_srli_epi32(dst, 24);

			d_r = _mm_slli_epi32(dst, 8);
			d_r = _mm_srli_epi32(d_r, 24);

			d_g = _mm_slli_epi32(dst, 16);
			d_g = _mm_srli_epi32(d_g, 24);

			d_b = _mm_slli_epi32(dst, 24);
			d_b = _mm_srli_epi32(d_b, 24);

			d_r = _mm_or_si128(d_r, c_r);
			d_g = _mm_or_si128(d_g, c_g);
			d_b = _mm_or_si128(d_b, c_b);

			d_a = _mm_mullo_epi16(d_a, a);
			d_r = _mm_madd_epi16(d_r, a);
			d_g = _mm_madd_epi16(d_g, a);
			d_b = _mm_madd_epi16(d_b, a);

			d_a = _mm_srli_epi32(d_a, 8);
			d_r = _mm_srli_epi32(d_r, 8);
			d_g = _mm_srli_epi32(d_g, 8);
			d_b = _mm_srli_epi32(d_b, 8);

			d_a = _mm_slli_epi32(d_a, 24);
			d_r = _mm_slli_epi32(d_r, 16);
			d_g = _mm_slli_epi32(d_g, 8);

			d_b = _mm_or_si128(d_b, d_g);
			d_b = _mm_or_si128(d_b, d_r);

			return _mm_or_si128(d_b, d_a);
		}

		template <typename... Args>
		static __forceinline void pix_mix_row(BYTE* const __restrict dst, const BYTE* const __restrict alpha, const int w, const DWORD color,
											  Args... args) {
			BYTE* dstPtr{ dst };
			const BYTE* alphaPtr{ alpha };
			const __m128i c_r{ _mm_set1_epi32((color & 0xFF0000)) };
			const __m128i c_g{ _mm_set1_epi32((color & 0xFF00) << 8) };
			const __m128i c_b{ _mm_set1_epi32((color & 0xFF) << 16) };

			const __m128i zero{ _mm_setzero_si128() };
			const __m128i ones{ _mm_set1_epi16(0x1) };

			const BYTE* const alpha_end0{ alphaPtr + (w & ~15) };
			const BYTE* const alpha_end{ alphaPtr + w };

			int i{ 0 };
			for (; alphaPtr < alpha_end0; alphaPtr += 16, dstPtr += 16 * 4, i += 16) {
				__m128i a{ _mm_loadu_si128(reinterpret_cast<const __m128i*>(alphaPtr)) };
				__m128i d1{ _mm_loadu_si128(reinterpret_cast<const __m128i*>(dstPtr)) };
				__m128i d2{ _mm_loadu_si128(reinterpret_cast<const __m128i*>(dstPtr + 16)) };
				__m128i d3{ _mm_loadu_si128(reinterpret_cast<const __m128i*>(dstPtr + 32)) };
				__m128i d4{ _mm_loadu_si128(reinterpret_cast<const __m128i*>(dstPtr + 48)) };

				a = calc_alpha_value(a, color, args..., i);
				__m128i ra{ _mm_cmpeq_epi32(zero, zero) };
				ra = _mm_xor_si128(ra, a);
				__m128i a1{ _mm_unpacklo_epi8(ra, a) };
				__m128i a2{ _mm_unpackhi_epi8(a1, zero) };
				a1 = _mm_unpacklo_epi8(a1, zero);
				a1 = _mm_add_epi16(a1, ones);
				a2 = _mm_add_epi16(a2, ones);

				__m128i a3{ _mm_unpackhi_epi8(ra, a) };
				__m128i a4{ _mm_unpackhi_epi8(a3, zero) };
				a3 = _mm_unpacklo_epi8(a3, zero);
				a3 = _mm_add_epi16(a3, ones);
				a4 = _mm_add_epi16(a4, ones);

				d1 = pix_mix_row(d1, c_r, c_g, c_b, a1);
				d2 = pix_mix_row(d2, c_r, c_g, c_b, a2);
				d3 = pix_mix_row(d3, c_r, c_g, c_b, a3);
				d4 = pix_mix_row(d4, c_r, c_g, c_b, a4);

				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr), d1);
				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr + 16), d2);
				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr + 32), d3);
				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr + 48), d4);
			}
			DWORD* dst_w{ reinterpret_cast<DWORD*>(dstPtr) };
			for (; alphaPtr < alpha_end; ++alphaPtr, ++dst_w, ++i) {
				pix_mix(dst_w, color, *alphaPtr, args[i]...);
			}
		}

		template <typename... Args>
		static __forceinline void pix_mix_row(BYTE* const dst, const BYTE alpha, const int w, const DWORD color, Args... args) {
			BYTE* dstPtr{ dst };
			const __m128i c_r{ _mm_set1_epi32((color & 0xFF0000)) };
			const __m128i c_g{ _mm_set1_epi32((color & 0xFF00) << 8) };
			const __m128i c_b{ _mm_set1_epi32((color & 0xFF) << 16) };

			const int ROUNDING_ERR{ static_cast<int>(1 << (6 - 1)) };
			const DWORD a_{ static_cast<DWORD>((alpha * (color >> 24) + ROUNDING_ERR) >> 6) };
			const __m128i a{ _mm_set1_epi32(((a_ + 1) << 16) | (0x100 - a_)) };

			const BYTE* const dst_end0{ dstPtr + ((4 * w) & ~63) };
			const BYTE* const dst_end{ dstPtr + 4 * w };
			for (; dstPtr < dst_end0; dstPtr += 16 * 4) {
				__m128i d1{ _mm_loadu_si128(reinterpret_cast<const __m128i*>(dstPtr)) };
				__m128i d2{ _mm_loadu_si128(reinterpret_cast<const __m128i*>(dstPtr + 16)) };
				__m128i d3{ _mm_loadu_si128(reinterpret_cast<const __m128i*>(dstPtr + 32)) };
				__m128i d4{ _mm_loadu_si128(reinterpret_cast<const __m128i*>(dstPtr + 48)) };

				d1 = pix_mix_row(d1, c_r, c_g, c_b, a);
				d2 = pix_mix_row(d2, c_r, c_g, c_b, a);
				d3 = pix_mix_row(d3, c_r, c_g, c_b, a);
				d4 = pix_mix_row(d4, c_r, c_g, c_b, a);

				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr), d1);
				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr + 16), d2);
				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr + 32), d3);
				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr + 48), d4);
			}
			for (; dstPtr < dst_end; dstPtr += 4) {
				pix_mix(reinterpret_cast<DWORD*>(dstPtr), color, alpha, args...);
			}
		}
	};

	struct AVX2 {

		// Calculate alpha value AVX2
		static __forceinline __m256i __vectorcall calc_alpha_value(const __m256i alpha, const DWORD color, [[maybe_unused]] const std::size_t unusedIndex) {
			const int ROUNDING_ERR{ static_cast<int>(1 << (6 - 1)) };

			const __m256i zero{ _mm256_setzero_si256() };
			const __m256i color_alpha_128{ _mm256_set1_epi16(color >> 24) };
			const __m256i round_err_128{ _mm256_set1_epi16(ROUNDING_ERR) };

			__m256i srchi{ alpha };
			__m256i packed{ alpha };
			packed = _mm256_unpacklo_epi8(packed, zero);
			srchi = _mm256_unpackhi_epi8(srchi, zero);
			packed = _mm256_mullo_epi16(packed, color_alpha_128);
			srchi = _mm256_mullo_epi16(srchi, color_alpha_128);
			packed = _mm256_adds_epu16(packed, round_err_128);
			packed = _mm256_srli_epi16(packed, 6);
			srchi = _mm256_adds_epu16(srchi, round_err_128);
			srchi = _mm256_srli_epi16(srchi, 6);
			packed = _mm256_packus_epi16(packed, srchi);

			return packed;
		}

		static __forceinline __m256i calc_alpha_value(const __m256i border, const DWORD color, [[maybe_unused]] const BYTE* const __restrict unusedAm,
													  const BYTE* const __restrict body, const std::size_t i) {
			return calc_alpha_value(_mm256_subs_epu8(border, _mm256_lddqu_si256(reinterpret_cast<const __m256i*>(body + i))),
									color, 0);
		}

		static __forceinline __m256i calc_alpha_value(const __m256i alpha, const DWORD color, const BYTE* const __restrict am, const std::size_t i) {
			const int ROUNDING_ERR{ static_cast<int>(1 << (12 - 1)) };

			const __m256i color_alpha_128{ _mm256_set1_epi16(color >> 24) };
			const __m256i round_err_128{ _mm256_set1_epi16(ROUNDING_ERR >> 8) };

			const __m256i zero{ _mm256_setzero_si256() };

			__m256i mask{ _mm256_lddqu_si256(reinterpret_cast<const __m256i*>(am + i)) };
			__m256i src1hi{ alpha };
			__m256i packed{ alpha };
			__m256i maskhi{ mask };

			packed = _mm256_unpacklo_epi8(packed, zero);
			src1hi = _mm256_unpackhi_epi8(src1hi, zero);
			mask = _mm256_unpacklo_epi8(zero, mask);
			maskhi = _mm256_unpackhi_epi8(zero, maskhi);
			packed = _mm256_mullo_epi16(packed, color_alpha_128);
			src1hi = _mm256_mullo_epi16(src1hi, color_alpha_128);
			packed = _mm256_mulhi_epu16(packed, mask);
			src1hi = _mm256_mulhi_epu16(src1hi, maskhi);
			packed = _mm256_adds_epu16(packed, round_err_128);
			src1hi = _mm256_adds_epu16(src1hi, round_err_128);
			packed = _mm256_srli_epi16(packed, 12 + 8 - 16);
			src1hi = _mm256_srli_epi16(src1hi, 12 + 8 - 16);
			packed = _mm256_packus_epi16(packed, src1hi);

			return packed;
		}

		static __forceinline __m256i calc_alpha_value(const __m256i border, const DWORD color, [[maybe_unused]] const BYTE* const __restrict unusedAm,
													  const BYTE* const __restrict body, const BYTE* const __restrict am,
													  const std::size_t i) {
			return calc_alpha_value(_mm256_subs_epu8(border, _mm256_lddqu_si256(reinterpret_cast<const __m256i*>(body + i))),
									color, am, i);
		}

		static __forceinline __m256i pix_mix_row(const __m256i& dst, const __m256i& c_r, const __m256i& c_g,
												 const __m256i& c_b, const __m256i& a) {
			__m256i d_a, d_r, d_g, d_b;

			d_a = _mm256_srli_epi32(dst, 24);

			d_r = _mm256_slli_epi32(dst, 8);
			d_r = _mm256_srli_epi32(d_r, 24);

			d_g = _mm256_slli_epi32(dst, 16);
			d_g = _mm256_srli_epi32(d_g, 24);

			d_b = _mm256_slli_epi32(dst, 24);
			d_b = _mm256_srli_epi32(d_b, 24);

			d_r = _mm256_or_si256(d_r, c_r);
			d_g = _mm256_or_si256(d_g, c_g);
			d_b = _mm256_or_si256(d_b, c_b);

			d_a = _mm256_mullo_epi16(d_a, a);
			d_r = _mm256_madd_epi16(d_r, a);
			d_g = _mm256_madd_epi16(d_g, a);
			d_b = _mm256_madd_epi16(d_b, a);

			d_a = _mm256_srli_epi32(d_a, 8);
			d_r = _mm256_srli_epi32(d_r, 8);
			d_g = _mm256_srli_epi32(d_g, 8);
			d_b = _mm256_srli_epi32(d_b, 8);

			d_a = _mm256_slli_epi32(d_a, 24);
			d_r = _mm256_slli_epi32(d_r, 16);
			d_g = _mm256_slli_epi32(d_g, 8);

			d_b = _mm256_or_si256(d_b, d_g);
			d_b = _mm256_or_si256(d_b, d_r);

			return _mm256_or_si256(d_b, d_a);
		}

		template <typename... Args>
		static __forceinline void pix_mix_row(BYTE* const __restrict dst, const BYTE* const __restrict alpha, const int w, const DWORD color,
											  Args... args) {
			BYTE* dstPtr{ dst };
			const BYTE* alphaPtr{ alpha };
			const __m256i c_r{ _mm256_set1_epi32((color & 0xFF0000)) };
			const __m256i c_g{ _mm256_set1_epi32((color & 0xFF00) << 8) };
			const __m256i c_b{ _mm256_set1_epi32((color & 0xFF) << 16) };

			const __m256i zero{ _mm256_setzero_si256() };
			const __m256i ones{ _mm256_set1_epi16(1) };

			const BYTE* const alpha_end0{ alphaPtr + (w & ~31) };
			const BYTE* const alpha_end1{ alphaPtr + (w & ~15) };
			const BYTE* const alpha_end{ alphaPtr + w };

			const __m256i perm_mask{ _mm256_set_epi32(7, 3, 5, 1, 6, 2, 4, 0) };

			int i{ 0 };
			for (; alphaPtr < alpha_end0; alphaPtr += 32, dstPtr += 32 * 4, i += 32) {
				// TODO: Refactor memory allocation and use aligned loads
				__m256i a{ _mm256_lddqu_si256(reinterpret_cast<const __m256i*>(alphaPtr)) };

				__m256i d1{ _mm256_lddqu_si256(reinterpret_cast<const __m256i*>(dstPtr)) };
				__m256i d2{ _mm256_lddqu_si256(reinterpret_cast<const __m256i*>(dstPtr + 32)) };
				__m256i d3{ _mm256_lddqu_si256(reinterpret_cast<const __m256i*>(dstPtr + 64)) };
				__m256i d4{ _mm256_lddqu_si256(reinterpret_cast<const __m256i*>(dstPtr + 96)) };

				a = calc_alpha_value(a, color, args..., i);
				a = _mm256_permutevar8x32_epi32(a, perm_mask);

				__m256i ra{ _mm256_cmpeq_epi32(zero, zero) };
				ra = _mm256_xor_si256(ra, a);

				__m256i a1{ _mm256_unpacklo_epi8(ra, a) };
				__m256i a2{ _mm256_unpackhi_epi8(ra, a) };

				__m256i a3{ _mm256_unpackhi_epi8(a1, zero) };
				a1 = _mm256_unpacklo_epi8(a1, zero);

				__m256i a4{ _mm256_unpackhi_epi8(a2, zero) };
				a2 = _mm256_unpacklo_epi8(a2, zero);

				a1 = _mm256_add_epi16(a1, ones);
				a3 = _mm256_add_epi16(a3, ones);

				a2 = _mm256_add_epi16(a2, ones);
				a4 = _mm256_add_epi16(a4, ones);

				d1 = pix_mix_row(d1, c_r, c_g, c_b, a1);
				d2 = pix_mix_row(d2, c_r, c_g, c_b, a2);
				d3 = pix_mix_row(d3, c_r, c_g, c_b, a3);
				d4 = pix_mix_row(d4, c_r, c_g, c_b, a4);

				_mm256_storeu_si256(reinterpret_cast<__m256i*>(dstPtr), d1);
				_mm256_storeu_si256(reinterpret_cast<__m256i*>(dstPtr + 32), d2);
				_mm256_storeu_si256(reinterpret_cast<__m256i*>(dstPtr + 64), d3);
				_mm256_storeu_si256(reinterpret_cast<__m256i*>(dstPtr + 96), d4);
			}

			// Zero upper halves of YMM registers to avoid AVX/SSE translation penalties
			_mm256_zeroupper();

			// We could compute tail with masked loads/stores, but they are expensive, so it is better to do 128-bit vectors
			// instead
			// for (; alphaPtr < alpha_end1 - 16; alphaPtr += 16, dstPtr += 16 * 4, i += 16) {
			if (alpha_end0 != alpha_end1) {
				const auto zero_low{ _mm256_castsi256_si128(zero) };
				const auto ones_low{ _mm256_castsi256_si128(ones) };

				__m128i a{ _mm_lddqu_si128(reinterpret_cast<const __m128i*>(alphaPtr)) };
				__m128i d1{ _mm_lddqu_si128(reinterpret_cast<const __m128i*>(dstPtr)) };
				__m128i d2{ _mm_lddqu_si128(reinterpret_cast<const __m128i*>(dstPtr + 16)) };
				__m128i d3{ _mm_lddqu_si128(reinterpret_cast<const __m128i*>(dstPtr + 32)) };
				__m128i d4{ _mm_lddqu_si128(reinterpret_cast<const __m128i*>(dstPtr + 48)) };

				a = SSE2::calc_alpha_value(a, color, args..., i);
				__m128i ra{ _mm_cmpeq_epi32(zero_low, zero_low) };
				ra = _mm_xor_si128(ra, a);
				__m128i a1{ _mm_unpacklo_epi8(ra, a) };
				__m128i a2{ _mm_unpackhi_epi8(a1, zero_low) };
				a1 = _mm_unpacklo_epi8(a1, zero_low);
				a1 = _mm_add_epi16(a1, ones_low);
				a2 = _mm_add_epi16(a2, ones_low);

				__m128i a3{ _mm_unpackhi_epi8(ra, a) };
				__m128i a4{ _mm_unpackhi_epi8(a3, zero_low) };
				a3 = _mm_unpacklo_epi8(a3, zero_low);
				a3 = _mm_add_epi16(a3, ones_low);
				a4 = _mm_add_epi16(a4, ones_low);

				const auto c_r_low{ _mm256_castsi256_si128(c_r) };
				const auto c_g_low{ _mm256_castsi256_si128(c_g) };
				const auto c_b_low{ _mm256_castsi256_si128(c_b) };

				d1 = SSE2::pix_mix_row(d1, c_r_low, c_g_low, c_b_low, a1);
				d2 = SSE2::pix_mix_row(d2, c_r_low, c_g_low, c_b_low, a2);
				d3 = SSE2::pix_mix_row(d3, c_r_low, c_g_low, c_b_low, a3);
				d4 = SSE2::pix_mix_row(d4, c_r_low, c_g_low, c_b_low, a4);

				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr), d1);
				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr + 16), d2);
				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr + 32), d3);
				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr + 48), d4);

				alphaPtr += 16, dstPtr += 16 * 4, i += 16;
			}

			DWORD* dst_w{ reinterpret_cast<DWORD*>(dstPtr) };
			for (; alphaPtr < alpha_end; ++alphaPtr, ++dst_w, ++i) {
				SSE2::pix_mix(dst_w, color, *alphaPtr, args[i]...);
			}
		}

		template <typename... Args>
		static __forceinline void pix_mix_row(BYTE* const dst, const BYTE alpha, const int w, const DWORD color, Args... args) {
			BYTE* dstPtr{ dst };
			const __m256i c_r{ _mm256_set1_epi32((color & 0xFF0000)) };
			const __m256i c_g{ _mm256_set1_epi32((color & 0xFF00) << 8) };
			const __m256i c_b{ _mm256_set1_epi32((color & 0xFF) << 16) };

			const int ROUNDING_ERR{ static_cast<int>(1 << (6 - 1)) };
			const DWORD a_{ static_cast<DWORD>((alpha * (color >> 24) + ROUNDING_ERR) >> 6) };
			const __m256i a{ _mm256_set1_epi32(((a_ + 1) << 16) | (0x100 - a_)) };

			const BYTE* const dst_end0{ dstPtr + ((4 * w) & ~127) };
			const BYTE* const dst_end{ dstPtr + 4 * w };
			for (; dstPtr < dst_end0; dstPtr += 32 * 4) {
				__m256i d1{ _mm256_lddqu_si256(reinterpret_cast<const __m256i*>(dstPtr)) };
				__m256i d2{ _mm256_lddqu_si256(reinterpret_cast<const __m256i*>(dstPtr + 32)) };
				__m256i d3{ _mm256_lddqu_si256(reinterpret_cast<const __m256i*>(dstPtr + 64)) };
				__m256i d4{ _mm256_lddqu_si256(reinterpret_cast<const __m256i*>(dstPtr + 96)) };

				d1 = pix_mix_row(d1, c_r, c_g, c_b, a);
				d2 = pix_mix_row(d2, c_r, c_g, c_b, a);
				d3 = pix_mix_row(d3, c_r, c_g, c_b, a);
				d4 = pix_mix_row(d4, c_r, c_g, c_b, a);

				_mm256_storeu_si256(reinterpret_cast<__m256i*>(dstPtr), d1);
				_mm256_storeu_si256(reinterpret_cast<__m256i*>(dstPtr + 32), d2);
				_mm256_storeu_si256(reinterpret_cast<__m256i*>(dstPtr + 64), d3);
				_mm256_storeu_si256(reinterpret_cast<__m256i*>(dstPtr + 96), d4);
			}

			// Zero upper halves of YMM registers to avoid AVX/SSE translation penalties
			_mm256_zeroupper();

			if (dst_end - dst_end0 >= 16 * 4) {
				__m128i d1{ _mm_loadu_si128(reinterpret_cast<const __m128i*>(dstPtr)) };
				__m128i d2{ _mm_loadu_si128(reinterpret_cast<const __m128i*>(dstPtr + 16)) };
				__m128i d3{ _mm_loadu_si128(reinterpret_cast<const __m128i*>(dstPtr + 32)) };
				__m128i d4{ _mm_loadu_si128(reinterpret_cast<const __m128i*>(dstPtr + 48)) };

				const auto c_r_low{ _mm256_castsi256_si128(c_r) };
				const auto c_g_low{ _mm256_castsi256_si128(c_g) };
				const auto c_b_low{ _mm256_castsi256_si128(c_b) };
				const auto a_low{ _mm256_castsi256_si128(a) };

				d1 = SSE2::pix_mix_row(d1, c_r_low, c_g_low, c_b_low, a_low);
				d2 = SSE2::pix_mix_row(d2, c_r_low, c_g_low, c_b_low, a_low);
				d3 = SSE2::pix_mix_row(d3, c_r_low, c_g_low, c_b_low, a_low);
				d4 = SSE2::pix_mix_row(d4, c_r_low, c_g_low, c_b_low, a_low);

				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr), d1);
				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr + 16), d2);
				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr + 32), d3);
				_mm_storeu_si128(reinterpret_cast<__m128i*>(dstPtr + 48), d4);

				dstPtr += 4 * 16;
			}

			for (; dstPtr < dst_end; dstPtr += 4) {
				SSE2::pix_mix(reinterpret_cast<DWORD*>(dstPtr), color, alpha, args...);
			}
		}
	};

	///////////////////////////////////////////////////////////////////////////

	// Draw single color fill or shadow
	template <typename VER>
	void DrawInternal(BYTE* const __restrict dst, const int pitch, const BYTE* const __restrict alpha, const int overlay_pitch, const int width,
					  const int height, const DWORD* const __restrict switchpts){
		BYTE* dstPtr{ dst };
		const BYTE* alphaPtr{ alpha };
		int remaining{ height };
		// The <<6 is due to pixmix expecting the alpha parameter to be
		// the multiplication of two 6-bit unsigned numbers but we
		// only have one here. (No alpha mask.)
		while (remaining--) {
			VER::pix_mix_row(dstPtr, alphaPtr, width, switchpts[0]);
			alphaPtr += overlay_pitch;
			dstPtr += pitch;
		}
	}

	// Draw single color border
	template <typename VER>
	void DrawInternal(BYTE* const __restrict dst, const int pitch, const BYTE* const __restrict alpha, const int overlay_pitch, const int width,
					  const int height, const DWORD* const __restrict switchpts, const BYTE* const __restrict srcBorder,
					  const BYTE* const __restrict srcBody){
		BYTE* dstPtr{ dst };
		const BYTE* alphaPtr{ alpha };
		const BYTE* srcBodyPtr{ srcBody };
		int remaining{ height };
		// src contains two different bitmaps, interlaced per pixel.
		// The first stored is the fill, the second is the widened
		// fill region created by CreateWidenedRegion().
		// Since we're drawing only the border, we must obtain that
		// by subtracting the fill from the widened region. The
		// subtraction must be saturating since the widened region
		// pixel value can be smaller than the fill value.
		// This happens when blur edges is used.

		while (remaining--) {
			VER::pix_mix_row(dstPtr, alphaPtr, width, switchpts[0], srcBorder, srcBodyPtr);
			srcBodyPtr += overlay_pitch;
			alphaPtr += overlay_pitch;
			dstPtr += pitch;
		}
	}

	// Draw multi color fill or shadow
	template <typename VER>
	void DrawInternal(BYTE* const __restrict dst, const int pitch, const BYTE* const __restrict alpha, const int overlay_pitch, const int width,
					  const int height, const DWORD* const __restrict switchpts, const int xo){
		BYTE* dstPtr{ dst };
		const BYTE* alphaPtr{ alpha };
		int remaining{ height };
		// xo is the offset (usually negative) we have moved into the image
		// So if we have passed the switchpoint (?) switch to another color
		// (So switchpts stores both colours *and* coordinates?)
		const int len{ static_cast<int>(std::max(0, std::min(static_cast<int>(switchpts[3]) - xo, width))) };
		const int len1{ static_cast<int>(width - len) };
		const int len_bytes{ static_cast<int>(len * sizeof(DWORD)) };

		while (remaining--) {
			VER::pix_mix_row(dstPtr, alphaPtr, len, switchpts[0]);
			dstPtr += len_bytes;
			alphaPtr += len;
			VER::pix_mix_row(dstPtr, alphaPtr, len1, switchpts[2]);
			dstPtr += pitch - len_bytes;
			alphaPtr += overlay_pitch - len;
		}
	}

	// Draw multi color border
	template <typename VER>
	void DrawInternal(BYTE* const __restrict dst, const int pitch, const BYTE* const __restrict alpha, const int overlay_pitch, const int width,
					  const int height, const DWORD* const __restrict switchpts, const BYTE* const __restrict srcBorder,
					  const BYTE* const __restrict srcBody, const int xo){
		BYTE* dstPtr{ dst };
		const BYTE* alphaPtr{ alpha };
		int remaining{ height };
		const int len{ static_cast<int>(std::max(0, std::min(static_cast<int>(switchpts[3]) - xo, width))) };
		const int len1{ static_cast<int>(width - len) };
		const int len_bytes{ static_cast<int>(len * sizeof(DWORD)) };

		while (remaining--) {
			VER::pix_mix_row(dstPtr, alphaPtr, len, switchpts[0], srcBorder, srcBody);
			dstPtr += len_bytes;
			alphaPtr += len;
			VER::pix_mix_row(dstPtr, alphaPtr, len1, switchpts[2], srcBorder, srcBody);
			dstPtr += pitch - len_bytes;
			alphaPtr += overlay_pitch - len;
		}
	}

	// Draw single color border with alpha mask
	template <typename VER>
	void DrawInternal(BYTE* const __restrict dst, const int pitch, const BYTE* const __restrict alpha, const int overlay_pitch, const int width,
					  const int height, const DWORD* const __restrict switchpts, const BYTE* const __restrict srcBorder,
					  const BYTE* const __restrict srcBody, const BYTE* const __restrict alpha_mask, const int alpha_pitch){
		BYTE* dstPtr{ dst };
		const BYTE* alphaPtr{ alpha };
		const BYTE* srcBodyPtr{ srcBody };
		const BYTE* alpha_maskPtr{ alpha_mask };
		int remaining{ height };
		while (remaining--) {
			VER::pix_mix_row(dstPtr, alphaPtr, width, switchpts[0], srcBorder, srcBodyPtr, alpha_maskPtr);
			alpha_maskPtr += alpha_pitch;
			srcBodyPtr += overlay_pitch;
			alphaPtr += overlay_pitch;
			dstPtr += pitch;
		}
	}

	// Draw single color fill or shadow with alpha mask
	template <typename VER>
	void DrawInternal(BYTE* const __restrict dst, const int pitch, const BYTE* const __restrict alpha, const int overlay_pitch, const int width,
					  const int height, const DWORD* const __restrict switchpts, const BYTE* const __restrict alpha_mask,
					  const int alpha_pitch){
		BYTE* dstPtr{ dst };
		const BYTE* alphaPtr{ alpha };
		const BYTE* alpha_maskPtr{ alpha_mask };
		int remaining{ height };
		// Both s and am contain 6-bit bitmaps of two different
		// alpha masks; s is the subtitle shape and am is the
		// clipping mask.
		// Multiplying them together yields a 12-bit number.
		// I think some imprecision is introduced here??
		while (remaining--) {
			VER::pix_mix_row(dstPtr, alphaPtr, width, switchpts[0], alpha_maskPtr);
			alpha_maskPtr += alpha_pitch;
			alphaPtr += overlay_pitch;
			dstPtr += pitch;
		}
	}

	// Draw multi color border with alpha mask
	template <typename VER>
	void DrawInternal(BYTE* const __restrict dst, const int pitch, const BYTE* const __restrict alpha, const int overlay_pitch, const int width,
					  const int height, const DWORD* const __restrict switchpts, const BYTE* const __restrict srcBorder,
					  const BYTE* const __restrict srcBody, const BYTE* const __restrict alpha_mask, const int alpha_pitch, const int xo){
		BYTE* dstPtr{ dst };
		const BYTE* alphaPtr{ alpha };
		const BYTE* alpha_maskPtr{ alpha_mask };
		int remaining{ height };
		const int len{ static_cast<int>(std::max(0, std::min(static_cast<int>(switchpts[3]) - xo, width))) };
		const int len1{ static_cast<int>(width - len) };
		const int len_bytes{ static_cast<int>(len * sizeof(DWORD)) };

		while (remaining--) {
			VER::pix_mix_row(dstPtr, alphaPtr, len, switchpts[0], srcBorder, srcBody);
			dstPtr += len_bytes;
			alphaPtr += len;
			alpha_maskPtr += len;
			VER::pix_mix_row(dstPtr, alphaPtr, len1, switchpts[2], srcBorder, srcBody);
			dstPtr += pitch - len_bytes;
			alphaPtr += overlay_pitch - len;
			alpha_maskPtr += alpha_pitch - len;
		}
	}

	// Draw multi color fill or shadow with alpha mask
	template <typename VER>
	void DrawInternal(BYTE* const __restrict dst, const int pitch, const BYTE* const __restrict alpha, const int overlay_pitch, const int width,
					  const int height, const DWORD* const __restrict switchpts, const BYTE* const __restrict alpha_mask, const int alpha_pitch,
					  const int xo){
		BYTE* dstPtr{ dst };
		const BYTE* alphaPtr{ alpha };
		const BYTE* alpha_maskPtr{ alpha_mask };
		int remaining{ height };
		const int len{ static_cast<int>(std::max(0, std::min(static_cast<int>(switchpts[3]) - xo, width))) };
		const int len1{ static_cast<int>(width - len) };
		const int len_bytes{ static_cast<int>(len * sizeof(DWORD)) };

		while (remaining--) {
			VER::pix_mix_row(dstPtr, alphaPtr, len, switchpts[0], alpha_maskPtr);
			dstPtr += len_bytes;
			alphaPtr += len;
			alpha_maskPtr += len;
			VER::pix_mix_row(dstPtr, alphaPtr, len1, switchpts[2], alpha_maskPtr);
			dstPtr += pitch - len_bytes;
			alphaPtr += overlay_pitch - len;
			alpha_maskPtr += alpha_pitch - len;
		}
	}

	template <typename VER>
	void DrawInternal(BYTE* const __restrict dst, const int pitch, const BYTE alpha, const int width, const int height, const DWORD color){
		BYTE* dstPtr{ dst };
		int remaining{ height };
		while (remaining--) {
			VER::pix_mix_row(dstPtr, alpha, width, color);
			dstPtr += pitch;
		}
	}
}

template <typename VER>
CRect Rasterizer::DrawImpl(SubPicDesc& spd, CRect& clipRect, byte* const pAlphaMask, const int xsub, const int ysub,
						   const DWORD* const switchpts, const bool fBody, const bool fBorder) const
{
	CRect bbox{0, 0, 0, 0};

	if (!m_pOverlayData || !switchpts || (!fBody && !fBorder)) {
		return bbox;
	}

	// Limit drawn area to intersection of rendering surface and rectangular clip area
	CRect r{0, 0, spd.w, spd.h};
	r &= clipRect;

	// Remember that all subtitle coordinates are specified in 1/8 pixels
	// (x+4)>>3 rounds to nearest whole pixel.
	// ??? What is xsub, ysub, mOffsetX and mOffsetY ?
	int x{ static_cast<int>((xsub + m_pOverlayData->mOffsetX + 4) >> 3) };
	int y{ static_cast<int>((ysub + m_pOverlayData->mOffsetY + 4) >> 3) };
	int w{ static_cast<int>(m_pOverlayData->mOverlayWidth) };
	int h{ static_cast<int>(m_pOverlayData->mOverlayHeight) };
	int xo{ 0 }, yo{ 0 };

	// Again, limiting?
	if (x < r.left) {
		xo = r.left - x;
		w -= r.left - x;
		x = r.left;
	}
	if (y < r.top) {
		yo = r.top - y;
		h -= r.top - y;
		y = r.top;
	}
	if (x + w > r.right) {
		w = r.right - x;
	}
	if (y + h > r.bottom) {
		h = r.bottom - y;
	}

	// Check if there's actually anything to render
	if ((w <= 0) || (h <= 0)) {
		return bbox;
	}

	bbox.SetRect(x, y, x + w, y + h);
	bbox &= CRect{0, 0, spd.w, spd.h};

	BYTE* const srcBody{ m_pOverlayData->mpOverlayBufferBody + m_pOverlayData->mOverlayPitch * yo + xo };
	BYTE* const srcBorder{ m_pOverlayData->mpOverlayBufferBorder + m_pOverlayData->mOverlayPitch * yo + xo };
	BYTE* const alphaMask{ pAlphaMask + spd.w * y + x };
	BYTE* const dst{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((reinterpret_cast<DWORD*>((spd.bits + spd.pitch * y))+ x)))) };
	BYTE* const s{ fBorder ? srcBorder : srcBody };

	enum {
		NONE = 0,
		ALPHA = 1,
		BODY = 1 << 1,
		SWITCHPOINT = 1 << 2,
	};

	int draw_op{ 0 };
	draw_op |= pAlphaMask ? ALPHA : 0;
	draw_op |= fBody ? BODY : 0;
	draw_op |= switchpts[1] != DWORD_MAX ? SWITCHPOINT : 0;

	switch (draw_op) {
		case BODY:
			// Draw single color fill or shadow
			DrawInternal<VER>(dst, spd.pitch, s, m_pOverlayData->mOverlayPitch, w, h, switchpts);
			break;
		case NONE:
			// Draw single color border
			ASSERT(s == srcBorder);
			__assume(s == srcBorder);
			DrawInternal<VER>(dst, spd.pitch, s, m_pOverlayData->mOverlayPitch, w, h, switchpts, srcBorder,
							  srcBody);
			break;
		case BODY | SWITCHPOINT:
			// Draw multi color fill or shadow
			DrawInternal<VER>(dst, spd.pitch, s, m_pOverlayData->mOverlayPitch, w, h, switchpts, xo);
			break;
		case SWITCHPOINT:
			// Draw multi color border
			ASSERT(s == srcBorder);
			__assume(s == srcBorder);
			DrawInternal<VER>(dst, spd.pitch, s, m_pOverlayData->mOverlayPitch, w, h, switchpts, srcBorder,
							  srcBody, xo);
			break;
		case ALPHA:
			// Draw single color border with alpha mask
			ASSERT(s == srcBorder);
			__assume(s == srcBorder);
			DrawInternal<VER>(dst, spd.pitch, s, m_pOverlayData->mOverlayPitch, w, h, switchpts, srcBorder,
							  srcBody, alphaMask, spd.w);
			break;
		case ALPHA | BODY:
			// Draw single color fill or shadow with alpha mask
			DrawInternal<VER>(dst, spd.pitch, s, m_pOverlayData->mOverlayPitch, w, h, switchpts, alphaMask,
							  spd.w);
			break;
		case ALPHA | SWITCHPOINT:
			// Draw multi color border with alpha mask
			ASSERT(s == srcBorder);
			__assume(s == srcBorder);
			DrawInternal<VER>(dst, spd.pitch, s, m_pOverlayData->mOverlayPitch, w, h, switchpts, srcBorder,
							  srcBody, alphaMask, spd.w, xo);
			break;
		case ALPHA | BODY | SWITCHPOINT:
			// Draw multi color fill or shadow with alpha mask
			DrawInternal<VER>(dst, spd.pitch, s, m_pOverlayData->mOverlayPitch, w, h, switchpts, alphaMask,
							  spd.w, xo);
			break;
		default:
			ASSERT(FALSE);
	}

	return bbox;
}

// Render a subpicture onto a surface.
// spd is the surface to render on.
// clipRect is a rectangular clip region to render inside.
// pAlphaMask is an alpha clipping mask.
// xsub and ysub ???
// switchpts seems to be an array of fill colours interlaced with coordinates.
//	switchpts[i*2] contains a colour and switchpts[i*2+1] contains the coordinate to use that colour from
// fBody tells whether to render the body of the subs.
// fBorder tells whether to render the border of the subs.
CRect Rasterizer::Draw(SubPicDesc& spd, CRect& clipRect, byte* const pAlphaMask, const int xsub, const int ysub,
					   const DWORD* const switchpts, const bool fBody, const bool fBorder) const
{
	if (m_bUseAVX2) {
		return DrawImpl<AVX2>(spd, clipRect, pAlphaMask, xsub, ysub, switchpts, fBody, fBorder);
	}
	return DrawImpl<SSE2>(spd, clipRect, pAlphaMask, xsub, ysub, switchpts, fBody, fBorder);
}

template <typename VER>
void Rasterizer::FillSolidRectImpl(SubPicDesc& spd, const int x, const int y, const int nWidth, const int nHeight, const DWORD lColor) const
  {
	BYTE* const dst{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((reinterpret_cast<DWORD*>((spd.bits + spd.pitch * y))+ x)))) };
	DrawInternal<VER>(dst, spd.pitch, static_cast<BYTE>(0x40), nWidth, nHeight, lColor);
}

void Rasterizer::FillSolidRect(SubPicDesc& spd, const int x, const int y, const int nWidth, const int nHeight, const DWORD lColor) const
  {
	ASSERT((spd.w >= x + nWidth) && (spd.h >= y + nHeight));
	ASSERT((x >= 0) && (y >= 0));
	if ((x < 0) || (y < 0)) {
		return;
	}

	if (m_bUseAVX2) {
		FillSolidRectImpl<AVX2>(spd, x, y, nWidth, nHeight, lColor);
	} else {
		FillSolidRectImpl<SSE2>(spd, x, y, nWidth, nHeight, lColor);
	}
}
