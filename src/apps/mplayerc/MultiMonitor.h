/*
 * (C) 2002 Donald Kackman (don@itsEngineering.com)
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

class CMonitor : public CObject
{
public:
	explicit CMonitor();
	CMonitor( const CMonitor& monitor );
	virtual ~CMonitor();

	void Attach( const HMONITOR hMonitor );
	[[nodiscard]] HMONITOR Detach();

	void ClipRectToMonitor( const LPRECT lprc, const BOOL UseWorkAreaRect = FALSE ) const;
	void CenterRectToMonitor(const LPRECT lprc, const BOOL UseWorkAreaRect = FALSE, const CRect& inflateRect = {}) const;
	void CenterWindowToMonitor( CWnd* const pWnd, const BOOL UseWorkAreaRect = FALSE ) const;

	[[nodiscard]] HDC CreateMonDC() const;

	void GetMonitorRect( const LPRECT lprc ) const;
	void GetWorkAreaRect( const LPRECT lprc ) const;

	void GetName( CString& string ) const;
	void GetDeviceId( CString& string ) const;

	[[nodiscard]] int GetBitsPerPixel() const;

	[[nodiscard]] BOOL IsOnMonitor( const POINT pt ) const;
	[[nodiscard]] BOOL IsOnMonitor( const CWnd* const pWnd ) const;
	[[nodiscard]] BOOL IsOnMonitor( const LPRECT lprc ) const;

	[[nodiscard]] BOOL IsPrimaryMonitor() const;
	[[nodiscard]] BOOL IsMonitor() const;

	[[nodiscard]] constexpr operator HMONITOR() const noexcept { return m_hMonitor; }

	BOOL operator ==( const CMonitor& monitor ) const {
		return m_hMonitor == reinterpret_cast<HMONITOR>(static_cast<void*>(monitor));
	}

	BOOL operator !=( const CMonitor& monitor ) const {
		return !( *this == monitor );
	}

	CMonitor& operator =( const CMonitor& monitor ) {
		m_hMonitor = reinterpret_cast<HMONITOR>(static_cast<void*>(monitor));
		return *this;
	}

private:
	HMONITOR m_hMonitor;
};

class CMonitors : public CObject
{
public:
	explicit CMonitors();
	virtual ~CMonitors();

	[[nodiscard]] CMonitor GetMonitor( const int index ) const;

	[[nodiscard]] int GetCount() const   {
		return static_cast<int>(m_MonitorArray.GetCount());
	}

	[[nodiscard]] static CMonitor GetNearestMonitor( const LPRECT lprc );
	[[nodiscard]] static CMonitor GetNearestMonitor( const POINT pt );
	[[nodiscard]] static CMonitor GetNearestMonitor( const CWnd* const pWnd );

	[[nodiscard]] static BOOL IsOnScreen( const POINT pt );
	[[nodiscard]] static BOOL IsOnScreen( const CWnd* const pWnd );
	[[nodiscard]] static BOOL IsOnScreen( const LPRECT lprc );

	static void GetVirtualDesktopRect( const LPRECT lprc );

	[[nodiscard]] static BOOL IsMonitor( const HMONITOR hMonitor );

	[[nodiscard]] static CMonitor GetPrimaryMonitor();
	[[nodiscard]] static BOOL AllMonitorsShareDisplayFormat();

	[[nodiscard]] static int GetMonitorCount();

private:
	CObArray m_MonitorArray;

	struct tagMATCHMONITOR  {
		HMONITOR target;
		BOOL foundMatch;
	};
	using MATCHMONITOR = tagMATCHMONITOR;
	using LPMATCHMONITOR = MATCHMONITOR*;

	static BOOL CALLBACK FindMatchingMonitorHandle(
		const HMONITOR hMonitor,
		const HDC hdcMonitor,
		const LPRECT lprcMonitor,
		const LPARAM dwData
	);

	struct tagADDMONITOR  {
		CObArray* pMonitors;
		int currentIndex;
	};
	using ADDMONITOR = tagADDMONITOR;
	using LPADDMONITOR = ADDMONITOR*;

	static BOOL CALLBACK AddMonitorsCallBack(
		const HMONITOR hMonitor,
		const HDC hdcMonitor,
		const LPRECT lprcMonitor,
		const LPARAM dwData
	);
};
