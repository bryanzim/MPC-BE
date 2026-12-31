#include "Ap4MpcFragmentTable.h"

#include "Ap4ByteStream.h"

namespace
{
	constexpr AP4_UI32 kSampleIsDifference{ 0x00010000U };
	constexpr AP4_UI32 kSampleFlagDependsYes{ 0x01000000U };
}

AP4_Result AP4_MpcFragmentSampleTable::GetSample(const AP4_Ordinal index, AP4_Sample& sample)
{
	if (index >= m_FragmentSamples.ItemCount())
	{
		return AP4_ERROR_OUT_OF_RANGE;
	}

	sample = m_FragmentSamples[index];
	return AP4_SUCCESS;
}

AP4_Result AP4_MpcFragmentSampleTable::AddTrun(AP4_TrunAtom* trun,
	AP4_TfhdAtom* tfhd,
	AP4_TrexAtom* trex,
	AP4_ByteStream& stream,
	AP4_UI64& dts_origin,
	const AP4_Offset moof_offset,
	AP4_Offset& mdat_payload_offset)
{
	if ((trun == nullptr) || (tfhd == nullptr))
	{
		return AP4_SUCCESS;
	}

	const AP4_Flags tfhd_flags = tfhd->GetFlags();
	const AP4_Flags trun_flags = trun->GetFlags();
	const AP4_Cardinal start = m_FragmentSamples.ItemCount();
	m_FragmentSamples.SetItemCount(start + trun->GetEntries().ItemCount());

	AP4_Offset data_offset = 0;
	if (tfhd_flags & AP4_TFHD_FLAG_BASE_DATA_OFFSET_PRESENT)
	{
		data_offset = tfhd->GetBaseDataOffset();
	}
	else
	{
		data_offset = moof_offset;
	}
	if (trun_flags & AP4_TRUN_FLAG_DATA_OFFSET_PRESENT)
	{
		data_offset += static_cast<AP4_Offset>(trun->GetDataOffset());
	}
	if (data_offset == moof_offset)
	{
		data_offset = mdat_payload_offset;
	}
	else
	{
		mdat_payload_offset = data_offset;
	}

	AP4_UI32 sample_description_index = 0;
	if (tfhd_flags & AP4_TFHD_FLAG_SAMPLE_DESCRIPTION_INDEX_PRESENT)
	{
		sample_description_index = tfhd->GetSampleDescriptionIndex();
	}
	else if (trex != nullptr)
	{
		sample_description_index = trex->GetDefaultSampleDescriptionIndex();
	}

	AP4_UI32 default_sample_size = 0;
	if (tfhd_flags & AP4_TFHD_FLAG_DEFAULT_SAMPLE_SIZE_PRESENT)
	{
		default_sample_size = tfhd->GetDefaultSampleSize();
	}
	else if (trex != nullptr)
	{
		default_sample_size = trex->GetDefaultSampleSize();
	}

	AP4_UI32 default_sample_duration = 0;
	if (tfhd_flags & AP4_TFHD_FLAG_DEFAULT_SAMPLE_DURATION_PRESENT)
	{
		default_sample_duration = tfhd->GetDefaultSampleDuration();
	}
	else if (trex != nullptr)
	{
		default_sample_duration = trex->GetDefaultSampleDuration();
	}

	AP4_UI32 default_sample_flags = 0;
	if (tfhd_flags & AP4_TFHD_FLAG_DEFAULT_SAMPLE_FLAGS_PRESENT)
	{
		default_sample_flags = tfhd->GetDefaultSampleFlags();
	}
	else if (trex != nullptr)
	{
		default_sample_flags = trex->GetDefaultSampleFlags();
	}

	bool found_keyframe = false;
	AP4_UI64 dts = dts_origin ? dts_origin : m_Duration;
	const AP4_Array<AP4_TrunAtom::Entry>& entries = trun->GetEntries();
	for (AP4_Cardinal i = 0; i < entries.ItemCount(); ++i)
	{
		const AP4_TrunAtom::Entry& entry = entries[i];
		AP4_Sample& sample = m_FragmentSamples[start + i];

		if (trun_flags & AP4_TRUN_FLAG_SAMPLE_SIZE_PRESENT)
		{
			sample.SetSize(entry.sample_size);
		}
		else
		{
			sample.SetSize(default_sample_size);
		}
		mdat_payload_offset += sample.GetSize();

		if (trun_flags & AP4_TRUN_FLAG_SAMPLE_DURATION_PRESENT)
		{
			sample.SetDuration(entry.sample_duration);
		}
		else
		{
			sample.SetDuration(default_sample_duration);
		}

		AP4_UI32 sample_flags = default_sample_flags;
		if ((i == 0) && (trun_flags & AP4_TRUN_FLAG_FIRST_SAMPLE_FLAGS_PRESENT))
		{
			sample_flags = trun->GetFirstSampleFlags();
		}
		else if (trun_flags & AP4_TRUN_FLAG_SAMPLE_FLAGS_PRESENT)
		{
			sample_flags = entry.sample_flags;
		}
		if ((!found_keyframe) && ((sample_flags & (kSampleIsDifference | kSampleFlagDependsYes)) == 0))
		{
			found_keyframe = true;
			sample.SetSync(true);
		}
		else
		{
			sample.SetSync(false);
		}

		if (sample_description_index >= 1U)
		{
			sample.SetDescriptionIndex(sample_description_index - 1U);
		}

		sample.SetDataStream(stream);
		sample.SetOffset(data_offset);
		data_offset += sample.GetSize();
		sample.SetDts(dts);

		AP4_SI32 composition_offset = 0;
		if (trun_flags & AP4_TRUN_FLAG_SAMPLE_COMPOSITION_TIME_OFFSET_PRESENT)
		{
			composition_offset = static_cast<AP4_SI32>(entry.sample_composition_time_offset);
		}
		sample.SetCts(static_cast<AP4_UI64>(static_cast<AP4_SI64>(dts) + composition_offset));

		dts += sample.GetDuration();
		m_Duration += sample.GetDuration();
	}

	dts_origin = dts;
	return AP4_SUCCESS;
}

AP4_Result AP4_MpcFragmentSampleTable::GetSampleIndexForTimeStamp(const AP4_SI64 ts, AP4_Ordinal& index)
{
	for (AP4_Ordinal i = 0; i < m_FragmentSamples.ItemCount(); ++i)
	{
		if (static_cast<AP4_SI64>(m_FragmentSamples[i].GetCts()) > ts)
		{
			index = (i == 0) ? i : (i - 1);
			return AP4_SUCCESS;
		}
	}

	return AP4_FAILURE;
}

void AP4_MpcFragmentSampleTable::Clear()
{
	m_FragmentSamples.Clear();
	m_Duration = 0;
}
