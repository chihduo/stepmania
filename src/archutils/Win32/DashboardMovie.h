#ifndef DASHBOARD_MOVIE_H
#define DASHBOARD_MOVIE_H

#include <atomic>

struct RageSurface;
namespace DashboardMovie
{
	constexpr char WorkerOption[] = "--dashboard-movie-thumbnail";
	constexpr int MaxSize = 160;
	int RunWorker(const char* extension);
	RageSurface* Load(const RString& path, const std::atomic<bool>& cancel, RString& error);
}

#endif
