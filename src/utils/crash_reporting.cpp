//  MinkowskiKart - a fun racing game with go-kart
//
//  Copyright (C) 2013-2015 Lionel Fuentes
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

#include "utils/crash_reporting.hpp"
#include "utils/command_line.hpp"
#include "utils/constants.hpp"
#include "utils/log.hpp"
#include "utils/string_utils.hpp"

#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <vector>

#if defined(WIN32) && !defined(DEBUG)
    // --------------------- Windows version -----------------
    #include <windows.h>
    #include <dbghelp.h>
    #include <stdlib.h>
    #include <signal.h>
    #include <new.h>

    typedef BOOL  (__stdcall *tSymCleanup)(
        _In_ HANDLE hProcess
        );
    typedef PVOID (__stdcall *tSymFunctionTableAccess64)(
        _In_ HANDLE hProcess,
        _In_ DWORD64 AddrBase
    );
    typedef BOOL  (__stdcall *tSymGetLineFromAddr64)(
        _In_ HANDLE hProcess,
        _In_ DWORD64 qwAddr,
        _Out_ PDWORD pdwDisplacement,
        _Out_ PIMAGEHLP_LINE64 Line64
    );
    typedef DWORD64 (__stdcall *tSymGetModuleBase64)(
        _In_ HANDLE hProcess,
        _In_ DWORD64 qwAddr
    );
    typedef BOOL  (__stdcall *tSymGetSymFromAddr64)(
        _In_ HANDLE hProcess,
        _In_ DWORD64 qwAddr,
        _Out_opt_ PDWORD64 pdwDisplacement,
        _Inout_ PIMAGEHLP_SYMBOL64  Symbol
    );
    typedef BOOL  (__stdcall *tSymInitializeW)(
        _In_ HANDLE hProcess,
        _In_opt_ PCWSTR UserSearchPath,
        _In_ BOOL fInvadeProcess
    );
    typedef DWORD (__stdcall *tSymSetOptions)(
        _In_ DWORD   SymOptions
    );
    typedef BOOL  (__stdcall *tStackWalk64)(
        _In_ DWORD MachineType,
        _In_ HANDLE hProcess,
        _In_ HANDLE hThread,
        _Inout_ LPSTACKFRAME64 StackFrame,
        _Inout_ PVOID ContextRecord,
        _In_opt_ PREAD_PROCESS_MEMORY_ROUTINE64 ReadMemoryRoutine,
        _In_opt_ PFUNCTION_TABLE_ACCESS_ROUTINE64 FunctionTableAccessRoutine,
        _In_opt_ PGET_MODULE_BASE_ROUTINE64 GetModuleBaseRoutine,
        _In_opt_ PTRANSLATE_ADDRESS_ROUTINE64 TranslateAddress
    );
    typedef DWORD (__stdcall *tUnDecorateSymbolName)(
        _In_ PCSTR name,
        _Out_ PSTR outputString,
        _In_ DWORD maxStringLength,
        _In_ DWORD flags
    );
    typedef BOOL (__stdcall *tSymFromAddr) (
        _In_ HANDLE hProcess,
        _In_ DWORD64 Address,
        _Out_opt_ PDWORD64 Displacement,
        _Inout_ PSYMBOL_INFO Symbol
        );
    typedef BOOL (__stdcall *tMiniDumpWriteDump) (
        _In_ HANDLE hProcess,
        _In_ DWORD ProcessId,
        _In_ HANDLE hFile,
        _In_ MINIDUMP_TYPE DumpType,
        _In_opt_ PMINIDUMP_EXCEPTION_INFORMATION ExceptionParam,
        _In_opt_ PMINIDUMP_USER_STREAM_INFORMATION UserStreamParam,
        _In_opt_ PMINIDUMP_CALLBACK_INFORMATION CallbackParam
        );

    namespace CrashReporting
    {
        void getCallStackWithContext(std::string& callstack, PCONTEXT pContext);

        /** Folder for the dumps and path of the log file. They are plain
         *  arrays, so that they can still be used after a crash. */
        static wchar_t m_dump_dir[MAX_PATH] = {};
        static wchar_t m_log_file[MAX_PATH] = {};

        /** Thread that is handling a crash, 0 if there was none. */
        static volatile LONG m_crashed_thread = 0;

        // --------------------------------------------------------------------
        void setReportFiles(const std::string& dir,
                            const std::string& log_file)
        {
            std::wstring w_dir = StringUtils::utf8ToWide(dir).c_str();
            std::wstring w_log = StringUtils::utf8ToWide(log_file).c_str();
            wchar_t path[MAX_PATH];
            // The crash window should show normal Windows paths
            DWORD length = GetFullPathNameW(w_dir.c_str(), MAX_PATH, path, NULL);
            if (length == 0 || length >= MAX_PATH)
                return;
            wcscpy(m_dump_dir, path);
            length = GetFullPathNameW(w_log.c_str(), MAX_PATH, path, NULL);
            if (length > 0 && length < MAX_PATH)
                wcscpy(m_log_file, path);

            // Keep the two newest dumps, so with the next one there are three.
            // This is done here since a crashed game should do little.
            std::vector<std::pair<ULONGLONG, std::wstring> > dumps;
            WIN32_FIND_DATAW data;
            HANDLE find = FindFirstFileW(
                (std::wstring(m_dump_dir) + L"crash-*.dmp").c_str(), &data);
            if (find == INVALID_HANDLE_VALUE)
                return;
            do
            {
                ULARGE_INTEGER time;
                time.LowPart  = data.ftLastWriteTime.dwLowDateTime;
                time.HighPart = data.ftLastWriteTime.dwHighDateTime;
                dumps.push_back(std::make_pair(time.QuadPart,
                    std::wstring(m_dump_dir) + data.cFileName));
            } while (FindNextFileW(find, &data));
            FindClose(find);
            std::sort(dumps.begin(), dumps.end());
            for (size_t i = 0; i + 2 < dumps.size(); i++)
                DeleteFileW(dumps[i].second.c_str());
        }   // setReportFiles

        // --------------------------------------------------------------------
        /** Writes a small memory dump, which shows developers with the symbols
         *  of this version where the game crashed.
         *  \param info Description of the exception, or NULL if there is none.
         *  \param path Set to the path of the dump.
         *  \return True if the dump was written.
         */
        static bool writeDump(struct _EXCEPTION_POINTERS *info,
                              wchar_t (&path)[MAX_PATH + 80])
        {
            HMODULE dll = LoadLibraryW(L"DbgHelp.dll");
            if (!dll || !m_dump_dir[0])
                return false;
            tMiniDumpWriteDump write =
                (tMiniDumpWriteDump)GetProcAddress(dll, "MiniDumpWriteDump");
            if (!write)
                return false;

            SYSTEMTIME t;
            GetLocalTime(&t);
            swprintf(path, MAX_PATH + 80,
                     L"%lscrash-%hs-%04d%02d%02d-%02d%02d%02d.dmp", m_dump_dir,
                     STK_VERSION, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
                     t.wSecond);
            HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL,
                                      CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                                      NULL);
            if (file == INVALID_HANDLE_VALUE)
                return false;
            MINIDUMP_EXCEPTION_INFORMATION exception;
            exception.ThreadId          = GetCurrentThreadId();
            exception.ExceptionPointers = info;
            exception.ClientPointers    = FALSE;
            const MINIDUMP_TYPE type = (MINIDUMP_TYPE)
                (MiniDumpWithIndirectlyReferencedMemory |
                 MiniDumpWithUnloadedModules);
            const BOOL ok = write(GetCurrentProcess(), GetCurrentProcessId(),
                                  file, type,
                                  info ? &exception : NULL, NULL, NULL);
            CloseHandle(file);
            if (!ok)
                DeleteFileW(path);
            return ok != FALSE;
        }   // writeDump

        // --------------------------------------------------------------------
        /** The player may post the text in public, and the folder of the user
         *  has the name of the account. The Explorer understands %APPDATA%. */
        std::string getPublicPath(const wchar_t* path)
        {
            wchar_t folder[MAX_PATH] = {};
            const DWORD length =
                GetEnvironmentVariableW(L"APPDATA", folder, MAX_PATH);
            if (length > 0 && length < MAX_PATH &&
                _wcsnicmp(path, folder, length) == 0)
                return "%APPDATA%" + StringUtils::wideToUtf8(path + length);
            return StringUtils::wideToUtf8(path);
        }   // getPublicPath

        // --------------------------------------------------------------------
        void winCrashHandler(struct _EXCEPTION_POINTERS *info=NULL)
        {
            // Threads can crash one after the other while the window is open,
            // and the code below can crash as well.
            const LONG thread = (LONG)GetCurrentThreadId();
            const LONG crashed =
                InterlockedCompareExchange(&m_crashed_thread, thread, 0);
            if (crashed == thread)
                return;
            else if (crashed != 0)
                Sleep(INFINITE);

            // First the dump, because it needs nothing from the game.
            wchar_t dump[MAX_PATH + 80] = {};
            const bool has_dump = writeDump(info, dump);

            std::string callstack;
            // Walking the stack changes the context
            CONTEXT context;
            if (info)
            {
                context = *info->ContextRecord;
                getCallStackWithContext(callstack, &context);
            }
            else
                getCallStack(callstack);

            std::string msg = std::string("Minkowski Kart ") + STK_VERSION +
                " has crashed. Sorry!\n\n"
                "Please report this at\n"
                "https://github.com/rchristie95/MinkowskiKart/issues\n"
                "Ctrl+C copies this text.";
            if (m_log_file[0] || has_dump)
                msg += " Please also attach these files:\n";
            if (m_log_file[0])
                msg += getPublicPath(m_log_file) + "\n";
            if (has_dump)
                msg += getPublicPath(dump) + "\n";
            // tools/parallel-test.py counts "crashed!" in the log
            msg += "\nMinkowskiKart crashed! Call stack:";
            msg += callstack;
            Log::error("StackTrace", "%s", msg.c_str());
            Log::flushBuffers();
            // The window of the game could cover everything in fullscreen mode
            MessageBoxW(NULL, StringUtils::utf8ToWide(msg).c_str(),
                        L"Minkowski Kart has crashed",
                        MB_ICONERROR | MB_OK | MB_SETFOREGROUND | MB_TOPMOST);
            // Some handlers return to the game, which can crash again
            InterlockedExchange(&m_crashed_thread, 0);
        }   // winCrashHandler

        // --------------------------------------------------------------------
        LONG WINAPI sehHandler(_In_ struct _EXCEPTION_POINTERS *ExceptionInfo)
        {
            winCrashHandler(ExceptionInfo);
            return EXCEPTION_EXECUTE_HANDLER;
        }   // sehHandler

        // --------------------------------------------------------------------
        void pureCallHandler()
        {
            winCrashHandler();
        }   // pureCallHandler

        // --------------------------------------------------------------------
        int newHandler( size_t )
        {
            winCrashHandler();
            return 0;
        }   // newHandler

        // --------------------------------------------------------------------
        void invalidParameterHandler(const wchar_t *, const wchar_t *,
                                     const wchar_t *, unsigned int, uintptr_t)
        {
            winCrashHandler();
        }   // invalidParameterHandler

        // --------------------------------------------------------------------
        void signalHandler(int code)
        {
            winCrashHandler();
        }   // signalHandler
        // --------------------------------------------------------------------

        void installHandlers()
        {
            // ----- Per-process handlers -----
            SetUnhandledExceptionFilter(sehHandler);    // Top-level SEH handler
            _set_purecall_handler(pureCallHandler);     // Pure virtual function calls handler

            // Disable in mingw because it requires ucrtbase.dll which only
            // bundled in windows 10
#if !defined(__MINGW32__)
            // Catch new operator memory allocation exceptions
            _set_new_mode(1); // Force malloc() to call new handler too
            _set_new_handler(newHandler);
#endif

            _set_invalid_parameter_handler(invalidParameterHandler);     // Catch invalid parameter exceptions.
            //_set_security_error_handler(securityHandler);              // Catch buffer overrun exceptions

            signal(SIGABRT, signalHandler);
            signal(SIGINT,  signalHandler);
            signal(SIGTERM, signalHandler);

            // ----- Per-thread handlers -----
            // TODO
        }   // installHandlers

        // --------------------------------------------------------------------
        /** Returns the file name of the program or library that contains an
         *  address, and the offset in it. With the symbols of this version
         *  the function can be found from that later.
         */
        static std::string getModuleOffset(DWORD64 address)
        {
            HMODULE module = NULL;
            char path[MAX_PATH] = {};
            if (!GetModuleHandleExA(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                (LPCSTR)(uintptr_t)address, &module) ||
                !GetModuleFileNameA(module, path, MAX_PATH))
                return "<unknown>";
            const char *name = strrchr(path, '\\');
            char offset[32];
            snprintf(offset, sizeof(offset), "+0x%llx",
                     (unsigned long long)(address - (uintptr_t)module));
            return std::string(name ? name + 1 : path) + offset;
        }   // getModuleOffset

        // --------------------------------------------------------------------
        void getCallStackWithContext(std::string& callstack, PCONTEXT pContext)
        {
            HINSTANCE hDbgHelpDll = LoadLibrary(L"DbgHelp.dll");
            if (!hDbgHelpDll)
            {
                Log::warn("CrashReporting", "Failed to load DLL dbghelp.dll");
                callstack = "Crash reporting failed to load DLL dbghelp.dll";
                return;
            }

            // Retrieve the DLL functions
#define GET_FUNC_PTR(FuncName)  \
    t##FuncName _##FuncName = (t##FuncName)GetProcAddress(hDbgHelpDll, #FuncName); \
    if(!_##FuncName)                                                               \
     {                                                                             \
         Log::warn("CrashReporting", "Failed to import symbol " #FuncName          \
                   " from hDbgHelpDll");                                           \
            FreeLibrary(hDbgHelpDll);                                              \
            return;                                                                \
    }

                GET_FUNC_PTR(SymCleanup)
                GET_FUNC_PTR(SymFunctionTableAccess64)
                GET_FUNC_PTR(SymGetLineFromAddr64)
                GET_FUNC_PTR(SymGetModuleBase64)
                GET_FUNC_PTR(SymGetSymFromAddr64)
                GET_FUNC_PTR(SymInitializeW)
                GET_FUNC_PTR(SymSetOptions)
                GET_FUNC_PTR(UnDecorateSymbolName)
                GET_FUNC_PTR(SymFromAddr);
                GET_FUNC_PTR(StackWalk64);
#undef GET_FUNC_PTR

            const HANDLE  hProcess  = GetCurrentProcess();
            const HANDLE  hThread   = GetCurrentThread();

            // Since the stack trace can also be used for leak checks, don't
            // initialise this all the time.
            static bool first_time = true;

            // Initialize the symbol hander for the process
            if (first_time)
            {
                // Get the file path of the executable
                std::string path = StringUtils::getPath(CommandLine::getExecName());
                irr::core::stringw w_path = StringUtils::utf8ToWide(path);
                // Finally initialize the symbol handler.
                BOOL bOk = _SymInitializeW(hProcess,
                    w_path.empty() ? NULL : w_path.c_str(), TRUE);
                if (!bOk)
                {
                    Log::warn("CrashReporting", "SymInitializeW() failed");
                    FreeLibrary(hDbgHelpDll);
                    return;
                }

                _SymSetOptions(SYMOPT_LOAD_LINES);
                first_time = false;
            }   // if first_time

            // Get the stack trace
            {
                // Initialize the STACKFRAME structure so that it
                // corresponds to the current function call
                STACKFRAME64    stackframe;
                memset(&stackframe, 0, sizeof(stackframe));
                stackframe.AddrPC.Mode      = AddrModeFlat;
                stackframe.AddrStack.Mode   = AddrModeFlat;
                stackframe.AddrFrame.Mode   = AddrModeFlat;
#if defined(_M_ARM)
                stackframe.AddrPC.Offset    = pContext->Pc;
                stackframe.AddrStack.Offset = pContext->Sp;
                stackframe.AddrFrame.Offset = pContext->R11;
                const DWORD machine_type    = IMAGE_FILE_MACHINE_ARM;
#elif defined(_M_ARM64)
                stackframe.AddrPC.Offset    = pContext->Pc;
                stackframe.AddrStack.Offset = pContext->Sp;
                stackframe.AddrFrame.Offset = pContext->Fp;
                const DWORD machine_type    = IMAGE_FILE_MACHINE_ARM64;
#elif defined(_WIN64)
                stackframe.AddrPC.Offset    = pContext->Rip;
                stackframe.AddrStack.Offset = pContext->Rsp;
                stackframe.AddrFrame.Offset = pContext->Rbp;
                const DWORD machine_type    = IMAGE_FILE_MACHINE_AMD64;
#else
                stackframe.AddrPC.Offset    = pContext->Eip;
                stackframe.AddrStack.Offset = pContext->Esp;
                stackframe.AddrFrame.Offset = pContext->Ebp;
                const DWORD machine_type = IMAGE_FILE_MACHINE_I386;
#endif


                // Walk the stack
                const int   max_nb_calls = 32;
                for(int i=0 ; i < max_nb_calls ; i++)
                {
                    const BOOL stackframe_ok =
                         _StackWalk64(machine_type, hProcess, hThread,
                                      &stackframe, pContext, NULL,
                                      _SymFunctionTableAccess64,
                                      _SymGetModuleBase64, NULL       );
                    if (!stackframe_ok) break;

                    // Decode the symbol and add it to the call stack
                    DWORD64 sym_displacement;
                    char buffer[ sizeof(SYMBOL_INFO) +
                                 MAX_SYM_NAME * sizeof(TCHAR) ];
                    PSYMBOL_INFO symbol = (PSYMBOL_INFO)buffer;
                    symbol->MaxNameLen = MAX_SYM_NAME;
                    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
                    if (!_SymFromAddr(hProcess, stackframe.AddrPC.Offset,
                        &sym_displacement, symbol))
                    {
                        callstack += "\n " +
                            getModuleOffset(stackframe.AddrPC.Offset);
                        continue;
                    }
                    IMAGEHLP_LINE64 line64;
                    memset(&line64, 0, sizeof(line64));
                    line64.SizeOfStruct = sizeof(line64);
                    DWORD   dwDisplacement = (DWORD)sym_displacement;
                    if (_SymGetLineFromAddr64(hProcess,
                        stackframe.AddrPC.Offset,
                        &dwDisplacement, &line64))
                    {
                        std::string s(line64.FileName);
                        callstack += "\n " + StringUtils::getBasename(s)
                                  + ":" + symbol->Name + ":"
                                  + StringUtils::toString(line64.LineNumber);
                    }   // if SymGetLineFromAddr64
                    else
                    {
                        callstack += std::string("\n ") + symbol->Name;
                    }
                }   // for i < max_calls
            }   // get the stack trace

            FreeLibrary(hDbgHelpDll);
        }   //   // getCallStackWithContext

        // --------------------------------------------------------------------
        void getCallStack(std::string& callstack)
        {
            CONTEXT context;
            memset(&context, 0, sizeof(CONTEXT));
            context.ContextFlags = CONTEXT_FULL;
            RtlCaptureContext(&context);
            getCallStackWithContext(callstack, &context);
        }   // getCallStack

    }   // end namespace CrashReporting

// ============================================================================

#elif ENABLE_LIBBFD
    // --------------------- Unix version -----------------------
    /* Derived from addr2line.c from binutils

    addr2line.c -- convert addresses to line number and function name
    Copyright (C) 1997-2015 Free Software Foundation, Inc.
    Contributed by Ulrich Lauther <Ulrich.Lauther@mchp.siemens.de>

    This file is part of GNU Binutils.

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 3, or (at your option)
    any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, 51 Franklin Street - Fifth Floor, Boston,
    MA 02110-1301, USA.  */

    #define PACKAGE 1
    #define PACKAGE_VERSION 1
    #include <signal.h>
    #include <execinfo.h>
    #include <bfd.h>

    #if defined(__APPLE__)
    #include <mach-o/dyld.h>
    #endif

    #if defined(__FreeBSD__) || defined(__DragonFly__)
    #include <sys/sysctl.h>
    #endif

    #include "string_utils.hpp"

    namespace CrashReporting
    {
        // BFD of current running MK binary, only can be useful
        // if compiled with debug symbols
        static bfd *m_stk_bfd = NULL;

        // Symbol table
        static asymbol **m_syms = NULL;

        // Address in BFD to find file names or function name
        static bfd_vma m_adress = 0;

        static const char *m_file_name = NULL;
        static const char *m_function_name = NULL;
        static unsigned int m_line = 0;
        static int m_found = 0;

        // Look for an address in a section.  This is called via
        // bfd_map_over_sections.
        void findAddressInSection(bfd* input, asection *section,
                                  void *data ATTRIBUTE_UNUSED)
        {
            bfd_vma vma = 0;
            bfd_size_type size = 0;

            if (m_found)
                return;

            if ((bfd_get_section_flags(m_stk_bfd, section) & SEC_ALLOC) == 0)
                return;

            vma = bfd_get_section_vma(m_stk_bfd, section);
            if (m_adress < vma)
                return;

            size = bfd_section_size(m_stk_bfd, section);
            if (m_adress >= vma + size)
                return;

            m_found = bfd_find_nearest_line(m_stk_bfd, section, m_syms,
                m_adress - vma, &m_file_name, &m_function_name, &m_line);
        }

        void signalHandler(int signal_no)
        {
            if (m_stk_bfd == NULL)
            {
                Log::warn("CrashReporting", "Failed loading or missing BFD of "
                          "MK binary, no backtrace available when reporting");
                exit(0);
            }

            Log::error("CrashReporting", "MK has crashed! Backtrace info:");
            std::string stack;
            getCallStack(stack);

            std::vector<std::string> each = StringUtils::split(stack, '\n');
            for (unsigned int i = 3; i < each.size(); i++)
            {
                // Skip 3 stacks which are crash_reporting doing
                Log::error("CrashReporting", "%s", each[i].c_str());
            }
            exit(0);
        }

        void loadSTKBFD()
        {
            char *path = NULL;
#if defined(__linux__)
            path = realpath("/proc/self/exe", NULL);
#elif defined(__NetBSD__)
            path = realpath("/proc/curproc/exe", NULL);
#elif defined(__sun)
        path = realpath("/proc/self/path/a.out", NULL);
#elif defined(__APPLE__)
            path = (char*)malloc(PATH_MAX+1);
            uint32_t len = PATH_MAX;
            if (_NSGetExecutablePath(path, &len) != 0) {
                free((void*)path);
                return;
            }
            path[len] = 0;
#elif defined(__FreeBSD__) || defined(__DragonFly__)
            int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PATHNAME, -1};
            size_t len = PATH_MAX;
            path = (char*)malloc(PATH_MAX+1);
            if (sysctl(mib, 4, path, &len, NULL, 0) == -1) {
                free((void*)path);
                return;
            }
            path[len] = 0;
#endif
            m_stk_bfd = bfd_openr(path, NULL);
            free((void*)path);

            if (m_stk_bfd == NULL)
            {
                return;
            }

            if (bfd_check_format(m_stk_bfd, bfd_archive))
            {
                m_stk_bfd = NULL;
                return;
            }

            if (!bfd_check_format(m_stk_bfd, bfd_object))
            {
                m_stk_bfd = NULL;
                return;
            }

            // Read in the symbol table.
            unsigned int size = 0;
            long symcount = 0;

            if ((bfd_get_file_flags(m_stk_bfd) & HAS_SYMS) == 0)
            {
                m_stk_bfd = NULL;
                return;
            }

            symcount = bfd_read_minisymbols(m_stk_bfd, false, (void**)&m_syms,
                &size);
            if (symcount == 0)
            {
                symcount = bfd_read_minisymbols(m_stk_bfd, true/* dynamic*/,
                    (void**)&m_syms, &size);
            }

            if (symcount < 0)
            {
                m_stk_bfd = NULL;
                m_syms = NULL;
                return;
            }
        }

        void installHandlers()
        {
            loadSTKBFD();
            struct sigaction sa = {{0}};
            sa.sa_handler = &signalHandler;
            sigemptyset(&sa.sa_mask);
            sa.sa_flags = SA_RESTART;
            sigaction(SIGSEGV, &sa, NULL);
            sigaction(SIGUSR1, &sa, NULL);
        }

        void getCallStack(std::string& callstack)
        {
            if (m_stk_bfd == NULL) return;

            void *trace[16];
            int i, trace_size = 0;
            trace_size = backtrace(trace, 16);
            for (i = 0; i < trace_size; i++)
            {
                m_adress = (bfd_vma)(trace[i]);
                m_found = 0;
                m_file_name = NULL;
                m_function_name = NULL;
                m_line = 0;

                bfd_map_over_sections(m_stk_bfd, findAddressInSection, NULL);
                if (m_found && m_file_name != NULL)
                {
                    callstack = callstack + m_file_name + ":" +
                        StringUtils::toString(m_line) + "\n";
                }
                else if (m_function_name != NULL)
                {
                    callstack = callstack + m_function_name + "\n";
                }
                else
                    callstack = callstack + "No symbol found" + "\n";
            }
        }

        // The stack is only written to the log here
        void setReportFiles(const std::string& dir,
                            const std::string& log_file) {}
    }   // end namespace CrashReporting

#else

    namespace CrashReporting
    {
        void installHandlers() {}
        void setReportFiles(const std::string& dir,
                            const std::string& log_file) {}
        void getCallStack(std::string& callstack) {}
    }   // end namespace CrashReporting

#endif
