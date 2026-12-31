/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2014 see Authors.txt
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
#include "FileDropTarget.h"


// CFileDropTarget

//IMPLEMENT_DYNAMIC(CFileDropTarget, COleDropTarget)
CFileDropTarget::CFileDropTarget(CDropTarget* const pDropTarget)
	: m_pDropTarget{pDropTarget}
{
	ASSERT(m_pDropTarget);
}

CFileDropTarget::~CFileDropTarget()
{
}

[[nodiscard]] DROPEFFECT CFileDropTarget::OnDragEnter([[maybe_unused]] CWnd* const pWnd, COleDataObject* const pDataObject, const DWORD dwKeyState, const CPoint point){
	return m_pDropTarget ? m_pDropTarget->OnDragEnter(pDataObject, dwKeyState, point) : DROPEFFECT_NONE;
}

[[nodiscard]] DROPEFFECT CFileDropTarget::OnDragOver([[maybe_unused]] CWnd* const pWnd, COleDataObject* const pDataObject, const DWORD dwKeyState, const CPoint point){
	return m_pDropTarget ? m_pDropTarget->OnDragOver(pDataObject, dwKeyState, point) : DROPEFFECT_NONE;
}

[[nodiscard]] BOOL CFileDropTarget::OnDrop([[maybe_unused]] CWnd* const pWnd, COleDataObject* const pDataObject, const DROPEFFECT dropEffect, const CPoint point){
	return m_pDropTarget ? m_pDropTarget->OnDrop(pDataObject, dropEffect, point) : DROPEFFECT_NONE;
}

[[nodiscard]] DROPEFFECT CFileDropTarget::OnDropEx([[maybe_unused]] CWnd* const pWnd, COleDataObject* const pDataObject, const DROPEFFECT dropDefault, const DROPEFFECT dropList, const CPoint point){
	return m_pDropTarget ? m_pDropTarget->OnDropEx(pDataObject, dropDefault, dropList, point) : DROPEFFECT_NONE;
}

void CFileDropTarget::OnDragLeave([[maybe_unused]] CWnd* const pWnd) {
	if (m_pDropTarget) {
		m_pDropTarget->OnDragLeave();
	}
}

[[nodiscard]] DROPEFFECT CFileDropTarget::OnDragScroll([[maybe_unused]] CWnd* const pWnd, const DWORD dwKeyState, const CPoint point) {
	return m_pDropTarget ? m_pDropTarget->OnDragScroll(dwKeyState, point) : DROPEFFECT_NONE;
}

BEGIN_MESSAGE_MAP(CFileDropTarget, COleDropTarget)
END_MESSAGE_MAP()
