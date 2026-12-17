/*
 * SpaceNet.exe - starts the game with the editor attached.
 * Built for Gothic 1 (__G1), Gothic Sequel (__G1A) or Gothic 2 NotR (__G2A).
 *
 * The editor DLLs lie in the folder "SpaceNet" next to this exe. The game is
 * created suspended, and SpaceNet_Union.dll is queued to be loaded by its main
 * thread before the entry point runs; it loads SpaceNet_Interface.dll itself.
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

static const wchar_t *const g_dlls[] = { L"SpaceNet_Interface.dll", L"SpaceNet_Union.dll" };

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

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, LPWSTR args, int show)
{
    wchar_t own[MAX_PATH], sys[MAX_PATH], exe[MAX_PATH], tmp[MAX_PATH], dll[MAX_PATH], cmd[4096], *s;
    STARTUPINFOW si = { sizeof si };
    PROCESS_INFORMATION pi;
    void *remote;
    SIZE_T bytes;
    int found;
    (void)inst; (void)prev; (void)show;

    /* the exe may lie in "system" or in the game folder */
    GetModuleFileNameW(NULL, sys, MAX_PATH);
    if ((s = wcsrchr(sys, L'\\')) != NULL) *s = 0;
    wcscpy(own, sys);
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

    for (int i = 0; i < ARRAYSIZE(g_dlls); i++) { /* the main DLL is the last: its path stays in "dll" */
        if (swprintf(dll, MAX_PATH, L"%ls\\SpaceNet\\%ls", own, g_dlls[i]) < 0)
            return fail(L"The path of the game folder is too long.", 0);
        if (!exists(dll)) {
            swprintf(cmd, 4096, L"The editor file was not found:\n%ls\n\n"
                                L"Copy the folder \"SpaceNet\" next to SpaceNet.exe.", dll);
            return fail(cmd, 0);
        }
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
