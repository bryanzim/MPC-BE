/*
* (C) 2014 see Authors.txt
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
#include <cmath>
#include <cstddef>

#include "Ellipse.h"

CEllipse::CEllipse(const int rx, const int ry)
	: m_rx{rx}
	, m_ry{ry}
	, m_2rx{2 * m_rx}
	, m_2ry{2 * m_ry}
	, nIntersectCacheLineSize{static_cast<std::size_t>(2 * (m_rx - 1) + 1)}
{
	m_arc.resize(m_2ry + 1);
	m_arc[m_ry] = m_rx;
	for (int dy{ 1 }; dy <= m_ry; ++dy) {
		m_arc[m_ry - dy] = m_arc[m_ry + dy] = std::lround(m_rx * std::sqrt(1 - static_cast<double>(dy * dy) / (m_ry * m_ry)));
	}

	m_intersectCache.clear();
	m_intersectCache.resize(nIntersectCacheLineSize * m_2ry, NOT_CACHED);
}

[[nodiscard]] int CEllipse::GetLeftIntersect(const int dx, const int dy) {
	ASSERT(dy >= 0); // We are sure dy is always greater or equal to 0 in our case

	// Crude conditions to filter every case that won't intersect at all or not on the left
	if ((dx > -m_rx) && ((dx < m_rx)) /*&& dy > -m_2ry*/ && (dy < m_2ry)) {
		const std::size_t nCache{ static_cast<std::size_t>(nIntersectCacheLineSize * dy + dx + m_rx - 1) };
		int iRes{ static_cast<int>(m_intersectCache[nCache]) };

		if (iRes == NOT_CACHED) {
			iRes = (dx > 0) ? NO_INTERSECT_INNER : NO_INTERSECT_OUTER;

			const double dx_2rx{ static_cast<double>(static_cast<double>(dx) / m_2rx) };
			const double dy_2ry{ static_cast<double>(static_cast<double>(dy) / m_2ry) };
			const double C{ static_cast<double>(1.0 / (dx_2rx * dx_2rx + dy_2ry * dy_2ry) - 1.0) };

			// We might not intersect even if the above conditions are true
			if (C >= 0.0) {
				const double sqrtC{ static_cast<double>(std::sqrt(C)) };
				// Make sure that we are on the left for real
				if (m_rx * (dx_2rx - dy_2ry * sqrtC) < std::min(0, dx)) {
					iRes = static_cast<int>(std::floor(m_ry * (dy_2ry + dx_2rx * sqrtC)));
					// Account for possible rounding
					if (GetArc(iRes) < GetArc(iRes - dy) - dx) {
						--iRes;
					}
				}
			}

			m_intersectCache[nCache] = iRes;
		}

		return iRes;
	}

	return (dx > 0) ? NO_INTERSECT_INNER : NO_INTERSECT_OUTER;
}

template<typename IntersectFunction>
void CEllipseCenterGroup::AddPoint(CAtlList<EllipseCenter>& centers, const IntersectFunction intersect, const int x, const int y)
{
	POSITION pos{ centers.GetTailPosition() };
	while (pos) {
		POSITION posCur{ pos };
		auto& center{ centers.GetPrev(pos) };

		const int dyIntersect{ static_cast<int>(intersect(x - center.x, y - center.y)) };
		if (dyIntersect != CEllipse::NO_INTERSECT_INNER) {
			const int yIntersect{ static_cast<int>((dyIntersect == CEllipse::NO_INTERSECT_OUTER) ? (y - m_pEllipse->GetYRadius() - 1) : (center.y + dyIntersect)) };
			if (yIntersect < center.yStopDrawing) {
				center.yStopDrawing = yIntersect;
				if (pos && (center.yStopDrawing <= centers.GetAt(pos).yStopDrawing)) {
					centers.RemoveAt(posCur);
				}
			} else {
				break;
			}
		}
	}

	auto& center{ centers.GetAt(centers.AddTail()) };
	center.x = x;
	center.y = y;
	center.yStopDrawing = y + m_pEllipse->GetYRadius();
}

void CEllipseCenterGroup::AddSpan(const int y, const int xLeft, const int xRight) {
	AddPoint(m_leftCenters, [this](int dx, int dy) { return m_pEllipse->GetLeftIntersect(dx, dy); }, xLeft, y);
	AddPoint(m_rightCenters, [this](int dx, int dy) { return m_pEllipse->GetRightIntersect(dx, dy); }, xRight, y);
}

[[nodiscard]] CEllipseCenterGroup::Position CEllipseCenterGroup::GetRelativePosition(const int xLeft, const int y) const {
	if (IsEmpty()) {
		return INSIDE;
	} else {
		const int dx{ static_cast<int>(xLeft - m_leftCenters.GetTail().x) };
		const int dy{ static_cast<int>(y - m_leftCenters.GetTail().y) };

		const int dyIntersect{ static_cast<int>(m_pEllipse->GetLeftIntersect(dx, dy)) };
		if ((dyIntersect != CEllipse::NO_INTERSECT_INNER) && (dyIntersect != CEllipse::NO_INTERSECT_OUTER)) {
			return INSIDE;
		} else if (dx > 0) {
			return AFTER;
		} else {
			return BEFORE;
		}
	}
}

void CEllipseCenterGroup::FlushLine(const int y, std::vector<SpanEndPoint>& wideSpanEndPoints)
{
	POSITION posLeft{ m_leftCenters.GetHeadPosition() };
	while (posLeft) {
		POSITION posPrec{ posLeft };
		auto& leftCenter{ m_leftCenters.GetNext(posLeft) };
		if (y <= leftCenter.yStopDrawing) {
			const int dx{ static_cast<int>(m_pEllipse->GetArc(leftCenter.y - y)) };
			wideSpanEndPoints.emplace_back(leftCenter.x - dx, false);

			if (y == leftCenter.yStopDrawing) {
				m_leftCenters.RemoveAt(posPrec);
			}
			break;
		} else {
			m_leftCenters.RemoveAt(posPrec);
		}
	}

	POSITION posRight{ m_rightCenters.GetHeadPosition() };
	while (posRight) {
		POSITION posPrec{ posRight };
		auto& rightCenter{ m_rightCenters.GetNext(posRight) };
		if (y <= rightCenter.yStopDrawing) {
			const int dx{ static_cast<int>(m_pEllipse->GetArc(rightCenter.y - y)) };
			wideSpanEndPoints.emplace_back(rightCenter.x + dx, true);

			if (y == rightCenter.yStopDrawing) {
				m_rightCenters.RemoveAt(posPrec);
			}
			break;
		} else {
			m_rightCenters.RemoveAt(posPrec);
		}
	}
}
