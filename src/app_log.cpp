#include "app_log.h"

#include <quill/Backend.h>
#include <quill/Frontend.h>
#include <quill/sinks/FileSink.h>
#include <quill/sinks/NullSink.h>

#include <chrono>
#include <cstdlib>
#include <memory>
#include <string>
#include <mutex>
#include <atomic>

#include <windows.h>

namespace applog {

namespace {
// 0 = no console; otherwise the number of the console now open. ConsoleSink compares it with the one it has a handle to.
std::atomic<unsigned> g_console{0};

// Writes to the console window, if there is one. The backend thread alone opens, uses and closes the handle, so
// turning the console off never pulls it away in the middle of a write.
class ConsoleSink final : public quill::Sink
{
public:
	~ConsoleSink() override { Close(); }

	void write_log(quill::MacroMetadata const *, uint64_t, std::string_view, std::string_view, std::string const &,
		std::string_view, quill::LogLevel, std::string_view, std::string_view,
		std::vector<std::pair<std::string, std::string>> const *, std::string_view, std::string_view statement) override
	{
		Sync();
		Put(statement);
	}
	void flush_sink() override {}
	void run_periodic_tasks() noexcept override { Sync(); }

private:
	void Sync() noexcept
	{
		const unsigned now = g_console.load(std::memory_order_acquire);
		if (now == m_console) return;
		Close();
		m_console = now;
		if (!now) return;
		m_out = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
			OPEN_EXISTING, 0, nullptr);
		Put("Live log. Earlier messages are in hanteichan.log.\n");
	}
	void Put(std::string_view s) noexcept
	{
		DWORD n = 0;
		if (m_out != INVALID_HANDLE_VALUE) WriteFile(m_out, s.data(), (DWORD)s.size(), &n, nullptr);
	}
	void Close() noexcept
	{
		if (m_out != INVALID_HANDLE_VALUE) CloseHandle(m_out);
		m_out = INVALID_HANDLE_VALUE;
	}
	HANDLE m_out = INVALID_HANDLE_VALUE;
	unsigned m_console = 0;
};

BOOL WINAPI ConsoleEvent(DWORD event)
{
	if (event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT) return TRUE;   // never quit from the log window
	if (event != CTRL_CLOSE_EVENT) return FALSE;
	// Windows ends the process when this handler returns, losing unsaved work. Leave the console and end only this
	// thread instead.
	g_console.store(0, std::memory_order_release);
	FreeConsole();
	ExitThread(0);
}
} // namespace

bool ConsoleShown() { return g_console.load(std::memory_order_acquire) != 0; }

bool ShowConsole(bool show)
{
	if (show == ConsoleShown()) return true;
	if (!show) {
		g_console.store(0, std::memory_order_release);
		FreeConsole();
		return true;
	}
	Get();
	// AllocConsole replaces the standard handles; put them back so nothing keeps handles to a console that can close.
	const DWORD ids[] = {STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, STD_ERROR_HANDLE};
	HANDLE std[3];
	for (int i = 0; i < 3; i++) std[i] = GetStdHandle(ids[i]);
	if (!AllocConsole()) {
		HC_LOG_WARN("Console window: AllocConsole failed ({})", GetLastError());
		return false;
	}
	// No quick edit: a mouse selection would pause the log thread.
	if (const HANDLE in = GetStdHandle(STD_INPUT_HANDLE); in && in != INVALID_HANDLE_VALUE) {
		DWORD mode = 0;
		if (GetConsoleMode(in, &mode)) SetConsoleMode(in, (mode & ~ENABLE_QUICK_EDIT_MODE) | ENABLE_EXTENDED_FLAGS);
	}
	for (int i = 0; i < 3; i++) SetStdHandle(ids[i], std[i]);
	SetConsoleOutputCP(CP_UTF8);
	SetConsoleTitleW(L"gonpt\u00e9chan log");
	SetConsoleCtrlHandler(ConsoleEvent, TRUE);
	static unsigned number = 0;
	g_console.store(++number, std::memory_order_release);
	return true;
}

quill::Logger *Get()
{
	static quill::Logger *logger = nullptr;
	static std::once_flag once;
	std::call_once(once, [] {
		quill::BackendOptions opts;
		opts.thread_name = "hc_log_backend";
		// Sleep between queue polls instead of spinning; log latency does not matter here.
		opts.sleep_duration = std::chrono::milliseconds(2);
		opts.enable_yield_when_idle = true;
		quill::Backend::start(opts);

		quill::FileSinkConfig cfg;
		cfg.set_open_mode('w');
		// FileSink canonicalises its path and throws when it can't: a working folder on a UNC path
		// (\\server\share, \\wsl.localhost\...) made the editor die at startup. Fall back to %TEMP%, then to no log.
		std::shared_ptr<quill::Sink> sink;
		try {
			sink = quill::Frontend::create_or_get_sink<quill::FileSink>("hanteichan.log", cfg);
		} catch (const std::exception &) {
			try {
				const char *tmp = std::getenv("TEMP");
				sink = quill::Frontend::create_or_get_sink<quill::FileSink>(std::string(tmp ? tmp : ".") + "\\hanteichan.log", cfg);
			} catch (const std::exception &) {
				sink = quill::Frontend::create_or_get_sink<quill::NullSink>("hc_null");
			}
		}
		quill::PatternFormatterOptions pattern{"[%(time)] [%(log_level)] %(message)", "%H:%M:%S.%Qms",
			quill::Timezone::LocalTime};
		logger = quill::Frontend::create_or_get_logger("hc",
			{std::move(sink), quill::Frontend::create_or_get_sink<ConsoleSink>("hc_console")}, pattern);
		if (const char *dbg = std::getenv("HC_LOG_DEBUG"); dbg && *dbg && *dbg != '0')
			logger->set_log_level(quill::LogLevel::Debug);
	});
	return logger;
}

void EnableDebug()
{
	Get()->set_log_level(quill::LogLevel::Debug);
}

} // namespace applog
