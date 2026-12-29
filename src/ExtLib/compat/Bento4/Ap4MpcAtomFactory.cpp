#include "Ap4MpcAtomFactory.h"

#include "Ap4Atom.h"
#include "Ap4ChplAtom.h"
#include "Ap4CmvdAtom.h"
#include "Ap4DataInfoAtom.h"
#include "Ap4DcomAtom.h"
#include "Ap4Dvc1Atom.h"
#include "Ap4EndaAtom.h"
#include "Ap4FtabAtom.h"
#include "Ap4MpcAtoms.h"
#include "Ap4MpcTextSampleEntry.h"
#include "Ap4PaspAtom.h"
#include "Ap4SampleEntry.h"

AP4_Result AP4_MpcAtomFactory::CreateAtomFromStream(AP4_ByteStream& stream,
	const AP4_UI32 type,
	const AP4_UI32 size_32,
	const AP4_UI64 size_64,
	AP4_Atom*& atom)
{
	if (GetContext() == AP4_ATOM_TYPE_STSD)
	{
		switch (type)
		{
		case AP4_ATOM_TYPE_TEXT:
			atom = new AP4_TextSampleEntry(size_32, stream, *this);
			return AP4_SUCCESS;
		case AP4_ATOM_TYPE_TX3G:
			atom = new AP4_Tx3gSampleEntry(size_32, stream, *this);
			return AP4_SUCCESS;
		case AP4_ATOM_TYPE_RAW:
		{
			AP4_Position pos = 0;
			AP4_UI16 channel_count = 0;
			stream.Tell(pos);
			stream.Seek(pos + 16);
			stream.ReadUI16(channel_count);
			stream.Seek(pos);
			if (channel_count == 0)
			{
				atom = new AP4_VisualSampleEntry(type, size_32, stream, *this);
			}
			else
			{
				atom = new AP4_AudioSampleEntry(type, size_32, stream, *this);
			}
			return AP4_SUCCESS;
		}
		case AP4_ATOM_TYPE_CVID:
		case AP4_ATOM_TYPE_SVQ1:
		case AP4_ATOM_TYPE_SVQ2:
		case AP4_ATOM_TYPE_SVQ3:
		case AP4_ATOM_TYPE_H261:
		case AP4_ATOM_TYPE_h263:
		case AP4_ATOM_TYPE_H263:
		case AP4_ATOM_TYPE_S263:
		case AP4_ATOM_TYPE_JPEG:
		case AP4_ATOM_TYPE_MJP2:
		case AP4_ATOM_TYPE_AVj2:
		case AP4_ATOM_TYPE_PNG:
		case AP4_ATOM_TYPE_RLE:
		case AP4_ATOM_TYPE_MJPA:
		case AP4_ATOM_TYPE_MJPB:
		case AP4_ATOM_TYPE_RPZA:
		case AP4_ATOM_TYPE_DIVX:
		case AP4_ATOM_TYPE_8BPS:
		case AP4_ATOM_TYPE_3IV1:
		case AP4_ATOM_TYPE_3IV2:
		case AP4_ATOM_TYPE_IV32:
		case AP4_ATOM_TYPE_IV41:
		case AP4_ATOM_TYPE_VP31:
		case AP4_ATOM_TYPE_HDV1:
		case AP4_ATOM_TYPE_HDV2:
		case AP4_ATOM_TYPE_HDV3:
		case AP4_ATOM_TYPE_HDV4:
		case AP4_ATOM_TYPE_HDV5:
		case AP4_ATOM_TYPE_HDV6:
		case AP4_ATOM_TYPE_HDV7:
		case AP4_ATOM_TYPE_HDV8:
		case AP4_ATOM_TYPE_HDV9:
		case AP4_ATOM_TYPE_HDVA:
		case AP4_ATOM_TYPE_XDV1:
		case AP4_ATOM_TYPE_XDV2:
		case AP4_ATOM_TYPE_XDV3:
		case AP4_ATOM_TYPE_XDV4:
		case AP4_ATOM_TYPE_XDV5:
		case AP4_ATOM_TYPE_XDV6:
		case AP4_ATOM_TYPE_XDV7:
		case AP4_ATOM_TYPE_XDV8:
		case AP4_ATOM_TYPE_XDV9:
		case AP4_ATOM_TYPE_XDVA:
		case AP4_ATOM_TYPE_XDVB:
		case AP4_ATOM_TYPE_XDVC:
		case AP4_ATOM_TYPE_XDVD:
		case AP4_ATOM_TYPE_XDVE:
		case AP4_ATOM_TYPE_XDVF:
		case AP4_ATOM_TYPE_XD51:
		case AP4_ATOM_TYPE_XD54:
		case AP4_ATOM_TYPE_XD55:
		case AP4_ATOM_TYPE_XD59:
		case AP4_ATOM_TYPE_XD5A:
		case AP4_ATOM_TYPE_XD5B:
		case AP4_ATOM_TYPE_XD5C:
		case AP4_ATOM_TYPE_XD5D:
		case AP4_ATOM_TYPE_XD5E:
		case AP4_ATOM_TYPE_XD5F:
		case AP4_ATOM_TYPE_XDHD:
		case AP4_ATOM_TYPE_ICOD:
		case AP4_ATOM_TYPE_AVdn:
		case AP4_ATOM_TYPE_AVdh:
		case AP4_ATOM_TYPE_apv1:
		case AP4_ATOM_TYPE_FFV1:
		case AP4_ATOM_TYPE_OVC1:
		case AP4_ATOM_TYPE_VC1:
		case AP4_ATOM_TYPE_WMV1:
		case AP4_ATOM_TYPE_CUVC:
		case AP4_ATOM_TYPE_CHQX:
		case AP4_ATOM_TYPE_CFHD:
		case AP4_ATOM_TYPE_DIV3:
		case AP4_ATOM_TYPE_3IVD:
		case AP4_ATOM_TYPE_AVrp:
		case AP4_ATOM_TYPE_R10g:
		case AP4_ATOM_TYPE_R10k:
		case AP4_ATOM_TYPE_r210:
		case AP4_ATOM_TYPE_b16g:
		case AP4_ATOM_TYPE_b48r:
		case AP4_ATOM_TYPE_b64a:
		case AP4_ATOM_TYPE_V210:
		case AP4_ATOM_TYPE_v210:
		case AP4_ATOM_TYPE_v308:
		case AP4_ATOM_TYPE_v408:
		case AP4_ATOM_TYPE_2vuy:
		case AP4_ATOM_TYPE_2Vuy:
		case AP4_ATOM_TYPE_DVOO:
		case AP4_ATOM_TYPE_yuvs:
		case AP4_ATOM_TYPE_v410:
		case AP4_ATOM_TYPE_yv12:
		case AP4_ATOM_TYPE_yuv2:
		case AP4_ATOM_TYPE_APCN:
		case AP4_ATOM_TYPE_APCH:
		case AP4_ATOM_TYPE_APCO:
		case AP4_ATOM_TYPE_APCS:
		case AP4_ATOM_TYPE_AP4H:
		case AP4_ATOM_TYPE_AP4X:
		case AP4_ATOM_TYPE_MJPG:
		case AP4_ATOM_TYPE_AVDJ:
		case AP4_ATOM_TYPE_DMB1:
		case AP4_ATOM_TYPE_DVC:
		case AP4_ATOM_TYPE_DVCP:
		case AP4_ATOM_TYPE_DVPP:
		case AP4_ATOM_TYPE_DV5N:
		case AP4_ATOM_TYPE_DV5P:
		case AP4_ATOM_TYPE_DVH2:
		case AP4_ATOM_TYPE_DVH3:
		case AP4_ATOM_TYPE_DVH4:
		case AP4_ATOM_TYPE_DVH5:
		case AP4_ATOM_TYPE_DVH6:
		case AP4_ATOM_TYPE_DVHP:
		case AP4_ATOM_TYPE_DVHQ:
		case AP4_ATOM_TYPE_ULRA:
		case AP4_ATOM_TYPE_ULRG:
		case AP4_ATOM_TYPE_ULY0:
		case AP4_ATOM_TYPE_ULY2:
		case AP4_ATOM_TYPE_M8RG:
		case AP4_ATOM_TYPE_M8RA:
		case AP4_ATOM_TYPE_M8G0:
		case AP4_ATOM_TYPE_M8Y0:
		case AP4_ATOM_TYPE_M8Y2:
		case AP4_ATOM_TYPE_M8Y4:
		case AP4_ATOM_TYPE_M8YA:
		case AP4_ATOM_TYPE_M0RG:
		case AP4_ATOM_TYPE_M0RA:
		case AP4_ATOM_TYPE_M0R0:
		case AP4_ATOM_TYPE_M0Y2:
		case AP4_ATOM_TYPE_M2RG:
		case AP4_ATOM_TYPE_M2RA:
		case AP4_ATOM_TYPE_AVC1:
		case AP4_ATOM_TYPE_AVC2:
		case AP4_ATOM_TYPE_AVC3:
		case AP4_ATOM_TYPE_AVC4:
		case AP4_ATOM_TYPE_DVAV:
		case AP4_ATOM_TYPE_DVA1:
		case AP4_ATOM_TYPE_AVLG:
		case AP4_ATOM_TYPE_XALG:
		case AP4_ATOM_TYPE_AI1P:
		case AP4_ATOM_TYPE_AI1Q:
		case AP4_ATOM_TYPE_AI12:
		case AP4_ATOM_TYPE_AI13:
		case AP4_ATOM_TYPE_AI15:
		case AP4_ATOM_TYPE_AI16:
		case AP4_ATOM_TYPE_AI5P:
		case AP4_ATOM_TYPE_AI5Q:
		case AP4_ATOM_TYPE_AI52:
		case AP4_ATOM_TYPE_AI53:
		case AP4_ATOM_TYPE_AI55:
		case AP4_ATOM_TYPE_AI56:
		case AP4_ATOM_TYPE_AIVX:
		case AP4_ATOM_TYPE_AVIN:
		case AP4_ATOM_TYPE_HVC1:
		case AP4_ATOM_TYPE_HEV1:
		case AP4_ATOM_TYPE_DVHE:
		case AP4_ATOM_TYPE_DVH1:
		case AP4_ATOM_TYPE_VVC1:
		case AP4_ATOM_TYPE_VVI1:
		case AP4_ATOM_TYPE_vp08:
		case AP4_ATOM_TYPE_vp09:
		case AP4_ATOM_TYPE_av01:
		case AP4_ATOM_TYPE_dav1:
		case AP4_ATOM_TYPE_Hap1:
		case AP4_ATOM_TYPE_Hap5:
		case AP4_ATOM_TYPE_HapA:
		case AP4_ATOM_TYPE_HapM:
		case AP4_ATOM_TYPE_HapY:
		case AP4_ATOM_TYPE_FMP4:
		case AP4_ATOM_TYPE_tsc2:
		case AP4_ATOM_TYPE_SHQ0:
		case AP4_ATOM_TYPE_SHQ1:
		case AP4_ATOM_TYPE_SHQ2:
		case AP4_ATOM_TYPE_SHQ3:
		case AP4_ATOM_TYPE_SHQ4:
		case AP4_ATOM_TYPE_SHQ5:
		case AP4_ATOM_TYPE_SHQ7:
		case AP4_ATOM_TYPE_SHQ9:
			atom = new AP4_VisualSampleEntry(type, size_32, stream, *this);
			return AP4_SUCCESS;
		case AP4_ATOM_TYPE_SAMR:
		case AP4_ATOM_TYPE__MP3:
		case AP4_ATOM_TYPE_IMA4:
		case AP4_ATOM_TYPE_QDMC:
		case AP4_ATOM_TYPE_QDM2:
		case AP4_ATOM_TYPE_SPEX:
		case AP4_ATOM_TYPE_NONE:
		case AP4_ATOM_TYPE_TWOS:
		case AP4_ATOM_TYPE_SOWT:
		case AP4_ATOM_TYPE_IN24:
		case AP4_ATOM_TYPE_IN32:
		case AP4_ATOM_TYPE_FL32:
		case AP4_ATOM_TYPE_FL64:
		case AP4_ATOM_TYPE_LPCM:
		case AP4_ATOM_TYPE_IPCM:
		case AP4_ATOM_TYPE_ALAW:
		case AP4_ATOM_TYPE_ULAW:
		case AP4_ATOM_TYPE_NMOS:
		case AP4_ATOM_TYPE_MAC3:
		case AP4_ATOM_TYPE_MAC6:
		case AP4_ATOM_TYPE_SAWB:
		case AP4_ATOM_TYPE_OWMA:
		case AP4_ATOM_TYPE_WMA:
		case AP4_ATOM_TYPE_MP2:
		case AP4_ATOM_TYPE_AC_4:
			atom = new AP4_AudioSampleEntry(type, size_32, stream, *this);
			return AP4_SUCCESS;
		case AP4_ATOM_TYPE_mlpa:
			atom = new AP4_AudioSampleEntry(type, size_32, stream, *this);
			return AP4_SUCCESS;
		default:
			if ((type & 0xffff0000U) == AP4_ATOM_TYPE('m', 's', 0, 0))
			{
				atom = new AP4_AudioSampleEntry(type, size_32, stream, *this);
				return AP4_SUCCESS;
			}
			break;
		}
	}

	switch (type)
	{
		case AP4_ATOM_TYPE_FTAB:
			atom = new AP4_FtabAtom(size_32, stream);
			return AP4_SUCCESS;
		case AP4_ATOM_TYPE_CHPL:
			atom = new AP4_ChplAtom(size_32, stream);
			return AP4_SUCCESS;
		case AP4_ATOM_TYPE_DCOM:
			atom = new AP4_DcomAtom(size_32, stream);
			return AP4_SUCCESS;
		case AP4_ATOM_TYPE_CMVD:
			atom = new AP4_CmvdAtom(size_32, stream, *this);
			return AP4_SUCCESS;
		case AP4_ATOM_TYPE_ENDA:
			atom = new AP4_EndaAtom(size_32, stream);
			return AP4_SUCCESS;
		case AP4_ATOM_TYPE_PASP:
			atom = new AP4_PaspAtom(size_32, stream);
			return AP4_SUCCESS;
		case AP4_ATOM_TYPE_DVC1:
			atom = new AP4_Dvc1Atom(size_32, stream);
			return AP4_SUCCESS;
		case AP4_ATOM_TYPE('n','a','m','e'):
		case AP4_ATOM_TYPE('c','l','e','f'):
		case AP4_ATOM_TYPE('f','i','e','l'):
		case AP4_ATOM_TYPE('a','v','c','C'):
		case AP4_ATOM_TYPE('h','v','c','C'):
		case AP4_ATOM_TYPE('v','v','c','C'):
		case AP4_ATOM_TYPE('v','p','c','C'):
		case AP4_ATOM_TYPE('a','v','1','C'):
		case AP4_ATOM_TYPE('a','r','e','s'):
		case AP4_ATOM_TYPE('c','l','a','p'):
		case AP4_ATOM_TYPE('c','o','l','r'):
		case AP4_ATOM_TYPE('m','d','c','v'):
		case AP4_ATOM_TYPE('c','l','l','i'):
		case AP4_ATOM_TYPE('d','O','p','s'):
		case AP4_ATOM_TYPE('w','f','e','x'):
		case AP4_ATOM_TYPE('g','l','b','l'):
		case AP4_ATOM_TYPE('p','c','m','C'):
		case AP4_ATOM_TYPE('d','f','L','a'):
			atom = new AP4_DataInfoAtom(type, size_32, stream);
			return AP4_SUCCESS;
		default:
			return AP4_AtomFactory::CreateAtomFromStream(stream, type, size_32, size_64, atom);
	}
}
