#include <Windows.h>
#include <nsis/pluginapi.h>
#include <stdio.h>
#include <string.h>

typedef void (__cdecl *timer_create_t)(HWND, int, TCHAR *, stack_t **, extra_parameters *);
typedef void (__cdecl *timer_destroy_t)(HWND, int, TCHAR *, stack_t **, extra_parameters *);
typedef UINT_PTR (*plugin_callback_t)(enum NSPIM);
typedef int (WINAPI *message_box_t)(HWND, LPCTSTR, LPCTSTR, UINT);
typedef BOOL (WINAPI *unregister_class_t)(LPCTSTR, HINSTANCE);

static TCHAR g_event_path[MAX_PATH];
static plugin_callback_t g_plugin_callback = NULL;
static message_box_t g_original_message_box = NULL;
static unregister_class_t g_original_unregister_class = NULL;
static bool g_fail_registration = false;
static int g_cleanup_calls = 0;
static int g_message_box_calls = 0;
static int g_registration_calls = 0;

static void append_event(const char *const event)
{
    HANDLE file = CreateFile(g_event_path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if(file == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(file, event, static_cast<DWORD>(strlen(event)), &written, NULL);
    WriteFile(file, "\n", 1, &written, NULL);
    CloseHandle(file);
}

static int NSISCALL execute_code_segment(const int, const HWND) { return 0; }
static void NSISCALL validate_filename(TCHAR *) {}
static int NSISCALL register_plugin_callback(const HMODULE, const NSISPLUGINCALLBACK callback)
{
    ++g_registration_calls;
    if(g_fail_registration)
    {
        append_event("register-failed");
        return -1;
    }
    g_plugin_callback = callback;
    append_event("register");
    return 0;
}

static int WINAPI record_message_box(HWND, LPCTSTR, LPCTSTR, UINT)
{
    ++g_message_box_calls;
    append_event("cleanup-warning");
    return IDOK;
}

static BOOL WINAPI record_unregister_class(LPCTSTR name, HINSTANCE instance)
{
    ++g_cleanup_calls;
    append_event("cleanup-unregister-class");
    return g_original_unregister_class(name, instance);
}

static bool patch_import(IMAGE_THUNK_DATA32 *const slot, const ULONG_PTR replacement, ULONG_PTR *const original)
{
    DWORD old_protect = 0;
    if(!VirtualProtect(&slot->u1.Function, sizeof(DWORD), PAGE_READWRITE, &old_protect)) return false;
    *original = static_cast<ULONG_PTR>(slot->u1.Function);
    slot->u1.Function = static_cast<DWORD>(replacement);
    DWORD ignored = 0;
    VirtualProtect(&slot->u1.Function, sizeof(DWORD), old_protect, &ignored);
    return (*original != 0);
}

static bool hook_lifecycle_imports(const HMODULE module)
{
    BYTE *const base = reinterpret_cast<BYTE *>(module);
    const IMAGE_DOS_HEADER *const dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
    const IMAGE_NT_HEADERS32 *const nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(base + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY imports = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if(imports.VirtualAddress == 0) return false;
#ifdef UNICODE
    static const char *const message_box_name = "MessageBoxW";
    static const char *const unregister_name = "UnregisterClassW";
#else
    static const char *const message_box_name = "MessageBoxA";
    static const char *const unregister_name = "UnregisterClassA";
#endif
    bool found_message_box = false;
    bool found_unregister = false;
    IMAGE_IMPORT_DESCRIPTOR *const descriptors = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR *>(base + imports.VirtualAddress);
    for(IMAGE_IMPORT_DESCRIPTOR *descriptor = descriptors; descriptor->Name; ++descriptor)
    {
        const char *const dll_name = reinterpret_cast<const char *>(base + descriptor->Name);
        if(_stricmp(dll_name, "USER32.dll") != 0) continue;
        if(descriptor->OriginalFirstThunk == 0) return false;
        IMAGE_THUNK_DATA32 *const names = reinterpret_cast<IMAGE_THUNK_DATA32 *>(base + descriptor->OriginalFirstThunk);
        IMAGE_THUNK_DATA32 *const iat = reinterpret_cast<IMAGE_THUNK_DATA32 *>(base + descriptor->FirstThunk);
        for(IMAGE_THUNK_DATA32 *name = names, *slot = iat; name->u1.AddressOfData; ++name, ++slot)
        {
            if(IMAGE_SNAP_BY_ORDINAL32(name->u1.Ordinal)) continue;
            const IMAGE_IMPORT_BY_NAME *const imported = reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(base + name->u1.AddressOfData);
            const char *const imported_name = reinterpret_cast<const char *>(imported->Name);
            if(strcmp(imported_name, message_box_name) == 0)
            {
                ULONG_PTR original = 0;
                if(!patch_import(slot, reinterpret_cast<ULONG_PTR>(&record_message_box), &original)) return false;
                g_original_message_box = reinterpret_cast<message_box_t>(original);
                found_message_box = true;
            }
            else if(strcmp(imported_name, unregister_name) == 0)
            {
                ULONG_PTR original = 0;
                if(!patch_import(slot, reinterpret_cast<ULONG_PTR>(&record_unregister_class), &original)) return false;
                g_original_unregister_class = reinterpret_cast<unregister_class_t>(original);
                found_unregister = true;
            }
        }
    }
    return found_message_box && found_unregister;
}

static bool push_int(stack_t **const top, const int value)
{
    stack_t *const item = static_cast<stack_t *>(GlobalAlloc(GPTR, sizeof(stack_t) + 1024 * sizeof(TCHAR)));
    if(!item) return false;
    item->next = *top;
    wsprintf(item->text, _T("%d"), value);
    *top = item;
    return true;
}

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
    while(top && *top) { stack_t *const next = (*top)->next; GlobalFree(static_cast<HGLOBAL>(*top)); *top = next; }
}

static bool create_and_destroy_timer(const timer_create_t create_timer, const timer_destroy_t destroy_timer)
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
    if(!push_int(&stack, 1) || !push_int(&stack, 60000)) return false;
    create_timer(NULL, 1024, variables, &stack, &extra);
    TCHAR timer_id[1024] = {};
    if(!pop_text(&stack, timer_id, _countof(timer_id))) { free_stack(&stack); return false; }
    free_stack(&stack);
    if(_tcscmp(timer_id, _T("error")) == 0) return false;
    append_event("timer-created");
    stack = NULL;
    if(!push_text(&stack, timer_id)) return false;
    destroy_timer(NULL, 1024, variables, &stack, &extra);
    TCHAR result[1024] = {};
    if(!pop_text(&stack, result, _countof(result))) { free_stack(&stack); return false; }
    free_stack(&stack);
    if(_tcscmp(result, _T("ok")) != 0) return false;
    append_event("timer-destroyed");
    return true;
}

static bool run_explicit(const TCHAR *const plugin_path, const int cycles, const bool fail_registration)
{
    g_fail_registration = fail_registration;
    for(int round = 1; round <= cycles; ++round)
    {
        g_plugin_callback = NULL;
        g_cleanup_calls = 0;
        g_message_box_calls = 0;
        g_registration_calls = 0;
        HMODULE const plugin = LoadLibrary(plugin_path);
        if(!plugin || !hook_lifecycle_imports(plugin)) return false;
        const timer_create_t create_timer = reinterpret_cast<timer_create_t>(GetProcAddress(plugin, "TimerCreate"));
        const timer_destroy_t destroy_timer = reinterpret_cast<timer_destroy_t>(GetProcAddress(plugin, "TimerDestroy"));
        if((!create_timer) || (!destroy_timer) || (!create_and_destroy_timer(create_timer, destroy_timer))) return false;
        if(fail_registration)
        {
            if(g_plugin_callback || (g_registration_calls != 2)) return false;
        }
        else
        {
            if((!g_plugin_callback) || (g_registration_calls != 1)) return false;
            append_event("unload-callback-enter");
            g_plugin_callback(NSPIM_UNLOAD);
            append_event("unload-callback-return");
        }
        if(!FreeLibrary(plugin) || (GetModuleHandle(plugin_path) != NULL)) return false;
        append_event("unmapped");
        if((g_cleanup_calls != 1) || (g_message_box_calls != 0)) return false;
    }
    return true;
}

int _tmain(const int argc, TCHAR **const argv)
{
    if(argc != 4)
    {
        _ftprintf(stderr, _T("usage: DllLifecycleRuntime.exe <StdUtils.dll> <event-log> <explicit|registration-failure|exit>\n"));
        return 2;
    }
    lstrcpyn(g_event_path, argv[2], _countof(g_event_path));
    if((_tcscmp(argv[3], _T("explicit")) == 0) || (_tcscmp(argv[3], _T("registration-failure")) == 0))
    {
        const bool fail_registration = (_tcscmp(argv[3], _T("registration-failure")) == 0);
        const int cycles = fail_registration ? 1 : 3;
        if(!run_explicit(argv[1], cycles, fail_registration)) return 3;
        _tprintf(_T("RESULT mode=%s cycles=%d cleanup_callbacks=%d\n"), argv[3], cycles, cycles);
        return 0;
    }
    if(_tcscmp(argv[3], _T("exit")) != 0) return 4;
    g_fail_registration = false;
    HMODULE const plugin = LoadLibrary(argv[1]);
    if(!plugin || !hook_lifecycle_imports(plugin)) return 5;
    const timer_create_t create_timer = reinterpret_cast<timer_create_t>(GetProcAddress(plugin, "TimerCreate"));
    const timer_destroy_t destroy_timer = reinterpret_cast<timer_destroy_t>(GetProcAddress(plugin, "TimerDestroy"));
    if((!create_timer) || (!destroy_timer) || (!create_and_destroy_timer(create_timer, destroy_timer))) return 6;
    if(!g_plugin_callback) return 7;
    append_event("exit-process");
    fflush(stderr);
    ExitProcess(0);
}
