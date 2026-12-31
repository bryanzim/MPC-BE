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

#pragma once

#include <array>

//
// CAudioNormalizer
//

class CAudioNormalizer
{
protected:
	int  m_level{ 75 };
	bool m_boost{ true };
	int  m_stepping{ 8 };
	int m_stepping_vol{ static_cast<int>(1 << m_stepping) };
	int  m_rising{ 0 };

	int m_vol{ static_cast<int>(m_stepping_vol) };

	unsigned m_predictor{ 0U };
	std::array<BYTE, 4096U> m_prediction{};

	[[nodiscard]] int ProcessInternal(float * const samples, const unsigned numsamples, const unsigned nch);

public:
	explicit CAudioNormalizer();
	virtual ~CAudioNormalizer();

	void SetParam(const int Level, const bool Boost, const int Steping);
	[[nodiscard]] int Process(float* const samples, const unsigned numsamples, const unsigned nch);
};

//
// CAudioAutoVolume
//

class CAudioAutoVolume
{
protected:
	struct smooth_t {
		double * data;
		double max;
		int size;
		int used;
		int current;
	};

	smooth_t *m_smooth[10] = {};
	const double m_normalize_level{ 0.25 };
	const double m_silence_level{ 0.01 };
	const double m_max_mult{ 5.0 };

	const bool   m_do_compress{ false };
	const double m_cutoff{ 13000.0 };
	const double m_degree{ 2.0 };

	void calc_power_level(float * const samples, const int numsamples, const int nch);
	void adjust_gain(float * const samples, const int numsamples, const int nch, const double gain);
	smooth_t *SmoothNew(const int size);
	void SmoothDelete(smooth_t * const del);
	void SmoothAddSample(smooth_t* const sm, const double sample);
	[[nodiscard]] double SmoothGetMax(smooth_t * const sm);

public:
	explicit CAudioAutoVolume();
	virtual ~CAudioAutoVolume();

	[[nodiscard]] int Process(float* const samples, const int numsamples, const int nch);
};
