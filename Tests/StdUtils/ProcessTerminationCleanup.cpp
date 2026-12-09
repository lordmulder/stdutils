#include <Windows.h>
#include <nsis/pluginapi.h>
#include <stdio.h>
#include <string.h>

typedef void (__cdecl *timer_create_t)(HWND, int, TCHAR *, stack_t **, extra_parameters *);
typedef int (WINAPI *message_box_t)(HWND, LPCTSTR, LPCTSTR, UINT);

static TCHAR g_marker[MAX_PATH];
static message_box_t g_original_message_box = NULL;

static int NSISCALL execute_code_segment(int, HWND)
{
	return 0;
}

static void NSISCALL validate_filename(TCHAR *)
{
}

static int NSISCALL register_plugin_callback(HMODULE, NSISPLUGINCALLBACK)
{
	return 0;
}

static int WINAPI record_message_box(HWND, LPCTSTR, LPCTSTR, UINT)
{
	HANDLE file = CreateFile(g_marker, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if(file != INVALID_HANDLE_VALUE)
	{
		static const char marker[] = "cleanup callback ran during process termination";
		DWORD written = 0;
		WriteFile(file, marker, sizeof(marker) - 1, &written, NULL);
		CloseHandle(file);
	}
	return IDOK;
}

static bool hook_message_box(const HMODULE module)
{
	BYTE *const base = reinterpret_cast<BYTE *>(module);
	const IMAGE_DOS_HEADER *const dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
	const IMAGE_NT_HEADERS32 *const nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(base + dos->e_lfanew);
	const IMAGE_DATA_DIRECTORY imports = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
	if(imports.VirtualAddress == 0)
	{
		return false;
	}

#ifdef UNICODE
	static const char *const message_box_import = "MessageBoxW";
#else
	static const char *const message_box_import = "MessageBoxA";
#endif

	IMAGE_IMPORT_DESCRIPTOR *const descriptors = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR *>(base + imports.VirtualAddress);
	for(IMAGE_IMPORT_DESCRIPTOR *descriptor = descriptors; descriptor->Name; ++descriptor)
	{
		const char *const dll_name = reinterpret_cast<const char *>(base + descriptor->Name);
		if(_stricmp(dll_name, "USER32.dll") != 0)
		{
			continue;
		}

		if(descriptor->OriginalFirstThunk == 0)
		{
			return false;
		}

		IMAGE_THUNK_DATA32 *const names = reinterpret_cast<IMAGE_THUNK_DATA32 *>(base + descriptor->OriginalFirstThunk);
		IMAGE_THUNK_DATA32 *const iat = reinterpret_cast<IMAGE_THUNK_DATA32 *>(base + descriptor->FirstThunk);
		for(IMAGE_THUNK_DATA32 *name = names, *slot = iat; name->u1.AddressOfData; ++name, ++slot)
		{
			if(IMAGE_SNAP_BY_ORDINAL32(name->u1.Ordinal))
			{
				continue;
			}

			const IMAGE_IMPORT_BY_NAME *const import_name = reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(base + name->u1.AddressOfData);
			if(strcmp(reinterpret_cast<const char *>(import_name->Name), message_box_import) != 0)
			{
				continue;
			}

			DWORD old_protect = 0;
			if(!VirtualProtect(&slot->u1.Function, sizeof(slot->u1.Function), PAGE_READWRITE, &old_protect))
			{
				return false;
			}
			g_original_message_box = reinterpret_cast<message_box_t>(slot->u1.Function);
			slot->u1.Function = static_cast<DWORD>(reinterpret_cast<ULONG_PTR>(&record_message_box));
			DWORD ignored = 0;
			VirtualProtect(&slot->u1.Function, sizeof(slot->u1.Function), old_protect, &ignored);
			return (g_original_message_box != NULL);
		}
	}

	return false;
}

static void push_int(stack_t **const top, const int value)
{
	stack_t *const item = static_cast<stack_t *>(GlobalAlloc(GPTR, sizeof(stack_t) + 1024 * sizeof(TCHAR)));
	if(item)
	{
		item->next = *top;
		wsprintf(item->text, _T("%d"), value);
		*top = item;
	}
}

int _tmain(const int argc, TCHAR **const argv)
{
	if(argc < 3)
	{
		return 2;
	}
	lstrcpyn(g_marker, argv[2], MAX_PATH);

	HMODULE const plugin = LoadLibrary(argv[1]);
	if(!plugin)
	{
		return 3;
	}
	if(!hook_message_box(plugin))
	{
		return 4;
	}
	const timer_create_t timer_create = reinterpret_cast<timer_create_t>(GetProcAddress(plugin, "TimerCreate"));
	if(!timer_create)
	{
		return 5;
	}

	exec_flags_t flags = {};
	flags.plugin_api_version = NSISPIAPIVER_CURR;
	extra_parameters extra = {};
	extra.exec_flags = &flags;
	extra.ExecuteCodeSegment = execute_code_segment;
	extra.validate_filename = validate_filename;
	extra.RegisterPluginCallback = register_plugin_callback;
	TCHAR variables[32768] = {};
	stack_t *stack = NULL;
	stack_t **const stacktop = &stack;
	push_int(stacktop, 1);
	push_int(stacktop, 60000);
	timer_create(NULL, 1024, variables, stacktop, &extra);
	if((!stack) || (_tcscmp(stack->text, _T("error")) == 0))
	{
		return 6;
	}
	GlobalFree((HGLOBAL)stack);

	if((argc > 3) && (_tcscmp(argv[3], _T("freelibrary")) == 0))
	{
		if(!FreeLibrary(plugin))
		{
			return 7;
		}
		if(GetModuleHandle(_T("StdUtils.dll")) != NULL)
		{
			return 8;
		}
		return 0;
	}

	fputs("TimerCreate succeeded; exiting without TimerDestroy to exercise DLL_PROCESS_DETACH.\n", stderr);
	fflush(stderr);
	ExitProcess(0);
}
