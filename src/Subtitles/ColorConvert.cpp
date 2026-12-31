/*
 * (C) 2016-2026 see Authors.txt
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
#include "ColorConvert.h"

namespace ColorConvert {
	namespace {
		constexpr double rgb_low_TV{ 16.0 };
		constexpr double rgb_high_TV{ 219.0 };

		struct CS { double Kr, Kb, Kg; };
		constexpr CS k601{ 0.299,  0.114,  0.587 };
		constexpr CS k709{ 0.2125, 0.0721, 0.7154 };
		constexpr CS k2020{ 0.2627, 0.0593, 0.6780 };
	}

	void Converter::Set(const ColorSpace cs, const ConvertType type) {
		if ((cs == m_cs) && (type == m_type)) {
			return;
		}

		m_cs = cs;
		m_type = type;

		const CS c { cs == ColorSpace::BT2020 ? k2020
			: cs == ColorSpace::REC709 ? k709
			: k601};

		const bool srcTV{ static_cast<bool>(((type == ConvertType::TV_2_TV) || (type == ConvertType::TV_2_PC))) };
		const bool dstPC{ static_cast<bool>(((type == ConvertType::PC_2_PC) || (type == ConvertType::TV_2_PC))) };

		const double src_low{ static_cast<double>(srcTV ? rgb_low_TV : 0.0) };
		m_rgb_low = dstPC ? 0.0 : rgb_low_TV;
		m_rgb_high = dstPC ? 255.0 : rgb_high_TV;
		const double coeff{ static_cast<double>((dstPC ? 255.0 : rgb_high_TV) / (srcTV ? rgb_high_TV : 255.0)) };

		for (int i{ 0 }; i < 256; ++i) {
			const double y{ static_cast<double>((i - src_low) * coeff) };
			m_ry[i] = y; m_gy[i] = y; m_by[i] = y;

			const double cr{ static_cast<double>(i - 128.0) };
			const double cb{ static_cast<double>(i - 128.0) };
			m_rv[i] = 2.0 * cr * (1.0 - c.Kr);
			m_gv[i] = -2.0 * cr * (1.0 - c.Kr) * c.Kr / c.Kg;
			m_gu[i] = -2.0 * cb * (1.0 - c.Kb) * c.Kb / c.Kg;
			m_bu[i] = 2.0 * cb * (1.0 - c.Kb);
		}
	}

	[[nodiscard]] DWORD Converter::YCrCbToRGB(const BYTE A, const BYTE Y, const BYTE Cr, const BYTE Cb) const   {
		const double r{ static_cast<double>(std::clamp(m_ry[Y] + m_rv[Cr], 0.0, m_rgb_high) + m_rgb_low) };
		const double g{ static_cast<double>(std::clamp(m_gy[Y] + m_gu[Cb] + m_gv[Cr], 0.0, m_rgb_high) + m_rgb_low) };
		const double b{ static_cast<double>(std::clamp(m_by[Y] + m_bu[Cb], 0.0, m_rgb_high) + m_rgb_low) };

		return D3DCOLOR_ARGB(A, static_cast<BYTE>(r), static_cast<BYTE>(g), static_cast<BYTE>(b));
	}
} // namespace ColorConvert
