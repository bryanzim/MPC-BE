/*
 * (C) 2014-2026 see Authors.txt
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

#include <cstdint>


#include "SampleFormat.h"
#include "DSUtil/SimpleBuffer.h"

struct SwrContext;

class CMixer
{
private:
	SwrContext* m_pSWRCxt{ nullptr };
	double* m_matrix_dbl{ nullptr };
	double  m_center_level{ 1.0 };
	double  m_surround_level{ 1.0 };
	bool    m_normalize_matrix{ false };
	bool    m_dummy_channels{ false };
	bool    m_ActualContext{ false };

	SampleFormat m_in_sf{ SAMPLE_FMT_NONE };
	SampleFormat m_out_sf{ SAMPLE_FMT_NONE };
	std::uint64_t m_in_layout{ 0U };
	std::uint32_t m_out_layout{ 0U };
	int     m_in_channels{ 0 };
	int     m_out_channels{ 0 };
	int     m_in_samplerate{ 0 };
	int     m_out_samplerate{ 0 };

	enum AVSampleFormat m_in_avsf;
	enum AVSampleFormat m_out_avsf;

	CSimpleBuffer<std::int32_t> m_Buffer1;
	CSimpleBuffer<std::int32_t> m_Buffer2;

public:
	explicit CMixer();
	~CMixer();

private:
	[[nodiscard]] bool Init();

public:
	void SetOptions(const double center_level, const double suround_level, const bool normalize_matrix, const bool dummy_channels);
	void UpdateInput(const SampleFormat in_sf, const std::uint64_t in_layout, const int in_samplerate = 48000);
	void UpdateOutput(const SampleFormat out_sf, const std::uint32_t out_layout, const int out_samplerate = 48000);

	[[nodiscard]] int Mixing(BYTE* const pOutput, const int out_samples, const BYTE* const pInput, const int in_samples);
	[[nodiscard]] int Mixing2(BYTE* const pOutput, const int out_samples, const BYTE** const ppInputs, const int in_samples);

	[[nodiscard]] int Receive(BYTE* const pOutput, const int out_samples); // needed when using resampling
	[[nodiscard]] std::int64_t GetDelay() const;                       // needed when using resampling
	[[nodiscard]] int CalcOutSamples(const int in_samples);          // needed when using resampling
	void FlushBuffers();                          // needed when using resampling
};
