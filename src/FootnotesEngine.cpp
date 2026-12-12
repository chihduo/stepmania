#include "global.h"
#include "FootnotesEngine.h"
#include "FootnotesLandings.h"
#include "PrefsManager.h"
#include "RageThreads.h"
#include "RageUtil.h"
#include "Steps.h"

RString FootnotesString(JSContext* ctx, JSValueConst value)
{
	const char* str = JS_ToCString(ctx, value);
	if(!str) return "";
	RString result(str);
	JS_FreeCString(ctx, str);
	return result;
}

namespace {
const char* FootnoteType(const TapNote& note)
{
	switch(note.type) {
		case TapNoteType_Tap: case TapNoteType_Attack: return "Tap";
		case TapNoteType_HoldHead: return note.subType == TapNoteSubType_Roll ? "Roll" : "Hold";
		case TapNoteType_Lift: return "Lift";
		case TapNoteType_Mine: return "Mine";
		default: return nullptr;
	}
}
}

JSValue FootnotesEngine::ConvertTime(JSContext* ctx, JSValueConst, int argc, JSValueConst* argv, int toBeat)
{
	auto* s = static_cast<FootnotesEngine*>(JS_GetContextOpaque(ctx));
	double value;
	if(argc < 1) return JS_ThrowTypeError(ctx, "A beat or song time is required.");
	if(JS_ToFloat64(ctx, &value, argv[0])) return JS_EXCEPTION;
	return JS_NewFloat64(ctx, toBeat ? s->timing.GetBeatFromElapsedTimeNoOffset(float(value) + s->offset)
		: s->timing.GetElapsedTimeFromBeatNoOffset(float(value)) - s->offset);
}

bool FootnotesEngine::Check(JSValueConst result)
{
	if(!JS_IsException(result)) return true;
	FootnotesValue exception(ctx, JS_GetException(ctx));
	// QuickJS throws null if even the out-of-memory error cannot be allocated.
	error.clear();
	if(!JS_IsNull(exception.v) && !JS_IsUninitialized(exception.v) && !JS_IsUndefined(exception.v))
		error = FootnotesString(ctx, exception.v);
	if(JS_IsNull(exception.v) || error == "InternalError: out of memory")
		error = "The Footnotes planner ran out of memory on this chart.";
	if(error.empty()) error = "Footnotes could not prepare this chart.";
	return false;
}

JSValue FootnotesEngine::Chart()
{
	JSValue chart = JS_NewObject(ctx);
	if(JS_IsException(chart)) return chart;
	JSValue entries = JS_NewArray(ctx);
	if(JS_IsException(entries) || JS_SetPropertyStr(ctx, chart, "notes", entries) < 0) {
		JS_FreeValue(ctx, chart);
		return JS_EXCEPTION;
	}
	JS_SetPropertyStr(ctx, chart, "layout", JS_NewString(ctx, layout.c_str()));
	JS_SetPropertyStr(ctx, chart, "rate", JS_NewFloat64(ctx, rate));
	JS_SetPropertyStr(ctx, chart, "end", JS_NewFloat64(ctx, end));
	JSValue reserved = JS_NewArray(ctx);
	if(JS_SetPropertyStr(ctx, chart, "reserved", reserved) < 0) { JS_FreeValue(ctx, chart); return JS_EXCEPTION; }
	unsigned count = 0, reservedCount = 0;
	addresses.clear();
	bool hasSteps = false;
	FOREACH_NONEMPTY_ROW_ALL_TRACKS(notes, row) {
		if(cancel) break;
		if(timing.IsWarpAtRow(row)) continue;
		const bool fake = timing.IsFakeAtRow(row);
		const double beat = double(row) / ROWS_PER_BEAT;
		const float second = timing.GetElapsedTimeFromBeatNoOffset(float(beat)) - offset;
		for(int col = 0; col < notes.GetNumTracks(); ++col) {
			const TapNote& n = notes.GetTapNote(col, row);
			const char* type = FootnoteType(n);
			if(!type || (fake && n.type != TapNoteType_Mine)) {
				if(n.type != TapNoteType_Empty) {
					JSValue slot = JS_NewArray(ctx);
					JS_SetPropertyUint32(ctx, slot, 0, JS_NewFloat64(ctx, beat));
					JS_SetPropertyUint32(ctx, slot, 1, JS_NewInt32(ctx, col));
					JS_SetPropertyUint32(ctx, reserved, reservedCount++, slot);
				}
				continue;
			}
			JSValue note = JS_NewObject(ctx);
			if(JS_IsException(note)) { JS_FreeValue(ctx, chart); return note; }
			JS_SetPropertyStr(ctx, note, "beat", JS_NewFloat64(ctx, beat));
			JS_SetPropertyStr(ctx, note, "second", JS_NewFloat64(ctx, second));
			JS_SetPropertyStr(ctx, note, "col", JS_NewInt32(ctx, col));
			JS_SetPropertyStr(ctx, note, "type", JS_NewString(ctx, type));
			addresses.push_back({col, row});
			if(n.iKeysoundIndex >= 0 || n.type == TapNoteType_Attack)
				JS_SetPropertyStr(ctx, note, "locked", JS_TRUE);
			if(fake) JS_SetPropertyStr(ctx, note, "fake", JS_TRUE);
			if(n.type == TapNoteType_HoldHead)
				JS_SetPropertyStr(ctx, note, "hold", JS_NewFloat64(ctx, double(n.iDuration) / ROWS_PER_BEAT));
			if(!hasSteps && n.type != TapNoteType_Mine) {
				firstStep = second;
				hasSteps = true;
			}
			if(JS_SetPropertyUint32(ctx, entries, count++, note) < 0) {
				JS_FreeValue(ctx, chart);
				return JS_EXCEPTION;
			}
		}
	}
	if(!hasSteps) error = "This chart has no playable footwork.";
	return chart;
}

FootnotesEngine::~FootnotesEngine()
{
	Stop();
	if(ctx) JS_FreeContext(ctx);
	if(runtime) JS_FreeRuntime(runtime);
}

void FootnotesEngine::Join()
{
	if(worker.joinable()) {
		worker.join();
		if(runtime) JS_UpdateStackTop(runtime);
	}
}

void FootnotesEngine::Stop()
{
	cancel = true;
	Join();
}

void FootnotesEngine::Start(Steps& source, const char* layoutName, float musicRate, float songEnd)
{
	if(!layoutName || !GetFileContents("Data/Footnotes/dancer.js", script)) {
		error = layoutName ? "The installed Footnotes dancer data is missing." : "This pad layout is unsupported.";
		complete = true;
		return;
	}
	layout = layoutName;
	rate = musicRate;
	end = songEnd;
	offset = rate * PREFSMAN->m_fGlobalOffsetSeconds;
	timing = *source.GetTimingData();
	source.GetNoteData(notes);
	worker = std::thread([this]() {
		RageThreadRegister thread("Footnotes planner");
		timing.PrepareLookup();
		try { Prepare(); }
		catch(const std::exception& ex) { error = ssprintf("Footnotes could not prepare this chart (%s).", ex.what()); }
		complete = true;
	});
}

bool FootnotesEngine::Open()
{
	runtime = JS_NewRuntime();
	if(!runtime) { error = "Could not start Footnotes."; return false; }
	JS_SetMemoryLimit(runtime, 384u * 1024 * 1024);
	JS_SetMaxStackSize(runtime, 512 * 1024);
	JS_SetInterruptHandler(runtime, [](JSContext*, void* p) { return int(static_cast<FootnotesEngine*>(p)->cancel.load()); }, this);
	ctx = JS_NewContext(runtime);
	if(!ctx) { error = "Could not start the Footnotes planner."; return false; }
	JS_SetContextOpaque(ctx, this);
	FootnotesValue global(ctx, JS_GetGlobalObject(ctx));
	if(!RegisterFootnotesLandings(ctx, global.v)) {
		error = "Could not initialize the Footnotes landing search.";
		return false;
	}
	FootnotesValue loaded(ctx, JS_Eval(ctx, script.data(), script.size(), "Footnotes/dancer.js", JS_EVAL_TYPE_GLOBAL));
	RString().swap(script);
	return Check(loaded.v) && !cancel;
}

JSValue FootnotesEngine::Call(const char* method, JSValueConst options)
{
	FootnotesValue global(ctx, JS_GetGlobalObject(ctx));
	FootnotesValue api(ctx, JS_GetPropertyStr(ctx, global.v, "Footnotes"));
	FootnotesValue prepare(ctx, JS_GetPropertyStr(ctx, api.v, method));
	FootnotesValue chart(ctx, Chart());
	if(JS_IsException(chart.v)) return JS_EXCEPTION;
	if(!error.empty() || cancel) return JS_ThrowInternalError(ctx, "%s", error.c_str());
	FootnotesValue toSecond(ctx, JS_NewCFunctionMagic(ctx, ConvertTime, "secondsFromBeat", 1, JS_CFUNC_generic_magic, 0));
	FootnotesValue toBeat(ctx, JS_NewCFunctionMagic(ctx, ConvertTime, "beatFromSeconds", 1, JS_CFUNC_generic_magic, 1));
	JSValueConst args[] = {chart.v, toSecond.v, toBeat.v, options};
	return JS_Call(ctx, prepare.v, JS_UNDEFINED, 4, args);
}
