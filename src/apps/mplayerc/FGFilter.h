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

#define MERIT64(merit)             ((static_cast<UINT64>((merit))) << 16)
#define MERIT64_DO_NOT_USE         (MERIT64(MERIT_DO_NOT_USE))
#define MERIT64_DO_USE             (MERIT64(MERIT_DO_NOT_USE + 1))
#define MERIT64_UNLIKELY           (MERIT64(MERIT_UNLIKELY))
#define MERIT64_NORMAL             (MERIT64(MERIT_NORMAL))
#define MERIT64_PREFERRED          (MERIT64(MERIT_PREFERRED))
#define MERIT64_RENDERER           (MERIT64(MERIT_PREFERRED + 1) + 0x100) // more than "RDP DShow Redirection Filter"
#define MERIT64_ABOVE_DSHOW        (MERIT64(1) << 32)
#define MERIT64_EXT_FILTERS_PREFER (MERIT64_ABOVE_DSHOW + 0x2000)
#define MERIT64_HIGH               (MERIT64_ABOVE_DSHOW << 5)
#define MERIT64_HIGHEST            (MERIT64_ABOVE_DSHOW << 10)

class CFGFilter
{
protected:
	CLSID m_clsid;
	CStringW m_name;
	struct {
		union {
			UINT64 val;
			struct {
				UINT64 low:16, mid:32, high:16;
			};
		};
	} m_merit;
	std::list<GUID> m_types;

public:
	explicit CFGFilter(const CLSID& clsid, const CStringW name = L"", const UINT64 merit = MERIT64_DO_USE);
	virtual ~CFGFilter() {}

	[[nodiscard]] constexpr CLSID GetCLSID() const noexcept { return m_clsid; }
	[[nodiscard]] CStringW GetName() const noexcept { return m_name; }
	[[nodiscard]] constexpr UINT64 GetMerit() const noexcept {
		return m_merit.val;
	}
	[[nodiscard]] constexpr DWORD GetMeritForDirectShow() const noexcept {
		return m_merit.mid;
	}
	[[nodiscard]] const std::list<GUID>& GetTypes() const;
	void SetTypes(const std::list<GUID>& types);
	void SetMerit(const UINT64 merit);
	void SetName(const CString name);
	void AddType(const GUID& majortype, const GUID& subtype);
	[[nodiscard]] bool CheckTypes(const std::vector<GUID>& types, const bool fExactMatch) const;

	std::list<CString> m_protocols;
	std::list<CString> m_extensions;
	std::list<CString> m_chkbytes;
	// TODO: subtype?

	virtual HRESULT Create(IBaseFilter** ppBF, std::list<CComQIPtr<IUnknown, &IID_IUnknown>>& pUnks) PURE;

	[[nodiscard]] virtual CString GetType() const {
		return L"CFGFilter";
	}
};

class CFGFilterRegistry : public CFGFilter
{
protected:
	CStringW m_DisplayName;
	CComPtr<IMoniker> m_pMoniker;

	void ExtractFilterData(BYTE* const p, const UINT len);

public:
	explicit CFGFilterRegistry(IMoniker* const pMoniker, const UINT64 merit = MERIT64_DO_USE);
	explicit CFGFilterRegistry(const CStringW DisplayName, const UINT64 merit = MERIT64_DO_USE);
	explicit CFGFilterRegistry(const CLSID& clsid, const UINT64 merit = MERIT64_DO_USE);

	[[nodiscard]] CStringW GetDisplayName() const noexcept {
		return m_DisplayName;
	}
	[[nodiscard]] IMoniker* GetMoniker() const noexcept {
		return m_pMoniker;
	}

	HRESULT Create(IBaseFilter** const ppBF, std::list<CComQIPtr<IUnknown, &IID_IUnknown>>& pUnks) override;

	[[nodiscard]] virtual CString GetType() const override   {
		return L"CFGFilterRegistry";
	}
private:
	void QueryProperties();
};

template<class T>
class CFGFilterInternal : public CFGFilter
{
public:
	explicit CFGFilterInternal(const CStringW name = L"", const UINT64 merit = MERIT64_DO_USE) : CFGFilter{__uuidof(T), name, merit} {}

	HRESULT Create(IBaseFilter** const ppBF, [[maybe_unused]] std::list<CComQIPtr<IUnknown, &IID_IUnknown>>& pUnks) override {
		CheckPointer(ppBF, E_POINTER);

		HRESULT hr{ static_cast<HRESULT>(S_OK) };
		CComPtr<IBaseFilter> pBF{ DNew T(nullptr, &hr) };
		if (FAILED(hr)) {
			return hr;
		}

		*ppBF = pBF.Detach();

		return hr;
	}

	[[nodiscard]] virtual CString GetType() const override   {
		return L"CFGFilterInternal";
	}
};

class CFGFilterFile : public CFGFilter
{
protected:
	CString m_path;
	HINSTANCE m_hInst{ nullptr };

public:
	CFGFilterFile(const CLSID& clsid, const CString path, const CStringW name = L"", const UINT64 merit = MERIT64_DO_USE);

	HRESULT Create(IBaseFilter** const ppBF, std::list<CComQIPtr<IUnknown, &IID_IUnknown>>& pUnks) override;

	[[nodiscard]] virtual CString GetType() const override   {
		return L"CFGFilterFile";
	}
};

class CFGFilterVideoRenderer : public CFGFilter
{
protected:
	HWND m_hWnd;
	bool m_bIsPreview{};

public:
	CFGFilterVideoRenderer(const HWND hWnd, const CLSID& clsid, const CStringW name = L"", const UINT64 merit = MERIT64_DO_USE, const bool bIsPreview = false);

	HRESULT Create(IBaseFilter** const ppBF, std::list<CComQIPtr<IUnknown, &IID_IUnknown>>& pUnks) override;

	[[nodiscard]] virtual CString GetType() const override   {
		return L"CFGFilterVideoRenderer";
	}
};

class CFGFilterList
{
	struct filter_t {
		int index;
		CFGFilter* pFGF;
		int group;
		bool exactmatch, autodelete;
	};
	[[nodiscard]] static int filter_cmp(const filter_t& a, const filter_t& b);
	std::list<filter_t> m_filters;
	std::vector<CFGFilter*> m_sortedfilters;

public:
	explicit CFGFilterList();
	virtual ~CFGFilterList();

	[[nodiscard]] bool IsEmpty() const {
		return m_filters.empty();
	}
	void RemoveAll();
	void Insert(CFGFilter* const pFGF, const int group, const bool exactmatch = false, const bool autodelete = true);

	[[nodiscard]] unsigned GetSortedSize();
	[[nodiscard]] CFGFilter* GetFilter(const unsigned pos) const;
};
