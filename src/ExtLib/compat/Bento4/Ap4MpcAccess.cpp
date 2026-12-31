#include "Ap4MpcAccess.h"

#include "Ap4ByteStream.h"
#include "Ap4ContainerAtom.h"
#include "Ap4DataInfoAtom.h"
#include "Ap4EndaAtom.h"
#include "Ap4MpcPalette.h"
#include "Ap4TrakAtom.h"
#include "Ap4Utils.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <numeric>

namespace
{
	constexpr double kPi = 3.14159265358979323846;

	bool WriteAtom(AP4_Atom* atom, AP4_MemoryByteStream*& stream)
	{
		stream = new AP4_MemoryByteStream();
		if ((atom == nullptr) || AP4_FAILED(atom->Write(*stream)))
		{
			stream->Release();
			stream = nullptr;
			return false;
		}
		return AP4_SUCCEEDED(stream->Seek(0));
	}

	void ReduceDim(AP4_UI64& num, AP4_UI64& den)
	{
		const AP4_UI64 gcd = std::gcd(num, den);
		if (gcd != 0)
		{
			num /= gcd;
			den /= gcd;
		}
	}
}

AP4_Atom* Ap4MpcFindChild(const AP4_Track* track, const char* path)
{
	if ((track == nullptr) || (track->GetTrakAtom() == nullptr))
	{
		return nullptr;
	}
	return const_cast<AP4_TrakAtom*>(track->GetTrakAtom())->FindChild(path);
}

void Ap4MpcGetPictAR(const AP4_TkhdAtom* tkhd, long& num, long& den)
{
	num = 0;
	den = 0;
	if (tkhd == nullptr)
	{
		return;
	}

	const AP4_UI32 width = tkhd->GetWidth();
	const AP4_UI32 height = tkhd->GetHeight();
	const AP4_SI32* matrix = tkhd->GetMatrix();
	if ((width == 0) || (height == 0) || (matrix == nullptr))
	{
		return;
	}
	if (((matrix[0] == 65536) && (matrix[4] == 65536))
		|| matrix[1] || matrix[3] || matrix[5] || matrix[7])
	{
		return;
	}

	const AP4_UI32 pixel_width = width >> 16;
	const AP4_UI32 pixel_height = height >> 16;
	AP4_UI64 aspect_num = (static_cast<AP4_UI64>(pixel_width) * static_cast<AP4_UI32>(matrix[0]))
		+ (static_cast<AP4_UI64>(pixel_height) * static_cast<AP4_UI32>(matrix[3]))
		+ (static_cast<AP4_UI64>(matrix[6]) << 16);
	AP4_UI64 aspect_den = (static_cast<AP4_UI64>(pixel_width) * static_cast<AP4_UI32>(matrix[1]))
		+ (static_cast<AP4_UI64>(pixel_height) * static_cast<AP4_UI32>(matrix[4]))
		+ (static_cast<AP4_UI64>(matrix[7]) << 16);
	if ((aspect_num == 0) || (aspect_den == 0))
	{
		return;
	}

	ReduceDim(aspect_num, aspect_den);
	while ((aspect_num > 0x7FFFFFFFULL) || (aspect_den > 0x7FFFFFFFULL))
	{
		aspect_num >>= 1;
		aspect_den >>= 1;
	}
	if ((aspect_num == 0) || (aspect_den == 0))
	{
		return;
	}
	ReduceDim(aspect_num, aspect_den);
	num = static_cast<long>(aspect_num);
	den = static_cast<long>(aspect_den);
}

int Ap4MpcGetRotation(const AP4_TkhdAtom* tkhd)
{
	if ((tkhd == nullptr) || (tkhd->GetMatrix() == nullptr))
	{
		return 0;
	}

	const AP4_SI32* matrix = tkhd->GetMatrix();
	double rotation = std::atan2(static_cast<double>(matrix[1]), static_cast<double>(matrix[0])) * 180.0 / kPi;
	if (rotation < 0.0)
	{
		rotation += 360.0;
	}
	return static_cast<int>(rotation + 0.5);
}

void Ap4MpcGetSttsTotals(const AP4_SttsAtom* stts, AP4_UI64& total_duration, AP4_UI32& total_frames)
{
	total_duration = 0;
	total_frames = 0;
	if (stts == nullptr)
	{
		return;
	}

	AP4_MemoryByteStream* stream = nullptr;
	if (!WriteAtom(const_cast<AP4_SttsAtom*>(stts), stream))
	{
		return;
	}

	AP4_UI32 size = 0;
	AP4_UI32 type = 0;
	stream->ReadUI32(size);
	stream->ReadUI32(type);
	if (size == 1U)
	{
		AP4_UI64 size64 = 0;
		stream->ReadUI64(size64);
	}
	AP4_UI08 version = 0;
	AP4_UI32 flags = 0;
	stream->ReadUI08(version);
	stream->ReadUI24(flags);
	AP4_UI32 entry_count = 0;
	stream->ReadUI32(entry_count);
	for (AP4_UI32 i = 0; i < entry_count; ++i)
	{
		AP4_UI32 sample_count = 0;
		AP4_UI32 sample_duration = 0;
		if (AP4_FAILED(stream->ReadUI32(sample_count)) || AP4_FAILED(stream->ReadUI32(sample_duration)))
		{
			break;
		}
		total_duration += static_cast<AP4_UI64>(sample_count) * sample_duration;
		total_frames += sample_count;
	}
	stream->Release();
}

bool Ap4MpcReadAudioFields(AP4_AudioSampleEntry* entry,
	AP4_UI16& sample_size,
	AP4_UI32& samples_per_packet,
	AP4_UI32& bytes_per_frame,
	AP4_UI16& endian,
	AP4_UI32& format_flags)
{
	sample_size = 0;
	samples_per_packet = 0;
	bytes_per_frame = 0;
	endian = static_cast<AP4_UI16>(ENDIAN_NOTSET);
	format_flags = 0;
	if (entry == nullptr)
	{
		return false;
	}

	AP4_MemoryByteStream* stream = nullptr;
	if (!WriteAtom(entry, stream))
	{
		return false;
	}

	stream->Seek(entry->GetHeaderSize() + 8);
	AP4_UI16 qt_version = 0;
	AP4_UI16 qt_revision = 0;
	AP4_UI32 qt_vendor = 0;
	AP4_UI16 channel_count = 0;
	stream->ReadUI16(qt_version);
	stream->ReadUI16(qt_revision);
	stream->ReadUI32(qt_vendor);
	stream->ReadUI16(channel_count);
	stream->ReadUI16(sample_size);
	AP4_UI16 compression_id = 0;
	AP4_UI16 packet_size = 0;
	AP4_UI32 sample_rate = 0;
	stream->ReadUI16(compression_id);
	stream->ReadUI16(packet_size);
	stream->ReadUI32(sample_rate);

	AP4_UI32 qt_v1_samples_per_packet = 0;
	AP4_UI32 qt_v1_bytes_per_packet = 0;
	AP4_UI32 qt_v1_bytes_per_frame = 0;
	AP4_UI32 qt_v2_bytes_per_audio_packet = 0;
	AP4_UI32 qt_v2_frames_per_packet = 0;
	if (qt_version == 1)
	{
		stream->ReadUI32(qt_v1_samples_per_packet);
		stream->ReadUI32(qt_v1_bytes_per_packet);
		stream->ReadUI32(qt_v1_bytes_per_frame);
		AP4_UI32 bytes_per_sample = 0;
		stream->ReadUI32(bytes_per_sample);
	}
	else if (qt_version == 2)
	{
		AP4_UI32 struct_size = 0;
		double sample_rate64 = 0.0;
		AP4_UI32 channel_count_v2 = 0;
		AP4_UI32 reserved = 0;
		AP4_UI32 bits_per_channel = 0;
		stream->ReadUI32(struct_size);
		stream->ReadDouble(sample_rate64);
		stream->ReadUI32(channel_count_v2);
		stream->ReadUI32(reserved);
		stream->ReadUI32(bits_per_channel);
		stream->ReadUI32(format_flags);
		stream->ReadUI32(qt_v2_bytes_per_audio_packet);
		stream->ReadUI32(qt_v2_frames_per_packet);
		sample_size = static_cast<AP4_UI16>(bits_per_channel);
	}
	else
	{
		qt_v1_samples_per_packet = 1;
		qt_v1_bytes_per_packet = sample_size / 8;
		qt_v1_bytes_per_frame = channel_count * qt_v1_bytes_per_packet;
	}

	if (qt_version == 2)
	{
		samples_per_packet = qt_v2_frames_per_packet;
		bytes_per_frame = qt_v2_bytes_per_audio_packet;
	}
	else
	{
		samples_per_packet = qt_v1_samples_per_packet;
		bytes_per_frame = qt_v1_bytes_per_frame;
		if ((qt_version == 1) && (sample_size == 16) && (qt_v1_bytes_per_packet != 0))
		{
			sample_size = static_cast<AP4_UI16>(qt_v1_bytes_per_packet * 8);
		}
	}

	if (AP4_Atom* child = entry->GetChild(AP4_ATOM_TYPE_WAVE))
	{
		if (auto* wave = dynamic_cast<AP4_ContainerAtom*>(child))
		{
			if (auto* enda = dynamic_cast<AP4_EndaAtom*>(wave->GetChild(AP4_ATOM_TYPE('e', 'n', 'd', 'a'))))
			{
				endian = static_cast<AP4_UI16>(enda->ReadEndian());
			}
		}
	}

	if (auto* pcm = dynamic_cast<AP4_DataInfoAtom*>(entry->GetChild(AP4_ATOM_TYPE('p', 'c', 'm', 'C'))))
	{
		const AP4_DataBuffer* data = pcm->GetData();
		if ((data != nullptr) && (data->GetDataSize() == 6))
		{
			endian = data->GetData()[4];
			const AP4_UI08 pcm_size = data->GetData()[5];
			if ((pcm_size == 16) || (pcm_size == 24) || (pcm_size == 32))
			{
				sample_size = pcm_size;
			}
		}
	}

	stream->Release();
	return true;
}

bool Ap4MpcReadFlacConfig(AP4_SampleEntry* entry, AP4_DataBuffer& config, AP4_UI32& sample_rate, AP4_UI16& channels)
{
	sample_rate = 0;
	channels = 0;
	if (entry == nullptr)
	{
		return false;
	}

	auto* dfla = dynamic_cast<AP4_DataInfoAtom*>(entry->GetChild(AP4_ATOM_TYPE('d', 'f', 'L', 'a')));
	if (dfla == nullptr)
	{
		return false;
	}
	const AP4_DataBuffer* data = dfla->GetData();
	if ((data == nullptr) || (data->GetDataSize() < 8))
	{
		return false;
	}

	const AP4_Byte* bytes = data->GetData();
	if (bytes[0] != 0)
	{
		return false;
	}
	const AP4_UI08 type = bytes[4] & 0x7F;
	const AP4_UI32 size = (static_cast<AP4_UI32>(bytes[5]) << 16)
		| (static_cast<AP4_UI32>(bytes[6]) << 8)
		| static_cast<AP4_UI32>(bytes[7]);
	if ((type != 0) || (size != 34) || (data->GetDataSize() < 8 + size))
	{
		return false;
	}

	config.SetData(bytes + 8, size);
	const AP4_Byte* info = config.GetData();
	sample_rate = (static_cast<AP4_UI32>(info[10]) << 12)
		| (static_cast<AP4_UI32>(info[11]) << 4)
		| (static_cast<AP4_UI32>(info[12]) >> 4);
	channels = static_cast<AP4_UI16>(((info[12] >> 1) & 0x7) + 1);
	return true;
}

bool Ap4MpcStsdPayload(AP4_StsdAtom* stsd, AP4_DataBuffer& payload)
{
	if (stsd == nullptr)
	{
		return false;
	}

	AP4_MemoryByteStream* stream = nullptr;
	if (!WriteAtom(stsd, stream))
	{
		return false;
	}

	const AP4_Size header = stsd->GetHeaderSize() + 4;
	AP4_LargeSize size = 0;
	stream->GetSize(size);
	if (size <= header)
	{
		payload.SetDataSize(0);
		stream->Release();
		return true;
	}

	payload.SetDataSize(static_cast<AP4_Size>(size - header));
	stream->Seek(header);
	const bool ok = AP4_SUCCEEDED(stream->Read(payload.UseData(), payload.GetDataSize()));
	stream->Release();
	return ok;
}

bool Ap4MpcReadPalette(AP4_VisualSampleEntry* entry, AP4_UI32* palette)
{
	if ((entry == nullptr) || (palette == nullptr))
	{
		return false;
	}

	std::memset(palette, 0, 256 * sizeof(AP4_UI32));
	AP4_MemoryByteStream* stream = nullptr;
	if (!WriteAtom(entry, stream))
	{
		return false;
	}

	AP4_UI16 depth = 0;
	AP4_UI16 color_table_id = 0;
	stream->Seek(entry->GetHeaderSize() + 74);
	stream->ReadUI16(depth);
	stream->ReadUI16(color_table_id);

	const AP4_UI16 color_depth = depth & 0x1F;
	const AP4_UI16 color_greyscale = depth & 0x20;
	if ((color_depth != 2) && (color_depth != 4) && (color_depth != 8))
	{
		stream->Release();
		return false;
	}

	AP4_UI16 color_count = static_cast<AP4_UI16>(1U << color_depth);
	if (color_greyscale != 0)
	{
		int color_index = 255;
		const AP4_UI16 color_dec = static_cast<AP4_UI16>(256 / (color_count - 1));
		for (AP4_UI16 j = 0; j < color_count; ++j)
		{
			const AP4_Byte gray = static_cast<AP4_Byte>(color_index);
			palette[j] = (0xFFU << 24) | (static_cast<AP4_UI32>(gray) << 16) | (static_cast<AP4_UI32>(gray) << 8) | gray;
			color_index -= color_dec;
			if (color_index < 0)
			{
				color_index = 0;
			}
		}
		stream->Release();
		return true;
	}

	if (color_table_id != 0)
	{
		const AP4_Byte* color_table = qt_default_palette_256;
		if (color_depth == 2)
		{
			color_table = qt_default_palette_4;
		}
		else if (color_depth == 4)
		{
			color_table = qt_default_palette_16;
		}
		for (AP4_UI16 j = 0; j < color_count; ++j)
		{
			const AP4_Byte r = color_table[j * 3 + 0];
			const AP4_Byte g = color_table[j * 3 + 1];
			const AP4_Byte b = color_table[j * 3 + 2];
			palette[j] = (0xFFU << 24) | (static_cast<AP4_UI32>(r) << 16) | (static_cast<AP4_UI32>(g) << 8) | b;
		}
		stream->Release();
		return true;
	}

	AP4_UI32 color_start = 0;
	AP4_UI16 color_end = 0;
	stream->ReadUI32(color_start);
	stream->ReadUI16(color_count);
	stream->ReadUI16(color_end);
	if ((color_start <= 255U) && (color_end <= 255U))
	{
		for (AP4_UI16 j = static_cast<AP4_UI16>(color_start); j <= color_end; ++j)
		{
			AP4_Byte a = 0;
			AP4_Byte skip = 0;
			AP4_Byte r = 0;
			AP4_Byte g = 0;
			AP4_Byte b = 0;
			stream->ReadUI08(a);
			stream->ReadUI08(skip);
			stream->ReadUI08(r);
			stream->ReadUI08(skip);
			stream->ReadUI08(g);
			stream->ReadUI08(skip);
			stream->ReadUI08(b);
			stream->ReadUI08(skip);
			palette[j] = (static_cast<AP4_UI32>(a) << 24) | (static_cast<AP4_UI32>(r) << 16) | (static_cast<AP4_UI32>(g) << 8) | b;
		}
	}
	stream->Release();
	return true;
}
