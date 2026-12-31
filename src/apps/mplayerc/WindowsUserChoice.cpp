/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/*
 * Generate and check the UserChoice Hash, which protects file and protocol
 * associations on Windows 10.
 *
 * NOTE: This is also used in the WDBA, so it avoids XUL and XPCOM.
 *
 * References:
 * - PS-SFTA by Danysys <https://github.com/DanysysTeam/PS-SFTA>
 *  - based on a PureBasic version by LMongrain
 *    <https://github.com/DanysysTeam/SFTA>
 * - AssocHashGen by "halfmeasuresdisabled", see bug 1225660 and
 *   <https://www.reddit.com/r/ReverseEngineering/comments/3t7q9m/assochashgen_a_reverse_engineered_version_of/>
 * - SetUserFTA changelog
 *   <https://kolbi.cz/blog/2017/10/25/setuserfta-userchoice-hash-defeated-set-file-type-associations-per-user/>
 */

/*
  * (C) 2022-2023 see Authors.txt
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
#include <array>

#include <cstring>
#include <cstddef>

#include <windows.h>
#include <sddl.h>      // for ConvertSidToStringSidW
#include <wincrypt.h>  // for CryptoAPI base64
#include <bcrypt.h>    // for CNG MD5
#include <winternl.h>  // for NT_SUCCESS()
#include <functional>

#include "WindowsUserChoice.h"

#pragma comment(lib, "Bcrypt.lib")

namespace UserChoice {

std::unique_ptr<wchar_t[]> GetCurrentUserStringSid() {
  HANDLE rawProcessToken;
  if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY,
                          &rawProcessToken)) {
    return nullptr;
  }
  std::unique_ptr <HANDLE, std::function<void(HANDLE*)>> processToken{&rawProcessToken,
      [](HANDLE* handle) {
          ::CloseHandle(*handle);
      }};

  DWORD userSize{ 0U };
  if (!(!::GetTokenInformation(rawProcessToken, TokenUser, nullptr, 0,
                               &userSize) &&
        (::GetLastError() == ERROR_INSUFFICIENT_BUFFER))) {
    return nullptr;
  }

  const auto userBytes{ std::make_unique<unsigned char[]>(userSize) };
  if (!::GetTokenInformation(rawProcessToken, TokenUser, userBytes.get(),
                             userSize, &userSize)) {
    return nullptr;
  }

  wchar_t* rawSid{ nullptr };
  if (!::ConvertSidToStringSidW(
          reinterpret_cast<PTOKEN_USER>(userBytes.get())->User.Sid, &rawSid)) {
    return nullptr;
  }
  const std::unique_ptr<wchar_t, decltype(&LocalFree)> sid{rawSid, &LocalFree};

  // Copy instead of passing std::unique_ptr<wchar_t, LocalFreeDeleter> back to
  // the caller.
  const int sidLen{ static_cast<int>(::lstrlenW(sid.get()) + 1) };
  auto outSid{ std::make_unique<wchar_t[]>(sidLen) };
  std::memcpy(outSid.get(), sid.get(), sidLen * sizeof(wchar_t));

  return outSid;
}

/*
 * Create the string which becomes the input to the UserChoice hash.
 *
 * @see GenerateUserChoiceHash() for parameters.
 *
 * @return The formatted string, nullptr on failure.
 *
 * NOTE: This uses the format as of Windows 10 20H2 (latest as of this writing),
 * used at least since 1803.
 * There was at least one older version, not currently supported: On Win10 RTM
 * (build 10240, aka 1507) the hash function is the same, but the timestamp and
 * User Experience string aren't included; instead (for protocols) the string
 * ends with the exe path. The changelog of SetUserFTA suggests the algorithm
 * changed in 1703, so there may be two versions: before 1703, and 1703 to now.
 */
static std::unique_ptr<wchar_t[]> FormatUserChoiceString(const wchar_t* const aExt,
                                                   const wchar_t* const aUserSid,
                                                   const wchar_t* const aProgId,
                                                   const SYSTEMTIME aTimestamp) {
  SYSTEMTIME timestamp{ aTimestamp };
  timestamp.wSecond = 0;
  timestamp.wMilliseconds = 0;

  FILETIME fileTime {0};
  if (!::SystemTimeToFileTime(&timestamp, &fileTime)) {
    return nullptr;
  }

  // This string is built into Windows as part of the UserChoice hash algorithm.
  // It might vary across Windows SKUs (e.g. Windows 10 vs. Windows Server), or
  // across builds of the same SKU, but this is the only currently known
  // version. There isn't any known way of deriving it, so we assume this
  // constant value. If we are wrong, we will not be able to generate correct
  // UserChoice hashes.
  const wchar_t* const userExperience {
      L"User Choice set via Windows User Experience "
      L"{D18B6DD5-6124-4341-9318-804003BAFA0B}"};

  const wchar_t* const userChoiceFmt {
      L"%s%s%s"
      L"%08lx"
      L"%08lx"
      L"%s"};
  int userChoiceLen { _scwprintf(userChoiceFmt, aExt, aUserSid, aProgId,
                                 fileTime.dwHighDateTime,
                                 fileTime.dwLowDateTime, userExperience)};
  userChoiceLen += 1;  // _scwprintf does not include the terminator

  auto userChoice{ std::make_unique<wchar_t[]>(userChoiceLen) };
  ::_snwprintf_s(userChoice.get(), userChoiceLen, _TRUNCATE, userChoiceFmt, aExt,
               aUserSid, aProgId, fileTime.dwHighDateTime,
               fileTime.dwLowDateTime, userExperience);

  ::CharLowerW(userChoice.get());

  return userChoice;
}

// @return The MD5 hash of the input, nullptr on failure.
static std::unique_ptr<DWORD[]> CNG_MD5(const unsigned char* const bytes, const ULONG bytesLen) {
  constexpr ULONG MD5_BYTES{ 16U };
  constexpr ULONG MD5_DWORDS{ static_cast<ULONG>(MD5_BYTES / sizeof(DWORD)) };
  std::unique_ptr<DWORD[]> hash;

  BCRYPT_ALG_HANDLE hAlg{ nullptr };
  if (NT_SUCCESS(::BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_MD5_ALGORITHM,
                                               nullptr, 0))) {
    BCRYPT_HASH_HANDLE hHash{ nullptr };
    // As of Windows 7 the hash handle will manage its own object buffer when
    // pbHashObject is nullptr and cbHashObject is 0.
    if (NT_SUCCESS(
            ::BCryptCreateHash(hAlg, &hHash, nullptr, 0, nullptr, 0, 0))) {
      // BCryptHashData promises not to modify pbInput.
      if (NT_SUCCESS(::BCryptHashData(hHash, const_cast<unsigned char*>(bytes),
                                      bytesLen, 0))) {
        hash = std::make_unique<DWORD[]>(MD5_DWORDS);
        if (!NT_SUCCESS(::BCryptFinishHash(
                hHash, reinterpret_cast<unsigned char*>(hash.get()),
                MD5_DWORDS * sizeof(DWORD), 0))) {
          hash.reset();
        }
      }
      ::BCryptDestroyHash(hHash);
    }
    ::BCryptCloseAlgorithmProvider(hAlg, 0);
  }

  return hash;
}

// @return The input bytes encoded as base64, nullptr on failure.
static std::unique_ptr<wchar_t[]> CryptoAPI_Base64Encode(const unsigned char* const bytes,
                                                   const DWORD bytesLen) {
  DWORD base64Len{ 0U };
  if (!::CryptBinaryToStringW(bytes, bytesLen,
                              CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF,
                              nullptr, &base64Len)) {
    return nullptr;
  }
  auto base64{ std::make_unique<wchar_t[]>(base64Len) };
  if (!::CryptBinaryToStringW(bytes, bytesLen,
                              CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF,
                              base64.get(), &base64Len)) {
    return nullptr;
  }

  return base64;
}

[[nodiscard]] static constexpr DWORD WordSwap(const DWORD v) { return (v >> 16) | (v << 16); }

/*
 * Generate the UserChoice Hash.
 *
 * This implementation is based on the references listed above.
 * It is organized to show the logic as clearly as possible, but at some
 * point the reasoning is just "this is how it works".
 *
 * @param inputString   A null-terminated string to hash.
 *
 * @return The base64-encoded hash, or nullptr on failure.
 */
static std::unique_ptr<wchar_t[]> HashString(const wchar_t* const inputString) {
  auto inputBytes{ reinterpret_cast<const unsigned char*>(inputString) };
  const int inputByteCount{ static_cast<int>((::lstrlenW(inputString) + 1) * sizeof(wchar_t)) };

  constexpr std::size_t DWORDS_PER_BLOCK{ 2U };
  constexpr std::size_t BLOCK_SIZE{ static_cast<std::size_t>(sizeof(DWORD) * DWORDS_PER_BLOCK) };
  // Incomplete blocks are ignored.
  const int blockCount{ static_cast<int>(inputByteCount / BLOCK_SIZE) };

  if (blockCount == 0) {
    return nullptr;
  }

  // Compute an MD5 hash. md5[0] and md5[1] will be used as constant multipliers
  // in the scramble below.
  const auto md5{ CNG_MD5(inputBytes, inputByteCount) };
  if (!md5) {
    return nullptr;
  }

  // The following loop effectively computes two checksums, scrambled like a
  // hash after every DWORD is added.

  // Constant multipliers for the scramble, one set for each DWORD in a block.
  const std::array<std::array<DWORD, 5U>, DWORDS_PER_BLOCK> C0s{{
      {{md5[0] | 1, 0xCF98B111uL, 0x87085B9FuL, 0x12CEB96DuL, 0x257E1D83uL}},
      {{md5[1] | 1, 0xA27416F5uL, 0xD38396FFuL, 0x7C932B89uL, 0xBFA49F69uL}}}};
  const std::array<std::array<DWORD, 5U>, DWORDS_PER_BLOCK> C1s{{
      {{md5[0] | 1, 0xEF0569FBuL, 0x689B6B9FuL, 0x79F8A395uL, 0xC3EFEA97uL}},
      {{md5[1] | 1, 0xC31713DBuL, 0xDDCD1F0FuL, 0x59C3AF2DuL, 0x35BD1EC9uL}}}};

  // The checksums.
  DWORD h0{ 0U };
  DWORD h1{ 0U };
  // Accumulated total of the checksum after each DWORD.
  DWORD h0Acc{ 0U };
  DWORD h1Acc{ 0U };

  for (int i{ 0 }; i < blockCount; ++i) {
    for (int j{ 0 }; j < DWORDS_PER_BLOCK; ++j) {
      const DWORD* const C0{ C0s[j].data() };
      const DWORD* const C1{ C1s[j].data() };

      DWORD input;
      std::memcpy(&input, &inputBytes[(i * DWORDS_PER_BLOCK + j) * sizeof(DWORD)],
             sizeof(DWORD));

      h0 += input;
      // Scramble 0
      h0 *= C0[0];
      h0 = WordSwap(h0) * C0[1];
      h0 = WordSwap(h0) * C0[2];
      h0 = WordSwap(h0) * C0[3];
      h0 = WordSwap(h0) * C0[4];
      h0Acc += h0;

      h1 += input;
      // Scramble 1
      h1 = WordSwap(h1) * C1[1] + h1 * C1[0];
      h1 = (h1 >> 16) * C1[2] + h1 * C1[3];
      h1 = WordSwap(h1) * C1[4] + h1;
      h1Acc += h1;
    }
  }

  const std::array<DWORD, 2U> hash{h0 ^ h1, h0Acc ^ h1Acc};

  return CryptoAPI_Base64Encode(reinterpret_cast<const unsigned char*>(hash.data()),
                                (sizeof(hash[0]) * hash.size()));
}

std::unique_ptr<wchar_t[]> GetAssociationKeyPath(const wchar_t* const aExt) {
  const wchar_t* keyPathFmt;
  if (aExt[0] == L'.') {
    keyPathFmt =
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\%s";
  } else {
    keyPathFmt =
        L"SOFTWARE\\Microsoft\\Windows\\Shell\\Associations\\"
        L"UrlAssociations\\%s";
  }

  int keyPathLen{ static_cast<int>(_scwprintf(keyPathFmt, aExt)) };
  keyPathLen += 1;  // _scwprintf does not include the terminator

  auto keyPath{ std::make_unique<wchar_t[]>(keyPathLen) };
  ::_snwprintf_s(keyPath.get(), keyPathLen, _TRUNCATE, keyPathFmt, aExt);

  return keyPath;
}

std::unique_ptr<wchar_t[]> GenerateUserChoiceHash(const wchar_t* const aExt,
                                            const wchar_t* const aUserSid,
                                            const wchar_t* const aProgId,
                                            const SYSTEMTIME aTimestamp) {
  const auto userChoice{ FormatUserChoiceString(aExt, aUserSid, aProgId, aTimestamp) };
  if (!userChoice) {
    return nullptr;
  }
  return HashString(userChoice.get());
}

/*
 * NOTE: The passed-in current user SID is used here, instead of getting the SID
 * for the owner of the key. We are assuming that this key in HKCU is owned by
 * the current user, since we want to replace that key ourselves. If the key is
 * owned by someone else, then this check will fail; this is ok because we would
 * likely not want to replace that other user's key anyway.
 */
[[nodiscard]] CheckUserChoiceHashResult CheckUserChoiceHash(const wchar_t* const aExt,
                                              const wchar_t* const aUserSid){
  const auto keyPath{ GetAssociationKeyPath(aExt) };
  if (!keyPath) {
    return CheckUserChoiceHashResult::ERR_OTHER;
  }

  HKEY rawAssocKey;
  if (::RegOpenKeyExW(HKEY_CURRENT_USER, keyPath.get(), 0, KEY_READ,
                      &rawAssocKey) != ERROR_SUCCESS) {
    return CheckUserChoiceHashResult::ERR_OTHER;
  }
  std::unique_ptr<HKEY, std::function<void(HKEY*)>> assocKeyHolder{&rawAssocKey,
      [](HKEY* key) {
          ::RegCloseKey(*key);
      }};

  FILETIME lastWriteFileTime;
  {
    HKEY rawUserChoiceKey;
    if (::RegOpenKeyExW(rawAssocKey, L"UserChoice", 0, KEY_READ,
                        &rawUserChoiceKey) != ERROR_SUCCESS) {
      return CheckUserChoiceHashResult::ERR_OTHER;
    }
    std::unique_ptr<HKEY, std::function<void(HKEY*)>> userChoiceKeyHolder{&rawUserChoiceKey,
        [](HKEY* key) {
            ::RegCloseKey(*key);
        }};

    if (::RegQueryInfoKeyW(rawUserChoiceKey, nullptr, nullptr, nullptr,
                           nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                           nullptr, &lastWriteFileTime) != ERROR_SUCCESS) {
      return CheckUserChoiceHashResult::ERR_OTHER;
    }
  }

  SYSTEMTIME lastWriteSystemTime;
  if (!::FileTimeToSystemTime(&lastWriteFileTime, &lastWriteSystemTime)) {
    return CheckUserChoiceHashResult::ERR_OTHER;
  }

  // Read ProgId
  DWORD dataSizeBytes{ 0U };
  if (::RegGetValueW(rawAssocKey, L"UserChoice", L"ProgId", RRF_RT_REG_SZ,
                     nullptr, nullptr, &dataSizeBytes) != ERROR_SUCCESS) {
    return CheckUserChoiceHashResult::ERR_OTHER;
  }
  // +1 in case dataSizeBytes was odd, +1 to ensure termination
  DWORD dataSizeChars{ static_cast<DWORD>((dataSizeBytes / sizeof(wchar_t)) + 2) };
  const auto progId{ std::make_unique<wchar_t[]>(dataSizeChars) };
  if (::RegGetValueW(rawAssocKey, L"UserChoice", L"ProgId", RRF_RT_REG_SZ,
                     nullptr, progId.get(), &dataSizeBytes) != ERROR_SUCCESS) {
    return CheckUserChoiceHashResult::ERR_OTHER;
  }

  // Read Hash
  dataSizeBytes = 0;
  if (::RegGetValueW(rawAssocKey, L"UserChoice", L"Hash", RRF_RT_REG_SZ,
                     nullptr, nullptr, &dataSizeBytes) != ERROR_SUCCESS) {
    return CheckUserChoiceHashResult::ERR_OTHER;
  }
  dataSizeChars = (dataSizeBytes / sizeof(wchar_t)) + 2;
  const auto storedHash{ std::make_unique<wchar_t[]>(dataSizeChars) };
  if (::RegGetValueW(rawAssocKey, L"UserChoice", L"Hash", RRF_RT_REG_SZ,
                     nullptr, storedHash.get(),
                     &dataSizeBytes) != ERROR_SUCCESS) {
    return CheckUserChoiceHashResult::ERR_OTHER;
  }

  const auto computedHash {
      GenerateUserChoiceHash(aExt, aUserSid, progId.get(), lastWriteSystemTime)};
  if (!computedHash) {
    return CheckUserChoiceHashResult::ERR_OTHER;
  }

  if (::CompareStringOrdinal(computedHash.get(), -1, storedHash.get(), -1,
                             FALSE) != CSTR_EQUAL) {
    return CheckUserChoiceHashResult::ERR_MISMATCH;
  }

  return CheckUserChoiceHashResult::OK_V1;
}

std::unique_ptr<wchar_t[]> FormatProgID(const wchar_t* const aProgIDBase,
                                  const wchar_t* const aAumi) {
  const wchar_t* const progIDFmt{ L"%s-%s" };
  int progIDLen{ static_cast<int>(_scwprintf(progIDFmt, aProgIDBase, aAumi)) };
  progIDLen += 1;  // _scwprintf does not include the terminator

  auto progID{ std::make_unique<wchar_t[]>(progIDLen) };
  ::_snwprintf_s(progID.get(), progIDLen, _TRUNCATE, progIDFmt, aProgIDBase,
               aAumi);

  return progID;
}

[[nodiscard]] bool CheckProgIDExists(const wchar_t* const aProgID){
  HKEY key;
  if (::RegOpenKeyExW(HKEY_CLASSES_ROOT, aProgID, 0, KEY_READ, &key) !=
      ERROR_SUCCESS) {
    return false;
  }
  ::RegCloseKey(key);
  return true;
}

} // namespace UserChoice