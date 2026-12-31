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

#include "AudioHelper.h"
#include <MMReg.h>
#include "DSUtil/Utils.h"
#include "BassRedirect.h"

// CBassRedirect

void CBassRedirect::CalcAB() {
	if (m_samplerate > 0) {
		const double Fc{ static_cast<double>(static_cast<double>(m_cutoff_freq) / m_samplerate) };
		const float X{ static_cast<float>(std::exp(-2.0 * M_PI * Fc)) };
		A = 1.0f - X;
		B = X;
	}

	m_sample = 0.0f;
}

#define LOWPASSPROCESS(fmt) \
void CBassRedirect::Process_##fmt(fmt##_t* p, const int samples) \
{ \
    for (int i{ 0 }; i < samples; ++i) { \
        const float sample{ static_cast<float>(0.5 * (SAMPLE_##fmt##_to_float(p[0]) + SAMPLE_##fmt##_to_float(p[1]))) }; \
        m_sample = sample * A + m_sample * B; \
        p[m_lfepos] = SAMPLE_float_to_##fmt(m_sample); \
        p += m_chanels; \
    } \
} \
 

LOWPASSPROCESS(uint8)
LOWPASSPROCESS(int16)
LOWPASSPROCESS(int32)
LOWPASSPROCESS(float)
LOWPASSPROCESS(double)

void CBassRedirect::Process_int24(BYTE* const p, const int samples){
	BYTE* pPtr{ p };
	for (int i{ 0 }; i < samples; ++i) {
		const std::int32_t L{ static_cast<std::int32_t>(static_cast<std::uint32_t>(pPtr[0]) << 8 | static_cast<std::uint32_t>(pPtr[1]) << 16 | pPtr[2] << 24) };
		const std::int32_t R{ static_cast<std::int32_t>(static_cast<std::uint32_t>(pPtr[3]) << 8 | static_cast<std::uint32_t>(pPtr[4]) << 16 | pPtr[5] << 24) };

		const float sample{ static_cast<float>(0.5 * (SAMPLE_int32_to_float(L) + SAMPLE_int32_to_float(R))) };
		m_sample = sample * A + m_sample * B;

		std::int32_t LFE{ static_cast<std::int32_t>(SAMPLE_float_to_int32(m_sample)) };
		BYTE* const pLFE{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&LFE))) };
		pPtr[3*m_lfepos] = pLFE[1];
		pPtr[3*m_lfepos + 1] = pLFE[2];
		pPtr[3*m_lfepos + 2] = pLFE[3];

		pPtr += m_chanels * 3;
	}
}

void CBassRedirect::SetOptions(const int cutoff_freq) {
	if (cutoff_freq != m_cutoff_freq) {
		m_cutoff_freq = cutoff_freq;
		CalcAB();
	}
}

void CBassRedirect::UpdateInput(const SampleFormat sf, const std::uint32_t layout, const int samplerate) {
	m_sf = sf;

	if (layout != m_layout) {
		m_layout = layout;
		m_chanels = CountBits(layout);
		m_lfepos = BitNum(layout, SPEAKER_LOW_FREQUENCY);
		m_sample = 0.0f;
	}

	if (samplerate != m_samplerate) {
		m_samplerate = samplerate;
		CalcAB();
	}
}

void CBassRedirect::Process(BYTE* const p, const int samples){
	if (CHL_CONTAINS_ALL(m_layout, SPEAKER_FRONT_LEFT|SPEAKER_FRONT_RIGHT|SPEAKER_LOW_FREQUENCY)) {
		switch (m_sf) {
		case SAMPLE_FMT_U8:
			Process_uint8(reinterpret_cast<std::uint8_t*>(const_cast<void*>(static_cast<const void*>(p))), samples);
			break;
		case SAMPLE_FMT_S16:
			Process_int16(reinterpret_cast<std::int16_t*>(const_cast<void*>(static_cast<const void*>(p))), samples);
			break;
		case SAMPLE_FMT_S24:
			Process_int24(p, samples);
			break;
		case SAMPLE_FMT_S32:
			Process_int32(reinterpret_cast<std::int32_t*>(const_cast<void*>(static_cast<const void*>(p))), samples);
			break;
		case SAMPLE_FMT_FLT:
			Process_float(reinterpret_cast<float*>(const_cast<void*>(static_cast<const void*>(p))), samples);
			break;
		case SAMPLE_FMT_DBL:
			Process_double(reinterpret_cast<double*>(const_cast<void*>(static_cast<const void*>(p))), samples);
			break;
		}
	}
}
