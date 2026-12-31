/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2021 see Authors.txt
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

#include "../BaseSplitter/BaseSplitter.h"
#include "DSUtil/ID3Tag.h"

#include <ExtLib/compat/Bento4/Ap4MpcAtomFactory.h>
#include <ExtLib/compat/Bento4/Ap4MpcPlayback.h>

class CMP4SplitterFile : public CBaseSplitterFileEx
{
	AP4_MpcAtomFactory m_AtomFactory;
	AP4_MpcPlayback* m_pPlayback;

	[[nodiscard]] HRESULT Init();

public:
	CMP4SplitterFile(IAsyncReader* const pReader, HRESULT& hr);
	virtual ~CMP4SplitterFile();

	[[nodiscard]] AP4_Movie* GetMovie() const;
	[[nodiscard]] constexpr AP4_MpcPlayback* GetPlayback() const noexcept { return m_pPlayback; }

	CID3Tag* m_pID3Tag{ nullptr };
};
