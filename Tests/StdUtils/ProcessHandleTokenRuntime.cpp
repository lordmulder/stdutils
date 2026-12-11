#include <Windows.h>
#include <nsis/pluginapi.h>
#include <stdio.h>
#include <string.h>

typedef void (__cdecl *exec_shell_wait_t)(HWND, int, TCHAR *, stack_t **, extra_parameters *);
typedef void (__cdecl *wait_for_proc_t)(HWND, int, TCHAR *, stack_t **, extra_parameters *);

static int NSISCALL execute_code_segment(const int, const HWND) { return 0; }
static void NSISCALL validate_filename(TCHAR *) {}
static int NSISCALL register_plugin_callback(const HMODULE, const NSISPLUGINCALLBACK) { return 0; }

static bool push_text(stack_t **const top, const TCHAR *const value)
{
    stack_t *const item = static_cast<stack_t *>(GlobalAlloc(GPTR, sizeof(stack_t) + 1024 * sizeof(TCHAR)));
    if(!item) return false;
    item->next = *top;
    lstrcpyn(item->text, value, 1024);
    *top = item;
    return true;
}

static bool pop_text(stack_t **const top, TCHAR *const output, const int output_size)
{
    if((!top) || (!*top)) return false;
    stack_t *const item = *top;
    *top = item->next;
    lstrcpyn(output, item->text, output_size);
    GlobalFree(static_cast<HGLOBAL>(item));
    return true;
}

static void free_stack(stack_t **const top)
{
    while(top && *top)
    {
        stack_t *const item = *top;
        *top = item->next;
        GlobalFree(static_cast<HGLOBAL>(item));
    }
}

static bool is_hex_digit(const TCHAR c)
{
    return ((c >= _T('0')) && (c <= _T('9'))) ||
           ((c >= _T('A')) && (c <= _T('F'))) ||
           ((c >= _T('a')) && (c <= _T('f')));
}

static bool check_token(const TCHAR *const token)
{
    if((_tcslen(token) != 14) || (_tcsncmp(token, _T("hProc:"), 6) != 0)) return false;
    for(size_t i = 6; i < 14; ++i) if(!is_hex_digit(token[i])) return false;
    return true;
}

static bool check_wait_result(const wait_for_proc_t wait_for_proc, const TCHAR *const token, const TCHAR *const expected)
{
    exec_flags_t flags = {};
    flags.plugin_api_version = NSISPIAPIVER_CURR;
    extra_parameters extra = {};
    extra.exec_flags = &flags;
    extra.ExecuteCodeSegment = execute_code_segment;
    extra.validate_filename = validate_filename;
    extra.RegisterPluginCallback = register_plugin_callback;
    TCHAR variables[32768] = {};
    stack_t *stack = NULL;
    if(!push_text(&stack, token)) return false;
    wait_for_proc(NULL, 1024, variables, &stack, &extra);
    TCHAR actual[1024] = {};
    const bool popped = pop_text(&stack, actual, _countof(actual));
    free_stack(&stack);
    if((!popped) || (_tcscmp(actual, expected) != 0))
    {
        _ftprintf(stderr, _T("WaitForProcEx(%s) returned %s; expected %s\n"), token, popped ? actual : _T("<empty>"), expected);
        return false;
    }
    return true;
}

int _tmain(const int argc, TCHAR **const argv)
{
    if(argc != 2)
    {
        _ftprintf(stderr, _T("usage: ProcessHandleTokenRuntime.exe <StdUtils.dll>\n"));
        return 2;
    }
    HMODULE const plugin = LoadLibrary(argv[1]);
    if(!plugin)
    {
        fprintf(stderr, "LoadLibrary failed (%lu)\n", GetLastError());
        return 3;
    }
    const exec_shell_wait_t exec_shell_wait = reinterpret_cast<exec_shell_wait_t>(GetProcAddress(plugin, "ExecShellWaitEx"));
    const wait_for_proc_t wait_for_proc = reinterpret_cast<wait_for_proc_t>(GetProcAddress(plugin, "WaitForProcEx"));
    if((!exec_shell_wait) || (!wait_for_proc)) return 4;

    exec_flags_t flags = {};
    flags.plugin_api_version = NSISPIAPIVER_CURR;
    extra_parameters extra = {};
    extra.exec_flags = &flags;
    extra.ExecuteCodeSegment = execute_code_segment;
    extra.validate_filename = validate_filename;
    extra.RegisterPluginCallback = register_plugin_callback;
    TCHAR variables[32768] = {};
    stack_t *stack = NULL;
    TCHAR command_exe[MAX_PATH] = {};
    const UINT system_directory_len = GetSystemDirectory(command_exe, _countof(command_exe));
    if((system_directory_len == 0) || (system_directory_len >= _countof(command_exe))) return 5;
    lstrcat(command_exe, _T("\\cmd.exe"));
    if(!push_text(&stack, command_exe)) return 6;
    if(!push_text(&stack, _T("open"))) return 7;
    if(!push_text(&stack, _T("/c exit 42"))) return 8;
    _ftprintf(stderr, _T("Calling ExecShellWaitEx: file=%s verb=open args=/c exit 42\n"), command_exe);
    fflush(stderr);
    exec_shell_wait(NULL, 1024, variables, &stack, &extra);
    TCHAR status[1024] = {};
    TCHAR token[1024] = {};
    if((!pop_text(&stack, status, _countof(status))) || (!pop_text(&stack, token, _countof(token)))) return 9;
    free_stack(&stack);
    _ftprintf(stderr, _T("ExecShellWaitEx returned status=%s token=%s\n"), status, token);
    fflush(stderr);
    if(_tcscmp(status, _T("ok")) != 0)
    {
        _ftprintf(stderr, _T("ExecShellWaitEx returned %s\n"), status);
        return 10;
    }
    if(!check_token(token))
    {
        _ftprintf(stderr, _T("unexpected x86 process token: %s\n"), token);
        return 11;
    }
    _ftprintf(stderr, _T("Waiting for handle token %s\n"), token);
    fflush(stderr);
    if(!check_wait_result(wait_for_proc, token, _T("42"))) return 12;
    if(!check_wait_result(wait_for_proc, _T("invalid"), _T("error"))) return 13;
    if(!check_wait_result(wait_for_proc, _T("hProc:"), _T("error"))) return 14;
    if(!check_wait_result(wait_for_proc, _T("hProc:0000000"), _T("error"))) return 15;
    if(!check_wait_result(wait_for_proc, _T("hProc:00000000"), _T("error"))) return 16;
    if(!FreeLibrary(plugin)) return 17;
    puts("process handle token tests passed");
    return 0;
}



