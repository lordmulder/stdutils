#include <Windows.h>
#include <malloc.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static int s_free_call_count = 0;
static int s_getmainargs_call_count = 0;
static bool s_fail_getmainargs = false;

extern "C" void __cdecl test_free(void *const ptr)
{
	(void)ptr;
	++s_free_call_count;
}

#define __MSVC_FUNC_H__
#define free test_free
#include "../../Contrib/StdUtils/src/ParameterParser.cpp"
#undef free
#include "../../Contrib/StdUtils/src/CleanUp.cpp"

RTL_CRITICAL_SECTION g_pStdUtilsMutex;

#ifdef UNICODE
extern "C" int __wgetmainargs(int *const argc, wchar_t ***const argv, wchar_t ***const envp, const int doWildCard, _startupinfo *const startInfo)
{
	static wchar_t program[] = L"fixture.exe";
	static wchar_t probe[] = L"/probe=value";
	static wchar_t duplicate[] = L"--probe=second";
	static wchar_t with_equals[] = L"--double=a=b";
	static wchar_t empty[] = L"/empty=";
	static wchar_t leading_space[] = L" /spaced=left";
	static wchar_t unicode[] = L"/unicode=\x03A9";
	static wchar_t flag[] = L"/flag";
	static wchar_t *arguments[] = { program, probe, with_equals, empty, leading_space, unicode, duplicate, flag, NULL };
	static wchar_t *environment[] = { NULL };
	++s_getmainargs_call_count;
	(void)doWildCard;
	(void)startInfo;
	if(s_fail_getmainargs)
	{
		*argc = 91;
		*argv = NULL;
		*envp = environment;
		return -1;
	}
	*argc = 8;
	*argv = arguments;
	*envp = environment;
	return 0;
}

bool wcs_whitespace(const wchar_t c)
{
	return (c == L' ') || (c == L'\t');
}

const wchar_t *wcstrim_left(const wchar_t *const input)
{
	const wchar_t *result = input;
	while(wcs_whitespace(*result))
	{
		++result;
	}
	return result;
}
#define TEST_MAIN wmain
#define TEST_STR_CMP wcscmp
#else
extern "C" int __getmainargs(int *const argc, char ***const argv, char ***const envp, const int doWildCard, _startupinfo *const startInfo)
{
	static char program[] = "fixture.exe";
	static char probe[] = "/probe=value";
	static char duplicate[] = "--probe=second";
	static char with_equals[] = "--double=a=b";
	static char empty[] = "/empty=";
	static char leading_space[] = " /spaced=left";
	static char unicode[] = "/unicode=ok";
	static char flag[] = "/flag";
	static char *arguments[] = { program, probe, with_equals, empty, leading_space, unicode, duplicate, flag, NULL };
	static char *environment[] = { NULL };
	++s_getmainargs_call_count;
	(void)doWildCard;
	(void)startInfo;
	if(s_fail_getmainargs)
	{
		*argc = 91;
		*argv = NULL;
		*envp = environment;
		return -1;
	}
	*argc = 8;
	*argv = arguments;
	*envp = environment;
	return 0;
}

bool str_whitespace(const char c)
{
	return (c == ' ') || (c == '\t');
}

const char *strtrim_left(const char *const input)
{
	const char *result = input;
	while(str_whitespace(*result))
	{
		++result;
	}
	return result;
}
#define TEST_MAIN main
#define TEST_STR_CMP strcmp
#endif

static DWORD WINAPI concurrent_parser_reader(LPVOID)
{
	for(int i = 0; i < 2000; i++)
	{
		TCHAR value[32] = { 0 };
		if(!commandline_get_arg(T("probe"), value, _countof(value)) || (TEST_STR_CMP(value, T("value")) != 0))
		{
			return 1;
		}
		if((commandline_get_cnt() != 7) || !commandline_get_raw(0, value, _countof(value)) || (TEST_STR_CMP(value, T("/probe=value")) != 0))
		{
			return 2;
		}
		SwitchToThread();
	}
	return 0;
}

static DWORD WINAPI concurrent_parser_cleanup(LPVOID)
{
	for(int i = 0; i < 250; i++)
	{
		cleanup_execute_tasks();
		Sleep(0);
	}
	return 0;
}

int TEST_MAIN(void)
{
	InitializeCriticalSection(&g_pStdUtilsMutex);

	TCHAR value[32] = { 0 };
	s_fail_getmainargs = true;
	if(commandline_get_cnt() != -1)
	{
		return 1;
	}
	if(s_initialized || (s_argc != 0) || s_argv || s_envp || (s_getmainargs_call_count != 1))
	{
		return 2;
	}
	cleanup_execute_tasks();

	s_fail_getmainargs = false;
	if(!commandline_get_arg(T("probe"), value, _countof(value)) || (TEST_STR_CMP(value, T("value")) != 0))
	{
		return 3;
	}
	if(!commandline_get_arg(T("PROBE"), value, _countof(value)) || (TEST_STR_CMP(value, T("value")) != 0))
	{
		return 4;
	}
	if(!commandline_get_arg(T("double"), value, _countof(value)) || (TEST_STR_CMP(value, T("a=b")) != 0))
	{
		return 5;
	}
	if(!commandline_get_arg(T("empty"), value, _countof(value)) || value[0] != T('\0'))
	{
		return 6;
	}
	if(!commandline_get_arg(T("spaced"), value, _countof(value)) || (TEST_STR_CMP(value, T("left")) != 0))
	{
		return 7;
	}
	#ifdef UNICODE
	if(!commandline_get_arg(T("unicode"), value, _countof(value)) || (TEST_STR_CMP(value, T("\x03A9")) != 0))
	#else
	if(!commandline_get_arg(T("unicode"), value, _countof(value)) || (TEST_STR_CMP(value, T("ok")) != 0))
	#endif
	{
		return 8;
	}
	if(!commandline_get_arg(T("flag"), value, _countof(value)) || value[0] != T('\0'))
	{
		return 9;
	}
	if(commandline_get_arg(T("bad=name"), value, _countof(value)))
	{
		return 10;
	}
	if(!commandline_get_arg(T("probe"), NULL, 0))
	{
		return 11;
	}
	if(commandline_get_cnt() != 7)
	{
		return 12;
	}
	if(!commandline_get_raw(0, value, _countof(value)) || (TEST_STR_CMP(value, T("/probe=value")) != 0))
	{
		return 13;
	}
	if(!commandline_get_raw(1, value, _countof(value)) || (TEST_STR_CMP(value, T("--double=a=b")) != 0))
	{
		return 14;
	}
	if(!commandline_get_raw(6, value, _countof(value)) || (TEST_STR_CMP(value, T("/flag")) != 0))
	{
		return 15;
	}
	if(commandline_get_raw(-1, value, _countof(value)) || commandline_get_raw(INT_MAX, value, _countof(value)))
	{
		return 16;
	}
	if(commandline_get_raw(0, NULL, 0) || commandline_get_raw(0, value, 0))
	{
		return 17;
	}
	value[0] = T('x');
	if(!commandline_get_raw(0, value, 1) || (value[0] != T('\0')))
	{
		return 18;
	}
	if(s_getmainargs_call_count != 2)
	{
		return 19;
	}

	cleanup_execute_tasks();
	if(s_initialized || s_argv || s_envp || (s_argc != 0))
	{
		return 20;
	}
	if(commandline_get_cnt() != 7 || (s_getmainargs_call_count != 3))
	{
		return 21;
	}
	cleanup_execute_tasks();

	HANDLE threads[4] = { NULL, NULL, NULL, NULL };
	for(size_t i = 0; i < 3; i++)
	{
		threads[i] = CreateThread(NULL, 0, concurrent_parser_reader, NULL, 0, NULL);
		if(!threads[i])
		{
			return 22;
		}
	}
	threads[3] = CreateThread(NULL, 0, concurrent_parser_cleanup, NULL, 0, NULL);
	if(!threads[3])
	{
		return 23;
	}
	WaitForMultipleObjects(_countof(threads), threads, TRUE, INFINITE);
	for(size_t i = 0; i < _countof(threads); i++)
	{
		DWORD thread_result = DWORD(-1);
		GetExitCodeThread(threads[i], &thread_result);
		CloseHandle(threads[i]);
		if(thread_result != 0)
		{
			return 24;
		}
	}
	cleanup_execute_tasks();
	DeleteCriticalSection(&g_pStdUtilsMutex);

	if(s_free_call_count != 0)
	{
		fprintf(stderr, "ParameterParser freed %d CRT-owned argument pointers\n", s_free_call_count);
		return 25;
	}

	puts("ParameterParser initialization, semantics, bounds, ownership, and synchronized cleanup regression passed");
	return 0;
}
