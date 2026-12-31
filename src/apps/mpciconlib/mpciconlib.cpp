/*
 * (C) 2008-2021 see Authors.txt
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

#include <Windows.h>
#include "resource.h"
#include <array>
#include <cstddef>
#include <cwchar>
#include <cwctype>

extern "C" __declspec(dllexport) [[nodiscard]] int get_icon_index(const LPCWSTR _ext)
{
	std::array<wchar_t, 10U> ext{}; // must be equal to the length of the longest string being compared + 1 or more

	if ((!_ext) || (std::wcslen(_ext) >= ext.size())) {
		return IDI_NONE;
	}

	::wcscpy_s(ext.data(), ext.size(), _ext);
	std::size_t i{ 0U };
	while (ext[i] != L'\0') {
		ext[i] = static_cast<wchar_t>(std::towlower(ext[i]));
		++i;
	}

	int iconindex{ static_cast<int>(IDI_NONE) };

	// icons by type
	if (std::wcscmp(ext.data(), L":video") == 0) {
		iconindex = IDI_DEFAULT_VIDEO_ICON;
	} else if (std::wcscmp(ext.data(), L":audio") == 0) {
		iconindex = IDI_DEFAULT_AUDIO_ICON;
	} else if (std::wcscmp(ext.data(), L":playlist") == 0) {
		iconindex = IDI_PLAYLIST_ICON;
	}
	// icons by extension
	else if (std::wcscmp(ext.data(), L".3g2") == 0) {
		iconindex = IDI_3G2_ICON;
	} else if ((std::wcscmp(ext.data(), L".3ga") == 0)
			|| (std::wcscmp(ext.data(), L".3gp") == 0)) {
		iconindex = IDI_3GP_ICON;
	} else if (std::wcscmp(ext.data(), L".3gp2") == 0) {
		iconindex = IDI_3GP2_ICON;
	} else if (std::wcscmp(ext.data(), L".3gpp") == 0) {
		iconindex = IDI_3GPP_ICON;
	} else if (std::wcscmp(ext.data(), L".aac") == 0) {
		iconindex = IDI_AAC_ICON;
	} else if (std::wcscmp(ext.data(), L".ac3") == 0) {
		iconindex = IDI_AC3_ICON;
	} else if (std::wcscmp(ext.data(), L".aif") == 0) {
		iconindex = IDI_AIF_ICON;
	} else if (std::wcscmp(ext.data(), L".aifc") == 0) {
		iconindex = IDI_AIFC_ICON;
	} else if (std::wcscmp(ext.data(), L".aiff") == 0) {
		iconindex = IDI_AIFF_ICON;
	} else if (std::wcscmp(ext.data(), L".alac") == 0) {
		iconindex = IDI_ALAC_ICON;
	} else if ((std::wcscmp(ext.data(), L".amr") == 0)
			|| (std::wcscmp(ext.data(), L".awb") == 0)) {
		iconindex = IDI_AMR_ICON;
	} else if (std::wcscmp(ext.data(), L".amv") == 0) {
		iconindex = IDI_AMV_ICON;
	} else if (std::wcscmp(ext.data(), L".aob") == 0) {
		iconindex = IDI_AOB_ICON;
	} else if (std::wcscmp(ext.data(), L".ape") == 0) {
		iconindex = IDI_APE_ICON;
	} else if (std::wcscmp(ext.data(), L".apl") == 0) {
		iconindex = IDI_APL_ICON;
	} else if (std::wcscmp(ext.data(), L".asf") == 0) {
		iconindex = IDI_ASF_ICON;
	} else if (std::wcscmp(ext.data(), L".au") == 0) {
		iconindex = IDI_AU_ICON;
	} else if (std::wcscmp(ext.data(), L".avi") == 0) {
		iconindex = IDI_AVI_ICON;
	} else if (std::wcscmp(ext.data(), L".bik") == 0) {
		iconindex = IDI_BIK_ICON;
	} else if (std::wcscmp(ext.data(), L".cda") == 0) {
		iconindex = IDI_CDA_ICON;
	} else if (std::wcscmp(ext.data(), L".divx") == 0) {
		iconindex = IDI_DIVX_ICON;
	} else if (std::wcscmp(ext.data(), L".dsa") == 0) {
		iconindex = IDI_DSA_ICON;
	} else if (std::wcscmp(ext.data(), L".dsm") == 0) {
		iconindex = IDI_DSM_ICON;
	} else if (std::wcscmp(ext.data(), L".dss") == 0) {
		iconindex = IDI_DSS_ICON;
	} else if (std::wcscmp(ext.data(), L".dsv") == 0) {
		iconindex = IDI_DSV_ICON;
	} else if ((std::wcscmp(ext.data(), L".dts") == 0)
			|| (std::wcscmp(ext.data(), L".dtshd") == 0)) {
		iconindex = IDI_DTS_ICON;
	} else if (std::wcscmp(ext.data(), L".evo") == 0) {
		iconindex = IDI_EVO_ICON;
	} else if (std::wcscmp(ext.data(), L".f4v") == 0) {
		iconindex = IDI_F4V_ICON;
	} else if (std::wcscmp(ext.data(), L".flac") == 0) {
		iconindex = IDI_FLAC_ICON;
	} else if (std::wcscmp(ext.data(), L".flc") == 0) {
		iconindex = IDI_FLC_ICON;
	} else if (std::wcscmp(ext.data(), L".fli") == 0) {
		iconindex = IDI_FLI_ICON;
	} else if (std::wcscmp(ext.data(), L".flic") == 0) {
		iconindex = IDI_FLIC_ICON;
	} else if ((std::wcscmp(ext.data(), L".flv") == 0)
			|| (std::wcscmp(ext.data(), L".iflv") == 0)) {
		iconindex = IDI_FLV_ICON;
	} else if (std::wcscmp(ext.data(), L".hdmov") == 0) {
		iconindex = IDI_HDMOV_ICON;
	} else if (std::wcscmp(ext.data(), L".ifo") == 0) {
		iconindex = IDI_IFO_ICON;
	} else if (std::wcscmp(ext.data(), L".ivf") == 0) {
		iconindex = IDI_IVF_ICON;
	} else if (std::wcscmp(ext.data(), L".m1a") == 0) {
		iconindex = IDI_M1A_ICON;
	} else if (std::wcscmp(ext.data(), L".m1v") == 0) {
		iconindex = IDI_M1V_ICON;
	} else if (std::wcscmp(ext.data(), L".m2a") == 0) {
		iconindex = IDI_M2A_ICON;
	} else if (std::wcscmp(ext.data(), L".m2p") == 0) {
		iconindex = IDI_M2P_ICON;
	} else if ((std::wcscmp(ext.data(), L".m2t") == 0)
			|| (std::wcscmp(ext.data(), L".ssif") == 0)) {
		iconindex = IDI_M2T_ICON;
	} else if (std::wcscmp(ext.data(), L".m2ts") == 0) {
		iconindex = IDI_M2TS_ICON;
	} else if (std::wcscmp(ext.data(), L".m2v") == 0) {
		iconindex = IDI_M2V_ICON;
	} else if (std::wcscmp(ext.data(), L".m4a") == 0) {
		iconindex = IDI_M4A_ICON;
	} else if (std::wcscmp(ext.data(), L".m4b") == 0) {
		iconindex = IDI_M4B_ICON;
	} else if (std::wcscmp(ext.data(), L".m4v") == 0) {
		iconindex = IDI_M4V_ICON;
	} else if (std::wcscmp(ext.data(), L".mid") == 0) {
		iconindex = IDI_MID_ICON;
	} else if (std::wcscmp(ext.data(), L".midi") == 0) {
		iconindex = IDI_MIDI_ICON;
	} else if (std::wcscmp(ext.data(), L".mka") == 0) {
		iconindex = IDI_MKA_ICON;
	} else if ((std::wcscmp(ext.data(), L".mkv") == 0)
			|| (std::wcscmp(ext.data(), L".mk3d") == 0)) {
		iconindex = IDI_MKV_ICON;
	} else if (std::wcscmp(ext.data(), L".mlp") == 0) {
		iconindex = IDI_MLP_ICON;
	} else if ((std::wcscmp(ext.data(), L".mov") == 0)
			|| (std::wcscmp(ext.data(), L".qt") == 0)) {
		iconindex = IDI_MOV_ICON;
	} else if (std::wcscmp(ext.data(), L".mp2") == 0) {
		iconindex = IDI_MP2_ICON;
	} else if (std::wcscmp(ext.data(), L".mp2v") == 0) {
		iconindex = IDI_MP2V_ICON;
	} else if (std::wcscmp(ext.data(), L".mp3") == 0) {
		iconindex = IDI_MP3_ICON;
	} else if (std::wcscmp(ext.data(), L".mp4") == 0) {
		iconindex = IDI_MP4_ICON;
	} else if (std::wcscmp(ext.data(), L".mp4v") == 0) {
		iconindex = IDI_MP4V_ICON;
	} else if (std::wcscmp(ext.data(), L".mpa") == 0) {
		iconindex = IDI_MPA_ICON;
	} else if (std::wcscmp(ext.data(), L".mpc") == 0) {
		iconindex = IDI_MPC_ICON;
	} else if (std::wcscmp(ext.data(), L".mpe") == 0) {
		iconindex = IDI_MPE_ICON;
	} else if (std::wcscmp(ext.data(), L".mpeg") == 0) {
		iconindex = IDI_MPEG_ICON;
	} else if ((std::wcscmp(ext.data(), L".mpg") == 0)
			|| (std::wcscmp(ext.data(), L".pss") == 0)) {
		iconindex = IDI_MPG_ICON;
	} else if (std::wcscmp(ext.data(), L".mpv2") == 0) {
		iconindex = IDI_MPV2_ICON;
	} else if (std::wcscmp(ext.data(), L".mpv4") == 0) {
		iconindex = IDI_MPV4_ICON;
	} else if (std::wcscmp(ext.data(), L".mts") == 0) {
		iconindex = IDI_MTS_ICON;
	} else if (std::wcscmp(ext.data(), L".ofr") == 0) {
		iconindex = IDI_OFR_ICON;
	} else if (std::wcscmp(ext.data(), L".ofs") == 0) {
		iconindex = IDI_OFS_ICON;
	} else if (std::wcscmp(ext.data(), L".oga") == 0) {
		iconindex = IDI_OGA_ICON;
	} else if (std::wcscmp(ext.data(), L".ogg") == 0) {
		iconindex = IDI_OGG_ICON;
	} else if (std::wcscmp(ext.data(), L".ogm") == 0) {
		iconindex = IDI_OGM_ICON;
	} else if (std::wcscmp(ext.data(), L".ogv") == 0) {
		iconindex = IDI_OGV_ICON;
//	} else if (wcscmp(ext, L".plc") == 0) {
//		iconindex = IDI_PLC_ICON;
	} else if (std::wcscmp(ext.data(), L".pva") == 0) {
		iconindex = IDI_PVA_ICON;
	} else if (std::wcscmp(ext.data(), L".ra") == 0) {
		iconindex = IDI_RA_ICON;
	} else if (std::wcscmp(ext.data(), L".ram") == 0) {
		iconindex = IDI_RAM_ICON;
	} else if ((std::wcscmp(ext.data(), L".rat") == 0)
			|| (std::wcscmp(ext.data(), L".ratdvd") == 0)) {
		iconindex = IDI_RATDVD_ICON;
	} else if (std::wcscmp(ext.data(), L".rec") == 0) {
		iconindex = IDI_REC_ICON;
	} else if ((std::wcscmp(ext.data(), L".rm") == 0)
			|| (std::wcscmp(ext.data(), L".rmvb") == 0)) {
		iconindex = IDI_RM_ICON;
	} else if (std::wcscmp(ext.data(), L".rmi") == 0) {
		iconindex = IDI_RMI_ICON;
	} else if (std::wcscmp(ext.data(), L".rmm") == 0) {
		iconindex = IDI_RMM_ICON;
	} else if (std::wcscmp(ext.data(), L".roq") == 0) {
		iconindex = IDI_ROQ_ICON;
	} else if (std::wcscmp(ext.data(), L".rp") == 0) {
		iconindex = IDI_RP_ICON;
	} else if (std::wcscmp(ext.data(), L".rt") == 0) {
		iconindex = IDI_RT_ICON;
	} else if (std::wcscmp(ext.data(), L".smil") == 0) {
		iconindex = IDI_SMIL_ICON;
	} else if (std::wcscmp(ext.data(), L".smk") == 0) {
		iconindex = IDI_SMK_ICON;
	} else if (std::wcscmp(ext.data(), L".snd") == 0) {
		iconindex = IDI_SND_ICON;
	} else if (std::wcscmp(ext.data(), L".swf") == 0) {
		iconindex = IDI_SWF_ICON;
	} else if (std::wcscmp(ext.data(), L".tak") == 0) {
		iconindex = IDI_TAK_ICON;
	} else if (std::wcscmp(ext.data(), L".tp") == 0) {
		iconindex = IDI_TP_ICON;
	} else if (std::wcscmp(ext.data(), L".trp") == 0) {
		iconindex = IDI_TRP_ICON;
	} else if (std::wcscmp(ext.data(), L".ts") == 0) {
		iconindex = IDI_TS_ICON;
	} else if (std::wcscmp(ext.data(), L".tta") == 0) {
		iconindex = IDI_TTA_ICON;
	} else if (std::wcscmp(ext.data(), L".vob") == 0) {
		iconindex = IDI_VOB_ICON;
//	} else if (wcscmp(ext, L".vp6") == 0) {
//		iconindex = IDI_VP6_ICON;
	} else if (std::wcscmp(ext.data(), L".wav") == 0) {
		iconindex = IDI_WAV_ICON;
//	} else if (wcscmp(ext, L".wbm") == 0) {
//		iconindex = IDI_WBM_ICON;
	} else if (std::wcscmp(ext.data(), L".webm") == 0) {
		iconindex = IDI_WEBM_ICON;
	} else if (std::wcscmp(ext.data(), L".wm") == 0) {
		iconindex = IDI_WM_ICON;
	} else if (std::wcscmp(ext.data(), L".wma") == 0) {
		iconindex = IDI_WMA_ICON;
	} else if (std::wcscmp(ext.data(), L".wmp") == 0) {
		iconindex = IDI_WMP_ICON;
	} else if (std::wcscmp(ext.data(), L".wmv") == 0) {
		iconindex = IDI_WMV_ICON;
	} else if (std::wcscmp(ext.data(), L".wv") == 0) {
		iconindex = IDI_WV_ICON;
	} else if (std::wcscmp(ext.data(), L".opus") == 0) {
		iconindex = IDI_OPUS_ICON;
	}
	// playlists (need for compatibility with older versions)
	else if ((std::wcscmp(ext.data(), L".asx") == 0)
			|| (std::wcscmp(ext.data(), L".bdmv") == 0)
			|| (std::wcscmp(ext.data(), L".m3u") == 0)
			|| (std::wcscmp(ext.data(), L".m3u8") == 0)
			|| (std::wcscmp(ext.data(), L".mpcpl") == 0)
			|| (std::wcscmp(ext.data(), L".mpls") == 0)
			|| (std::wcscmp(ext.data(), L".pls") == 0)
			|| (std::wcscmp(ext.data(), L".wpl") == 0)
			|| (std::wcscmp(ext.data(), L".xspf") == 0)
			|| (std::wcscmp(ext.data(), L".cue") == 0)) {
		iconindex = IDI_PLAYLIST_ICON;
	}

	return iconindex;
}
