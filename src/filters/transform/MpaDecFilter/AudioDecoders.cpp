/*
 * (C) 2017-2021 see Authors.txt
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
#include <cstdint>

#include <MMReg.h>
#include "AudioTools/SampleFormat.h"
#include "AudioDecoders.h"

void bswap16_buf(std::uint16_t* const dst16, const std::uint16_t* const src16, const unsigned len){
	std::uint16_t* dst16Ptr{ dst16 };
	const std::uint16_t* src16Ptr{ src16 };
	unsigned remaining{ len };
	while (remaining--) {
		*dst16Ptr++ = _byteswap_ushort(*src16Ptr++);
	}
}

void dvdlpcm20_to_pcm32(std::uint32_t* const dst32, const std::uint8_t* const src, const unsigned blocks, const unsigned channels){
	std::uint32_t* dst32Ptr{ dst32 };
	const std::uint8_t* srcPtr{ src };
	unsigned remaining{ blocks };
	while (remaining--) {
		const std::uint8_t* b{ srcPtr + channels * 4 };
		for (unsigned i{ 0U }; i < channels; ++i) {
			*dst32Ptr++ = (srcPtr[0] << 24) | (srcPtr[1] << 16) | ((*b & 0xF0) << 8);
			*dst32Ptr++ = (srcPtr[2] << 24) | (srcPtr[3] << 16) | ((*b & 0x0F) << 12);
			srcPtr += 4;
			++b;
		}
		srcPtr = b;
	}
}

void dvdlpcm24_to_pcm32(std::uint32_t* const dst32, const std::uint8_t* const src, const unsigned blocks, const unsigned channels){
	std::uint32_t* dst32Ptr{ dst32 };
	const std::uint8_t* srcPtr{ src };
	unsigned remaining{ blocks };
	while (remaining--) {
		const std::uint8_t* b{ srcPtr + channels * 4 };
		for (unsigned i{ 0U }; i < channels; ++i) {
			*dst32Ptr++ = (srcPtr[0] << 24) | (srcPtr[1] << 16) | (*b++ << 8);
			*dst32Ptr++ = (srcPtr[2] << 24) | (srcPtr[3] << 16) | (*b++ << 8);
			srcPtr += 4;
		}
		srcPtr = b;
	}
}

std::unique_ptr<BYTE[]> DecodeDvdLPCM(unsigned& dst_size, SampleFormat& dst_sf, BYTE* const src, unsigned& src_size, const unsigned channels, const unsigned bitdepth)
{
	// https://wiki.multimedia.cx/index.php/PCM#DVD_PCM

	const unsigned blocksize{ static_cast<unsigned>(channels * 2 * bitdepth / 8) };
	if (!blocksize || (blocksize > src_size)) {
		return nullptr;
	}

	const unsigned blocks{ static_cast<unsigned>(src_size / blocksize) };
	const unsigned allsamples{ static_cast<unsigned>(blocks * 2 * channels) };

	dst_size = allsamples * (bitdepth <= 16 ? 2 : 4); // convert to 16 and 32-bit
	std::unique_ptr<BYTE[]> dst{new(std::nothrow) BYTE[dst_size]};
	if (!dst) {
		return nullptr;
	}

	if (bitdepth == 16) {
		bswap16_buf(reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(dst.get()))), reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(src))), allsamples);
		dst_sf = SAMPLE_FMT_S16;
	}
	else if (bitdepth == 20) {
		dvdlpcm20_to_pcm32(reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(dst.get()))), src, blocks, channels);
		dst_sf = SAMPLE_FMT_S32;
	}
	else if (bitdepth == 24) {
		dvdlpcm24_to_pcm32(reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(dst.get()))), src, blocks, channels);
		dst_sf = SAMPLE_FMT_S32;
	}

	src_size %= blocksize;

	return dst;
}

std::unique_ptr<BYTE[]> DecodeDvdaLPCM(unsigned& dst_size, SampleFormat& dst_sf, BYTE* const src, unsigned& src_size, const DVDA_INFO& a)
{
	BYTE* srcPtr{ src };
	const unsigned raw_group1_size{ static_cast<unsigned>(a.channels1 * a.bitdepth1 / 4) };
	const unsigned raw_group2_size{ static_cast<unsigned>(a.channels2 * a.bitdepth2 / 4) };
	const unsigned raw_group2_factor{ static_cast<unsigned>(a.samplerate1 / a.samplerate2) };
	const unsigned blocksize{ static_cast<unsigned>(raw_group1_size + raw_group2_size / raw_group2_factor) };

	if (!blocksize || (blocksize > src_size)) {
		return nullptr;
	}

	unsigned blocks{ static_cast<unsigned>(src_size / blocksize) };
	const unsigned channels{ static_cast<unsigned>(a.channels1 + a.channels2) };
	const unsigned allsamples{ static_cast<unsigned>(blocks * 2 * channels) };

	dst_size = allsamples * (a.bitdepth1 <= 16 ? 2 : 4); // convert to 16 and 32-bit
	std::unique_ptr<BYTE[]> dst{new(std::nothrow) BYTE[dst_size]};
	if (!dst) {
		return nullptr;
	}

	if ((a.bitdepth1 == a.bitdepth2) && (a.samplerate1 == a.samplerate2)) {
		if (a.bitdepth1 == 16) {
			std::uint16_t* src16{ reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(srcPtr))) };
			std::uint16_t* dst_1{ reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(dst.get()))) };
			std::uint16_t* dst_2{ dst_1 + a.channels1 };

			while (blocks--) {
				for (unsigned i{ 0U }; i < a.channels2; ++i) {
					dst_2[i]            = _byteswap_ushort(*src16++);
					dst_2[i + channels] = _byteswap_ushort(*src16++);
				}
				for (unsigned i{ 0U }; i < a.channels1; ++i) {
					dst_1[i]            = _byteswap_ushort(*src16++);
					dst_1[i + channels] = _byteswap_ushort(*src16++);
				}
				dst_1 += 2 * channels;
				dst_2 = dst_1 + a.channels1;
			}
			dst_sf = SAMPLE_FMT_S16;
		}
		else {
			std::uint32_t* dst_1{ reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(dst.get()))) };
			std::uint32_t* dst_2{ dst_1 + a.channels1 };

			if (a.bitdepth1 == 20) {
				while (blocks--) {
					std::uint8_t* b{ srcPtr + a.channels2 * 4 };
					for (unsigned i{ 0U }; i < a.channels2; ++i) {
						dst_2[i]            = (srcPtr[0] << 24) | (srcPtr[1] << 16) | ((*b & 0xF0) << 8);
						dst_2[i + channels] = (srcPtr[2] << 24) | (srcPtr[3] << 16) | ((*b & 0x0F) << 12);
						srcPtr += 4;
						++b;
					}
					srcPtr = b;
					b = srcPtr + a.channels1 * 4;
					for (unsigned i{ 0U }; i < a.channels1; ++i) {
						dst_1[i]            = (srcPtr[0] << 24) | (srcPtr[1] << 16) | ((*b & 0xF0) << 8);
						dst_1[i + channels] = (srcPtr[2] << 24) | (srcPtr[3] << 16) | ((*b & 0x0F) << 12);
						srcPtr += 4;
						++b;
					}
					srcPtr = b;
					dst_1 += 2 * channels;
					dst_2 = dst_1 + a.channels1;
				}
			}
			else if (a.bitdepth1 == 24) {
				while (blocks--) {
					std::uint8_t* b{ srcPtr + a.channels2 * 4 };
					for (unsigned i{ 0U }; i < a.channels2; ++i) {
						dst_2[i]            = (srcPtr[0] << 24) | (srcPtr[1] << 16) | (*b++ << 8);
						dst_2[i + channels] = (srcPtr[2] << 24) | (srcPtr[3] << 16) | (*b++ << 8);
						srcPtr += 4;
					}
					srcPtr = b;
					b = srcPtr + a.channels1 * 4;
					for (unsigned i{ 0U }; i < a.channels1; ++i) {
						dst_1[i]            = (srcPtr[0] << 24) | (srcPtr[1] << 16) | (*b++ << 8);
						dst_1[i + channels] = (srcPtr[2] << 24) | (srcPtr[3] << 16) | (*b++ << 8);
						srcPtr += 4;
					}
					srcPtr = b;
					dst_1 += 2 * channels;
					dst_2 = dst_1 + a.channels1;
				}
			}
			dst_sf = SAMPLE_FMT_S32;
		}
	}
	// channels assigned to group 2 have a lower samplerate/bit-depth than the channels in group 1
	else {
		std::array<std::uint8_t, 2 * 4 * sizeof(std::int32_t)> pcm_group1_pack;
		std::array<std::uint8_t, 2 * 4 * sizeof(std::int32_t)> pcm_group2_pack;

		const unsigned pcm_group1_size{ static_cast<unsigned>(2U * a.channels1 * sizeof(std::int32_t)) };
		const unsigned pcm_group2_size{ static_cast<unsigned>(2U * a.channels2 * sizeof(std::int32_t)) };

		std::uint8_t* const data{ dst.get() };
		std::uint8_t* buf_out{ data };
		std::uint8_t* const buf{ srcPtr };
		std::uint8_t* buf_inp{ buf };

		unsigned raw_group2_index{ 0U };

		while (buf_inp + raw_group1_size + (raw_group2_index == 0 ? raw_group2_size : 0) <= buf + src_size) {
			int pcm_byte_index;
			pcm_byte_index = 0;
			if (raw_group2_index == 0) {
				for (unsigned i{ 0U }; i < 2 * a.channels2; ++i) {
					switch (a.bitdepth2) {
					case 16:
						if (a.bitdepth1 > 16) {
							pcm_group2_pack[pcm_byte_index++] = 0;
							pcm_group2_pack[pcm_byte_index++] = 0;
						}
						pcm_group2_pack[pcm_byte_index++] = buf_inp[2 * i + 1];
						pcm_group2_pack[pcm_byte_index++] = buf_inp[2 * i];
						break;
					case 20:
						pcm_group2_pack[pcm_byte_index++] = 0;
						if (i % 2)
							{ pcm_group2_pack[pcm_byte_index++] = buf_inp[4 * a.channels2 + i / 2] & 0x0f; }
						else
							{ pcm_group2_pack[pcm_byte_index++] = buf_inp[4 * a.channels2 + i / 2] >> 4; }
						pcm_group2_pack[pcm_byte_index++] = buf_inp[2 * i + 1];
						pcm_group2_pack[pcm_byte_index++] = buf_inp[2 * i];
						break;
					case 24:
						pcm_group2_pack[pcm_byte_index++] = 0;
						pcm_group2_pack[pcm_byte_index++] = buf_inp[4 * a.channels2 + i];
						pcm_group2_pack[pcm_byte_index++] = buf_inp[2 * i + 1];
						pcm_group2_pack[pcm_byte_index++] = buf_inp[2 * i];
						break;
					default:
						break;
					}
				}
				buf_inp += raw_group2_size;
			}
			++raw_group2_index;
			if (raw_group2_index == raw_group2_factor) {
				raw_group2_index = 0;
			}
			pcm_byte_index = 0;
			for (unsigned i{ 0U }; i < 2 * a.channels1; ++i) {
				switch (a.bitdepth1) {
				case 16:
					pcm_group1_pack[pcm_byte_index++] = buf_inp[2 * i + 1];
					pcm_group1_pack[pcm_byte_index++] = buf_inp[2 * i];
					break;
				case 20:
					pcm_group1_pack[pcm_byte_index++] = 0;
					if (i % 2)
						{ pcm_group1_pack[pcm_byte_index++] = buf_inp[4 * a.channels1 + i / 2] << 4; }
					else
						{ pcm_group1_pack[pcm_byte_index++] = buf_inp[4 * a.channels1 + i / 2] & 0xf0; }
					pcm_group1_pack[pcm_byte_index++] = buf_inp[2 * i + 1];
					pcm_group1_pack[pcm_byte_index++] = buf_inp[2 * i];
					break;
				case 24:
					pcm_group1_pack[pcm_byte_index++] = 0;
					pcm_group1_pack[pcm_byte_index++] = buf_inp[4 * a.channels1 + i];
					pcm_group1_pack[pcm_byte_index++] = buf_inp[2 * i + 1];
					pcm_group1_pack[pcm_byte_index++] = buf_inp[2 * i];
					break;
				default:
					break;
				}
			}
			buf_inp += raw_group1_size;
			std::memcpy(buf_out, pcm_group1_pack.data(), pcm_group1_size / 2);
			buf_out += pcm_group1_size / 2;
			std::memcpy(buf_out, pcm_group2_pack.data(), pcm_group2_size / 2);
			buf_out += pcm_group2_size / 2;
			std::memcpy(buf_out, pcm_group1_pack.data() + pcm_group1_size / 2, pcm_group1_size / 2);
			buf_out += pcm_group1_size / 2;
			std::memcpy(buf_out, pcm_group2_pack.data() + pcm_group2_size / 2, pcm_group2_size / 2);
			buf_out += pcm_group2_size / 2;
		}
		dst_sf = SAMPLE_FMT_S32;
	}

	if (a.groupassign >= 18) {
		const unsigned last{ static_cast<unsigned>((a.groupassign == 20) ? 5 : 4) };

		if (a.bitdepth1 == 16) {
			std::uint16_t* const dst16{ reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(dst.get()))) };
			for (unsigned i{ 0U }; i < allsamples; i += channels) {
				std::swap(dst16[i + 2], dst16[i + 4]);
				std::swap(dst16[i + 3], dst16[i + last]);
			}
		} else {
			std::uint32_t* const dst32{ reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(dst.get()))) };
			for (unsigned i{ 0U }; i < allsamples; i += channels) {
				std::swap(dst32[i + 2], dst32[i + 4]);
				std::swap(dst32[i + 3], dst32[i + last]);
			}
		}
	}

	src_size %= blocksize;

	return dst;
}

std::unique_ptr<BYTE[]> DecodeHdmvLPCM(unsigned& dst_size, SampleFormat& dst_sf, BYTE* const src, unsigned& src_size, const unsigned channels, const unsigned bitdepth, const BYTE channel_conf)
{
	BYTE* srcPtr{ src };
	const unsigned framesize{ static_cast<unsigned>(((channels + 1) & ~1) * ((bitdepth + 7) / 8)) };
	if (!framesize) {
		return nullptr;
	}
	const unsigned frames{ static_cast<unsigned>(src_size / framesize) };

	dst_size = frames * channels * (bitdepth <= 16 ? 2 : 4); // convert to 16 and 32-bit
	std::unique_ptr<BYTE[]> dst{new(std::nothrow) BYTE[dst_size]};
	if (!dst) {
		return nullptr;
	}

	auto& remap{ s_scmap_hdmv[channel_conf].ch };

	if (bitdepth == 16) {
		std::uint16_t* dst16{ reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(dst.get()))) };

		for (unsigned i{ 0U }; i < frames; ++i) {
			std::uint16_t* const src16{ reinterpret_cast<std::uint16_t*>(const_cast<void*>(static_cast<const void*>(srcPtr))) };
			for (unsigned j{ 0U }; j < channels; ++j) {
				*(dst16++) = _byteswap_ushort(src16[remap[j]]);
			}
			srcPtr += framesize;
		}
		dst_sf = SAMPLE_FMT_S16;
	}
	else if ((bitdepth == 20) || (bitdepth == 24)) {
		std::uint32_t* dst32{ reinterpret_cast<std::uint32_t*>(const_cast<void*>(static_cast<const void*>(dst.get()))) }; // convert to 32-bit

		for (unsigned i{ 0U }; i < frames; ++i) {
			for (unsigned j{ 0U }; j < channels; ++j) {
				const unsigned n{ static_cast<unsigned>(remap[j] * 3) };
				*(dst32++) = (srcPtr[n] << 24) | (srcPtr[n + 1] << 16) | (srcPtr[n + 2] << 8);
			}
			srcPtr += framesize;
		}
		dst_sf = SAMPLE_FMT_S32;
	}

	src_size %= framesize;

	return dst;
}
