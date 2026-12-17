#include "global.h"
#include "FootnotesLandings.h"
#include <algorithm>
#include <cstdint>
#include <limits>

namespace {
template<class T>
T* Buffer(JSContext* ctx, JSValueConst value, size_t count)
{
	size_t bytes = 0;
	auto* data = JS_GetArrayBuffer(ctx, &bytes, value);
	return data && bytes == count * sizeof(T) ? reinterpret_cast<T*>(data) : nullptr;
}

// Order and addition order match rank() and extendLandings() in FastStepPlanner.
enum { Fast, Swings, Crossed, Cost, Excess, Comfort, ScoreSize };
enum { Available, LandingExcess, LandingComfort, LandingSize };

JSValue RelaxLandings(JSContext* ctx, JSValueConst, int argc, JSValueConst* argv)
{
	int size;
	double swings, crossed, effort;
	if (argc != 10 || JS_ToInt32(ctx, &size, argv[5]) || size < 1 || size > 64 ||
		JS_ToFloat64(ctx, &swings, argv[6]) || JS_ToFloat64(ctx, &crossed, argv[7]) ||
		JS_ToFloat64(ctx, &effort, argv[8]))
		return JS_ThrowTypeError(ctx, "Invalid Footnotes landing dimensions or costs");
	const bool turnFast = JS_ToBool(ctx, argv[9]);
	const int pairs = size * size;
	const auto* from = Buffer<double>(ctx, argv[0], pairs * ScoreSize);
	auto* to = Buffer<double>(ctx, argv[1], pairs * ScoreSize);
	const auto* left = Buffer<double>(ctx, argv[2], pairs * LandingSize);
	const auto* right = Buffer<double>(ctx, argv[3], pairs * LandingSize);
	auto* changes = Buffer<uint32_t>(ctx, argv[4], pairs * 2);
	if (!from || !to || !left || !right || !changes)
		return JS_ThrowTypeError(ctx, "Invalid Footnotes landing buffers");
	auto* parents = changes + pairs;
	const uint32_t unseen = std::numeric_limits<uint32_t>::max();
	std::fill_n(parents, pairs, unseen);
	int changed = 0;
	for (int prior = 0; prior < pairs; ++prior) {
		const auto* score = from + prior * ScoreSize;
		if (!score[Fast]) continue;
		const auto* leftRow = left + (prior / size) * size * LandingSize;
		const auto* rightRow = right + (prior % size) * size * LandingSize;
		for (int l = 0; l < size; ++l) {
			const auto* a = leftRow + l * LandingSize;
			if (!a[Available]) continue;
			for (int r = 0; r < size; ++r) {
				const auto* b = rightRow + r * LandingSize;
				if (!b[Available]) continue;
				const int pair = l * size + r;
				auto* incumbent = to + pair * ScoreSize;
				const double candidate[ScoreSize] = {
					score[Fast] + (turnFast || a[Available] > 1 || b[Available] > 1),
					score[Swings] + swings, score[Crossed] + crossed, score[Cost] + effort,
					score[Excess] + a[LandingExcess] + b[LandingExcess],
					score[Comfort] + a[LandingComfort] + b[LandingComfort]
				};
				if (incumbent[Fast] && !std::lexicographical_compare(candidate, candidate + ScoreSize,
						incumbent, incumbent + ScoreSize)) continue;
				std::copy_n(candidate, ScoreSize, incumbent);
				if (parents[pair] == unseen) changes[changed++] = pair;
				parents[pair] = prior;
			}
		}
	}
	return JS_NewInt32(ctx, changed);
}
}

bool RegisterFootnotesLandings(JSContext* ctx, JSValueConst global)
{
	JSValue relax = JS_NewCFunction(ctx, RelaxLandings, "footnotesRelaxLandings", 10);
	return !JS_IsException(relax) && JS_SetPropertyStr(ctx, global, "footnotesRelaxLandings", relax) >= 0;
}
