#include <Windows.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

typedef struct { int newmode; } _startupinfo;
static int g_argc = 0;
#ifdef UNICODE
static wchar_t g_program[] = L"raw-bounds.exe";
static wchar_t g_first[] = L"/probe=value";
static wchar_t g_equals[] = L"--middle=a=b";
static wchar_t g_flag[] = L"/flag";
static wchar_t g_empty[] = L"/empty=";
static wchar_t g_last[] = L"--last=ok";
static wchar_t g_duplicate1[] = L"/duplicate=first";
static wchar_t g_duplicate2[] = L"--duplicate=second";
static wchar_t *g_argv[] = { g_program, g_first, g_equals, g_flag, g_empty, g_last, g_duplicate1, g_duplicate2, NULL };
static wchar_t *g_envp[] = { NULL };
#else
static char g_program[] = "raw-bounds.exe";
static char g_first[] = "/probe=value";
static char g_equals[] = "--middle=a=b";
static char g_flag[] = "/flag";
static char g_empty[] = "/empty=";
static char g_last[] = "--last=ok";
static char g_duplicate1[] = "/duplicate=first";
static char g_duplicate2[] = "--duplicate=second";
static char *g_argv[] = { g_program, g_first, g_equals, g_flag, g_empty, g_last, g_duplicate1, g_duplicate2, NULL };
static char *g_envp[] = { NULL };
#endif
static TCHAR **g_crt_argv = NULL;

#define __MSVC_FUNC_H__
#pragma warning(push)
#pragma warning(disable:4273) // Replace the imported CRT accessors with a controlled argv table.
#ifdef UNICODE
extern "C" int *__cdecl __p___argc(void) { return &g_argc; }
extern "C" wchar_t ***__cdecl __p___wargv(void) { return reinterpret_cast<wchar_t ***>(&g_crt_argv); }
extern "C" int __cdecl __wgetmainargs(int *argc, wchar_t ***argv, wchar_t ***envp, int, _startupinfo *)
#else
extern "C" int *__cdecl __p___argc(void) { return &g_argc; }
extern "C" char ***__cdecl __p___argv(void) { return reinterpret_cast<char ***>(&g_crt_argv); }
extern "C" int __cdecl __getmainargs(int *argc, char ***argv, char ***envp, int, _startupinfo *)
#endif
{
	*argc = g_argc;
	*argv = g_crt_argv;
	*envp = g_envp;
	return 0;
}
#pragma warning(pop)

#include "../../Contrib/StdUtils/src/ParameterParser.cpp"

RTL_CRITICAL_SECTION g_pStdUtilsMutex;
#ifdef UNICODE
bool wcs_whitespace(const wchar_t c) { return (c == L' ') || (c == L'\t'); }
const wchar_t *wcstrim_left(const wchar_t *const input)
{
	const wchar_t *result = input;
	while(wcs_whitespace(*result)) ++result;
	return result;
}
#define TEST_MAIN wmain
#define TEST_STR_CMP wcscmp
#else
bool str_whitespace(const char c) { return (c == ' ') || (c == '\t'); }
const char *strtrim_left(const char *const input)
{
	const char *result = input;
	while(str_whitespace(*result)) ++result;
	return result;
}
#define TEST_MAIN main
#define TEST_STR_CMP strcmp
#endif

int TEST_MAIN(void)
{
	InitializeCriticalSection(&g_pStdUtilsMutex);
	g_argc = static_cast<int>(_countof(g_argv) - 1);
	g_crt_argv = g_argv;
	TCHAR value[64] = {};
	int rc = 0;
	if(commandline_get_cnt() != 7) rc = 1;
	if((!rc) && (!commandline_get_raw(0, value, _countof(value)) || TEST_STR_CMP(value, T("/probe=value")))) rc = 2;
	if((!rc) && (!commandline_get_raw(6, value, _countof(value)) || TEST_STR_CMP(value, T("--duplicate=second")))) rc = 3;
	if((!rc) && commandline_get_raw(7, value, _countof(value))) rc = 4;
	if((!rc) && commandline_get_raw(-1, value, _countof(value))) rc = 5;
	if((!rc) && commandline_get_raw(INT_MIN, value, _countof(value))) rc = 6;
	if((!rc) && commandline_get_raw(INT_MAX, value, _countof(value))) rc = 7;
	DeleteCriticalSection(&g_pStdUtilsMutex);
	if(rc) fprintf(stderr, "raw ParameterStr bounds failed: %d\n", rc);
	else puts("raw ParameterStr bounds passed");
	return rc;
}
