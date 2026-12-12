#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int hle_filetrace_on;
int hle_filetrace(void);

static void require(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s (winerr=%lu)\n", what, GetLastError());
        ExitProcess(1);
    }
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "--environment-child"))
        return hle_filetrace() ? 0 : 2;

    wchar_t old_value[32768];
    DWORD old_length = GetEnvironmentVariableW(L"HLE_FILETRACE", old_value,
                                                (DWORD)(sizeof old_value / sizeof old_value[0]));
    BOOL had_old_value = old_length != 0;
    require(SetEnvironmentVariableW(L"HLE_FILETRACE", NULL) != 0 || GetLastError() == ERROR_ENVVAR_NOT_FOUND,
            "clear environment fixture");
    require(_wputenv_s(L"HLE_FILETRACE", L"") == 0, "clear CRT environment fixture");

    hle_filetrace_on = 0;
    require(!hle_filetrace(), "file tracing defaults off without the environment switch");
    hle_filetrace_on = 1;
    require(hle_filetrace(), "host file-trace switch enables diagnostics");
    hle_filetrace_on = 0;
    require(!hle_filetrace(), "host file-trace switch can be disabled");

    require(_wputenv_s(L"HLE_FILETRACE", L"1") == 0, "set child environment switch");
    wchar_t executable[MAX_PATH], command[MAX_PATH + 64];
    DWORD n = GetModuleFileNameW(NULL, executable, MAX_PATH);
    require(n && n < MAX_PATH, "resolve test executable path");
    _snwprintf(command, sizeof command / sizeof command[0], L"\"%s\" --environment-child", executable);
    command[(sizeof command / sizeof command[0]) - 1] = 0;
    STARTUPINFOW startup = { .cb = sizeof startup };
    PROCESS_INFORMATION process = {0};
    require(CreateProcessW(NULL, command, NULL, NULL, FALSE, CREATE_NO_WINDOW,
                           NULL, NULL, &startup, &process) != 0,
            "start isolated environment child");
    require(WaitForSingleObject(process.hProcess, 10000) == WAIT_OBJECT_0,
            "wait for environment child");
    DWORD exit_code = 99;
    require(GetExitCodeProcess(process.hProcess, &exit_code) != 0,
            "read environment child result");
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    require(exit_code == 0, "environment switch enables tracing in a fresh process");

    if (had_old_value) {
        require(SetEnvironmentVariableW(L"HLE_FILETRACE", old_value) != 0,
                "restore original environment value");
        require(_wputenv_s(L"HLE_FILETRACE", old_value) == 0,
                "restore original CRT environment value");
    } else {
        SetEnvironmentVariableW(L"HLE_FILETRACE", NULL);
        _wputenv_s(L"HLE_FILETRACE", L"");
    }
    puts("Windows HLE file-trace compatibility test passed");
    return 0;
}
