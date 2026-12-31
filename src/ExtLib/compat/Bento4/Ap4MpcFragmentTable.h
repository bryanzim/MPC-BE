#pragma once

#include "Ap4Array.h"
#include "Ap4Sample.h"
#include "Ap4TfhdAtom.h"
#include "Ap4TrexAtom.h"
#include "Ap4TrunAtom.h"

class AP4_MpcFragmentSampleTable
{
public:
	AP4_MpcFragmentSampleTable() = default;

	AP4_Result AddTrun(AP4_TrunAtom* trun,
		AP4_TfhdAtom* tfhd,
		AP4_TrexAtom* trex,
		AP4_ByteStream& stream,
		AP4_UI64& dts_origin,
		AP4_Offset moof_offset,
		AP4_Offset& mdat_payload_offset);
	AP4_Result GetSample(AP4_Ordinal index, AP4_Sample& sample);
	[[nodiscard]] AP4_Cardinal GetSampleCount() const
	{
		return m_FragmentSamples.ItemCount();
	}
	[[nodiscard]] AP4_UI64 GetDuration() const
	{
		return m_Duration;
	}
	void SetDuration(const AP4_UI64 duration)
	{
		m_Duration = duration;
	}
	AP4_Array<AP4_Sample>& GetSampleTable()
	{
		return m_FragmentSamples;
	}
	AP4_Result EnsureCapacity(const AP4_Cardinal sample_count)
	{
		return m_FragmentSamples.EnsureCapacity(sample_count);
	}
	AP4_Result GetSampleIndexForTimeStamp(AP4_SI64 ts, AP4_Ordinal& index);
	void Clear();

private:
	AP4_Array<AP4_Sample> m_FragmentSamples;
	AP4_UI64 m_Duration{ 0 };
};
