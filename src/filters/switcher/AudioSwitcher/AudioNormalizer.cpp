/*
 * (C) 2014-2022 see Authors.txt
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

#include "AudioNormalizer.h"

//
// CAudioNormalizer
//

CAudioNormalizer::CAudioNormalizer()
{
	m_prediction.fill(7);
}

CAudioNormalizer::~CAudioNormalizer()
{
}

[[nodiscard]] int CAudioNormalizer::ProcessInternal(float * const samples, const unsigned numsamples, const unsigned nch) {
	if (m_vol <= 0) {
		m_vol = 1;
	}

	const std::size_t allsamples{ static_cast<std::size_t>(numsamples * nch) };

	float max_peak{ 0.0f };
	for (std::size_t k{ 0U }; k < allsamples; ++k) {
		max_peak = std::max(max_peak , std::abs(samples[k]));
	}

	int tries{ 0 };

redo:
	const double factor{ static_cast<double>(m_vol != m_stepping_vol ? static_cast<double>(m_vol) / static_cast<double>((m_stepping_vol)): 1.0) };
	const double highest{ static_cast<double>(static_cast<double>(max_peak) * factor * 32768) };

	if (highest > 30000.0) {
		if (m_vol > m_stepping) {
			m_vol -= m_stepping;
		} else {
			m_vol = 1;
		}
		++tries;
		if (tries < 1024) {
			goto redo;
		} else {
			return numsamples;
		}
	}

	if (highest > 10.0) {
		const double t{ static_cast<double>((m_level << 15) / 100.0) };
		if (highest > t) {
			if (m_prediction[m_predictor] > 0) {
				m_prediction[m_predictor] = m_prediction[m_predictor] - 1;
			} else {
				m_prediction[m_predictor] = 0;
			}
			const int predict{ static_cast<int>(m_prediction[m_predictor]) };
			m_predictor >>= 1;
			m_rising = 0;
			if ((predict <= 7) && (m_vol > 1)) {
				--m_vol;
			}
		} else { // highest <= t
			if (m_prediction[m_predictor] < 15) {
				m_prediction[m_predictor] = m_prediction[m_predictor] + 1;
			} else {
				m_prediction[m_predictor] = 15;
			}
			const int predict{ static_cast<int>(m_prediction[m_predictor]) };
			m_predictor = (m_predictor >> 1) | 0x800;
			if (predict >= 8) {
				m_vol += (++m_rising < 128) ? 1 : m_stepping;
			}
		}
	}

	for (std::size_t k{ 0U }; k < allsamples; ++k) {
		samples[k] *= factor;
	}

	if ((m_boost == false) && (m_vol > m_stepping_vol)) {
		m_vol = m_stepping_vol;
	}

	return numsamples;
}

[[nodiscard]] int CAudioNormalizer::Process(float* const samples, const unsigned numsamples, const unsigned nch){
	unsigned remaining{ numsamples };
	int ret{ 0 };
	float* p{ samples };

	while (remaining > 0) {
		const unsigned process{ static_cast<unsigned>(std::min(remaining, 512u)) };

		ret += ProcessInternal(p, process, nch);
		remaining -= process;
		p += (process * nch);
	}

	return ret;
}

void CAudioNormalizer::SetParam(const int Level, const bool Boost, const int Steping) {
	m_level = Level;
	m_boost = Boost;
	if (m_stepping != Steping) {
		m_vol = (m_vol << Steping) / (1 << m_stepping);

		m_stepping = Steping;
		m_stepping_vol = 1 << m_stepping;
	}
}

//
// CAudioAutoVolume
//

CAudioAutoVolume::CAudioAutoVolume()
{
	for (std::size_t i{ 0U }; i < std::size(m_smooth); ++i)
	{
		m_smooth[i] = SmoothNew(100);
	}
}

CAudioAutoVolume::~CAudioAutoVolume()
{
	for (std::size_t i{ 0U }; i < std::size(m_smooth); ++i)
	{
		if (m_smooth[i]) { SmoothDelete(m_smooth[i]); }
	}
}

[[nodiscard]] int CAudioAutoVolume::Process(float * const samples, const int numsamples, const int nch){
	const std::size_t allsamples{ static_cast<std::size_t>(numsamples * nch) };
	for (std::size_t k{ 0U }; k < allsamples; ++k) {
		samples[k] *= INT16_MAX;
	}

	double level{ -1.0 };

	calc_power_level(samples, numsamples, nch);
	{
		int channel{ 0 };

		level = -1.0;
		for (channel = 0; channel < nch; ++channel)
		{
			const double channel_level{ static_cast<double>(SmoothGetMax(m_smooth[channel])) };

			if (channel_level > level) { level = channel_level; }
		}
	}

	if (level > m_silence_level)
	{
		double gain{ static_cast<double>(m_normalize_level / level) };

		if (gain > m_max_mult) { gain = m_max_mult; }

		adjust_gain(samples, numsamples, nch, gain);
	}

	for (std::size_t k{ 0U }; k < allsamples; ++k) {
		samples[k] /= INT16_MAX;
	}

	return numsamples;
}

void CAudioAutoVolume::calc_power_level(float * const samples, const int numsamples, const int nch) {
	int channel{ 0 };
	int i{ 0 };
	std::array<double, 8U> sum{};
	float *data = samples;

	for (channel = 0; channel < nch; ++channel)
	{
		sum[channel] = 0.0;
	}

	for (i = 0, channel = 0; i < numsamples * nch; ++i, ++data)
	{
		double sample{ static_cast<double>(*data) };
		double temp{ 0.0 };

		if (m_do_compress)
		{
			if (sample > m_cutoff) { sample = m_cutoff + (sample - m_cutoff) / m_degree; }
		}

		temp = sample*sample;

		sum[channel] += temp;

		++channel;
		channel = channel % nch;
	}

	{
		static const double NORMAL { 1.0 / static_cast<double>(INT16_MAX) };
		static const double NORMAL_SQUARED { NORMAL * NORMAL };
		const double channel_length{ static_cast<double>(2.0 / (numsamples * nch)) };

		for (channel = 0; channel < nch; ++channel)
		{
			const double level{ static_cast<double>(sum[channel] * channel_length * NORMAL_SQUARED) };

			SmoothAddSample(m_smooth[channel], std::sqrt(level));
		}
	}
}

void CAudioAutoVolume::adjust_gain(float * const samples, const int numsamples, const int nch, const double gain) {
	float *data = samples;
	int i{ 0 };
#define NO_GAIN 0.01

	if ((gain >= 1.0 - NO_GAIN) && (gain <= 1.0 + NO_GAIN)) { return; }

	for (i = 0; i < numsamples * nch; ++i, ++data)
	{
		double samp{ static_cast<double>(*data) };

		if (m_do_compress)
		{
			if (samp > m_cutoff) { samp = m_cutoff + (samp - m_cutoff) / m_degree; }
		}
		samp *= gain;
		*data = static_cast<float>(std::clamp(samp, static_cast<double>(INT16_MIN), static_cast<double>(INT16_MAX)));
	}
}

CAudioAutoVolume::smooth_t *CAudioAutoVolume::SmoothNew(const int size)
{
	smooth_t * const sm{ reinterpret_cast<smooth_t *>(const_cast<void*>(static_cast<const void*>(std::malloc(sizeof(smooth_t))))) };
	if (sm == nullptr) { return nullptr; }

	std::memset(sm, 0, sizeof(smooth_t));

	sm->data = reinterpret_cast<double *>(const_cast<void*>(static_cast<const void*>(std::malloc(size * sizeof(double)))));
	if (sm->data == nullptr)
	{
		std::free(sm);
		return nullptr;
	}
	std::memset(sm->data, 0, size * sizeof(double));

	sm->size = size;
	sm->current = sm->used = 0;
	sm->max = 0.0;
	return sm;
}

void CAudioAutoVolume::SmoothDelete(smooth_t * const del){
	if (del == nullptr)
		{ return; }

	if (del->data != nullptr) { std::free(del->data); }

	std::free(del);
}

void CAudioAutoVolume::SmoothAddSample(smooth_t* const sm, const double sample) {
	if (sm == nullptr)	{ return; }

	sm->data[sm->current] = sample;

	++sm->current;

	if (sm->current > sm->used) { ++sm->used; }
	if (sm->current >= sm->size) { sm->current %= sm->size; }
}

[[nodiscard]] double CAudioAutoVolume::SmoothGetMax(smooth_t * const sm) {
	if (sm == nullptr) { return -1.0; }

	{
		int i{ 0 };
		double smoothed{ 0.0 };

		for (i = 0; i < sm->used; ++i) { smoothed += sm->data[i]; }
		smoothed = smoothed / sm->used;

		if (sm->used < sm->size) { return (smoothed * sm->used + m_normalize_level * (sm->size - sm->used)) / sm->size; }

		if (sm->max < smoothed) { sm->max = smoothed; }
	}

	return sm->max;
}
