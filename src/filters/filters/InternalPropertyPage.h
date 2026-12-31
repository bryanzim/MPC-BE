/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2023 see Authors.txt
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

#include <afxcmn.h>
#include <map>
#include <HighDPI.h>

interface __declspec(uuid("03481710-D73E-4674-839F-03EDE2D60ED8"))
ISpecifyPropertyPages2 :
public ISpecifyPropertyPages {
	STDMETHOD (CreatePage) (const GUID& guid, IPropertyPage** ppPage) PURE;
};

class CInternalPropertyPageWnd : public CWnd, public CDPI
{
	bool m_fDirty;
	CComPtr<IPropertyPageSite> m_pPageSite;

protected:
	CFont m_font, m_monospacefont;
	int m_fontheight;

	// border: 0 - static or edit text without edges, 2 - radio bottom, 6 - edit text with edges
	void CalcTextRect(CRect& rect, const long x, const long y, const long w, const long border = 0);
	void CalcRect(CRect& rect, const long x, const long y, const long w, const long h);
	[[nodiscard]] virtual BOOL OnWndMsg(const UINT message, const WPARAM wParam, const LPARAM lParam, LRESULT* const pResult);

public:
	explicit CInternalPropertyPageWnd();

	void SetDirty(const bool fDirty = true) {
		m_fDirty = fDirty;
		if (m_pPageSite) {
			if (fDirty) {
				m_pPageSite->OnStatusChange(PROPPAGESTATUS_DIRTY);
			} else {
				m_pPageSite->OnStatusChange(PROPPAGESTATUS_CLEAN);
			}
		}
	}
	[[nodiscard]] constexpr bool GetDirty() const noexcept { return m_fDirty; }

	[[nodiscard]] virtual BOOL Create(IPropertyPageSite* const pPageSite, const LPCRECT pRect, CWnd* const pParentWnd);

	virtual bool OnConnect([[maybe_unused]] const std::list<CComQIPtr<IUnknown, &IID_IUnknown>>& pUnks) { return true; }
	virtual void OnDisconnect() {}
	[[nodiscard]] virtual bool OnActivate() { return true; }
	virtual void OnDeactivate() {}
	[[nodiscard]] virtual bool OnApply() { return true; }

	DECLARE_MESSAGE_MAP()
};

class CInternalPropertyPage
	: public CUnknown
	, public IPropertyPage
	, public CCritSec
{
	CComPtr<IPropertyPageSite> m_pPageSite;
	std::list<CComQIPtr<IUnknown, &IID_IUnknown>> m_pUnks;
	CInternalPropertyPageWnd* m_pWnd;

protected:
	virtual CInternalPropertyPageWnd* GetWindow() const PURE;
	virtual LPCWSTR GetWindowTitle() const PURE;
	virtual CSize GetWindowSize() const PURE;

public:
	CInternalPropertyPage(const LPUNKNOWN lpunk, HRESULT* const phr);
	virtual ~CInternalPropertyPage();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// IPropertyPage

	[[nodiscard]] STDMETHODIMP SetPageSite(IPropertyPageSite* const pPageSite);
	[[nodiscard]] STDMETHODIMP Activate(const HWND hwndParent, const LPCRECT pRect, const BOOL fModal);
	[[nodiscard]] STDMETHODIMP Deactivate();
	[[nodiscard]] STDMETHODIMP GetPageInfo(PROPPAGEINFO* const pPageInfo);
	[[nodiscard]] STDMETHODIMP SetObjects(const ULONG cObjects, LPUNKNOWN* const ppUnk);
	[[nodiscard]] STDMETHODIMP Show(const UINT nCmdShow);
	[[nodiscard]] STDMETHODIMP Move(const LPCRECT prect);
	[[nodiscard]] STDMETHODIMP IsPageDirty();
	[[nodiscard]] STDMETHODIMP Apply();
	[[nodiscard]] STDMETHODIMP Help(const LPCWSTR lpszHelpDir);
	[[nodiscard]] STDMETHODIMP TranslateAccelerator(const LPMSG lpMsg);
};

template<class WndClass>
class CInternalPropertyPageTempl : public CInternalPropertyPage
{
	[[nodiscard]] virtual CInternalPropertyPageWnd* GetWindow() const { return DNew WndClass(); }
	[[nodiscard]] virtual LPCWSTR GetWindowTitle() const { return WndClass::GetWindowTitle(); }
	[[nodiscard]] virtual CSize GetWindowSize() const { return WndClass::GetWindowSize(); }

public:
	CInternalPropertyPageTempl(const LPUNKNOWN lpunk, HRESULT* const phr)
		: CInternalPropertyPage{lpunk, phr} {
	}
};

class __declspec(uuid("A1EB391C-6089-4A87-9988-BE50872317D4"))
	CPinInfoWnd : public CInternalPropertyPageWnd
{
	CComQIPtr<IBaseFilter> m_pBF;

	enum {
		IDC_PP_COMBO1 = 10000,
		IDC_PP_EDIT1,
	};

	CStatic m_pin_static;
	CComboBox m_pin_combo;
	CEdit m_info_edit;

	std::map<CLSID, CString> m_CachedExternalFilters;
	static std::map<CLSID, CString> m_CachedRegistryFilters;
public:
	explicit CPinInfoWnd();

	bool OnConnect(const std::list<CComQIPtr<IUnknown, &IID_IUnknown>>& pUnks);
	void OnDisconnect();
	[[nodiscard]] bool OnActivate();
	void OnDeactivate();
	[[nodiscard]] bool OnApply();

	[[nodiscard]] constexpr static LPCWSTR GetWindowTitle() noexcept { return L"Pin Info"; }
	[[nodiscard]] static CSize GetWindowSize() { return CSize{0, 0}; }

	DECLARE_MESSAGE_MAP()

	void OnCbnSelchangeCombo1();

protected:
	[[nodiscard]] virtual BOOL OnWndMsg(const UINT message, const WPARAM wParam, const LPARAM lParam, LRESULT* const pResult);
};
