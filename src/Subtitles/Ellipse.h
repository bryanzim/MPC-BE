/*
* (C) 2014-2020 see Authors.txt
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


#include <atlcoll.h>

class CEllipse
{
public:
	enum {
		NO_INTERSECT_OUTER = INT_MIN,
		NO_INTERSECT_INNER = INT_MAX,
	};

private:
	static const int NOT_CACHED { NO_INTERSECT_OUTER + 1 };

	int m_rx{ -1 }, m_ry{ -1 };
	int m_2rx, m_2ry;

	std::vector<int> m_arc;

	std::vector<int> m_intersectCache;
	std::size_t nIntersectCacheLineSize;

public:
	CEllipse(const int rx, const int ry);

	[[nodiscard]] constexpr int GetXRadius() const noexcept { return m_rx; }

	[[nodiscard]] constexpr int GetYRadius() const noexcept { return m_ry; }

	[[nodiscard]] int GetArc(const int dy) const   {
		return m_arc[m_ry + dy];
	}

	[[nodiscard]] int GetLeftIntersect(const int dx, const int dy);

	[[nodiscard]] int GetRightIntersect(const int dx, const int dy) {
		return GetLeftIntersect(-dx, dy);
	}
};

using CEllipseSharedPtr = std::shared_ptr<CEllipse>;

struct EllipseCenter {
	int x, y;
	int yStopDrawing;
};

struct SpanEndPoint {
	int x;
	bool bEnd;

	SpanEndPoint(const int x, const bool bEnd)
		: x{x}
		, bEnd{bEnd} {}

	bool operator<(const SpanEndPoint& right) const {
		if (x == right.x) {
			return (!bEnd && right.bEnd);
		} else {
			return x < right.x;
		}
	}
};

class CEllipseCenterGroup
{
	const CEllipseSharedPtr& m_pEllipse;
	CAtlList<EllipseCenter> m_leftCenters, m_rightCenters;

	template<typename IntersectFunction>
	void AddPoint(CAtlList<EllipseCenter>& centers, const IntersectFunction intersect, const int x, const int y);

public:
	enum Position {
		BEFORE,
		INSIDE,
		AFTER
	};

	explicit CEllipseCenterGroup(const CEllipseSharedPtr& pEllipse)
		: m_pEllipse{pEllipse} {}

	CEllipseCenterGroup(const CEllipseCenterGroup& ellipseGroup)
		: m_pEllipse{ellipseGroup.m_pEllipse} {
		m_leftCenters.AddHeadList(&ellipseGroup.m_leftCenters);
		m_rightCenters.AddHeadList(&ellipseGroup.m_rightCenters);
	}

	[[nodiscard]] bool IsEmpty() const   {
		ASSERT(m_leftCenters.IsEmpty() == m_rightCenters.IsEmpty());
		return m_leftCenters.IsEmpty();
	}

	[[nodiscard]] Position GetRelativePosition(const int xLeft, const int y) const;

	void AddSpan(const int y, const int xLeft, const int xRight);

	void FlushLine(const int y, std::vector<SpanEndPoint>& wideSpanEndPoints);
};
