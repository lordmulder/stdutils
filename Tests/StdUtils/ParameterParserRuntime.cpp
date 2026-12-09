#include <Windows.h>
#include <nsis/pluginapi.h>
#include <stdio.h>
#include <stdlib.h>

static const int CYCLE_COUNT = 25;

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

static int NSISCALL execute_code_segment(const int, const HWND)
{
	return 0;
}

static void NSISCALL validate_filename(TCHAR *)
{
}

static int NSISCALL register_plugin_callback(const HMODULE, const NSISPLUGINCALLBACK)
{
	return 0;
}

static bool verify_crt_table(const int round, const char *const phase, argv_global_t const argv_global, int *const argc_global, const HANDLE heap, const msize_t msize, argv_table_t *const prior_tables, size_t *const retained_bytes)
{
	argv_table_t const argv = *argv_global;
	const int argc = *argc_global;
	if((!argv) || (argc < 2) || (!HeapValidate(heap, 0, argv)))
	{
		fprintf(stderr, "round %d %s: CRT argv table is invalid (argc=%d, argv=%p)\n", round, phase, argc, argv);
		return false;
	}

	const size_t block_size = msize(argv);
	const uintptr_t base = reinterpret_cast<uintptr_t>(argv);
	const uintptr_t limit = base + block_size;
	if(block_size < static_cast<size_t>(argc + 1) * sizeof(TCHAR *))
	{
		fprintf(stderr, "round %d %s: CRT argv allocation is too small (%zu bytes)\n", round, phase, block_size);
		return false;
	}
	for(int i = 0; i < argc; i++)
	{
		const uintptr_t arg = reinterpret_cast<uintptr_t>(argv[i]);
		if((!argv[i]) || (arg < base) || (arg >= limit) || HeapValidate(heap, 0, argv[i]))
		{
			fprintf(stderr, "round %d %s: argv[%d] is not an interior pointer in the CRT block\n", round, phase, i);
			return false;
		}
	}

	for(int i = 0; i < round - 1; i++)
	{
		if((!prior_tables[i]) || (!HeapValidate(heap, 0, prior_tables[i])))
		{
			fprintf(stderr, "round %d %s: prior CRT allocation %d was reclaimed\n", round, phase, i + 1);
			return false;
		}
		if(argv == prior_tables[i])
		{
			fprintf(stderr, "round %d %s: current CRT allocation reused a prior live block\n", round, phase);
			return false;
		}
	}

	if(phase[0] == 'a')
	{
		prior_tables[round - 1] = argv;
		*retained_bytes += block_size;
	}
	printf("round %d %s: argc=%d argv=%p bytes=%zu prior-live=%d\n", round, phase, argc, argv, block_size, round - 1);
	return true;
}

int _tmain(const int argc, TCHAR **const argv)
{
	if(argc < 2)
	{
		fprintf(stderr, "usage: ParameterParserRuntime.exe <StdUtils.dll> [arguments...]\n");
		return 2;
	}

	HMODULE msvcrt = LoadLibrary(_T("msvcrt.dll"));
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
	argv_table_t prior_tables[CYCLE_COUNT] = {};
	size_t retained_bytes = 0;

	for(int round = 1; round <= CYCLE_COUNT; round++)
	{
		HMODULE plugin = LoadLibrary(argv[1]);
		if(!plugin)
		{
			fprintf(stderr, "round %d: LoadLibrary failed (%lu)\n", round, GetLastError());
			return 10;
		}
		const parameter_count_t parameter_count = reinterpret_cast<parameter_count_t>(GetProcAddress(plugin, "ParameterCnt"));
		if(!parameter_count) return 11;

		stack_t *stack = NULL;
		stack_t **stacktop = &stack;
		parameter_count(NULL, 1024, variables, stacktop, &extra);
		if((!stack) || (_tstoi(stack->text) != argc - 1))
		{
			fprintf(stderr, "round %d: ParameterCnt returned an unexpected value\n", round);
			return 12;
		}
		GlobalFree((HGLOBAL)stack);

		if(!verify_crt_table(round, "before FreeLibrary", argv_global, argc_global, heap, msize, prior_tables, &retained_bytes)) return 13;
		if(!FreeLibrary(plugin)) return 14;
		if(GetModuleHandle(_T("StdUtils.dll")) != NULL)
		{
			fprintf(stderr, "round %d: StdUtils remains loaded after FreeLibrary\n", round);
			return 15;
		}
		if(!verify_crt_table(round, "after FreeLibrary", argv_global, argc_global, heap, msize, prior_tables, &retained_bytes)) return 16;
	}

	printf("RESULT cycles=%d retained_CRT_argv_blocks=%d retained_CRT_argv_bytes=%zu average_block_bytes=%zu\n", CYCLE_COUNT, CYCLE_COUNT, retained_bytes, retained_bytes / CYCLE_COUNT);
	return 0;
}
