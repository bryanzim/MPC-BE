/*
 * (C) 2013-2024 see Authors.txt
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
 *
 */

#pragma once

#include <adl/adl_sdk.h>
#include <winternl.h>
#include "include/d3dkmthk.h"

class CGPUUsage
{
	using ADL_MAIN_CONTROL_CREATE = int (*)(ADL_MAIN_MALLOC_CALLBACK, int);
	using ADL_MAIN_CONTROL_DESTROY = int (*)();
	using ADL_ADAPTER_NUMBEROFADAPTERS_GET = int (*)(int*);
	using ADL_ADAPTER_ADAPTERINFO_GET = int (*)(LPAdapterInfo, int);
	using ADL_ADAPTER_ACTIVE_GET = int (*)(int, int*);
	using ADL_OVERDRIVE_CAPS = int (*)(int iAdapterIndex, int *iSupported, int *iEnabled, int *iVersion);

	using ADL_OVERDRIVE5_ODPARAMETERS_GET = int (*)(int iAdapterIndex,  ADLODParameters *lpOdParameters);
	using ADL_OVERDRIVE5_CURRENTACTIVITY_GET = int (*)(int iAdapterIndex, ADLPMActivity *lpActivity);

	using ADL_OVERDRIVE6_CAPABILITIES_GET = int (*)(int iAdapterIndex, ADLOD6Capabilities *lpODCapabilities);
	using ADL_OVERDRIVE6_CURRENTSTATUS_GET = int (*)(int iAdapterIndex, ADLOD6CurrentStatus *lpCurrentStatus);

	using ADL2_OVERDRIVEN_CAPABILITIES_GET = int (*)(ADL_CONTEXT_HANDLE, int, ADLODNCapabilities*);
	using ADL2_OVERDRIVEN_PERFORMANCESTATUS_GET = int (*)(ADL_CONTEXT_HANDLE, int, ADLODNPerformanceStatus*);

	#define OK                            0
	#define NVAPI_MAX_PHYSICAL_GPUS      64
	#define NVAPI_MAX_USAGES_PER_GPU     33
	#define NVAPI_MAX_PSTATES_PER_GPU     8
	#define NVAPI_MAX_CLOCKS_PER_GPU  0x120
	struct gpuUsages {
		UINT version;
		UINT usage[NVAPI_MAX_USAGES_PER_GPU];
	};

	#define NVAPI_DOMAIN_GPU 0
	#define NVAPI_DOMAIN_VID 2
	struct gpuPStates {
		UINT version;
		UINT flag;
		struct {
			UINT present:1;
			UINT percent;
		} pstates[NVAPI_MAX_PSTATES_PER_GPU];
	};

	struct gpuClocks {
		UINT version;
		UINT clock[NVAPI_MAX_CLOCKS_PER_GPU];
	};

	using NvAPI_ShortString = char[64];

	using NvAPI_QueryInterface_t = int * (*)(unsigned int offset);
	using NvAPI_Initialize_t = int (*)();
	using NvAPI_EnumPhysicalGPUs_t = int (*)(int **handles, int *count);
	using NvAPI_GPU_GetUsages_t = int (*)(int *handle, gpuUsages *gpuUsages);
	using NvAPI_GPU_GetPStates_t = int (*)(int *handle, gpuPStates *gpuPStates);
	using NvAPI_GPU_GetFullName_t = int (*)(int *handle, NvAPI_ShortString gpuName);
	using NvAPI_GPU_GetAllClocks_t = int (*)(int *handle, gpuClocks *gpuClocks);

public:
	enum GPUType {
		ATI_GPU,
		NVIDIA_GPU,
		INTEL_GPU,
		OTHER_GPU,
		UNKNOWN_GPU
	};

	struct statistic {
		BYTE gpu{ 0U };
		BYTE decode{ 0U };
		BYTE processing{ 0U };
		UINT clock{ 0U };
		UINT64 memUsageCurrent{ 0U };
		UINT64 memUsageTotal{ 0U };

		bool bUseDecode{ false };
		bool bUseProcessing{ false };
	};

	explicit CGPUUsage();
	~CGPUUsage();
	[[nodiscard]] HRESULT Init(const CString& DeviceName, const CString& Device);

	void    GetUsage(statistic& gpu_statistic);
	[[nodiscard]] constexpr GPUType GetType() const noexcept { return m_GPUType; }

	[[nodiscard]] bool IsUseStatistics() const   { return !gpuTimeStatistics.empty(); }

private:
	[[nodiscard]] bool EnoughTimePassed();

	ULONGLONG     m_LastRun{ 0U };
	volatile LONG m_lRunCount{ 0 };

	GPUType m_GPUType{ UNKNOWN_GPU };
	statistic m_statistic{};

	struct {
		HMODULE                               hAtiADL;
		int                                   iAdapterId;
		int                                   iOverdriveVersion;

		ADL_MAIN_CONTROL_DESTROY              ADL_Main_Control_Destroy;
		ADL_OVERDRIVE5_CURRENTACTIVITY_GET    ADL_Overdrive5_CurrentActivity_Get;
		ADL_OVERDRIVE6_CURRENTSTATUS_GET      ADL_Overdrive6_CurrentStatus_Get;
		ADL2_OVERDRIVEN_PERFORMANCESTATUS_GET ADL2_OverdriveN_PerformanceStatus_Get;
	} ATIData;

	struct {
		HMODULE                  hNVApi;
		int*                     gpuHandles[NVAPI_MAX_PHYSICAL_GPUS];
		gpuUsages                gpuUsages;
		gpuPStates               gpuPStates;
		gpuClocks                gpuClocks;
		int                      gpuSelected;

		NvAPI_GPU_GetUsages_t    NvAPI_GPU_GetUsages;
		NvAPI_GPU_GetPStates_t   NvAPI_GPU_GetPStates;
		NvAPI_GPU_GetAllClocks_t NvAPI_GPU_GetAllClocks;
	} NVData;

	PFND3DKMT_QUERYSTATISTICS pD3DKMTQueryStatistics{ nullptr };
	PFND3DKMT_OPENADAPTERFROMHDC pD3DKMTOpenAdapterFromHdc{ nullptr };
	PFND3DKMT_CLOSEADAPTER pD3DKMTCloseAdapter{ nullptr };
	PFND3DKMT_QUERYADAPTERINFO pD3DKMTQueryAdapterInfo{ nullptr };

	D3DKMT_HANDLE AdapterHandle{ 0 };
	LUID AdapterLuid{};

	ULONG nodeCount{ 0U };
	bool bUseNode{ false };
	ULONG gpuNode{ static_cast<ULONG>(-1) };
	ULONG decodeNode{ static_cast<ULONG>(-1) };
	ULONG processingNode{ static_cast<ULONG>(-1) };

	HANDLE processHandle{ nullptr };

	struct LONGLONG_DELTA {
		LONGLONG Value;
		LONGLONG Delta;
	};
	struct gpuTimeStatistic {
		LONGLONG_DELTA gputotalRunningTime;
		LONGLONG runningTime;
	};
	std::vector <gpuTimeStatistic> gpuTimeStatistics;

	LONGLONG_DELTA totalRunning{};

	void Clean();
};
