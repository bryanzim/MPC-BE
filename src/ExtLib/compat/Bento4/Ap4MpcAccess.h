#pragma once

#include "Ap4Atom.h"
#include "Ap4DataBuffer.h"
#include "Ap4SampleEntry.h"
#include "Ap4StsdAtom.h"
#include "Ap4SttsAtom.h"
#include "Ap4TkhdAtom.h"
#include "Ap4Track.h"

#define ENDIAN_NOTSET -1
#define ENDIAN_BIG     0
#define ENDIAN_LITTLE  1

[[nodiscard]] AP4_Atom* Ap4MpcFindChild(const AP4_Track* track, const char* path);
void Ap4MpcGetPictAR(const AP4_TkhdAtom* tkhd, long& num, long& den);
[[nodiscard]] int Ap4MpcGetRotation(const AP4_TkhdAtom* tkhd);
void Ap4MpcGetSttsTotals(const AP4_SttsAtom* stts, AP4_UI64& total_duration, AP4_UI32& total_frames);
[[nodiscard]] bool Ap4MpcReadAudioFields(AP4_AudioSampleEntry* entry,
	AP4_UI16& sample_size,
	AP4_UI32& samples_per_packet,
	AP4_UI32& bytes_per_frame,
	AP4_UI16& endian,
	AP4_UI32& format_flags);
[[nodiscard]] bool Ap4MpcReadFlacConfig(AP4_SampleEntry* entry, AP4_DataBuffer& config, AP4_UI32& sample_rate, AP4_UI16& channels);
[[nodiscard]] bool Ap4MpcStsdPayload(AP4_StsdAtom* stsd, AP4_DataBuffer& payload);
[[nodiscard]] bool Ap4MpcReadPalette(AP4_VisualSampleEntry* entry, AP4_UI32* palette);
