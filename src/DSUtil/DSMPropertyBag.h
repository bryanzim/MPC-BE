/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2024 see Authors.txt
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

#include "IDSMResourceBag.h"

#include <map>
#include <unordered_map>
#include <mutex>

// IDSMPropertyBag

interface __declspec(uuid("232FD5D2-4954-41E7-BF9B-09E1257B1A95"))
IDSMPropertyBag :
public IPropertyBag2 {
	STDMETHOD(SetProperty) (LPCWSTR key, LPCWSTR value) PURE;
	STDMETHOD(SetProperty) (LPCWSTR key, VARIANT* var) PURE;
	STDMETHOD(GetProperty) (LPCWSTR key, BSTR* value) PURE;
	STDMETHOD(DelAllProperties) () PURE;
	STDMETHOD(DelProperty) (LPCWSTR key) PURE;
};

class IDSMPropertyBagImpl : public IDSMPropertyBag, public IPropertyBag
{
	std::mutex m_mutex;

protected:
	std::unordered_map<std::wstring, CStringW> m_properties; // unordered_map because no need to sort by key here

public:
	explicit IDSMPropertyBagImpl() = default;
	~IDSMPropertyBagImpl() = default;

	// IPropertyBag

	[[nodiscard]] STDMETHODIMP Read(const LPCOLESTR pszPropName, VARIANT* const pVar, IErrorLog* const pErrorLog)override;
	[[nodiscard]] STDMETHODIMP Write(const LPCOLESTR pszPropName, VARIANT* const pVar)override;

	// IPropertyBag2

	[[nodiscard]] STDMETHODIMP Read(const ULONG cProperties, PROPBAG2* const pPropBag, IErrorLog* const pErrLog, VARIANT* const pvarValue, HRESULT* const phrError)override;
	[[nodiscard]] STDMETHODIMP Write(const ULONG cProperties, PROPBAG2* const pPropBag, VARIANT* const pvarValue)override;
	[[nodiscard]] STDMETHODIMP CountProperties(ULONG* const pcProperties)override;
	[[nodiscard]] STDMETHODIMP GetPropertyInfo(ULONG iProperty, const ULONG cProperties, PROPBAG2* const pPropBag, ULONG* const pcProperties)override;
	[[nodiscard]] STDMETHODIMP LoadObject(const LPCOLESTR pstrName, const DWORD dwHint, IUnknown* const pUnkObject, IErrorLog* const pErrLog)override;

	// IDSMPropertyBag

	[[nodiscard]] STDMETHODIMP SetProperty(const LPCWSTR key, const LPCWSTR value)override;
	[[nodiscard]] STDMETHODIMP SetProperty(const LPCWSTR key, VARIANT* const var)override;
	[[nodiscard]] STDMETHODIMP GetProperty(const LPCWSTR key, BSTR* const value)override;
	[[nodiscard]] STDMETHODIMP DelAllProperties()override;
	[[nodiscard]] STDMETHODIMP DelProperty(const LPCWSTR key)override;
};

class CDSMResource
{
public:
	DWORD_PTR tag;
	CStringW name, desc, mime;
	std::vector<BYTE> data;
	explicit CDSMResource();
	CDSMResource(const CDSMResource& r);
	CDSMResource(const LPCWSTR name, const LPCWSTR desc, const LPCWSTR mime, BYTE* const pData, const int len, const DWORD_PTR tag = 0U);
	virtual ~CDSMResource();
	CDSMResource& operator = (const CDSMResource& r);

	// global access to all resources
	static CCritSec m_csResources;
	static std::map<std::uintptr_t, CDSMResource*> m_resources;
};

class IDSMResourceBagImpl : public IDSMResourceBag
{
protected:
	std::vector<CDSMResource> m_resources;

public:
	explicit IDSMResourceBagImpl();

	void operator += (const CDSMResource& r) { m_resources.emplace_back(r); }

	// IDSMResourceBag

	STDMETHODIMP_(DWORD) ResGetCount() override;
	[[nodiscard]] STDMETHODIMP ResGet(const DWORD iIndex, BSTR* const ppName, BSTR* const ppDesc, BSTR* const ppMime, BYTE** const ppData, DWORD* const pDataLen, DWORD_PTR* const pTag = nullptr)override;
	[[nodiscard]] STDMETHODIMP ResSet(const DWORD iIndex, const LPCWSTR pName, const LPCWSTR pDesc, const LPCWSTR pMime, BYTE* const pData, const DWORD len, const DWORD_PTR tag = 0U)override;
	[[nodiscard]] STDMETHODIMP ResAppend(const LPCWSTR pName, const LPCWSTR pDesc, const LPCWSTR pMime, BYTE* const pData, const DWORD len, const DWORD_PTR tag = 0U)override;
	[[nodiscard]] STDMETHODIMP ResRemoveAt(const DWORD iIndex)override;
	[[nodiscard]] STDMETHODIMP ResRemoveAll(const DWORD_PTR tag = 0U)override;
};

// IDSMChapterBag

interface __declspec(uuid("2D0EBE73-BA82-4E90-859B-C7C48ED3650F"))
IDSMChapterBag :
public IUnknown {
	STDMETHOD_(DWORD, ChapGetCount) () PURE;
	STDMETHOD(ChapGet) (DWORD iIndex, REFERENCE_TIME* prt, BSTR* ppName) PURE;
	STDMETHOD(ChapSet) (DWORD iIndex, REFERENCE_TIME rt, LPCWSTR pName) PURE;
	STDMETHOD(ChapAppend) (REFERENCE_TIME rt, LPCWSTR pName) PURE;
	STDMETHOD(ChapRemoveAt) (DWORD iIndex) PURE;
	STDMETHOD(ChapRemoveAll) () PURE;
	STDMETHOD_(long, ChapLookup) (REFERENCE_TIME* prt, BSTR* ppName) PURE;
	STDMETHOD(ChapSort) () PURE;
};

class CDSMChapter
{
	static int counter;
	int order;

public:
	REFERENCE_TIME rt;
	CStringW name;
	explicit CDSMChapter();
	CDSMChapter(const REFERENCE_TIME rt, const LPCWSTR name);
	//CDSMChapter& operator = (const CDSMChapter& c);
	[[nodiscard]] static int Compare(const void* const a, const void* const b);
};

class IDSMChapterBagImpl : public IDSMChapterBag
{
protected:
	std::vector<CDSMChapter> m_chapters;
	bool m_fSorted;

public:
	explicit IDSMChapterBagImpl();

	void operator += (const CDSMChapter& c) { m_chapters.emplace_back(c); m_fSorted = false; }

	// IDSMChapterBag

	STDMETHODIMP_(DWORD) ChapGetCount() override;
	[[nodiscard]] STDMETHODIMP ChapGet(const DWORD iIndex, REFERENCE_TIME* const prt, BSTR* const ppName = nullptr)override;
	[[nodiscard]] STDMETHODIMP ChapSet(const DWORD iIndex, const REFERENCE_TIME rt, const LPCWSTR pName)override;
	[[nodiscard]] STDMETHODIMP ChapAppend(const REFERENCE_TIME rt, const LPCWSTR pName)override;
	[[nodiscard]] STDMETHODIMP ChapRemoveAt(const DWORD iIndex)override;
	[[nodiscard]] STDMETHODIMP ChapRemoveAll()override;
	STDMETHODIMP_(long) ChapLookup(REFERENCE_TIME* const prt, BSTR* const ppName = nullptr) override;
	[[nodiscard]] STDMETHODIMP ChapSort()override;
};

class CDSMChapterBag : public CUnknown, public IDSMChapterBagImpl
{
public:
	CDSMChapterBag(const LPUNKNOWN pUnk, HRESULT* const phr);

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv)override;
};

template<class T>
int range_bsearch(const std::vector<T>& array, const REFERENCE_TIME rt)
{
	int i{ 0 }, j{ static_cast<int>(array.size() - 1U) }, ret{ -1 };
	if ((j >= 0) && (rt >= array[j].rt)) {
		return j;
	}
	while (i < j) {
		int mid{ static_cast<int>((i + j) >> 1) };
		const REFERENCE_TIME midrt{ array[mid].rt };
		if (rt == midrt) {
			ret = mid;
			break;
		} else if (rt < midrt) {
			ret = -1;
			if (j == mid) {
				--mid;
			}
			j = mid;
		} else if (rt > midrt) {
			ret = mid;
			if (i == mid) {
				++mid;
			}
			i = mid;
		}
	}
	return ret;
}
