/*
 * (C) 2016-2022 see Authors.txt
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

#include "stdafx.h"
#include <cstdint>


namespace TimecodeAnalyzer
{
	[[nodiscard]] double FrameRate_RoundToStandard(const double FrameRate);
	[[nodiscard]] REFERENCE_TIME FrameDuration_RoundToStandard(const REFERENCE_TIME FrameDuration);

	// A sufficient number of frames for calculating the average fps in most cases.
	const unsigned DefaultFrameNum{ 120U };

	[[nodiscard]] bool GetMonotoneInterval(std::vector<std::int64_t>& timecodes, std::uint64_t& interval, unsigned& num, const int feeze = 1);

	REFERENCE_TIME CalculateFrameTime(std::vector<std::int64_t>& timecodes, const unsigned timecodescaleRF, const int feeze = 1);
	double CalculateFPS(std::vector<std::int64_t>& timecodes, const unsigned timecodespersecond, const int feeze = 1);
}
