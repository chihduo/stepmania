#ifndef PAD_CHART_LIMITS_H
#define PAD_CHART_LIMITS_H

// Presses per second over four seconds (sustained) and one second (burst).
struct PadChartLimits
{
	int sustained = 4;
	int burst = 6;
	static PadChartLimits Current();
	bool AllowsPeaks(int oneSecond, int fourSeconds) const
	{
		return oneSecond >= 1 && oneSecond <= burst && fourSeconds >= oneSecond && fourSeconds <= 4 * sustained;
	}
	bool operator==(const PadChartLimits& other) const
	{
		return sustained == other.sustained && burst == other.burst;
	}
};
#endif
