/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2018 see Authors.txt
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

class __declspec(uuid("96F3E0BE-1BA4-4E79-973D-191FE425C86B"))
	CDeinterlacerFilter : public CTransformFilter
{
protected:
	[[nodiscard]] HRESULT CheckConnect(const PIN_DIRECTION dir, IPin* const pPin);
	[[nodiscard]] HRESULT CheckInputType(const CMediaType* const mtIn);
	[[nodiscard]] HRESULT CheckTransform(const CMediaType* const mtIn, const CMediaType* const mtOut);
	[[nodiscard]] HRESULT Transform(IMediaSample* const pIn, IMediaSample* const pOut);
	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pmt);

public:
	CDeinterlacerFilter(const LPUNKNOWN punk, HRESULT* const phr);
};
