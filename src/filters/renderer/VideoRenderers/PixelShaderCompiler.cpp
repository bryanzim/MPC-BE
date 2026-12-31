/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2022 see Authors.txt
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

#include "apps/mplayerc/resource.h"
#include "PixelShaderCompiler.h"

[[nodiscard]] HINSTANCE GetD3dcompilerDll() {
	static HINSTANCE s_hD3dcompilerDll{ ::LoadLibraryW(L"d3dcompiler_47.dll") }; // Windows Kits\8.1\Redist\D3D\[x86|x64]\d3dcompiler_47.dll

#ifdef _DEBUG
	if (s_hD3dcompilerDll == nullptr) {
		// try an absolute path (needed when running the debug version outside of Visual Studio)
		PWSTR pathProgramFilesX86{ nullptr };
		const HRESULT hr{ static_cast<HRESULT>(::SHGetKnownFolderPath(FOLDERID_ProgramFilesX86, 0, nullptr, &pathProgramFilesX86)) };
		CString path{ pathProgramFilesX86 };
		::CoTaskMemFree(pathProgramFilesX86);
	#ifdef _WIN64
		path.Append(L"\\Windows Kits\\8.1\\bin\\x64\\d3dcompiler_47.dll");
	#else
		path.Append(L"\\Windows Kits\\8.1\\bin\\x86\\d3dcompiler_47.dll");
	#endif
		s_hD3dcompilerDll = ::LoadLibraryW(path);
	}
#endif

	return s_hD3dcompilerDll;
}

// CPixelShaderCompiler

CPixelShaderCompiler::CPixelShaderCompiler(IDirect3DDevice9* const pD3DDev, const bool fStaySilent)
	: m_pD3DDev{pD3DDev}
{
	HINSTANCE hDll;
	hDll = GetD3dcompilerDll();

	if (hDll) {
		m_fnD3DCompile = reinterpret_cast<pD3DCompile>(::GetProcAddress(hDll, "D3DCompile"));
		m_fnD3DDisassemble = reinterpret_cast<pD3DDisassemble>(::GetProcAddress(hDll, "D3DDisassemble"));
	}

	if (!fStaySilent) {
		if (!hDll) {
			AfxMessageBox(ResStr(IDS_PIXELSHADERCOMPILER_0), MB_OK);
		} else if (!m_fnD3DCompile || !m_fnD3DDisassemble) {
			AfxMessageBox(ResStr(IDS_PIXELSHADERCOMPILER_1), MB_OK);
		}
	}
}

CPixelShaderCompiler::~CPixelShaderCompiler()
{
}

[[nodiscard]] HRESULT CPixelShaderCompiler::CompileShader(
	const LPCSTR pSrcData,
	const LPCSTR pFunctionName,
	const LPCSTR pProfile,
	const DWORD Flags,
	const D3D_SHADER_MACRO* const pDefines,
	IDirect3DPixelShader9** const ppPixelShader,
	CString* const errmsg,
	CString* const disasm){
	if (!m_fnD3DCompile || !m_fnD3DDisassemble) {
		return E_FAIL;
	}

	HRESULT hr;
	CComPtr<ID3DBlob> pShader, pErrorMsgs;
	hr = m_fnD3DCompile(pSrcData, static_cast<SIZE_T>(std::strlen(pSrcData)), nullptr, pDefines, nullptr, pFunctionName, pProfile, Flags, 0, &pShader, &pErrorMsgs);

	if (FAILED(hr)) {
		if (errmsg) {
			CStringA msg{ "Unexpected compiler error" };

			if (pErrorMsgs) {
				const int len{ static_cast<int>(pErrorMsgs->GetBufferSize()) };
				std::memcpy(msg.GetBufferSetLength(len), pErrorMsgs->GetBufferPointer(), len);
			}

			*errmsg = msg;
		}

		return hr;
	}

	if (ppPixelShader) {
		if (!m_pD3DDev) {
			return E_FAIL;
		}
		hr = m_pD3DDev->CreatePixelShader(reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(pShader->GetBufferPointer()))), ppPixelShader);
		if (FAILED(hr)) {
			return hr;
		}
	}

	if (disasm) {
		CComPtr<ID3DBlob> pDisAsm;
		hr = m_fnD3DDisassemble(pShader->GetBufferPointer(), pShader->GetBufferSize(), 0, nullptr, &pDisAsm);
		if (SUCCEEDED(hr) && pDisAsm) {
			*disasm = CString(reinterpret_cast<LPCSTR>(const_cast<void*>(static_cast<const void*>(pDisAsm->GetBufferPointer()))));
		}
	}

	return S_OK;
}

// CExternalPixelShader

[[nodiscard]] HRESULT CExternalPixelShader::Compile(CPixelShaderCompiler* const pCompiler) {
	const HRESULT hr{ static_cast<HRESULT>(pCompiler->CompileShader(m_SourceCode, "main", m_Profile, 0, nullptr, &m_pPixelShader)) };
	if (FAILED(hr)) {
		return hr;
	}
	return S_OK;
}

//

[[nodiscard]] HRESULT CreateShaderFromResource(IDirect3DDevice9* const pD3DDev, IDirect3DPixelShader9** const ppPixelShader, const UINT resid){
	if (!pD3DDev || !ppPixelShader) {
		return E_POINTER;
	}

	HRSRC hrsrc{ FindResource(AfxGetApp()->m_hInstance, MAKEINTRESOURCEW(resid), L"FILE") };
	if (!hrsrc) {
		return E_INVALIDARG;
	}
	const HGLOBAL hGlobal{ LoadResource(AfxGetApp()->m_hInstance, hrsrc) };
	if (!hGlobal) {
		return E_FAIL;
	}
	const DWORD size{ static_cast<DWORD>(SizeofResource(AfxGetApp()->m_hInstance, hrsrc)) };
	if (size < 4) {
		return E_FAIL;
	}

	return pD3DDev->CreatePixelShader(reinterpret_cast<const DWORD*>(const_cast<void*>(static_cast<const void*>(LockResource(hGlobal)))), ppPixelShader);
}
