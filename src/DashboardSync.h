#ifndef DASHBOARD_SYNC_H
#define DASHBOARD_SYNC_H

#include "json/json.h"
#include <atomic>
#include <functional>
#include <map>
#include <mutex>
#include <thread>

class XNode;
namespace Dashboard
{
struct Settings
{
	bool enabled = false;
	RString repository, branch, profile, credential;
};
struct ArtworkSummary
{
	bool complete = false, uploadCompared = false;
	unsigned ready = 0, fallback = 0, retained = 0, missing = 0, unavailable = 0, uploaded = 0;
	RString Text() const;
	Json::Value Counts() const;
};
struct SongExport
{
	Json::Value metadata;
	// Private source paths stay separate from the published metadata.
	RString banner, jacket, background, packBanner;
};
struct Snapshot
{
	Settings settings;
	RString guid, name, stats;
	bool machine = false;
	vector<SongExport> songs;
	vector<RString> logs, unavailableSongs;
	ArtworkSummary artwork;
	// Remote path -> local immutable export file.
	std::map<RString, RString> files;
};
struct Response { int code = 0; RString body; };
using Request = std::function<Response(const RString&, const RString&, const RString&)>;
using Progress = std::function<void(const RString&)>;
Settings GetSettings();
RString ProfileChoices();
RString WebURL(const Settings& settings, bool buildLog);
bool SaveCredential(const RString& token, RString& error);
RString Hash(const RString& data);
RString Base64(const RString& data);
RString Unbase64(const RString& data);
RString Sanitize(const XNode& source);
Snapshot Capture(); // Main thread only: freezes all live profile/song data.
void Export(Snapshot& snapshot, const Progress& progress, const std::atomic<bool>& cancel);
RString Publish(Snapshot& snapshot, const Request& request, const Progress& progress,
	const std::atomic<bool>& cancel); // Testable GitHub protocol, no platform dependencies.

enum class StatusKind { Progress, Success, Warning, Error };
struct StatusReport
{
	RString text;
	StatusKind kind = StatusKind::Progress;
};

class Job
{
public:
	~Job();
	bool Start(); // False if busy or setup validation failed; Status explains failures.
	void Cancel() { m_Cancel = true; }
	bool Busy() const { return m_Busy; }
	RString Status() const;
	StatusReport GetStatus() const;
private:
	void SetStatus(const RString& text, StatusKind kind = StatusKind::Progress);
	void Run(Snapshot snapshot);
	std::thread m_Thread;
	std::atomic<bool> m_Busy{false}, m_Cancel{false};
	mutable std::mutex m_Mutex;
	StatusReport m_Status;
};
}
#endif
