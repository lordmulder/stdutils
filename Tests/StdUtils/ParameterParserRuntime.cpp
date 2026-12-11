#include <Windows.h>
#include <nsis/pluginapi.h>
#include <stdio.h>
#include <string.h>

static const int CYCLE_COUNT = 25;
static const int CALLS_PER_LOAD = 1000;
typedef void (__cdecl *parameter_count_t)(HWND, int, TCHAR *, stack_t **, extra_parameters *);
typedef intptr_t (__cdecl *get_heap_handle_t)(void);
typedef size_t (__cdecl *msize_t)(void *);
typedef TCHAR **argv_table_t;
typedef TCHAR ***argv_global_t;
#ifdef UNICODE
static const char *const CRT_ARGV_EXPORT = "__wargv";
#else
static const char *const CRT_ARGV_EXPORT = "__argv";
#endif

static int NSISCALL execute_code_segment(const int, const HWND) { return 0; }
static void NSISCALL validate_filename(TCHAR *) {}
static int NSISCALL register_plugin_callback(const HMODULE, const NSISPLUGINCALLBACK) { return 0; }

typedef void (__cdecl *crt_free_t)(void *);
static crt_free_t g_original_crt_free = NULL;
static ULONG_PTR g_crt_argv_base = 0;
static size_t g_crt_argv_bytes = 0;
static unsigned int g_crt_argv_free_calls = 0;

static void __cdecl observe_crt_free(void *const block)
{
	const ULONG_PTR address = reinterpret_cast<ULONG_PTR>(block);
	if(g_crt_argv_base && (address >= g_crt_argv_base) && ((address - g_crt_argv_base) < g_crt_argv_bytes))
	{
		++g_crt_argv_free_calls;
		return; /* Keep the CRT block valid so the test can report the ownership violation. */
	}
	g_original_crt_free(block);
}

static int hook_crt_free(const HMODULE module)
{
	BYTE *const base = reinterpret_cast<BYTE *>(module);
	const IMAGE_DOS_HEADER *const dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
	const IMAGE_NT_HEADERS32 *const nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(base + dos->e_lfanew);
	const IMAGE_DATA_DIRECTORY imports = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
	if(imports.VirtualAddress == 0) return -1;
	IMAGE_IMPORT_DESCRIPTOR *const descriptors = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR *>(base + imports.VirtualAddress);
	for(IMAGE_IMPORT_DESCRIPTOR *descriptor = descriptors; descriptor->Name; ++descriptor)
	{
		const char *const dll_name = reinterpret_cast<const char *>(base + descriptor->Name);
		if(_stricmp(dll_name, "MSVCRT.dll") != 0) continue;
		if(descriptor->OriginalFirstThunk == 0) return -1;
		IMAGE_THUNK_DATA32 *const names = reinterpret_cast<IMAGE_THUNK_DATA32 *>(base + descriptor->OriginalFirstThunk);
		IMAGE_THUNK_DATA32 *const iat = reinterpret_cast<IMAGE_THUNK_DATA32 *>(base + descriptor->FirstThunk);
		for(IMAGE_THUNK_DATA32 *name = names, *slot = iat; name->u1.AddressOfData; ++name, ++slot)
		{
			if(IMAGE_SNAP_BY_ORDINAL32(name->u1.Ordinal)) continue;
			const IMAGE_IMPORT_BY_NAME *const import_name = reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(base + name->u1.AddressOfData);
			if(strcmp(reinterpret_cast<const char *>(import_name->Name), "free") != 0) continue;
			DWORD old_protect = 0;
			if(!VirtualProtect(&slot->u1.Function, sizeof(DWORD), PAGE_READWRITE, &old_protect)) return -1;
			g_original_crt_free = reinterpret_cast<crt_free_t>(slot->u1.Function);
			slot->u1.Function = static_cast<DWORD>(reinterpret_cast<ULONG_PTR>(&observe_crt_free));
			DWORD ignored = 0;
			VirtualProtect(&slot->u1.Function, sizeof(DWORD), old_protect, &ignored);
			return (g_original_crt_free != NULL) ? 1 : -1;
		}
	}
	return 0;
}

static bool verify_crt_table(const char *const phase, const argv_global_t argv_global,
                             int *const argc_global, const HANDLE heap,
                             const msize_t msize, argv_table_t *const first_table,
                             size_t *const block_size)
{
	argv_table_t const argv = *argv_global;
	const int argc = *argc_global;
	if((!argv) || (argc < 2) || (!HeapValidate(heap, 0, argv)))
	{
		fprintf(stderr, "%s: invalid CRT argv (argc=%d, argv=%p)\n", phase, argc, argv);
		return false;
	}
	const size_t bytes = msize(argv);
	if(bytes < static_cast<size_t>(argc + 1) * sizeof(TCHAR *))
	{
		fprintf(stderr, "%s: CRT argv allocation is too small (%zu bytes)\n", phase, bytes);
		return false;
	}
	const uintptr_t base = reinterpret_cast<uintptr_t>(argv);
	const uintptr_t limit = base + bytes;
	for(int i = 0; i < argc; ++i)
	{
		const uintptr_t arg = reinterpret_cast<uintptr_t>(argv[i]);
		if((!argv[i]) || (arg < base) || (arg >= limit) || HeapValidate(heap, 0, argv[i]))
		{
			fprintf(stderr, "%s: argv[%d] is not an interior pointer\n", phase, i);
			return false;
		}
	}
	if(!*first_table)
	{
		*first_table = argv;
		*block_size = bytes;
	}
	else if(argv != *first_table)
	{
		fprintf(stderr, "%s: CRT argv table changed across DLL reloads\n", phase);
		return false;
	}
	printf("%s: argc=%d argv=%p bytes=%zu\n", phase, argc, argv, bytes);
	return true;
}

int _tmain(const int argc, TCHAR **const argv)
{
	if(argc < 3)
	{
		fprintf(stderr, "usage: ParameterParserRuntime.exe <StdUtils.dll> <argument> [argument...]\n");
		return 2;
	}
	HMODULE const msvcrt = LoadLibrary(_T("msvcrt.dll"));
	if(!msvcrt) return 3;
	const get_heap_handle_t get_heap_handle = reinterpret_cast<get_heap_handle_t>(GetProcAddress(msvcrt, "_get_heap_handle"));
	const msize_t msize = reinterpret_cast<msize_t>(GetProcAddress(msvcrt, "_msize"));
	int *const argc_global = reinterpret_cast<int *>(GetProcAddress(msvcrt, "__argc"));
	argv_global_t const argv_global = reinterpret_cast<argv_global_t>(GetProcAddress(msvcrt, CRT_ARGV_EXPORT));
	if((!get_heap_handle) || (!msize) || (!argc_global) || (!argv_global)) return 4;
	const HANDLE heap = reinterpret_cast<HANDLE>(get_heap_handle());
	if(!heap) return 5;

	exec_flags_t flags = {};
	flags.plugin_api_version = NSISPIAPIVER_CURR;
	extra_parameters extra = {};
	extra.exec_flags = &flags;
	extra.ExecuteCodeSegment = execute_code_segment;
	extra.validate_filename = validate_filename;
	extra.RegisterPluginCallback = register_plugin_callback;
	TCHAR variables[32768] = {};
	argv_table_t first_table = NULL;
	size_t argv_bytes = 0;

	for(int round = 1; round <= CYCLE_COUNT; ++round)
	{
		HMODULE const plugin = LoadLibrary(argv[1]);
		if(!plugin)
		{
			fprintf(stderr, "round %d: LoadLibrary failed (%lu)\n", round, GetLastError());
			return 10;
		}
		const int free_hook = hook_crt_free(plugin);
		if(free_hook < 0)
		{
			fprintf(stderr, "round %d: failed to inspect or hook the MSVCRT free import\n", round);
			return 18;
		}
		if((free_hook == 0) && (round == 1)) fprintf(stderr, "MSVCRT free import is absent; this variant cannot link a CRT argv free through that import\n");
		TCHAR resolved[MAX_PATH] = {};
		if(!GetModuleFileName(plugin, resolved, _countof(resolved))) return 11;
		_tprintf(_T("round %d loaded %s\n"), round, resolved);
		const parameter_count_t parameter_count = reinterpret_cast<parameter_count_t>(GetProcAddress(plugin, "ParameterCnt"));
		if(!parameter_count) return 12;

		for(int call = 0; call < CALLS_PER_LOAD; ++call)
		{
			stack_t *stack = NULL;
			parameter_count(NULL, 1024, variables, &stack, &extra);
			if((!stack) || (_tstoi(stack->text) != argc - 1))
			{
				fprintf(stderr, "round %d call %d: ParameterCnt returned an unexpected result\n", round, call);
				return 13;
			}
			GlobalFree((HGLOBAL)stack);
		}

		char phase[80] = {};
		_snprintf_s(phase, sizeof(phase), _TRUNCATE, "round %d before unload", round);
		if(!verify_crt_table(phase, argv_global, argc_global, heap, msize, &first_table, &argv_bytes)) return 14;
		g_crt_argv_base = reinterpret_cast<ULONG_PTR>(*argv_global);
		g_crt_argv_bytes = argv_bytes;
		if(!FreeLibrary(plugin)) return 15;
		if((free_hook > 0) && (g_crt_argv_free_calls != 0))
		{
			fprintf(stderr, "round %d: parser attempted %u frees inside CRT argv storage\n", round, g_crt_argv_free_calls);
			return 19;
		}
		if(GetModuleHandle(resolved) != NULL)
		{
			fprintf(stderr, "round %d: StdUtils remains loaded after FreeLibrary\n", round);
			return 16;
		}
		_snprintf_s(phase, sizeof(phase), _TRUNCATE, "round %d after unload", round);
		if(!verify_crt_table(phase, argv_global, argc_global, heap, msize, &first_table, &argv_bytes)) return 17;
	}
	printf("RESULT cycles=%d calls_per_load=%d retained_CRT_argv_blocks=1 retained_CRT_argv_bytes=%zu parser_owned_crt_frees=%u\n", CYCLE_COUNT, CALLS_PER_LOAD, argv_bytes, g_crt_argv_free_calls);
	return 0;
}
