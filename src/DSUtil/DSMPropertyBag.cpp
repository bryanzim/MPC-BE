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
#include <cstring>
#include <cstddef>

#include "DSUtil.h"
#include "DSMPropertyBag.h"

//
// IDSMPropertyBagImpl
//

// IPropertyBag

[[nodiscard]] STDMETHODIMP IDSMPropertyBagImpl::Read(const LPCOLESTR pszPropName, VARIANT* const pVar, [[maybe_unused]] IErrorLog* const pErrorLog){
	CheckPointer(pVar, E_POINTER);
	if (pVar->vt != VT_EMPTY) {
		return E_INVALIDARG;
	}

	std::lock_guard lock(m_mutex);

	const auto it{ m_properties.find(pszPropName) };
	if (it == m_properties.end()) {
		return E_FAIL;
	}
	CComVariant(it->second).Detach(pVar);
	return S_OK;
}

[[nodiscard]] STDMETHODIMP IDSMPropertyBagImpl::Write(const LPCOLESTR pszPropName, VARIANT* const pVar){
	return SetProperty(pszPropName, pVar);
}

// IPropertyBag2

[[nodiscard]] STDMETHODIMP IDSMPropertyBagImpl::Read(const ULONG cProperties, PROPBAG2* const pPropBag, [[maybe_unused]] IErrorLog* const pErrLog, VARIANT* const pvarValue, HRESULT* const phrError){
	CheckPointer(pPropBag, E_POINTER);
	CheckPointer(pvarValue, E_POINTER);
	CheckPointer(phrError, E_POINTER);

	std::lock_guard lock(m_mutex);

	for (ULONG i{ 0U }; i < cProperties; ++i) {
		const auto it{ m_properties.find(pPropBag[i].pstrName) };

		if (it != m_properties.end() ) {
			CComVariant(it->second).Detach(pvarValue);
			phrError[i] = S_OK;
		} else {
			phrError[i] = E_FAIL;
		}
	}
	return S_OK;
}

[[nodiscard]] STDMETHODIMP IDSMPropertyBagImpl::Write(const ULONG cProperties, PROPBAG2* const pPropBag, VARIANT* const pvarValue){
	CheckPointer(pPropBag, E_POINTER);
	CheckPointer(pvarValue, E_POINTER);
	for (ULONG i{ 0U }; i < cProperties; ++i) {
		SetProperty(pPropBag[i].pstrName, &pvarValue[i]);
	}
	return S_OK;
}

[[nodiscard]] STDMETHODIMP IDSMPropertyBagImpl::CountProperties(ULONG* const pcProperties){
	CheckPointer(pcProperties, E_POINTER);

	std::lock_guard lock(m_mutex);

	*pcProperties = static_cast<ULONG>(m_properties.size());
	return S_OK;
}

[[nodiscard]] STDMETHODIMP IDSMPropertyBagImpl::GetPropertyInfo(ULONG iProperty, const ULONG cProperties, PROPBAG2* const pPropBag, ULONG* const pcProperties){
	CheckPointer(pPropBag, E_POINTER);
	CheckPointer(pcProperties, E_POINTER);

	std::lock_guard lock(m_mutex);

	if (iProperty + cProperties > static_cast<ULONG>(m_properties.size())) {
		return E_FAIL;
	}

	auto it{ m_properties.cbegin() };
	std::advance(it, iProperty);

	for (ULONG i{ 0U }; i < cProperties; ++i, ++iProperty, ++(*pcProperties)) {
		auto& key{ it->first };
		pPropBag[i].pstrName = static_cast<BSTR>(::CoTaskMemAlloc((key.length()+1)*sizeof(WCHAR)));
		if (!pPropBag[i].pstrName) {
			return E_FAIL;
		}
		::wcscpy_s(pPropBag[i].pstrName, key.length()+1, key.c_str());
	}
	return S_OK;
}

[[nodiscard]] STDMETHODIMP IDSMPropertyBagImpl::LoadObject([[maybe_unused]] const LPCOLESTR pstrName, [[maybe_unused]] const DWORD dwHint, [[maybe_unused]] IUnknown* const pUnkObject, [[maybe_unused]] IErrorLog* const pErrLog) {
	return E_NOTIMPL;
}

// IDSMProperyBag

[[nodiscard]] HRESULT IDSMPropertyBagImpl::SetProperty(const LPCWSTR key, const LPCWSTR value) {
	CheckPointer(key, E_POINTER);
	CheckPointer(value, E_POINTER);

	std::lock_guard lock(m_mutex);

	const auto it{ m_properties.find(key) };
	if (it != m_properties.end()) {
		it->second = value;
	} else {
		m_properties.emplace(key, value);
	}

	return S_OK;
}

[[nodiscard]] HRESULT IDSMPropertyBagImpl::SetProperty(const LPCWSTR key, VARIANT* const var){
	CheckPointer(key, E_POINTER);
	CheckPointer(var, E_POINTER);
	if ((var->vt & (VT_BSTR | VT_BYREF)) != VT_BSTR) {
		return E_INVALIDARG;
	}
	return SetProperty(key, var->bstrVal);
}

[[nodiscard]] HRESULT IDSMPropertyBagImpl::GetProperty(const LPCWSTR key, BSTR* const value){
	CheckPointer(key, E_POINTER);
	CheckPointer(value, E_POINTER);

	std::lock_guard lock(m_mutex);

	const auto it{ m_properties.find(key) };
	if (it == m_properties.end()) {
		return E_FAIL;
	}
	*value = it->second.AllocSysString();
	return S_OK;
}

[[nodiscard]] HRESULT IDSMPropertyBagImpl::DelAllProperties() {
	std::lock_guard lock(m_mutex);

	m_properties.clear();
	return S_OK;
}

[[nodiscard]] HRESULT IDSMPropertyBagImpl::DelProperty(const LPCWSTR key) {
	std::lock_guard lock(m_mutex);

	return m_properties.erase(key) ? S_OK : S_FALSE;
}

//
// CDSMResource
//

// global access to all resources
CCritSec CDSMResource::m_csResources;
std::map<std::uintptr_t, CDSMResource*> CDSMResource::m_resources;

CDSMResource::CDSMResource()
	: mime{L"application/octet-stream"}
	, tag{0}
{
	CAutoLock cAutoLock(&m_csResources);
	m_resources[reinterpret_cast<std::uintptr_t>(this)] = this;
}

CDSMResource::CDSMResource(const CDSMResource& r)
{
	*this = r;

	CAutoLock cAutoLock(&m_csResources);
	m_resources[reinterpret_cast<std::uintptr_t>(this)] = this;
}

CDSMResource::CDSMResource(const LPCWSTR name, const LPCWSTR desc, const LPCWSTR mime, BYTE* const pData, const int len, const DWORD_PTR tag)
{
	this->name = name;
	this->desc = desc;
	this->mime = mime;
	data.assign(pData, pData + len);
	this->tag = tag;

	CAutoLock cAutoLock(&m_csResources);
	m_resources[reinterpret_cast<std::uintptr_t>(this)] = this;
}

CDSMResource::~CDSMResource()
{
	CAutoLock cAutoLock(&m_csResources);
	m_resources.erase(reinterpret_cast<std::uintptr_t>(this));
}

CDSMResource& CDSMResource::operator = (const CDSMResource& r)
{
	if ( this != &r ) {
		tag = r.tag;
		name = r.name;
		desc = r.desc;
		mime = r.mime;
		data = r.data;
	}
	return *this;
}

//
// IDSMResourceBagImpl
//

IDSMResourceBagImpl::IDSMResourceBagImpl() = default;

// IDSMResourceBag

STDMETHODIMP_(DWORD) IDSMResourceBagImpl::ResGetCount()
{
	return static_cast<DWORD>(m_resources.size());
}

[[nodiscard]] STDMETHODIMP IDSMResourceBagImpl::ResGet(const DWORD iIndex, BSTR* const ppName, BSTR* const ppDesc, BSTR* const ppMime, BYTE** const ppData, DWORD* const pDataLen, DWORD_PTR* const pTag){
	if (ppData) {
		CheckPointer(pDataLen, E_POINTER);
	}

	if (iIndex >= m_resources.size()) {
		return E_INVALIDARG;
	}

	CDSMResource& r{ m_resources[iIndex] };

	if (ppName) {
		*ppName = r.name.AllocSysString();
	}
	if (ppDesc) {
		*ppDesc = r.desc.AllocSysString();
	}
	if (ppMime) {
		*ppMime = r.mime.AllocSysString();
	}
	if (ppData) {
		*pDataLen = static_cast<DWORD>(r.data.size());
		std::memcpy(*ppData = reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(::CoTaskMemAlloc(*pDataLen)))), r.data.data(), *pDataLen);
	}
	if (pTag) {
		*pTag = r.tag;
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP IDSMResourceBagImpl::ResSet(const DWORD iIndex, const LPCWSTR pName, const LPCWSTR pDesc, const LPCWSTR pMime, BYTE* const pData, const DWORD len, const DWORD_PTR tag){
	if (iIndex >= m_resources.size()) {
		return E_INVALIDARG;
	}

	CDSMResource& r{ m_resources[iIndex] };

	if (pName) {
		r.name = pName;
	}
	if (pDesc) {
		r.desc = pDesc;
	}
	if (pMime) {
		r.mime = pMime;
	}
	if (pData && len) {
		r.data.assign(pData, pData + len);
	} else {
		r.data.clear();
	}
	r.tag = tag;

	return S_OK;
}

[[nodiscard]] STDMETHODIMP IDSMResourceBagImpl::ResAppend(const LPCWSTR pName, const LPCWSTR pDesc, const LPCWSTR pMime, BYTE* const pData, const DWORD len, const DWORD_PTR tag){
	m_resources.emplace_back(CDSMResource());

	return ResSet(static_cast<DWORD>(m_resources.size()) - 1, pName, pDesc, pMime, pData, len, tag);
}

[[nodiscard]] STDMETHODIMP IDSMResourceBagImpl::ResRemoveAt(const DWORD iIndex) {
	if (iIndex >= m_resources.size()) {
		return E_INVALIDARG;
	}

	m_resources.erase(m_resources.begin() + iIndex);

	return S_OK;
}

[[nodiscard]] STDMETHODIMP IDSMResourceBagImpl::ResRemoveAll(const DWORD_PTR tag) {
	if (tag) {
		for (std::ptrdiff_t i{ static_cast<std::ptrdiff_t>(m_resources.size() - 1) }; i >= 0; --i)
			{ if (m_resources[i].tag == tag) {
				m_resources.erase(m_resources.begin() + i);
			} }
	} else {
		m_resources.clear();
	}

	return S_OK;
}

//
// CDSMChapter
//

CDSMChapter::CDSMChapter()
{
	order = ++counter;
	rt = 0;
}

CDSMChapter::CDSMChapter(const REFERENCE_TIME rt, const LPCWSTR name)
{
	order = ++counter;
	this->rt = rt;
	this->name = name;
}

//CDSMChapter& CDSMChapter::operator = (const CDSMChapter& c)
//{
//	if ( this != &c ) {
//		order = c.counter;
//		rt = c.rt;
//		name = c.name;
//	}
//	return *this;
//}

int CDSMChapter::counter = 0;

[[nodiscard]] int CDSMChapter::Compare(const void* const a, const void* const b){
	const CDSMChapter* const ca{ static_cast<const CDSMChapter*>(a) };
	const CDSMChapter* const cb{ static_cast<const CDSMChapter*>(b) };

	if (ca->rt > cb->rt) {
		return 1;
	} else if (ca->rt < cb->rt) {
		return -1;
	}

	return ca->order - cb->order;
}

//
// IDSMChapterBagImpl
//

IDSMChapterBagImpl::IDSMChapterBagImpl()
{
	m_fSorted = false;
}

// IDSMRChapterBag

STDMETHODIMP_(DWORD) IDSMChapterBagImpl::ChapGetCount()
{
	return static_cast<DWORD>(m_chapters.size());
}

[[nodiscard]] STDMETHODIMP IDSMChapterBagImpl::ChapGet(const DWORD iIndex, REFERENCE_TIME* const prt, BSTR* const ppName){
	if (iIndex >= m_chapters.size()) {
		return E_INVALIDARG;
	}

	CDSMChapter& c{ m_chapters[iIndex] };

	if (prt) {
		*prt = c.rt;
	}
	if (ppName) {
		*ppName = c.name.AllocSysString();
	}

	return S_OK;
}

[[nodiscard]] STDMETHODIMP IDSMChapterBagImpl::ChapSet(const DWORD iIndex, const REFERENCE_TIME rt, const LPCWSTR pName) {
	if (iIndex >= m_chapters.size()) {
		return E_INVALIDARG;
	}

	CDSMChapter& c{ m_chapters[iIndex] };

	c.rt = rt;
	if (pName) {
		c.name = pName;
	}

	m_fSorted = false;

	return S_OK;
}

[[nodiscard]] STDMETHODIMP IDSMChapterBagImpl::ChapAppend(const REFERENCE_TIME rt, const LPCWSTR pName) {
	m_chapters.emplace_back(CDSMChapter());

	return ChapSet(static_cast<DWORD>(m_chapters.size()) - 1, rt, pName);
}

[[nodiscard]] STDMETHODIMP IDSMChapterBagImpl::ChapRemoveAt(const DWORD iIndex) {
	if (iIndex >= m_chapters.size()) {
		return E_INVALIDARG;
	}

	m_chapters.erase(m_chapters.begin() + iIndex);

	return S_OK;
}

[[nodiscard]] STDMETHODIMP IDSMChapterBagImpl::ChapRemoveAll() {
	m_chapters.clear();

	m_fSorted = false;

	return S_OK;
}

STDMETHODIMP_(long) IDSMChapterBagImpl::ChapLookup(REFERENCE_TIME* const prt, BSTR* const ppName)
{
	CheckPointer(prt, -1);

	ChapSort();

	const int i{ static_cast<int>(range_bsearch(m_chapters, *prt)) };
	if (i < 0) {
		return -1;
	}

	*prt = m_chapters[i].rt;
	if (ppName) {
		*ppName = m_chapters[i].name.AllocSysString();
	}

	return i;
}

[[nodiscard]] STDMETHODIMP IDSMChapterBagImpl::ChapSort() {
	if (m_fSorted) {
		return S_FALSE;
	}

	std::qsort(m_chapters.data(), m_chapters.size(), sizeof(CDSMChapter), CDSMChapter::Compare); // std::sort corrupts the value "order"

	m_fSorted = true;
	return S_OK;
}

//
// CDSMChapterBag
//

CDSMChapterBag::CDSMChapterBag([[maybe_unused]] const LPUNKNOWN pUnk, [[maybe_unused]] HRESULT* const phr)
	: CUnknown{L"CDSMChapterBag", nullptr}
{
}

[[nodiscard]] STDMETHODIMP CDSMChapterBag::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	CheckPointer(ppv, E_POINTER);

	return
		QI(IDSMChapterBag)
		__super::NonDelegatingQueryInterface(riid, ppv);
}
