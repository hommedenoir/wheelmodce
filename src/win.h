/* Minimal Win32 declarations (no Windows SDK needed to build). */
#ifndef WMWIN_H
#define WMWIN_H
typedef void *HANDLE; typedef unsigned long DWORD; typedef int BOOL; typedef void *HMODULE;
#define WINAPI __stdcall
#define INVALID_HANDLE_VALUE ((HANDLE)(long)-1)
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define FILE_END 2
#define STD_INPUT_HANDLE ((DWORD)-10)
#define STD_OUTPUT_HANDLE ((DWORD)-11)
#define MOVEFILE_REPLACE_EXISTING 1
#define MOVEFILE_WRITE_THROUGH 8
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define MEM_RELEASE 0x8000
#define PAGE_READWRITE 4
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
__declspec(dllimport) HANDLE WINAPI CreateFileA(const char*,DWORD,DWORD,void*,DWORD,DWORD,HANDLE);
__declspec(dllimport) BOOL WINAPI ReadFile(HANDLE,void*,DWORD,DWORD*,void*);
__declspec(dllimport) BOOL WINAPI WriteFile(HANDLE,const void*,DWORD,DWORD*,void*);
__declspec(dllimport) BOOL WINAPI CloseHandle(HANDLE);
__declspec(dllimport) DWORD WINAPI GetFileSize(HANDLE,DWORD*);
__declspec(dllimport) DWORD WINAPI SetFilePointer(HANDLE,long,long*,DWORD);
__declspec(dllimport) BOOL WINAPI MoveFileExA(const char*,const char*,DWORD);
__declspec(dllimport) BOOL WINAPI CopyFileA(const char*,const char*,BOOL);
__declspec(dllimport) BOOL WINAPI DeleteFileA(const char*);
__declspec(dllimport) DWORD WINAPI GetFileAttributesA(const char*);
__declspec(dllimport) DWORD WINAPI GetModuleFileNameA(HMODULE,char*,DWORD);
__declspec(dllimport) HMODULE WINAPI GetModuleHandleA(const char*);
__declspec(dllimport) HANDLE WINAPI GetStdHandle(DWORD);
__declspec(dllimport) char* WINAPI GetCommandLineA(void);
__declspec(dllimport) void* WINAPI VirtualAlloc(void*,unsigned long,DWORD,DWORD);
__declspec(dllimport) BOOL WINAPI VirtualFree(void*,unsigned long,DWORD);
__declspec(dllimport) void WINAPI ExitProcess(unsigned);
__declspec(dllimport) BOOL WINAPI DisableThreadLibraryCalls(HMODULE);
__declspec(dllimport) DWORD WINAPI GetLastError(void);
__declspec(dllimport) void WINAPI GetLocalTime(void*);
#define PAGE_EXECUTE_READWRITE 0x40
__declspec(dllimport) BOOL WINAPI VirtualProtect(void*,unsigned long,DWORD,DWORD*);
__declspec(dllimport) DWORD WINAPI GetTickCount(void);
__declspec(dllimport) DWORD WINAPI GetPrivateProfileStringA(const char*,const char*,const char*,char*,DWORD,const char*);
__declspec(dllimport) BOOL WINAPI FlushInstructionCache(HANDLE,const void*,unsigned long);
__declspec(dllimport) HANDLE WINAPI GetCurrentProcess(void);
/* winmm joystick API */
__declspec(dllimport) unsigned WINAPI joyGetNumDevs(void);
__declspec(dllimport) unsigned WINAPI joyGetDevCapsW(unsigned,void*,unsigned);
__declspec(dllimport) unsigned WINAPI joyGetPosEx(unsigned,void*);
typedef void *HWND;
typedef struct { unsigned long Data1; unsigned short Data2, Data3; unsigned char Data4[8]; } GUID;
typedef struct { unsigned lo; int hi; } LARGE_INT;
__declspec(dllimport) BOOL WINAPI QueryPerformanceCounter(long long*);
__declspec(dllimport) BOOL WINAPI QueryPerformanceFrequency(long long*);
__declspec(dllimport) HANDLE WINAPI CreateThread(void*,unsigned long,DWORD (WINAPI*)(void*),void*,DWORD,DWORD*);
__declspec(dllimport) void WINAPI Sleep(DWORD);
__declspec(dllimport) long WINAPI InterlockedCompareExchange(volatile long*,long,long);
__declspec(dllimport) long WINAPI InterlockedExchange(volatile long*,long);
__declspec(dllimport) DWORD WINAPI GetCurrentProcessId(void);
__declspec(dllimport) HWND WINAPI GetForegroundWindow(void);
__declspec(dllimport) DWORD WINAPI GetWindowThreadProcessId(HWND,DWORD*);
__declspec(dllimport) unsigned long WINAPI VirtualQuery(const void*,void*,unsigned long);
__declspec(dllimport) void* WINAPI Direct3DCreate9(unsigned);
__declspec(dllimport) HWND WINAPI CreateWindowExA(DWORD,const char*,const char*,DWORD,int,int,int,int,HWND,void*,void*,void*);
__declspec(dllimport) BOOL WINAPI DestroyWindow(HWND);
__declspec(dllimport) unsigned WINAPI SendInput(unsigned,void*,int);
__declspec(dllimport) unsigned WINAPI MapVirtualKeyA(unsigned,unsigned);
__declspec(dllimport) short WINAPI GetAsyncKeyState(int);
__declspec(dllimport) long WINAPI DirectInput8Create(void*,DWORD,const GUID*,void**,void*);
#endif
