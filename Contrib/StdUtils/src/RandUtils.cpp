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

#include "RandUtils.h"

#include "Mutex.h"
#include "UnicodeSupport.h"
#include "msvc_utils.h"
#include <intrin.h>

//External
extern RTL_CRITICAL_SECTION g_pStdUtilsMutex;
extern HINSTANCE g_StdUtilsInstance;

//Prototype
typedef BOOLEAN (__stdcall *TRtlGenRandom)(PVOID RandomBuffer, ULONG RandomBufferLength);

//Counter
static volatile long s_counter = 0;

//State
static volatile bool s_rand_initflag = false;
static TRtlGenRandom s_pRtlGenRandom = NULL;

///////////////////////////////////////////////////////////////////////////////
// INTERNAL FUNCTIONS
///////////////////////////////////////////////////////////////////////////////

/* Robert Jenkins' 96 bit Mix Function */
static unsigned int _mix(unsigned int a, unsigned int b, unsigned int c)
{
	a=a-b;  a=a-c;  a=a^(c >> 13);
	b=b-c;  b=b-a;  b=b^(a <<  8);
	c=c-a;  c=c-b;  c=c^(b >> 13);
	a=a-b;  a=a-c;  a=a^(c >> 12);
	b=b-c;  b=b-a;  b=b^(a << 16);
	c=c-a;  c=c-b;  c=c^(b >>  5);
	a=a-b;  a=a-c;  a=a^(c >>  3);
	b=b-c;  b=b-a;  b=b^(a << 10);
	c=c-a;  c=c-b;  c=c^(b >> 15);
	return c;
}

/* get a clock-specific seed */
static inline unsigned int _seed_time(void)
{
	FILETIME filetime;
	GetSystemTimeAsFileTime(&filetime);
	return _mix(filetime.dwHighDateTime, filetime.dwLowDateTime, GetTickCount());
}

/* get a process-specific seed */
static inline unsigned int _seed_proc(void)
{
	const unsigned int hInstance = static_cast<unsigned int>(reinterpret_cast<uintptr_t>(g_StdUtilsInstance));
	return _mix(_getpid(), __threadid(), hInstance);
}

/* seed the fallback rand() function with a hard-to-predict seed */
static inline void legacy_init(void)
{
	srand(_mix(_seed_time(), _seed_proc(), _InterlockedIncrement(&s_counter)));
}

/* fallback rand() function */
static inline unsigned int legacy_rand(void)
{
	return
		((static_cast<unsigned int>(rand()) & 0x7FFu) << 21) |
		((static_cast<unsigned int>(rand()) & 0x7FFu) << 10) |
		((static_cast<unsigned int>(rand()) & 0x3FFu));
}

/* initialize random */
static TRtlGenRandom initialize_rand(void)
{
	MutexLocker locker(&g_pStdUtilsMutex);

	if(s_rand_initflag)
	{
		return s_pRtlGenRandom;
	}

	TRtlGenRandom pRtlGenRandom = NULL;

	locker.unlock();

	if(const HMODULE advapi32 = GetModuleHandle(T("Advapi32.dll")))
	{
		pRtlGenRandom = reinterpret_cast<TRtlGenRandom>(GetProcAddress(advapi32, "SystemFunction036"));
	}

	locker.relock();

	if(!s_rand_initflag)
	{
		s_pRtlGenRandom = pRtlGenRandom;
		s_rand_initflag = true;
	}
	else
	{
		pRtlGenRandom = s_pRtlGenRandom;
	}

	return pRtlGenRandom;
}

///////////////////////////////////////////////////////////////////////////////
// PUBLIC FUNCTIONS
///////////////////////////////////////////////////////////////////////////////

/* return the next random number in range [0..UINT_MAX] */
unsigned int next_rand(void)
{
	if(const TRtlGenRandom pRtlGenRandom = initialize_rand())
	{
		unsigned int rnd;
		if(pRtlGenRandom(&rnd, sizeof(unsigned int)))
		{
			return rnd;
		}
	}

	/*fallback implementation*/
	legacy_init();
	return legacy_rand();
}

/* fill buffer with randomized bytes */
void rand_bytes(BYTE *const buffer, const size_t size)
{
	if((!buffer) || (size < 1))
	{
		return;
	}

	if(size > ULONG_MAX)
	{
		FatalAppExit(0, T("Specified size exceeds the allowed maximum!"));
		return;
	}

	if(const TRtlGenRandom pRtlGenRandom = initialize_rand())
	{
		if(pRtlGenRandom(buffer, size))
		{
			return; /*success*/
		}
	}

	/*fallback implementation*/
	unsigned int temp = 0;
	legacy_init();
	for(size_t i = 0; i < size; ++i)
	{
		if(!(i & 3U))
		{
			temp = legacy_rand();
		}
		buffer[i] = (unsigned char)(temp & 0xFF);
		temp >>= 8;
	}
}
