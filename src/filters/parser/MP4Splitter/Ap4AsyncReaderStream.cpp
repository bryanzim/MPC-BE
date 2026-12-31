/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2026 see Authors.txt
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
#include "Ap4AsyncReaderStream.h"

AP4_AsyncReaderStream::AP4_AsyncReaderStream(CBaseSplitterFile* const pFile)
	: m_refs{1}
	, m_pFile{pFile}
{
	ASSERT(pFile);
}

AP4_AsyncReaderStream::~AP4_AsyncReaderStream()
{
	ASSERT(m_refs == 0);
}

void AP4_AsyncReaderStream::AddReference() {
	ASSERT(m_refs > 0);
	++m_refs;
}

void AP4_AsyncReaderStream::Release() {
	ASSERT(m_refs > 0);
	if (--m_refs == 0) {
		delete this;
	}
}

[[nodiscard]] AP4_Result AP4_AsyncReaderStream::ReadPartial(void* const buffer, const AP4_Size bytesToRead, AP4_Size& bytesRead){
	if (FAILED(m_pFile->ByteRead(buffer, bytesToRead))) {
		bytesRead = 0;
		return AP4_ERROR_READ_FAILED;
	}

	bytesRead = bytesToRead;
	return AP4_SUCCESS;
}

[[nodiscard]] AP4_Result AP4_AsyncReaderStream::WritePartial([[maybe_unused]] const void* const buffer, [[maybe_unused]] const AP4_Size bytesToWrite, AP4_Size& bytesWritten) {
	bytesWritten = 0;
	return AP4_ERROR_WRITE_FAILED;
}

[[nodiscard]] AP4_Result AP4_AsyncReaderStream::Seek(const AP4_Position position) {
	m_pFile->Seek(position);
	return (m_pFile->GetPos() == position) ? AP4_SUCCESS : AP4_FAILURE;
}

[[nodiscard]] AP4_Result AP4_AsyncReaderStream::Tell(AP4_Position& position) {
	position = static_cast<AP4_Position>(m_pFile->GetPos());
	return AP4_SUCCESS;
}

[[nodiscard]] AP4_Result AP4_AsyncReaderStream::GetSize(AP4_LargeSize& size) {
	size = m_pFile->IsStreaming() ? static_cast<AP4_LargeSize>(m_pFile->GetAvailable()) : static_cast<AP4_LargeSize>(m_pFile->GetLength());
	return AP4_SUCCESS;
}
