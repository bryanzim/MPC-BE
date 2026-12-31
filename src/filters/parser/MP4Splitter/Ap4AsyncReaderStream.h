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

#include <ExtLib/Bento4/Source/C++/Core/Ap4.h>
#include <ExtLib/Bento4/Source/C++/Core/Ap4File.h>
#include <ExtLib/Bento4/Source/C++/Core/Ap4ByteStream.h>

class AP4_AsyncReaderStream : public AP4_ByteStream
{
	int m_refs;
	CBaseSplitterFile* m_pFile;

public:
	explicit AP4_AsyncReaderStream(CBaseSplitterFile* const pFile);
	virtual ~AP4_AsyncReaderStream();

	void AddReference();
	void Release();

	[[nodiscard]] AP4_Result ReadPartial(void* const buffer, const AP4_Size bytesToRead, AP4_Size& bytesRead)override;
	[[nodiscard]] AP4_Result WritePartial(const void* const buffer, const AP4_Size bytesToWrite, AP4_Size& bytesWritten)override;
	[[nodiscard]] AP4_Result Seek(const AP4_Position position)override;
	[[nodiscard]] AP4_Result Tell(AP4_Position& position)override;
	[[nodiscard]] AP4_Result GetSize(AP4_LargeSize& size)override;
};
