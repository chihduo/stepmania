#ifndef PAD_CHART_CONVERSION_H
#define PAD_CHART_CONVERSION_H

#include "FootnotesEngine.h"
#include "PadChartLimits.h"
#include "json/json.h"

class Song;

class PadChartConversion final : public FootnotesEngine
{
public:
	~PadChartConversion() override { Stop(); }
	void Begin(Steps& source, float musicRate, PadChartLimits requested = PadChartLimits::Current());
	static RString SourceLabel(const Steps& source);
	static void RestoreSaved(Song& song);
	static bool DeleteSaved(Steps& version);
	Steps* Publish(Steps& source); // Game thread, after completion. The song owns the result.
	PadChartLimits Limits() const { return limits; }
	float Rate() const { return rate; }
	int ProgressPercent() const { return progress.load(std::memory_order_relaxed); }
	bool Matches(float musicRate, PadChartLimits requested = PadChartLimits::Current()) const { return rate == musicRate && limits == requested; }
	const RString& Key() const { return key; }
private:
	struct Edit { int row, from, to; bool normalize; };
	void Prepare() override;
	static JSValue ReportProgress(JSContext*, JSValueConst, int, JSValueConst*, int);
	std::atomic<int> progress{0};
	bool Apply(const vector<Edit>& edits, NoteData& output) const;
	bool LoadCache();
	void SaveCache(const vector<Edit>& edits);
	bool ApplyArrangement(const Json::Value& data);
	Steps* AddToSong(Steps& source, const RString& path) const;
	Json::Value arrangement;
	RString key, sourceFingerprint;
	PadChartLimits limits;
	int peakSecond = 0, peakFourSeconds = 0;
	int total = 0, unchanged = 0, changed = 0, dropped = 0;
};
#endif
