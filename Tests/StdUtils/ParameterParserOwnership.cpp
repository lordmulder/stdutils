#include <Windows.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static int s_free_call_count = 0;
static void (__cdecl *s_cleanup_task)(void) = NULL;

extern "C" void __cdecl test_free(void *const ptr)
{
	(void)ptr;
	++s_free_call_count;
}

#define __MSVC_FUNC_H__
#define free test_free
#include "../../Contrib/StdUtils/src/ParameterParser.cpp"
#undef free

RTL_CRITICAL_SECTION g_pStdUtilsMutex;

void cleanup_register_task(cleanup_task_t task)
{
	s_cleanup_task = task;
}

#ifdef UNICODE
extern "C" int __wgetmainargs(int *const argc, wchar_t ***const argv, wchar_t ***const envp, const int doWildCard, _startupinfo *const startInfo)
{
	static wchar_t program[] = L"fixture.exe";
	static wchar_t parameter[] = L"/probe=value";
	static wchar_t *arguments[] = { program, parameter, NULL };
	static wchar_t *environment[] = { NULL };
	(void)doWildCard;
	(void)startInfo;
	*argc = 2;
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
	static char parameter[] = "/probe=value";
	static char *arguments[] = { program, parameter, NULL };
	static char *environment[] = { NULL };
	(void)doWildCard;
	(void)startInfo;
	*argc = 2;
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

int TEST_MAIN(void)
{
	InitializeCriticalSection(&g_pStdUtilsMutex);

	TCHAR value[32] = { 0 };
	if(!commandline_get_arg(T("probe"), value, _countof(value)))
	{
		return 1;
	}
	if(TEST_STR_CMP(value, T("value")) != 0)
	{
		return 2;
	}
	if(!s_cleanup_task)
	{
		return 3;
	}

	s_cleanup_task();
	DeleteCriticalSection(&g_pStdUtilsMutex);

	if(s_free_call_count != 0)
	{
		fprintf(stderr, "ParameterParser freed %d CRT-owned argument pointers\n", s_free_call_count);
		return 4;
	}

	puts("ParameterParser ownership regression passed");
	return 0;
}
