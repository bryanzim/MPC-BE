#include <cstddef>

/*
 * (C) 2022 see Authors.txt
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

#ifndef AESDECRYPTOR_H
#define AESDECRYPTOR_H

#include <bcrypt.h>
#include <memory>

class CAESDecryptor final
{
	struct HeapAllocDeleter {
		void operator()(LPVOID lpMem) {
			::HeapFree(::GetProcessHeap(), 0, lpMem);
		}
	};
	using uniqueHeapPtr = std::unique_ptr<UCHAR, HeapAllocDeleter>;

	bool m_bReadyDecrypt{};
	BCRYPT_ALG_HANDLE m_hAesAlg{ nullptr };

	uniqueHeapPtr m_pKeyObject;
	uniqueHeapPtr m_pIV;

	ULONG m_BlockLen{};
	BCRYPT_KEY_HANDLE m_hKey{ nullptr };

public:
	static constexpr std::size_t AESBLOCKSIZE{ 16U };

	explicit CAESDecryptor();
	~CAESDecryptor();

	[[nodiscard]] bool SetKey(const BYTE* const key, const std::size_t keySize, const BYTE* const iv, const std::size_t ivSize);
	[[nodiscard]] bool Decrypt(const BYTE* const encryptedData, const std::size_t encryptedSize, BYTE* const decryptedData, std::size_t& decryptedSize, const bool bPadding);

	[[nodiscard]] constexpr bool IsInitialized() const   noexcept { return m_hAesAlg != nullptr; }
	[[nodiscard]] constexpr bool IsReadyDecrypt() const noexcept { return m_bReadyDecrypt; }
};

#endif