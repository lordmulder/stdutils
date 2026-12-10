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

#pragma warning(disable:4996)

#include "Mutex.h"
#include "UnicodeSupport.h"
#include "CleanUp.h"

#include <malloc.h>
#include <msvc_utils.h>

//External
extern RTL_CRITICAL_SECTION g_pStdUtilsMutex;

//Unicode support
#ifdef UNICODE
#define __ARGV (*__p___wargv())
#define __GETMAINARGS __wgetmainargs
#else
#define __ARGV (*__p___argv())
#define __GETMAINARGS __getmainargs
#endif // UNICODE

//Argument count
#define __ARGC (*__p___argc())

///////////////////////////////////////////////////////////////////////////////
// INITIALIZATION
///////////////////////////////////////////////////////////////////////////////

#define ARGS_INITIALIZED(_argc,_argv) \
	((*(_argc) != 0) && (*(_argv)) && ((*(_argv))[0]))

static bool get_mainargs(int *const p_argc, TCHAR ***const p_argv)
{
	MutexLocker locker(&g_pStdUtilsMutex);
	*p_argc = __ARGC;
	*p_argv = __ARGV;
	if (!ARGS_INITIALIZED(p_argc, p_argv))
	{
		TCHAR **p_envptr = NULL;
		_startupinfo si = { 0 };
		__GETMAINARGS(p_argc, p_argv, &p_envptr, 0, &si); /* __getmainargs() does not return a value on old Windows versions! */
		return ARGS_INITIALIZED(p_argc, p_argv);
	}
	return true;
}

#undef ARGS_INITIALIZED

///////////////////////////////////////////////////////////////////////////////
// INTERNAL FUNCTIONS
///////////////////////////////////////////////////////////////////////////////

static bool valid_argname(const TCHAR *const arg_name)
{
	if((arg_name[0] == T('/')) || (arg_name[0] == T('\\')) || (arg_name[0] == T('-')))
	{
		return false;
	}
	for(size_t i = 0; arg_name[i]; i++)
	{
		if((!ISGRAPH(arg_name[i])) || (arg_name[i] == T('=')))
		{
			return false;
		}
	}
	return true;
}

static const TCHAR *get_argument_offset(const TCHAR *const argstr)
{
	if((argstr[0] == T('/')) && argstr[1])
	{
		return &argstr[1];
	}
	if((argstr[0] == T('-')) && (argstr[1] == T('-')) && argstr[2])
	{
		return &argstr[2];
	}
	return NULL;
}

static bool try_parse_arg(const TCHAR *const argstr, const TCHAR *const arg_name, TCHAR *const dest_buff, const size_t dest_size)
{
	const TCHAR *arg_offset = get_argument_offset(argstr);
	if(arg_offset && ISGRAPH(arg_offset[0]) && (arg_offset[0] != T('=')))
	{
		const TCHAR *separator = STRCHR(arg_offset, T('='));
		if(!(separator && separator[0]))
		{
			if(STRICMP(arg_offset, arg_name) == 0)
			{
				if(dest_buff && (dest_size > 0))
				{
					dest_buff[0] = T('\0');
				}
				return true;
			}
		}
		else
		{
			const size_t arg_len = STRLEN(arg_name);
			if((separator - arg_offset == arg_len) && (STRNICMP(arg_offset, arg_name, arg_len) == 0))
			{
				if(dest_buff && (dest_size > 0))
				{
					if(++separator)
					{
						STRNCPY(dest_buff, separator, dest_size);
						dest_buff[dest_size-1] = T('\0');
					}
					else
					{
						dest_buff[0] = T('\0');
					}
				}
				return true;
			}
		}
	}
	return false;
}

///////////////////////////////////////////////////////////////////////////////
// PUBLIC FUNCTIONS
///////////////////////////////////////////////////////////////////////////////

bool commandline_get_arg(const TCHAR *const arg_name, TCHAR *const dest_buff, const size_t dest_size)
{
	if(arg_name && arg_name[0] && valid_argname(arg_name))
	{
		TCHAR **argv = NULL;
		int argc = 0;
		if(get_mainargs(&argc, &argv))
		{
			for(int i = 1; i < argc; i++)
			{
				if(try_parse_arg(STRTRIM_LEFT(argv[i]), arg_name, dest_buff, dest_size))
				{
					return true;
				}
			}
		}
	}
	return false;
}

int commandline_get_cnt(void)
{
	TCHAR **argv = NULL;
	int argc = 0;
	if(get_mainargs(&argc, &argv))
	{
		return (argc > 1) ? (argc - 1) : 0;
	}
	return -1;
}

bool commandline_get_raw(const int index, TCHAR *const dest_buff, const size_t dest_size)
{
	if((index >= 0) && (index < INT_MAX))
	{
		TCHAR **argv = NULL;
		int argc = 0;
		if(get_mainargs(&argc, &argv))
		{
			const int actual_index = index + 1;
			if(actual_index < argc)
			{
				STRNCPY(dest_buff, argv[actual_index], dest_size);
				dest_buff[dest_size-1] = T('\0');
				return true;
			}
		}
	}
	return false;
}

const TCHAR *commandline_get_all(void)
{
	const TCHAR *cmd = GetCommandLine();
	if((!cmd) || (!cmd[0]))
	{
		static const TCHAR *error = T("error");
		return error;
	}

	size_t pos = 0;
	while(WHITESPACE(cmd[pos])) pos++;

	bool flag = false;
	while(cmd[pos])
	{
		if(cmd[pos] == T('"'))
		{
			flag = (!flag);
		}
		else
		{
			if((!flag) && WHITESPACE(cmd[pos]))
			{
				break;
			}
		}
		pos++;
	}

	while(WHITESPACE(cmd[pos])) pos++;
	return &cmd[pos];
}
