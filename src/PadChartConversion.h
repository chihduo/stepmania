#ifndef PAD_CHART_CONVERSION_H
#define PAD_CHART_CONVERSION_H

#include "FootnotesEngine.h"
#include "PadChartLimits.h"

class PadChartConversion final : public FootnotesEngine
{
public:
	~PadChartConversion() override { Stop(); }
	void Begin(Steps& source, float musicRate);
	Steps* Publish(Steps& source); // Game thread, after completion. The song owns the result.
	float Rate() const { return rate; }
	bool Matches(float musicRate) const { return rate == musicRate && limits == PadChartLimits::Current(); }
	const RString& Key() const { return key; }
private:
	struct Edit { int row, from, to; bool normalize; };
	void Prepare() override;
	bool Apply(const vector<Edit>& edits, NoteData& output) const;
	bool LoadCache();
	void SaveCache(const vector<Edit>& edits) const;
	RString key;
	PadChartLimits limits;
	int peakSecond = 0, peakFourSeconds = 0;
	int total = 0, unchanged = 0, changed = 0, dropped = 0;
};
#endif
