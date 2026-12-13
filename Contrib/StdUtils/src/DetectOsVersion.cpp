///////////////////////////////////////////////////////////////////////////////
// StdUtils plug-in for NSIS
// Copyright (C) 2004-2026 LoRd_MuldeR <MuldeR2@GMX.de>
//
// This library is free software; you can redistribute it and/or
// modify it under the terms of the GNU Lesser General Public
// License as published by the Free Software Foundation; either
// version 2.1 of the License, or (at your option) any later version.
//
// This library is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
// Lesser General Public License for more details.
//
// You should have received a copy of the GNU Lesser General Public
// License along with this library; if not, write to the Free Software
// Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
//
// http://www.gnu.org/licenses/lgpl-2.1.txt
///////////////////////////////////////////////////////////////////////////////

#define WIN32_LEAN_AND_MEAN 1
#include <Windows.h>

#include <climits>

#include "DetectOsVersion.h"
#include "WinUtils.h"
#include "UnicodeSupport.h"
#include "Mutex.h"
#include "msvc_utils.h"

//Forward declaration
static bool get_os_version(OSVERSIONINFOEXW *const osInfo);
static bool verify_os_version(const DWORD major, const DWORD minor, const DWORD spack);
static bool verify_os_buildNo(const DWORD build);

//External vars
extern bool g_bStdUtilsVerbose;
extern RTL_CRITICAL_SECTION g_pStdUtilsMutex;

//Lazy initialization vars
static volatile unsigned int g_os_version_major = 0;
static volatile unsigned int g_os_version_minor = 0;
static volatile unsigned int g_os_version_spack = 0;
static volatile unsigned int g_os_version_build = 0;
static volatile unsigned int g_os_edition_state = 0;

// OS build-specific information
typedef struct
{
	const DWORD build;
	TCHAR name[32];
}
os_build_t;

// The end-of-list marker
#define OS_LIST_END { MAXDWORD, T("") }

// OS editions
#define OS_EDITION_WORKSTATION 1
#define OS_EDITION_SERVER 2

/*
 * Determine the *real* Windows version
 */
bool get_real_os_version(unsigned int *const major, unsigned int *const minor, unsigned int *const spack)
{
	*major = *minor = *spack = 0;

	//Enter critical section
	MutexLocker lock(&g_pStdUtilsMutex);

	//Already initialized?
	if(g_os_version_major != 0)
	{
		*major = g_os_version_major;
		*minor = g_os_version_minor;
		*spack = g_os_version_spack;
		return true;
	}

	//Temporary unlock
	lock.unlock();

	//Initialize local variables
	OSVERSIONINFOEXW osvi;

	//Try GetVersionEx() first
	if(!get_os_version(&osvi))
	{
		if(g_bStdUtilsVerbose)
		{
			MessageBox(0, T("GetVersionEx() has failed, cannot detect Windows version!"), T("StdUtils::get_real_os_version"), MB_ICONERROR|MB_TOPMOST);
		}
		return false;
	}

	//Make sure we are running on NT
	if((osvi.dwPlatformId == VER_PLATFORM_WIN32_NT) && (osvi.dwMajorVersion >= 4))
	{
		*major = osvi.dwMajorVersion;
		*minor = osvi.dwMinorVersion;
		*spack = osvi.wServicePackMajor;
	}
	else
	{
		return false; /* Not running on Windows NT, unsupported operating system! */
	}

	//Workaround for "compatibility" mode
	unsigned int nextVer[3];
	while ((*major <= MAXBYTE) && verify_os_version(nextVer[0] = *major + 1, 0, 0))
	{
		*major = nextVer[0];
		*spack = *minor = 0;
	}
	while ((*minor <= MAXBYTE) && verify_os_version(*major, nextVer[1] = *minor + 1, 0))
	{
		*minor = nextVer[1];
		*spack = 0;
	}
	while ((*spack <= MAXBYTE) && verify_os_version(*major, *minor, nextVer[2] = *spack + 1))
	{
		*spack = nextVer[2];
	}

	//Enter critical section
	lock.relock();

	//Save the results
	if(g_os_version_major == 0)
	{
		g_os_version_major = *major;
		g_os_version_minor = *minor;
		g_os_version_spack = *spack;
	}
	else
	{
		*major = g_os_version_major;
		*minor = g_os_version_minor;
		*spack = g_os_version_spack;
	}

	//Done
	return true;
}

/*
 * Determine the *real* Windows build number
 */
bool get_real_os_buildNo(unsigned int *const buildNo)
{
	*buildNo = 0;
	
	//Enter critical section
	MutexLocker lock(&g_pStdUtilsMutex);

	//Already initialized?
	if(g_os_version_build != 0)
	{
		*buildNo = g_os_version_build;
		return true;
	}

	//Temporary unlock
	lock.unlock();

	//Initialize local variables
	OSVERSIONINFOEXW osvi;

	//Try GetVersionEx() first
	if(!get_os_version(&osvi))
	{
		if(g_bStdUtilsVerbose)
		{
			MessageBox(0, T("GetVersionEx() has failed, cannot detect Windows version!"), T("StdUtils::get_real_os_buildNo"), MB_ICONERROR|MB_TOPMOST);
		}
		return false;
	}

	//Make sure we are running on NT
	if((osvi.dwPlatformId == VER_PLATFORM_WIN32_NT) && (osvi.dwMajorVersion >= 4))
	{
		*buildNo = osvi.dwBuildNumber;
	}
	else
	{
		return false; /* Not running on Windows NT, unsupported operating system! */
	}

	//Workaround for "compatibility" mode
	unsigned int nextBuild;
	for(unsigned int step = 10000; step > 0; step /= 10)
	{
		while ((*buildNo <= (MAXDWORD - step)) && verify_os_buildNo(nextBuild = *buildNo + step))
		{
			*buildNo = nextBuild;
		}
	}

	//Enter critical section
	lock.relock();

	//Save the results
	if(g_os_version_build == 0)
	{
		g_os_version_build = *buildNo;
	}
	else
	{
		*buildNo = g_os_version_build;
	}

	//Done
	return true;
}

/*
 * Get friendly OS version name
 */
const TCHAR *get_os_friendly_name(const unsigned int major, const unsigned int minor, const unsigned int build, const bool server)
{
	static const size_t LEGACY_NAME_COUNT = 8;
	static const struct
	{
		const DWORD major;
		const DWORD minor;
		const TCHAR name_ws[32];
		const TCHAR name_sv[32];
	}
	s_legacy_names[LEGACY_NAME_COUNT + 1] =
	{
		{ 4, 0, T("Windows NT 4.0"  ), T("Windows NT 4.0 (Server)") },
		{ 5, 0, T("Windows 2000"    ), T("Windows 2000 (Server)"  ) },
		{ 5, 1, T("Windows XP"      ), T("Windows XP (Server)"    ) },
		{ 5, 2, T("Windows XP (x64)"), T("Windows Server 2003"    ) },
		{ 6, 0, T("Windows Vista"   ), T("Windows Server 2008"    ) },
		{ 6, 1, T("Windows 7"       ), T("Windows Server 2008 R2" ) },
		{ 6, 2, T("Windows 8"       ), T("Windows Server 2012"    ) },
		{ 6, 3, T("Windows 8.1"     ), T("Windows Server 2012 R2" ) },
		{ 7, 0, T(""), T("") },
	};

	static const size_t WORKSTATION_NAME_COUNT = 2;
	static const os_build_t s_workstation_names[WORKSTATION_NAME_COUNT + 1] =
	{
		{ 10240, T("Windows 10") },
		{ 22000, T("Windows 11") },
		OS_LIST_END
	};

	static const size_t SERVER_NAME_COUNT = 4;
	static const os_build_t s_server_names[SERVER_NAME_COUNT + 1] =
	{
		{ 14393, T("Windows Server 2016") },
		{ 17763, T("Windows Server 2019") },
		{ 20348, T("Windows Server 2022") },
		{ 26100, T("Windows Server 2025") },
		OS_LIST_END
	};

	if ((major == 10) && (minor == 0))
	{
		const size_t name_count = server ? SERVER_NAME_COUNT : WORKSTATION_NAME_COUNT;
		const os_build_t *const names = server ? s_server_names : s_workstation_names;
		for(size_t i = 0; i < name_count; i++)
		{
			if((build >= names[i].build) && (build < names[i+1].build))
			{
				return &names[i].name[0];
			}
		}
	}
	else
	{
		for(size_t i = 0; i < LEGACY_NAME_COUNT; i++)
		{
			if((s_legacy_names[i].major == major) && (s_legacy_names[i].minor == minor))
			{
				return server ? (&s_legacy_names[i].name_sv[0]) : (&s_legacy_names[i].name_ws[0]);
			}
		}
	}

	if(g_bStdUtilsVerbose)
	{
		TCHAR buffer[256];
		SNPRINTF(buffer, 256, T("Running on an unknown windows version v%u.%u!"), major, minor);
		buffer[255] = '\0';
		MessageBox(0, buffer, T("StdUtils::get_os_friendly_name"), MB_ICONWARNING|MB_TOPMOST);
	}

	return T("unknown");
}

/*
 * Checks whether OS is a "server" (or "workstation") edition
 */
bool get_os_server_edition(bool *const bIsServer)
{
	bool success = false;

	//Enter critical section
	MutexLocker lock(&g_pStdUtilsMutex);

	//Already initialized?
	if((g_os_edition_state == OS_EDITION_WORKSTATION) || (g_os_edition_state == OS_EDITION_SERVER))
	{
		*bIsServer = (g_os_edition_state == OS_EDITION_SERVER);
		return true;
	}

	//Temporary unlock
	lock.unlock();

	//Initialize local variables
	OSVERSIONINFOEXW osvi;

	//Check for server/workstation edition
	if(get_os_version(&osvi))
	{
		switch(osvi.wProductType)
		{
		case VER_NT_SERVER:
		case VER_NT_DOMAIN_CONTROLLER:
			success = true;
			*bIsServer = true;
			break;
		case VER_NT_WORKSTATION:
			success = true;
			*bIsServer = false;
			break;
		}
	}

	//Enter critical section
	lock.relock();

	//Save the results
	if(g_os_edition_state == 0)
	{
		g_os_edition_state = (*bIsServer) ? OS_EDITION_SERVER : OS_EDITION_WORKSTATION;
	}

	return success;
}

/*
 * Get friendly name of the Windows 10 release
 */
const TCHAR *get_os_release_name(const unsigned int major, const unsigned int minor, const unsigned int build, const bool server)
{
	static const size_t RELEASE_NAME_COUNT = 21;
	static const os_build_t s_release_names[RELEASE_NAME_COUNT + 1] =
	{
		// Win10
		{ 10240, T("RTM" ) },
		{ 10586, T("1511") },
		{ 14393, T("1607") },
		{ 15063, T("1703") },
		{ 16299, T("1709") },
		{ 17134, T("1803") },
		{ 17763, T("1809") },
		{ 18362, T("1903") },
		{ 18363, T("1909") },
		{ 19041, T("2004") },
		{ 19042, T("20H2") },
		{ 19043, T("21H1") },
		{ 19044, T("21H2") },
		{ 19045, T("22H2") },
		// Win11
		{ 22000, T("RTM" ) },
		{ 22621, T("22H2") },
		{ 22631, T("23H2") },
		{ 26100, T("24H2") },
		{ 26200, T("25H2") },
		{ 26300, T("26H2") },
		{ 28000, T("26H1") },
		//EOL
		OS_LIST_END
	};

	if ((major == 10) && (minor == 0))
	{
		if(server)
		{
			return T("server"); /* Windows Server does not have releases */
		}
		for(size_t i = 0; i < RELEASE_NAME_COUNT; i++)
		{
			if((build >= s_release_names[i].build) && (build < s_release_names[i+1].build))
			{
				return &s_release_names[i].name[0];
			}
		}
		return T("unknown");
	}

	return T("unavail");
}

//===========================================================================
// INTERNAL FUNCTIONS
//===========================================================================

#define STATUS_SUCCESS ((LONG)0)

typedef LONG(__stdcall *RtlGetVersion)(LPOSVERSIONINFOEXW);
typedef LONG(__stdcall *RtlVerifyVersionInfo)(LPOSVERSIONINFOEXW, ULONG, ULONGLONG);

/*
 * Initialize OSVERSIONINFOEXW structure
 */
static void initialize_OSVERSIONINFOEXW(OSVERSIONINFOEXW *const osInfo)
{
	memset(osInfo, 0, sizeof(OSVERSIONINFOEXW));
	osInfo->dwOSVersionInfoSize = sizeof(OSVERSIONINFOEXW);
}

/*
 * Get OS version info
 */
static bool get_os_version(OSVERSIONINFOEXW *const osInfo)
{
	if (const HMODULE ntdll = GetModuleHandleW(L"ntdll"))
	{
		if (const RtlGetVersion pRtlGetVersion = (RtlGetVersion) GetProcAddress(ntdll, "RtlGetVersion"))
		{
			initialize_OSVERSIONINFOEXW(osInfo);
			if (pRtlGetVersion(osInfo) == STATUS_SUCCESS)
			{
				return true;
			}
		}
	}

	//Fallback
	initialize_OSVERSIONINFOEXW(osInfo);
	return BOOLIFY(GetVersionExW((LPOSVERSIONINFOW)osInfo));
}

/*
 * Verify OS version info
 */
static bool _verify_version_info(OSVERSIONINFOEXW *const osInfo, const ULONG typeMask, const ULONGLONG condMask)
{
	if (const HMODULE ntdll = GetModuleHandleW(L"ntdll"))
	{
		if (const RtlVerifyVersionInfo pRtlVerifyVersionInfo = (RtlVerifyVersionInfo) GetProcAddress(ntdll, "RtlVerifyVersionInfo"))
		{
			return (pRtlVerifyVersionInfo(osInfo, typeMask, condMask) == STATUS_SUCCESS);
		}
	}

	//Fallback
	return BOOLIFY(VerifyVersionInfoW(osInfo, typeMask, condMask));
}

/*
 * Verify a specific Windows version
 */
static bool verify_os_version(const DWORD major, const DWORD minor, const DWORD spack)
{
	OSVERSIONINFOEXW osvi;
	DWORDLONG dwlConditionMask = 0;

	//Initialize the OSVERSIONINFOEX structure
	initialize_OSVERSIONINFOEXW(&osvi);

	//Fill the OSVERSIONINFOEX structure
	osvi.dwMajorVersion = major;
	osvi.dwMinorVersion = minor;
	osvi.wServicePackMajor = (spack <= MAXWORD) ? static_cast<WORD>(spack) : MAXWORD;

	//Initialize the condition mask
	VER_SET_CONDITION(dwlConditionMask, VER_MAJORVERSION,     VER_GREATER_EQUAL);
	VER_SET_CONDITION(dwlConditionMask, VER_MINORVERSION,     VER_GREATER_EQUAL);
	VER_SET_CONDITION(dwlConditionMask, VER_SERVICEPACKMAJOR, VER_GREATER_EQUAL);

	// Perform the test
	return _verify_version_info(&osvi, VER_MAJORVERSION | VER_MINORVERSION | VER_SERVICEPACKMAJOR, dwlConditionMask);
}

/*
 * Verify a specific Windows version
 */
static bool verify_os_buildNo(const DWORD build)
{
	OSVERSIONINFOEXW osvi;
	DWORDLONG dwlConditionMask = 0;

	//Initialize the OSVERSIONINFOEX structure
	initialize_OSVERSIONINFOEXW(&osvi);

	//Fill the OSVERSIONINFOEX structure
	osvi.dwBuildNumber = build;

	//Initialize the condition mask
	VER_SET_CONDITION(dwlConditionMask, VER_BUILDNUMBER, VER_GREATER_EQUAL);

	// Perform the test
	return _verify_version_info(&osvi, VER_BUILDNUMBER, dwlConditionMask);
}

/*eof*/
