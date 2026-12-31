/*
 *      Copyright (C) 2010-2017 Hendrik Leppkes
 *      http://www.1f0.de
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License along
 *  with this program; if not, write to the Free Software Foundation, Inc.,
 *  51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */

#pragma once

#include <cstring>
#include <cmath>


#include <assert.h>
#include <cstdlib>

template <class T>
class FloatingAverage
{
public:
  explicit FloatingAverage(const unsigned int iNumSamples = 10U) {
    SetNumSamples(iNumSamples);
  }

  ~FloatingAverage() {
    std::free(m_Samples);
  }

  void SetNumSamples(const unsigned int iNumSamples) {
    if (iNumSamples > m_NumSamplesAlloc) {
      m_Samples = reinterpret_cast<T *>(const_cast<void*>(static_cast<const void*>(std::realloc(m_Samples, iNumSamples * sizeof(T)))));
      m_NumSamplesAlloc = iNumSamples;
    }
    std::memset(m_Samples, 0, sizeof(T) * m_NumSamplesAlloc);
    m_NumSamples = iNumSamples;
    m_CurrentSample = 0;
  }

  void Sample(const T fSample) {
    m_Samples[m_CurrentSample] = fSample;
    if (++m_CurrentSample >= m_NumSamples) {
      m_CurrentSample = 0;
    }
  }

  [[nodiscard]] T Average() const   {
    T fAverage{ 0 };
    for (unsigned int i{ 0U }; i < m_NumSamples; ++i) {
      fAverage += m_Samples[i] / m_NumSamples;
    }
    return fAverage;
  }

  [[nodiscard]] T Minimum() const   {
    T min{ m_Samples[0] };
    for (unsigned int i{ 1U }; i < m_NumSamples; ++i) {
      if (m_Samples[i] < min)
        { min = m_Samples[i]; }
    }
    return min;
  }

  [[nodiscard]] T AbsMinimum() const   {
    T min{ m_Samples[0] };
    for (unsigned int i{ 1U }; i < m_NumSamples; ++i) {
      if (std::abs(m_Samples[i]) < std::abs(min))
        { min = m_Samples[i]; }
    }
    return min;
  }

  [[nodiscard]] T Maximum() const   {
    T max{ m_Samples[0] };
    for (unsigned int i{ 1U }; i < m_NumSamples; ++i) {
      if (m_Samples[i] > max)
        { max = m_Samples[i]; }
    }
    return max;
  }

  [[nodiscard]] T AbsMaximum() const   {
    T max{ m_Samples[0] };
    for (unsigned int i{ 1U }; i < m_NumSamples; ++i) {
      if (std::abs(m_Samples[i]) > std::abs(max))
        { max = m_Samples[i]; }
    }
    return max;
  }

  void OffsetValues(const T value) const   {
    for (unsigned int i{ 0U }; i < m_NumSamples; ++i) {
      m_Samples[i] += value;
    }
  }

  unsigned int CurrentSample() const {
    return m_CurrentSample;
  }

private:
  T *m_Samples                   = nullptr;
  unsigned int m_NumSamples{ 0U };
  unsigned int m_NumSamplesAlloc{ 0U };
  unsigned int m_CurrentSample{ 0U };
};
