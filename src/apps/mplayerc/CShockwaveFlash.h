/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2017 see Authors.txt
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

/////////////////////////////////////////////////////////////////////////////
// CShockwaveFlash

class CShockwaveFlash : public CWnd
{
protected:
	DECLARE_DYNCREATE(CShockwaveFlash)
public:
	[[nodiscard]] const CLSID& GetClsid() const {
		static const CLSID clsid
			= { 0xD27CDB6E, 0xAE6D, 0x11CF, { 0x96, 0xB8, 0x44, 0x45, 0x53, 0x54, 0x0, 0x0 } };
		return clsid;
	}
	[[nodiscard]] virtual BOOL Create([[maybe_unused]] const LPCTSTR lpszClassName, const LPCTSTR lpszWindowName, const DWORD dwStyle,
						const RECT& rect, CWnd* const pParentWnd, const UINT nID, [[maybe_unused]]
						CCreateContext* const pContext = nullptr){
		return CreateControl(GetClsid(), lpszWindowName, dwStyle, rect, pParentWnd, nID);
	}

	[[nodiscard]] BOOL Create(const LPCTSTR lpszWindowName, const DWORD dwStyle, const RECT& rect, CWnd* const pParentWnd,
				const UINT nID, CFile* const pPersist = nullptr, const BOOL bStorage = FALSE,
				const BSTR bstrLicKey = nullptr){
		return CreateControl(GetClsid(), lpszWindowName, dwStyle, rect, pParentWnd, nID,
							 pPersist, bStorage, bstrLicKey);
	}

	// Attributes
public:

	// Operations
public:

	[[nodiscard]] long get_ReadyState() {
		long result;
		InvokeHelper(DISPID_READYSTATE, DISPATCH_PROPERTYGET, VT_I4, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	[[nodiscard]] long get_TotalFrames() {
		long result;
		InvokeHelper(0x7c, DISPATCH_PROPERTYGET, VT_I4, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	[[nodiscard]] BOOL get_Playing() {
		BOOL result;
		InvokeHelper(0x7d, DISPATCH_PROPERTYGET, VT_BOOL, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_Playing(const BOOL newValue) {
		static BYTE parms[] = VTS_BOOL ;
		InvokeHelper(0x7d, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] long get_Quality() {
		long result;
		InvokeHelper(0x69, DISPATCH_PROPERTYGET, VT_I4, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_Quality(const long newValue) {
		static BYTE parms[] = VTS_I4 ;
		InvokeHelper(0x69, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] long get_ScaleMode() {
		long result;
		InvokeHelper(0x78, DISPATCH_PROPERTYGET, VT_I4, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_ScaleMode(const long newValue) {
		static BYTE parms[] = VTS_I4 ;
		InvokeHelper(0x78, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] long get_AlignMode() {
		long result;
		InvokeHelper(0x79, DISPATCH_PROPERTYGET, VT_I4, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_AlignMode(const long newValue) {
		static BYTE parms[] = VTS_I4 ;
		InvokeHelper(0x79, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] long get_BackgroundColor() {
		long result;
		InvokeHelper(0x7b, DISPATCH_PROPERTYGET, VT_I4, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_BackgroundColor(const long newValue) {
		static BYTE parms[] = VTS_I4 ;
		InvokeHelper(0x7b, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] BOOL get_Loop() {
		BOOL result;
		InvokeHelper(0x6a, DISPATCH_PROPERTYGET, VT_BOOL, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_Loop(const BOOL newValue) {
		static BYTE parms[] = VTS_BOOL ;
		InvokeHelper(0x6a, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] CString get_Movie() {
		CString result;
		InvokeHelper(0x66, DISPATCH_PROPERTYGET, VT_BSTR, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_Movie(const LPCTSTR newValue) {
		static BYTE parms[] = VTS_BSTR ;
		InvokeHelper(0x66, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] long get_FrameNum() {
		long result;
		InvokeHelper(0x6b, DISPATCH_PROPERTYGET, VT_I4, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_FrameNum(const long newValue) {
		static BYTE parms[] = VTS_I4 ;
		InvokeHelper(0x6b, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	void SetZoomRect(const long left, const long top, const long right, const long bottom) {
		static BYTE parms[] = VTS_I4 VTS_I4 VTS_I4 VTS_I4 ;
		InvokeHelper(0x6d, DISPATCH_METHOD, VT_EMPTY, nullptr, parms, left, top, right, bottom);
	}
	void Zoom(const long factor) {
		static BYTE parms[] = VTS_I4 ;
		InvokeHelper(0x76, DISPATCH_METHOD, VT_EMPTY, nullptr, parms, factor);
	}
	void Pan(const long x, const long y, const long mode) {
		static BYTE parms[] = VTS_I4 VTS_I4 VTS_I4 ;
		InvokeHelper(0x77, DISPATCH_METHOD, VT_EMPTY, nullptr, parms, x, y, mode);
	}
	void Play() {
		InvokeHelper(0x70, DISPATCH_METHOD, VT_EMPTY, nullptr, nullptr);
	}
	void Stop() {
		InvokeHelper(0x71, DISPATCH_METHOD, VT_EMPTY, nullptr, nullptr);
	}
	void Back() {
		InvokeHelper(0x72, DISPATCH_METHOD, VT_EMPTY, nullptr, nullptr);
	}
	void Forward() {
		InvokeHelper(0x73, DISPATCH_METHOD, VT_EMPTY, nullptr, nullptr);
	}
	void Rewind() {
		InvokeHelper(0x74, DISPATCH_METHOD, VT_EMPTY, nullptr, nullptr);
	}
	void StopPlay() {
		InvokeHelper(0x7e, DISPATCH_METHOD, VT_EMPTY, nullptr, nullptr);
	}
	void GotoFrame(const long FrameNum) {
		static BYTE parms[] = VTS_I4 ;
		InvokeHelper(0x7f, DISPATCH_METHOD, VT_EMPTY, nullptr, parms, FrameNum);
	}
	[[nodiscard]] long CurrentFrame() {
		long result;
		InvokeHelper(0x80, DISPATCH_METHOD, VT_I4, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	[[nodiscard]] BOOL IsPlaying() {
		BOOL result;
		InvokeHelper(0x81, DISPATCH_METHOD, VT_BOOL, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	[[nodiscard]] long PercentLoaded() {
		long result;
		InvokeHelper(0x82, DISPATCH_METHOD, VT_I4, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	[[nodiscard]] BOOL FrameLoaded(const long FrameNum) {
		BOOL result;
		static BYTE parms[] = VTS_I4 ;
		InvokeHelper(0x83, DISPATCH_METHOD, VT_BOOL, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), parms, FrameNum);
		return result;
	}
	[[nodiscard]] long FlashVersion() {
		long result;
		InvokeHelper(0x84, DISPATCH_METHOD, VT_I4, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	[[nodiscard]] CString get_WMode() {
		CString result;
		InvokeHelper(0x85, DISPATCH_PROPERTYGET, VT_BSTR, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_WMode(const LPCTSTR newValue) {
		static BYTE parms[] = VTS_BSTR ;
		InvokeHelper(0x85, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] CString get_SAlign() {
		CString result;
		InvokeHelper(0x86, DISPATCH_PROPERTYGET, VT_BSTR, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_SAlign(const LPCTSTR newValue) {
		static BYTE parms[] = VTS_BSTR ;
		InvokeHelper(0x86, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] BOOL get_Menu() {
		BOOL result;
		InvokeHelper(0x87, DISPATCH_PROPERTYGET, VT_BOOL, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_Menu(const BOOL newValue) {
		static BYTE parms[] = VTS_BOOL ;
		InvokeHelper(0x87, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] CString get_Base() {
		CString result;
		InvokeHelper(0x88, DISPATCH_PROPERTYGET, VT_BSTR, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_Base(const LPCTSTR newValue) {
		static BYTE parms[] = VTS_BSTR ;
		InvokeHelper(0x88, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] CString get_Scale() {
		CString result;
		InvokeHelper(0x89, DISPATCH_PROPERTYGET, VT_BSTR, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_Scale(const LPCTSTR newValue) {
		static BYTE parms[] = VTS_BSTR ;
		InvokeHelper(0x89, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] BOOL get_DeviceFont() {
		BOOL result;
		InvokeHelper(0x8a, DISPATCH_PROPERTYGET, VT_BOOL, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_DeviceFont(const BOOL newValue) {
		static BYTE parms[] = VTS_BOOL ;
		InvokeHelper(0x8a, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] BOOL get_EmbedMovie() {
		BOOL result;
		InvokeHelper(0x8b, DISPATCH_PROPERTYGET, VT_BOOL, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_EmbedMovie(const BOOL newValue) {
		static BYTE parms[] = VTS_BOOL ;
		InvokeHelper(0x8b, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] CString get_BGColor() {
		CString result;
		InvokeHelper(0x8c, DISPATCH_PROPERTYGET, VT_BSTR, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_BGColor(const LPCTSTR newValue) {
		static BYTE parms[] = VTS_BSTR ;
		InvokeHelper(0x8c, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] CString get_Quality2() {
		CString result;
		InvokeHelper(0x8d, DISPATCH_PROPERTYGET, VT_BSTR, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_Quality2(const LPCTSTR newValue) {
		static BYTE parms[] = VTS_BSTR ;
		InvokeHelper(0x8d, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	void LoadMovie(const long layer, const LPCTSTR url) {
		static BYTE parms[] = VTS_I4 VTS_BSTR ;
		InvokeHelper(0x8e, DISPATCH_METHOD, VT_EMPTY, nullptr, parms, layer, url);
	}
	void TGotoFrame(const LPCTSTR target, const long FrameNum) {
		static BYTE parms[] = VTS_BSTR VTS_I4 ;
		InvokeHelper(0x8f, DISPATCH_METHOD, VT_EMPTY, nullptr, parms, target, FrameNum);
	}
	void TGotoLabel(const LPCTSTR target, const LPCTSTR label) {
		static BYTE parms[] = VTS_BSTR VTS_BSTR ;
		InvokeHelper(0x90, DISPATCH_METHOD, VT_EMPTY, nullptr, parms, target, label);
	}
	[[nodiscard]] long TCurrentFrame(const LPCTSTR target) {
		long result;
		static BYTE parms[] = VTS_BSTR ;
		InvokeHelper(0x91, DISPATCH_METHOD, VT_I4, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), parms, target);
		return result;
	}
	[[nodiscard]] CString TCurrentLabel(const LPCTSTR target) {
		CString result;
		static BYTE parms[] = VTS_BSTR ;
		InvokeHelper(0x92, DISPATCH_METHOD, VT_BSTR, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), parms, target);
		return result;
	}
	void TPlay(const LPCTSTR target) {
		static BYTE parms[] = VTS_BSTR ;
		InvokeHelper(0x93, DISPATCH_METHOD, VT_EMPTY, nullptr, parms, target);
	}
	void TStopPlay(const LPCTSTR target) {
		static BYTE parms[] = VTS_BSTR ;
		InvokeHelper(0x94, DISPATCH_METHOD, VT_EMPTY, nullptr, parms, target);
	}
	void SetVariable(const LPCTSTR name, const LPCTSTR value) {
		static BYTE parms[] = VTS_BSTR VTS_BSTR ;
		InvokeHelper(0x97, DISPATCH_METHOD, VT_EMPTY, nullptr, parms, name, value);
	}
	[[nodiscard]] CString GetVariable(const LPCTSTR name) {
		CString result;
		static BYTE parms[] = VTS_BSTR ;
		InvokeHelper(0x98, DISPATCH_METHOD, VT_BSTR, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), parms, name);
		return result;
	}
	void TSetProperty(const LPCTSTR target, const long property, const LPCTSTR value) {
		static BYTE parms[] = VTS_BSTR VTS_I4 VTS_BSTR ;
		InvokeHelper(0x99, DISPATCH_METHOD, VT_EMPTY, nullptr, parms, target, property, value);
	}
	[[nodiscard]] CString TGetProperty(const LPCTSTR target, const long property) {
		CString result;
		static BYTE parms[] = VTS_BSTR VTS_I4 ;
		InvokeHelper(0x9a, DISPATCH_METHOD, VT_BSTR, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), parms, target, property);
		return result;
	}
	void TCallFrame(const LPCTSTR target, const long FrameNum) {
		static BYTE parms[] = VTS_BSTR VTS_I4 ;
		InvokeHelper(0x9b, DISPATCH_METHOD, VT_EMPTY, nullptr, parms, target, FrameNum);
	}
	void TCallLabel(const LPCTSTR target, const LPCTSTR label) {
		static BYTE parms[] = VTS_BSTR VTS_BSTR ;
		InvokeHelper(0x9c, DISPATCH_METHOD, VT_EMPTY, nullptr, parms, target, label);
	}
	void TSetPropertyNum(const LPCTSTR target, const long property, const double value) {
		static BYTE parms[] = VTS_BSTR VTS_I4 VTS_R8 ;
		InvokeHelper(0x9d, DISPATCH_METHOD, VT_EMPTY, nullptr, parms, target, property, value);
	}
	[[nodiscard]] double TGetPropertyNum(const LPCTSTR target, const long property) {
		double result;
		static BYTE parms[] = VTS_BSTR VTS_I4 ;
		InvokeHelper(0x9e, DISPATCH_METHOD, VT_R8, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), parms, target, property);
		return result;
	}
	[[nodiscard]] double TGetPropertyAsNumber(const LPCTSTR target, const long property) {
		double result;
		static BYTE parms[] = VTS_BSTR VTS_I4 ;
		InvokeHelper(0xac, DISPATCH_METHOD, VT_R8, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), parms, target, property);
		return result;
	}
	[[nodiscard]] CString get_SWRemote() {
		CString result;
		InvokeHelper(0x9f, DISPATCH_PROPERTYGET, VT_BSTR, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_SWRemote(const LPCTSTR newValue) {
		static BYTE parms[] = VTS_BSTR ;
		InvokeHelper(0x9f, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] CString get_FlashVars() {
		CString result;
		InvokeHelper(0xaa, DISPATCH_PROPERTYGET, VT_BSTR, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_FlashVars(const LPCTSTR newValue) {
		static BYTE parms[] = VTS_BSTR ;
		InvokeHelper(0xaa, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}
	[[nodiscard]] CString get_AllowScriptAccess() {
		CString result;
		InvokeHelper(0xab, DISPATCH_PROPERTYGET, VT_BSTR, reinterpret_cast<void*>(const_cast<void*>(static_cast<const void*>(&result))), nullptr);
		return result;
	}
	void put_AllowScriptAccess(const LPCTSTR newValue) {
		static BYTE parms[] = VTS_BSTR ;
		InvokeHelper(0xab, DISPATCH_PROPERTYPUT, VT_EMPTY, nullptr, parms, newValue);
	}

};
