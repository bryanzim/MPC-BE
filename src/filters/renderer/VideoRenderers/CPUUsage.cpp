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
 * use source from http://www.philosophicalgeek.com/2009/01/03/determine-cpu-usage-of-current-process-c-and-c/
 *
 */

#include "StdAfx.h"
#include "CPUUsage.h"

CCPUUsage::CCPUUsage()
{
	GetUsage();
}


/**********************************************
* CCPUUsage::GetUsage
* returns the percent of the CPU that this process
* has used since the last time the method was called.
* If there is not enough information, -1 is returned.
* If the method is recalled to quickly, the previous value
* is returned.
***********************************************/
[[nodiscard]] const short CCPUUsage::GetUsage() {
	//create a local copy to protect against race conditions in setting the
	//member variable
	short nCpuCopy{ static_cast<short>(m_nCPUUsage) };
	if (::InterlockedIncrement(&m_lRunCount) == 1) {
		/*
		If this is called too often, the measurement itself will greatly affect the
		results.
		*/

		if (!EnoughTimePassed()) {
			::InterlockedDecrement(&m_lRunCount);
			return nCpuCopy;
		}

		FILETIME ftSysIdle, ftSysKernel, ftSysUser;
		FILETIME ftProcCreation, ftProcExit, ftProcKernel, ftProcUser;

		if (!GetSystemTimes(&ftSysIdle, &ftSysKernel, &ftSysUser) ||
			!GetProcessTimes(::GetCurrentProcess(), &ftProcCreation, &ftProcExit, &ftProcKernel, &ftProcUser)) {

			::InterlockedDecrement(&m_lRunCount);
			return nCpuCopy;
		}

		if (!IsFirstRun()) {
			/*
			CPU usage is calculated by getting the total amount of time the system has operated
			since the last measurement (made up of kernel + user) and the total
			amount of time the process has run (kernel + user).
			*/
			const ULONGLONG ftSysKernelDiff{ static_cast<ULONGLONG>(SubtractTimes(ftSysKernel, m_ftPrevSysKernel)) };
			const ULONGLONG ftSysUserDiff{ static_cast<ULONGLONG>(SubtractTimes(ftSysUser, m_ftPrevSysUser)) };

			const ULONGLONG ftProcKernelDiff{ static_cast<ULONGLONG>(SubtractTimes(ftProcKernel, m_ftPrevProcKernel)) };
			const ULONGLONG ftProcUserDiff{ static_cast<ULONGLONG>(SubtractTimes(ftProcUser, m_ftPrevProcUser)) };

			const ULONGLONG nTotalSys{ static_cast<ULONGLONG>(ftSysKernelDiff + ftSysUserDiff) };
			const ULONGLONG nTotalProc{ static_cast<ULONGLONG>(ftProcKernelDiff + ftProcUserDiff) };

			if (nTotalSys > 0) {
				m_nCPUUsage = static_cast<short>(((100.0 * nTotalProc) / nTotalSys));
			}
		}

		m_ftPrevSysKernel	= ftSysKernel;
		m_ftPrevSysUser		= ftSysUser;
		m_ftPrevProcKernel	= ftProcKernel;
		m_ftPrevProcUser	= ftProcUser;

		m_LastRun = ::GetTickCount64();

		nCpuCopy = m_nCPUUsage;
	}

	::InterlockedDecrement(&m_lRunCount);

	return nCpuCopy;
}

[[nodiscard]] ULONGLONG CCPUUsage::SubtractTimes(const FILETIME& ftA, const FILETIME& ftB) {
	LARGE_INTEGER a, b;
	a.LowPart	= ftA.dwLowDateTime;
	a.HighPart	= ftA.dwHighDateTime;

	b.LowPart	= ftB.dwLowDateTime;
	b.HighPart	= ftB.dwHighDateTime;

	return a.QuadPart - b.QuadPart;
}

[[nodiscard]] bool CCPUUsage::EnoughTimePassed() {
	const ULONGLONG minElapsedMS{ 1000U };
	return (::GetTickCount64() - m_LastRun) >= minElapsedMS;
}
