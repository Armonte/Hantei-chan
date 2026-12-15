// Console window toggle (src/app_log.h): on / off / on again, the log reaches the console, and closing the window
// turns it off without ending the process. The checks run in a child started with SW_HIDE, so no window ever shows.
#include "app_log.h"
#include <windows.h>
#include <string>

static bool WaitFor(bool (*done)()) { for (int i = 0; i < 100; i++) { if (done()) return true; Sleep(20); } return false; }

static bool ConsoleHasMarker()
{
	const HANDLE out = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
	if (out == INVALID_HANDLE_VALUE) return false;
	char text[2000]; DWORD n = 0;
	const bool ok = ReadConsoleOutputCharacterA(out, text, sizeof text, COORD{0, 0}, &n);
	CloseHandle(out);
	return ok && std::string(text, n).find("console-marker") != std::string::npos;
}

// Exit code: 0 = pass, otherwise the number of the failed check.
static int Child()
{
	if (GetConsoleWindow() || applog::ConsoleShown()) return 10;      // nothing until it is asked for
	HC_LOG_INFO("before");
	if (GetConsoleWindow()) return 11;                                // logging alone opens nothing
	for (int round = 0; round < 2; round++) {
		if (!applog::ShowConsole(true) || !applog::ConsoleShown()) return 12;
		const HWND w = GetConsoleWindow();
		if (!w) return 13;
		if (IsWindowVisible(w)) return 14;                             // the test must stay hidden
		HC_LOG_INFO("console-marker");
		if (!WaitFor(ConsoleHasMarker)) return 15;
		if (round == 0) {
			applog::ShowConsole(false);
			if (applog::ConsoleShown() || GetConsoleWindow()) return 16;
		} else {
			PostMessageW(w, WM_CLOSE, 0, 0);                           // the window's X
			if (!WaitFor([] { return !applog::ConsoleShown(); })) return 17;
			Sleep(6000);                                               // past Windows' 5 s close timeout
			if (GetConsoleWindow()) return 18;
		}
		HC_LOG_INFO("after");
	}
	return 0;
}

int main(int argc, char **)
{
	if (argc > 1) return Child();
	wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
	std::wstring cmd = L"\"" + std::wstring(exe) + L"\" child";
	STARTUPINFOW si{}; si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
	PROCESS_INFORMATION pi{};
	if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, DETACHED_PROCESS, nullptr, nullptr, &si, &pi)) return 1;
	DWORD code = 2;
	if (WaitForSingleObject(pi.hProcess, 30000) != WAIT_OBJECT_0) TerminateProcess(pi.hProcess, 3);
	WaitForSingleObject(pi.hProcess, 5000);
	GetExitCodeProcess(pi.hProcess, &code);
	CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
	return (int)code;
}
