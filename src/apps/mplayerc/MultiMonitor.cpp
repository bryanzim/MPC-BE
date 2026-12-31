/*
* (C) 2002 Donald Kackman (don@itsEngineering.com)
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
#include "MultiMonitor.h"
#include "DSUtil/std_helper.h"

CMonitor::CMonitor() : m_hMonitor{ nullptr }
{
}

CMonitor::CMonitor( const CMonitor& monitor  )
{
	m_hMonitor = reinterpret_cast<HMONITOR>(static_cast<void*>(monitor));
}

CMonitor::~CMonitor()
{
}

void CMonitor::Attach( const HMONITOR hMonitor ) {
	ASSERT( CMonitors::IsMonitor( hMonitor ) );

	m_hMonitor = hMonitor;
}

[[nodiscard]] HMONITOR CMonitor::Detach() {
	const HMONITOR hMonitor{ m_hMonitor };
	m_hMonitor = nullptr;
	return hMonitor;
}

[[nodiscard]] HDC CMonitor::CreateMonDC() const   {
	ASSERT( IsMonitor() );

	CString name;
	GetName( name );

	const HDC hdc{ ::CreateDCW( name, name, nullptr, nullptr ) };
	ASSERT( hdc != nullptr );

	CRect rect;
	GetMonitorRect( &rect );

	::SetViewportOrgEx( hdc, -rect.left, -rect.top, nullptr );
	::SetViewportExtEx( hdc, rect.Width(), rect.Height(), nullptr );

	return hdc;
}

[[nodiscard]] int CMonitor::GetBitsPerPixel() const   {
	const HDC hdc{ CreateMonDC() };
	const int ret{ static_cast<int>(::GetDeviceCaps( hdc, BITSPIXEL ) * ::GetDeviceCaps( hdc, PLANES )) };
	VERIFY( ::DeleteDC( hdc ) );

	return ret;
}

void CMonitor::GetName( CString& string ) const
  {
	ASSERT( IsMonitor() );

	MONITORINFOEXW mi;
	mi.cbSize = sizeof( mi );
	::GetMonitorInfoW( m_hMonitor, &mi );

	string = mi.szDevice;
}

void CMonitor::GetDeviceId( CString& string ) const
  {
	ASSERT( IsMonitor() );

	MONITORINFOEXW mi;
	mi.cbSize = sizeof( mi );
	::GetMonitorInfoW( m_hMonitor, &mi );

	DISPLAY_DEVICEW dd { sizeof(dd) };
	DWORD iDevNum{ 0U };
	while (EnumDisplayDevicesW(mi.szDevice, iDevNum, &dd, 0)) {
		if (dd.StateFlags & DISPLAY_DEVICE_ACTIVE && !(dd.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER)) {
			string = RegExpParse(dd.DeviceID, LR"(MONITOR\\(\S+\b)\\)");
			return;
		}
		++iDevNum;
	}
}

[[nodiscard]] BOOL CMonitor::IsOnMonitor( const POINT pt ) const   {
	CRect rect;
	GetMonitorRect( rect );

	return rect.PtInRect( pt );
}

[[nodiscard]] BOOL CMonitor::IsOnMonitor( const CWnd* const pWnd ) const   {
	CRect rect;
	GetMonitorRect( rect );

	ASSERT( ::IsWindow( pWnd->GetSafeHwnd() ) );
	CRect wndRect;
	pWnd->GetWindowRect( &wndRect );

	return rect.IntersectRect( rect, wndRect );
}

[[nodiscard]] BOOL CMonitor::IsOnMonitor( const LPRECT lprc ) const   {
	CRect rect;
	GetMonitorRect( rect );

	return rect.IntersectRect( rect, lprc );
}

void CMonitor::GetMonitorRect( const LPRECT lprc ) const
  {
	ASSERT( IsMonitor() );

	MONITORINFO mi;
	mi.cbSize = sizeof( mi );
	::GetMonitorInfoW( m_hMonitor, &mi );

	::SetRect( lprc, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right, mi.rcMonitor.bottom );
}

void CMonitor::GetWorkAreaRect( const LPRECT lprc ) const
  {
	ASSERT( IsMonitor() );

	MONITORINFO mi;
	mi.cbSize = sizeof( mi );
	::GetMonitorInfoW( m_hMonitor, &mi );

	::SetRect( lprc, mi.rcWork.left, mi.rcWork.top, mi.rcWork.right, mi.rcWork.bottom);
}

void CMonitor::CenterRectToMonitor( const LPRECT lprc, const BOOL UseWorkAreaRect, const CRect& inflateRect) const
  {
	const int w{ static_cast<int>(lprc->right - lprc->left) };
	const int h{ static_cast<int>(lprc->bottom - lprc->top) };

	CRect rect;
	if ( UseWorkAreaRect ) {
		GetWorkAreaRect( &rect );
	} else {
		GetMonitorRect( &rect );
	}

	rect.InflateRect(inflateRect);

	// Added rounding to get exactly the same rect as the CWnd::CenterWindow method returns.
	lprc->left   = lround(rect.left + ( rect.Width() - w ) / 2.0);
	lprc->top    = lround(rect.top + ( rect.Height() - h ) / 2.0);
	lprc->right  = lprc->left + w;
	lprc->bottom = lprc->top + h;
}

void CMonitor::CenterWindowToMonitor( CWnd* const pWnd, const BOOL UseWorkAreaRect ) const
  {
	ASSERT( IsMonitor() );
	ASSERT( pWnd );
	ASSERT( ::IsWindow( pWnd->m_hWnd ) );

	CRect rect;
	pWnd->GetWindowRect( &rect );
	CenterRectToMonitor( &rect, UseWorkAreaRect );
	// Check if we are a child window and modify the coordinates accordingly
	if (pWnd->GetStyle() & WS_CHILD) {
		pWnd->GetParent()->ScreenToClient(&rect);
	}
	pWnd->SetWindowPos( nullptr, rect.left, rect.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE );
}

void CMonitor::ClipRectToMonitor( const LPRECT lprc, const BOOL UseWorkAreaRect ) const
  {
	const int w{ static_cast<int>(lprc->right - lprc->left) };
	const int h{ static_cast<int>(lprc->bottom - lprc->top) };

	CRect rect;
	if ( UseWorkAreaRect ) {
		GetWorkAreaRect( &rect );
	} else {
		GetMonitorRect( &rect );
	}

	lprc->left   = std::max(rect.left, std::min(rect.right - w, lprc->left));
	lprc->top    = std::max(rect.top,  std::min(rect.bottom - h, lprc->top));
	lprc->right  = lprc->left + w;
	lprc->bottom = lprc->top  + h;
}

[[nodiscard]] BOOL CMonitor::IsPrimaryMonitor() const   {
	ASSERT( IsMonitor() );

	MONITORINFO mi;

	mi.cbSize = sizeof( mi );
	::GetMonitorInfoW( m_hMonitor, &mi );

	return mi.dwFlags == MONITORINFOF_PRIMARY;
}

[[nodiscard]] BOOL CMonitor::IsMonitor() const   {
	return CMonitors::IsMonitor( m_hMonitor );
}

CMonitors::CMonitors()
{
	// WARNING : GetSystemMetrics(SM_CMONITORS) return only visible display monitors, and  EnumDisplayMonitors
	// enumerate visible and pseudo invisible monitors !!!
	// m_MonitorArray.SetSize( GetMonitorCount() );

	ADDMONITOR addMonitor;
	addMonitor.pMonitors = &m_MonitorArray;
	addMonitor.currentIndex = 0;

	::EnumDisplayMonitors( nullptr, nullptr, AddMonitorsCallBack, reinterpret_cast<LPARAM>(&addMonitor) );
}

CMonitors::~CMonitors()
{
	for (int i{ 0 }; i < m_MonitorArray.GetSize(); ++i ) {
		delete m_MonitorArray.GetAt( i );
	}
}

BOOL CALLBACK CMonitors::AddMonitorsCallBack( const HMONITOR hMonitor, [[maybe_unused]] const HDC hdcMonitor, [[maybe_unused]] const LPRECT lprcMonitor, const LPARAM dwData )
{
	LPADDMONITOR pAddMonitor{ reinterpret_cast<LPADDMONITOR>(dwData) };

	CMonitor* const pMonitor{ DNew CMonitor };
	pMonitor->Attach( hMonitor );

	pAddMonitor->pMonitors->Add( pMonitor );
	++pAddMonitor->currentIndex;

	return TRUE;
}

[[nodiscard]] CMonitor CMonitors::GetPrimaryMonitor() {
	HMONITOR hMonitor{ ::MonitorFromPoint( CPoint{ 0,0 }, MONITOR_DEFAULTTOPRIMARY ) };
	ASSERT( IsMonitor( hMonitor ) );

	CMonitor monitor;
	monitor.Attach( hMonitor );
	ASSERT( monitor.IsPrimaryMonitor() );

	return monitor;
}

[[nodiscard]] BOOL CMonitors::IsMonitor( const HMONITOR hMonitor ) {
	if ( hMonitor == nullptr ) {
		return FALSE;
	}

	MATCHMONITOR match;
	match.target = hMonitor;
	match.foundMatch = FALSE;

	::EnumDisplayMonitors( nullptr, nullptr, FindMatchingMonitorHandle, reinterpret_cast<LPARAM>(&match) );

	return match.foundMatch;
}

BOOL CALLBACK CMonitors::FindMatchingMonitorHandle( const HMONITOR hMonitor, [[maybe_unused]] const HDC hdcMonitor, [[maybe_unused]] const LPRECT lprcMonitor, const LPARAM dwData )
{
	const LPMATCHMONITOR pMatch{ reinterpret_cast<LPMATCHMONITOR>(dwData) };

	if ( hMonitor == pMatch->target ) {

		pMatch->foundMatch = TRUE;
		return FALSE;
	}

	pMatch->foundMatch = FALSE;
	return TRUE;
}

[[nodiscard]] BOOL CMonitors::AllMonitorsShareDisplayFormat() {
	return ::GetSystemMetrics( SM_SAMEDISPLAYFORMAT );
}

[[nodiscard]] int CMonitors::GetMonitorCount() {
	return ::GetSystemMetrics(SM_CMONITORS);
}

[[nodiscard]] CMonitor CMonitors::GetMonitor( const int index ) const   {
	ASSERT( (index >= 0) && (index < m_MonitorArray.GetCount()) );

	CMonitor* const pMonitor{ static_cast<CMonitor*>(m_MonitorArray.GetAt( index )) };

	return *pMonitor;
}

void CMonitors::GetVirtualDesktopRect( const LPRECT lprc ) {
	::SetRect( lprc,
			   ::GetSystemMetrics( SM_XVIRTUALSCREEN ),
			   ::GetSystemMetrics( SM_YVIRTUALSCREEN ),
			   ::GetSystemMetrics( SM_CXVIRTUALSCREEN ),
			   ::GetSystemMetrics( SM_CYVIRTUALSCREEN ) );

}

[[nodiscard]] BOOL CMonitors::IsOnScreen( const LPRECT lprc ) {
	return ::MonitorFromRect( lprc, MONITOR_DEFAULTTONULL ) != nullptr;
}

[[nodiscard]] BOOL CMonitors::IsOnScreen( const POINT pt ) {
	return ::MonitorFromPoint( pt, MONITOR_DEFAULTTONULL ) != nullptr;
}

[[nodiscard]] BOOL CMonitors::IsOnScreen( const CWnd* const pWnd ) {
	return ::MonitorFromWindow( pWnd->GetSafeHwnd(), MONITOR_DEFAULTTONULL ) != nullptr;
}

[[nodiscard]] CMonitor CMonitors::GetNearestMonitor( const LPRECT lprc ) {
	CMonitor monitor;
	monitor.Attach( ::MonitorFromRect( lprc, MONITOR_DEFAULTTONEAREST ) );

	return monitor;
}

[[nodiscard]] CMonitor CMonitors::GetNearestMonitor( const POINT pt ) {
	CMonitor monitor;
	monitor.Attach( ::MonitorFromPoint( pt, MONITOR_DEFAULTTONEAREST ) );

	return monitor;
}

[[nodiscard]] CMonitor CMonitors::GetNearestMonitor( const CWnd* const pWnd ){
	ASSERT( pWnd );
	ASSERT( ::IsWindow( pWnd->m_hWnd ) );

	CMonitor monitor;
	monitor.Attach( ::MonitorFromWindow( pWnd->GetSafeHwnd(), MONITOR_DEFAULTTONEAREST ) );

	return monitor;
}
