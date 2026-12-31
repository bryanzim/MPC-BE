/*
 * (C) 2014-2021 see Authors.txt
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
#include <cstddef>

#include "RateControl.h"

static const std::array<double, 10U> s_autorates{ 0.125, 0.25, 0.5, 1.0, 1.2, 1.5, 2.0, 4.0, 8.0, 16.0 };
static const std::array<double, 10U> s_dvdautorates{ -16.0, -8.0, -4.0, -2.0, -1.0, 1.0, 2.0, 4.0, 8.0, 16.0 };

[[nodiscard]] double GetNextRate(const double rate, const int step_pct) // 0..100%
{
	double nextRate{ rate };
	if (step_pct == 0) {
		std::size_t i{ 0U };
		for (; i < std::size(s_autorates) - 1; ++i) {
			if (s_autorates[i] > rate) {
				break;
			}
		}
		nextRate = s_autorates[i];
	} else {
		nextRate = IncreaseFloatByGrid(rate, -100 / step_pct);
		if (nextRate > MAXRATE) {
			nextRate = MAXRATE;
		}
	}

	return nextRate;
}

[[nodiscard]] double GetPreviousRate(const double rate, const int step_pct) // 0..100%
{
	double previousRate{ rate };
	if (step_pct == 0) {
		std::size_t i{ 1U };
		for (; i < std::size(s_autorates); ++i) {
			if (s_autorates[i] >= rate) {
				break;
			}
		}
		previousRate = s_autorates[i - 1];
	} else {
		previousRate = DecreaseFloatByGrid(rate, -100 / step_pct);
		if (previousRate < MINRATE) {
			previousRate = MINRATE;
		}
	}

	return previousRate;
}

[[nodiscard]] double GetNextDVDRate(const double rate) {
	std::size_t i{ 0U };
	for (; i < std::size(s_dvdautorates) - 1; ++i) {
		if (s_dvdautorates[i] > rate) {
			break;
		}
	}

	return s_dvdautorates[i];
}

[[nodiscard]] double GetPreviousDVDRate(const double rate) {
	std::size_t i{ 1U };
	for (; i < std::size(s_dvdautorates); ++i) {
		if (s_dvdautorates[i] >= rate) {
			break;
		}
	}

	return s_dvdautorates[i - 1];
}

[[nodiscard]] CString Rate2String(const double rate) {
	CString str;
	str.Format(L"%.3g", rate);
	if (str.Find('.') < 0) {
		str += L".0";
	}

	return str;
}
