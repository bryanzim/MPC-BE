/*
 * (C) 2017-2026 see Authors.txt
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

[[nodiscard]] extern CStringW GetDXVAModeString(const GUID& guidDecoder);
[[nodiscard]] extern CStringW GetDXVAModeStringAndName(const GUID& guidDecoder);

namespace DXVAState {
	void ClearState();
	void SetActiveState(const GUID& guidDXVADecoder, const LPCWSTR customDescription = nullptr);
	[[nodiscard]] const BOOL GetState() noexcept;
	[[nodiscard]] LPCWSTR GetDescription() noexcept;
	[[nodiscard]] LPCWSTR GetShortDescription() noexcept;
	[[nodiscard]] const GUID GetDecoderGUID() noexcept;
}
