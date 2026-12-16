/*
 * SpaceNet.exe - starts the game with the editor attached.
 * Built for Gothic 1 (__G1), Gothic Sequel (__G1A) or Gothic 2 NotR (__G2A).
 *
 * The editor DLLs are stored in this exe as resources. They are unpacked to a
 * temp folder, the game is created suspended, and SpacerUnionNet.dll is
 * queued to be loaded by its main thread before the entry point runs.
 * Nothing in the game folder is changed.
 */
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <wchar.h>
#include <stdio.h>
#include <string.h>

#define TITLE L"SpaceNet"

#ifdef __G1
/* the GD3D11 renderer recognises the editor by "-game:spacer_net.ini" */
#define GAME_VERSION L"Gothic 1.08k_mod"
#define GAME_ENTRY   0x0037A8D8u
#define GAME_ARGS    L"-game:spacer_net.ini"
static const wchar_t *const g_exes[] = { L"GothicMod.exe", L"Gothic.exe" };
#elif defined __G2A
#define GAME_VERSION L"Gothic 2 Night of the Raven 2.6"
#define GAME_ENTRY   0x003D4318u
#define GAME_ARGS    L"-game:spacer_net.ini"
static const wchar_t *const g_exes[] = { L"Gothic2.exe" };
#else
#define GAME_VERSION L"Gothic Sequel 1.12f"
#define GAME_ENTRY   0x003BE698u
#define GAME_ARGS    L"-zwindow"
static const wchar_t *const g_exes[] = { L"gothic.exe" };
#endif

static const struct { int id; const wchar_t *name; } g_files[] = {
    { 101, L"SpacerUnionNet.dll" },
    { 102, L"SpacerUnionInterface.dll" },
    { 103, L"ZWE_CONTROLLER.dll" },
};

static int fail(const wchar_t *text, DWORD code)
{
    wchar_t msg[1024];
    if (code) swprintf(msg, 1024, L"%ls\n\n(Windows error %lu)", text, code);
    else      swprintf(msg, 1024, L"%ls", text);
    MessageBoxW(NULL, msg, TITLE, MB_ICONERROR);
    return 1;
}

static int exists(const wchar_t *path)
{
    DWORD a = GetFileAttributesW(path);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

/* The version is recognised by the entry point; the editor calls the engine by fixed addresses. */
static int right_version(const wchar_t *exe)
{
    unsigned char b[1024];
    DWORD got = 0, pe;
    HANDLE f = CreateFileW(exe, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    ReadFile(f, b, sizeof b, &got, NULL);
    CloseHandle(f);
    if (got < sizeof b) return 0;
    memcpy(&pe, b + 0x3C, 4);
    if (pe > sizeof b - 0x2C || memcmp(b + pe, "PE\0\0", 4)) return 0;
    memcpy(&pe, b + pe + 0x28, 4);
    return pe == GAME_ENTRY;
}

/* 1 - found, 0 - no game in this folder, -1 - another version */
static int find_game(const wchar_t *dir, wchar_t *exe)
{
    int result = 0;
    for (int i = 0; i < ARRAYSIZE(g_exes); i++) {
        swprintf(exe, MAX_PATH, L"%ls\\%ls", dir, g_exes[i]);
        if (!exists(exe)) continue;
        if (right_version(exe)) return 1;
        result = -1;
    }
    return result;
}

/* FNV-1a over all DLLs: every build gets its own folder, a running copy is never overwritten. */
static unsigned hash_files(void)
{
    unsigned h = 2166136261u;
    for (int i = 0; i < ARRAYSIZE(g_files); i++) {
        HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(g_files[i].id), RT_RCDATA);
        const unsigned char *p = r ? LockResource(LoadResource(NULL, r)) : NULL;
        DWORD n = r ? SizeofResource(NULL, r) : 0;
        while (p && n--) h = (h ^ *p++) * 16777619u;
    }
    return h;
}

static int same_content(const wchar_t *path, const void *data, DWORD size)
{
    int same = 0;
    DWORD got = 0;
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    if (GetFileSize(f, NULL) == size) {
        void *b = HeapAlloc(GetProcessHeap(), 0, size);
        if (b) {
            same = ReadFile(f, b, size, &got, NULL) && got == size && !memcmp(b, data, size);
            HeapFree(GetProcessHeap(), 0, b);
        }
    }
    CloseHandle(f);
    return same;
}

static int unpack(int id, const wchar_t *path)
{
    HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(id), RT_RCDATA);
    const void *data = r ? LockResource(LoadResource(NULL, r)) : NULL;
    DWORD size = r ? SizeofResource(NULL, r) : 0, done = 0;
    HANDLE f;
    BOOL ok;
    if (!data) return 0;
    if (same_content(path, data, size)) return 1;
    f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    ok = WriteFile(f, data, size, &done, NULL) && done == size;
    CloseHandle(f);
    return ok;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, LPWSTR args, int show)
{
    wchar_t sys[MAX_PATH], exe[MAX_PATH], tmp[MAX_PATH], dll[MAX_PATH], cmd[4096], *s;
    STARTUPINFOW si = { sizeof si };
    PROCESS_INFORMATION pi;
    void *remote;
    SIZE_T bytes;
    int found;
    (void)inst; (void)prev; (void)show;

    /* the exe may lie in "system" or in the game folder */
    GetModuleFileNameW(NULL, sys, MAX_PATH);
    if ((s = wcsrchr(sys, L'\\')) != NULL) *s = 0;
    found = find_game(sys, exe);
    if (!found) {
        if (wcslen(sys) + 8 < MAX_PATH) wcscat(sys, L"\\system");
        found = find_game(sys, exe);
    }
    if (!found)
        return fail(L"The game was not found.\nPut SpaceNet.exe into the \"system\" folder of the game.", 0);
    if (found < 0)
        return fail(L"Wrong version of the game: this editor is built for " GAME_VERSION L" only.", 0);
    swprintf(dll, MAX_PATH, L"%ls\\SHW32.DLL", sys);
    if (!exists(dll))
        return fail(L"Union is not installed (system\\SHW32.DLL not found).", 0);
#ifndef __G1A
    swprintf(dll, MAX_PATH, L"%ls\\spacer_net.ini", sys);
    if (!exists(dll))
        return fail(L"system\\spacer_net.ini not found.", 0);
    /* the ini of the mod version also loads SpacerNET.mod: there would be two editors in one game */
    if (GetPrivateProfileStringW(L"FILES", L"VDF", L"", tmp, MAX_PATH, dll) > 0)
        return fail(L"system\\spacer_net.ini belongs to the mod version of the editor.\n"
                    L"Replace it, or clear the line \"VDF=\" in it.", 0);
#endif

    GetTempPathW(MAX_PATH - 64, tmp);
    swprintf(tmp + wcslen(tmp), 40, L"SpaceNet_%08x", hash_files());
    CreateDirectoryW(tmp, NULL);
    for (int i = ARRAYSIZE(g_files) - 1; i >= 0; i--) { /* the main DLL last: its path stays in "dll" */
        swprintf(dll, MAX_PATH, L"%ls\\%ls", tmp, g_files[i].name);
        if (!unpack(g_files[i].id, dll))
            return fail(L"Can't unpack the editor files to the temp folder.", GetLastError());
    }

    swprintf(cmd, 4096, L"\"%ls\" " GAME_ARGS L" %.3000ls", exe, args);
    if (!CreateProcessW(exe, cmd, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, sys, &si, &pi))
        return fail(L"Can't start the game.", GetLastError());

    /* kernel32 has the same address in every 32-bit process of a session */
    bytes = (wcslen(dll) + 1) * sizeof(wchar_t);
    remote = VirtualAllocEx(pi.hProcess, NULL, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remote || !WriteProcessMemory(pi.hProcess, remote, dll, bytes, NULL)
        || !QueueUserAPC((PAPCFUNC)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"),
                         pi.hThread, (ULONG_PTR)remote)) {
        DWORD e = GetLastError();
        TerminateProcess(pi.hProcess, 1);
        return fail(L"Can't attach the editor to the game.", e);
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
