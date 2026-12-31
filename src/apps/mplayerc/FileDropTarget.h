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

#pragma once

#include <afxole.h>

class CDropTarget
{
public:
	explicit CDropTarget() {}

	[[nodiscard]] virtual DROPEFFECT OnDragEnter([[maybe_unused]] COleDataObject* const pDataObject, [[maybe_unused]] const DWORD dwKeyState, [[maybe_unused]] const CPoint point) {
		return DROPEFFECT_NONE;
	}
	[[nodiscard]] virtual DROPEFFECT OnDragOver([[maybe_unused]] COleDataObject* const pDataObject, [[maybe_unused]] const DWORD dwKeyState, [[maybe_unused]] const CPoint point) {
		return DROPEFFECT_NONE;
	}
	[[nodiscard]] virtual BOOL OnDrop([[maybe_unused]] COleDataObject* const pDataObject, [[maybe_unused]] const DROPEFFECT dropEffect, [[maybe_unused]] const CPoint point) {
		return FALSE;
	}
	[[nodiscard]] virtual DROPEFFECT OnDropEx([[maybe_unused]] COleDataObject* const pDataObject, [[maybe_unused]] const DROPEFFECT dropDefault, [[maybe_unused]] const DROPEFFECT dropList, [[maybe_unused]] const CPoint point) {
		return static_cast<DROPEFFECT>(-1);
	}
	virtual void OnDragLeave() {}
	[[nodiscard]] virtual DROPEFFECT OnDragScroll([[maybe_unused]] const DWORD dwKeyState, [[maybe_unused]] const CPoint point) {
		return DROPEFFECT_NONE;
	}
};

// CFileDropTarget command target

class CFileDropTarget : public COleDropTarget
{
	//	DECLARE_DYNAMIC(CFileDropTarget)

private:
	CDropTarget* m_pDropTarget;

public:
	explicit CFileDropTarget(CDropTarget* const pDropTarget);
	virtual ~CFileDropTarget();

protected:
	DECLARE_MESSAGE_MAP()

	DROPEFFECT OnDragEnter(CWnd* const pWnd, COleDataObject* const pDataObject, const DWORD dwKeyState, const CPoint point);
	[[nodiscard]] DROPEFFECT OnDragOver(CWnd* const pWnd, COleDataObject* const pDataObject, const DWORD dwKeyState, const CPoint point);
	[[nodiscard]] BOOL OnDrop(CWnd* const pWnd, COleDataObject* const pDataObject, const DROPEFFECT dropEffect, const CPoint point);
	[[nodiscard]] DROPEFFECT OnDropEx(CWnd* const pWnd, COleDataObject* const pDataObject, const DROPEFFECT dropDefault, const DROPEFFECT dropList, const CPoint point);
	void OnDragLeave(CWnd* const pWnd);
	[[nodiscard]] DROPEFFECT OnDragScroll(CWnd* const pWnd, const DWORD dwKeyState, const CPoint point);
};
