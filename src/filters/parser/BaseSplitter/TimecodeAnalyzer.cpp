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

#include "stdafx.h"
#include <cmath>
#include <cstdint>
#include <cstddef>

#include "TimecodeAnalyzer.h"

[[nodiscard]] double TimecodeAnalyzer::FrameRate_RoundToStandard(const double FrameRate) {
	double roundedRate{ FrameRate };
	// rounded up to the standard values if the difference is not more than 0.05%
	     if ((FrameRate > 14.993) && (FrameRate <  15.008)) { roundedRate = 15; }
	else if ((FrameRate > 23.964) && (FrameRate <  23.988)) { roundedRate = 24/1.001; }
	else if ((FrameRate > 23.988) && (FrameRate <  24.012)) { roundedRate = 24; }
	else if ((FrameRate > 24.988) && (FrameRate <  25.013)) { roundedRate = 25; }
	else if ((FrameRate > 29.955) && (FrameRate <  29.985)) { roundedRate = 30/1.001; }
	else if ((FrameRate > 29.985) && (FrameRate <  30.015)) { roundedRate = 30; }
	else if ((FrameRate > 47.928) && (FrameRate <  47.976)) { roundedRate = 48/1.001; }
	else if ((FrameRate > 47.976) && (FrameRate <  48.024)) { roundedRate = 48; }
	else if ((FrameRate > 49.975) && (FrameRate <  50.025)) { roundedRate = 50; }
	else if ((FrameRate > 59.910) && (FrameRate <  59.970)) { roundedRate = 60/1.001; }
	else if ((FrameRate > 59.970) && (FrameRate <  60.030)) { roundedRate = 60; }
	else if ((FrameRate > 99.950) && (FrameRate < 100.050)) { roundedRate = 100; }
	else if ((FrameRate >119.820) && (FrameRate < 119.940)) { roundedRate = 120/1.001; }
	else if ((FrameRate >119.940) && (FrameRate < 120.060)) { roundedRate = 120; }

	return roundedRate;
}

[[nodiscard]] REFERENCE_TIME TimecodeAnalyzer::FrameDuration_RoundToStandard(const REFERENCE_TIME FrameDuration) {
	REFERENCE_TIME roundedDuration{ FrameDuration };
	// rounded up to the standard values if the difference is not more than 0.05%
	     if ((FrameDuration > 666333) && (FrameDuration < 667000)) { roundedDuration = UNITS / 15; }
	else if ((FrameDuration > 416874) && (FrameDuration < 417291)) { roundedDuration = UNITS * 1001 / 24000; }
	else if ((FrameDuration > 416458) && (FrameDuration < 416874)) { roundedDuration = UNITS / 24; }
	else if ((FrameDuration > 399800) && (FrameDuration < 400200)) { roundedDuration = UNITS / 25; }
	else if ((FrameDuration > 333499) && (FrameDuration < 333833)) { roundedDuration = UNITS * 1001 / 30000; }
	else if ((FrameDuration > 333166) && (FrameDuration < 333499)) { roundedDuration = UNITS / 30; }
	else if ((FrameDuration > 208437) && (FrameDuration < 208645)) { roundedDuration = UNITS * 1001 / 48000; }
	else if ((FrameDuration > 208229) && (FrameDuration < 208437)) { roundedDuration = UNITS / 48; }
	else if ((FrameDuration > 199900) && (FrameDuration < 200100)) { roundedDuration = UNITS / 50; }
	else if ((FrameDuration > 166749) && (FrameDuration < 166916)) { roundedDuration = UNITS * 1001 / 60000; }
	else if ((FrameDuration > 166583) && (FrameDuration < 166749)) { roundedDuration = UNITS / 60; }
	else if ((FrameDuration >  99950) && (FrameDuration < 100050)) { roundedDuration = UNITS / 100; }
	else if ((FrameDuration >  83374) && (FrameDuration <  83458)) { roundedDuration = UNITS * 1001 / 120000; }
	else if ((FrameDuration >  83291) && (FrameDuration <  83374)) { roundedDuration = UNITS / 120; }

	return roundedDuration;
}

bool TimecodeAnalyzer::GetMonotoneInterval(std::vector<std::int64_t>& timecodes, std::uint64_t& interval, unsigned& num, const int feeze)
{
	if (timecodes.size() < 2U) {
		return false;
	}

	std::sort(timecodes.begin(), timecodes.end());

	std::vector<int> durations;
	durations.reserve(timecodes.size() - 1);

	// calculate durations, discard the zero durations, correct the ranges with duration equal to 1.
	unsigned k{ 0U };
	for (std::size_t i{ 1U }; i < timecodes.size(); ++i) {
		const std::int64_t diff{ static_cast<std::int64_t>(timecodes[i] - timecodes[i - 1]) };
		if ((diff > 0) && (diff < INT_MAX)) {
			if (diff == 1) {
				// count values equal to 1
				++k;
			}
			else if ((k > 0) && (k < durations.size())) {
				// fill values equal to 1 due to the previous value
				std::size_t j{ static_cast<std::size_t>(durations.size() - k - 1) };
				int d{ static_cast<int>(durations[j] + k) };
				k += 1;
				while (k) {
					durations[j] = d / --k;
					d -= durations[j++];
				}
			}

			durations.push_back(static_cast<int>(diff));
		}
	}

	if (durations.empty()) {
		return false;
	}

	// find the longest monotone interval
	std::uint64_t longsum{ 0U };
	unsigned longcount{ 0U };
	std::uint64_t sum{ static_cast<std::uint64_t>(durations[0]) };
	unsigned count{ 1U };
	for (std::size_t i{ 1U }; i < durations.size(); ++i) {
		if (std::abs(durations[i - 1] - durations[i]) <= feeze) {
			sum += durations[i];
			++count;

			if (count > longcount) {
				longsum = sum;
				longcount = count;
			}
		}
		else {
			sum = durations[i];
			count = 1;
		}
	}

	interval = longsum;
	num = longcount;

	return true;
}

REFERENCE_TIME TimecodeAnalyzer::CalculateFrameTime(std::vector<std::int64_t>& timecodes, const unsigned timecodescaleRF, const int feeze)
{
	std::uint64_t interval;
	unsigned num;

	if (GetMonotoneInterval(timecodes, interval, num, feeze) && (num >= 10)) {
		return FrameDuration_RoundToStandard((interval * timecodescaleRF) / num);
	}

	return 0;
}

double TimecodeAnalyzer::CalculateFPS(std::vector<std::int64_t>& timecodes, const unsigned timecodespersecond, const int feeze)
{
	std::uint64_t interval;
	unsigned num;

	if (GetMonotoneInterval(timecodes, interval, num, feeze) && (num >= 10)) {
		return FrameRate_RoundToStandard(static_cast<double>(num) * timecodespersecond / interval);
	}

	return 0.0;
}
