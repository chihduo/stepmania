#include "global.h"
#ifdef HAVE_FFMPEG
#include "DashboardMovie.h"
#include "CryptManager.h"
#include "LuaManager.h"
#include "RageFile.h"
#include "RageFileManager.h"
#include "RageLog.h"
#include "RageSurface.h"
#include "RageSurface_Load.h"
#include "RageThreads.h"
#include "RageUtil.h"
#include <chrono>
#include <cstdio>
#include <windows.h>
extern "C" {
#include <libavutil/log.h>
}

namespace DashboardMovie
{
namespace
{
using File = std::unique_ptr<FILE, decltype(&fclose)>;
constexpr int NoFrame = 2;
constexpr int WorkerError = 3;
constexpr DWORD PathCapacity = 32768;
constexpr auto DecodeTimeout = std::chrono::seconds(15);

bool ValidExtension(const RString& extension)
{
	return !extension.empty() && extension.size() <= 8 &&
		extension.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789") == RString::npos;
}

// Use the game's open file so songs mounted from a package or another folder
// reach the decoder exactly as the song loader sees them.
struct Workspace
{
	std::wstring dir, source, result;

	bool Create(const RString& extension)
	{
		std::vector<wchar_t> temp(PathCapacity);
		DWORD n = GetTempPathW(PathCapacity, temp.data());
		if (!n || n >= PathCapacity) return false;
		std::wstring path = std::wstring(temp.data()) + L"StepMania-art-" +
			RStringToWstring(CryptManager::GenerateRandomUUID());
		if (!CreateDirectoryW(path.c_str(), nullptr)) return false;
		dir = path;
		source = dir + L"\\source." + RStringToWstring(extension);
		result = dir + L"\\frame";
		return true;
	}

	~Workspace()
	{
		if (!dir.empty())
		{
			DeleteFileW(result.c_str());
			DeleteFileW(source.c_str());
			RemoveDirectoryW(dir.c_str());
		}
	}

	bool CopyMovie(const RString& path, const std::atomic<bool>& cancel) const
	{
		RageFile movie;
		if (!movie.Open(path, RageFile::READ)) return false;
		File staged(_wfopen(source.c_str(), L"wb"), fclose);
		if (!staged) return false;
		std::vector<char> chunk(64 * 1024);
		while (!cancel)
		{
			int n = movie.Read(chunk.data(), chunk.size());
			if (n < 0) return false;
			if (!n) return fclose(staged.release()) == 0;
			if (fwrite(chunk.data(), 1, n, staged.get()) != size_t(n)) return false;
		}
		return false;
	}
};

LONG WINAPI ExitOnFault(EXCEPTION_POINTERS* fault)
{
	TerminateProcess(GetCurrentProcess(), fault->ExceptionRecord->ExceptionCode);
	return EXCEPTION_EXECUTE_HANDLER;
}

// Only a successful exit and one complete, bounded RGBA frame are accepted.
RageSurface* ReadFrame(FILE* file)
{
	uint32_t size[2];
	if (!file || fread(size, sizeof(size), 1, file) != 1 ||
		size[0] == 0 || size[0] > MaxSize || size[1] == 0 || size[1] > MaxSize)
		return nullptr;
	std::unique_ptr<RageSurface> frame(CreateSurface(size[0], size[1], 32,
		Swap32BE(0xff000000), Swap32BE(0x00ff0000), Swap32BE(0x0000ff00), Swap32BE(0x000000ff)));
	for (int row = 0; row < frame->h; ++row)
		if (fread(frame->pixels + row * frame->pitch, 4, frame->w, file) != size_t(frame->w))
			return nullptr;
	return fgetc(file) == EOF && !ferror(file) ? frame.release() : nullptr;
}

int WriteFrame(const char* extension)
{
	File output(fopen("frame", "wbx"), fclose);
	if (!output) return WorkerError;
	RString error;
	std::unique_ptr<RageSurface> frame(RageSurfaceUtils::LoadMovieThumbnail(
		RString("/source.") + extension, MaxSize, error));
	if (!frame)
	{
		fwrite(error.data(), 1, std::min<size_t>(512, error.size()), output.get());
		return NoFrame;
	}
	uint32_t size[] = { uint32_t(frame->w), uint32_t(frame->h) };
	if (fwrite(size, sizeof(size), 1, output.get()) != 1) return WorkerError;
	for (int row = 0; row < frame->h; ++row)
		if (fwrite(frame->pixels + row * frame->pitch, 4, frame->w, output.get()) != size_t(frame->w))
			return WorkerError;
	return fclose(output.release()) == 0 ? 0 : WorkerError;
}
}

int RunWorker(const char* extension)
{
	SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
	SetUnhandledExceptionFilter(ExitOnFault);
#ifdef _MSC_VER
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
	if (!ValidExtension(extension)) return WorkerError;
	std::vector<wchar_t> dir(PathCapacity);
	DWORD n = GetCurrentDirectoryW(PathCapacity, dir.data());
	if (!n || n >= PathCapacity) return WorkerError;

	// RageFileManager changes the current directory on construction. Restore the
	// private directory before mounting it. Do not open game logs or load a profile.
	RageThreadRegister thread("Dashboard movie thumbnail");
	LUA = new LuaManager;
	FILEMAN = new RageFileManager("StepMania.exe");
	int status = WorkerError;
	if (SetCurrentDirectoryW(dir.data()) && FILEMAN->Mount("dirro", ".", "/"))
	{
		LOG = new RageLog(false);
		// The parent records the decoder result. A GUI worker has no console.
		av_log_set_level(AV_LOG_QUIET);
		status = WriteFrame(extension);
		SAFE_DELETE(LOG);
	}
	SAFE_DELETE(FILEMAN);
	SAFE_DELETE(LUA);
	return status;
}

RageSurface* Load(const RString& path, const std::atomic<bool>& cancel, RString& error)
{
	RString ext = GetExtension(path);
	ext.MakeLower();
	if (!ValidExtension(ext)) { error = "Unsupported banner movie extension."; return nullptr; }
	Workspace workspace;
	if (!workspace.Create(ext) || !workspace.CopyMovie(path, cancel))
	{
		error = "Could not prepare the temporary banner movie.";
		return nullptr;
	}
	std::vector<wchar_t> exe(PathCapacity);
	DWORD n = GetModuleFileNameW(nullptr, exe.data(), PathCapacity);
	STARTUPINFOW startup = {};
	startup.cb = sizeof(startup);
	PROCESS_INFORMATION child = {};
	std::wstring command = L"StepMania.exe " + RStringToWstring(WorkerOption) + L" " + RStringToWstring(ext);
	if (!n || n >= PathCapacity || !CreateProcessW(exe.data(), &command[0], nullptr, nullptr,
		FALSE, CREATE_NO_WINDOW, nullptr, workspace.dir.c_str(), &startup, &child))
	{
		error = ssprintf("Could not start the movie decoder (Windows error %lu).", GetLastError());
		return nullptr;
	}
	CloseHandle(child.hThread);
	const auto deadline = std::chrono::steady_clock::now() + DecodeTimeout;
	DWORD wait;
	do {
		wait = WaitForSingleObject(child.hProcess, 50);
	} while (wait == WAIT_TIMEOUT && !cancel && std::chrono::steady_clock::now() < deadline);
	DWORD code = WorkerError;
	if (wait == WAIT_OBJECT_0)
		GetExitCodeProcess(child.hProcess, &code);
	else
	{
		TerminateProcess(child.hProcess, WorkerError);
		WaitForSingleObject(child.hProcess, INFINITE);
	}
	CloseHandle(child.hProcess);
	if (cancel) { error = "Movie thumbnail cancelled."; return nullptr; }
	if (wait == WAIT_TIMEOUT) { error = "Movie decoder timed out after 15 seconds."; return nullptr; }
	if (wait != WAIT_OBJECT_0) { error = "Could not wait for the movie decoder."; return nullptr; }
	File output(_wfopen(workspace.result.c_str(), L"rb"), fclose);
	if (code == 0)
	{
		if (auto* frame = ReadFrame(output.get())) return frame;
		error = "Movie decoder returned an incomplete frame.";
	}
	else if (code == NoFrame && output)
	{
		char reason[513] = {};
		fread(reason, 1, sizeof(reason) - 1, output.get());
		error = reason[0] ? reason : "Movie decoder found no readable frame.";
	}
	else error = ssprintf("Movie decoder exited with Windows code 0x%08lX.", code);
	return nullptr;
}
}
#endif
