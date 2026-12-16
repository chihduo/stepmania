// Headless checks for the game-facing dancer and the audio chain used by keyed charts.
#include "global.h"
#include "FootnotesDancer.h"
#include "FootnotesNoteField.h"
#include "FootnotesLandings.h"
#include "PadChartConversion.h"
#include "StepsUtil.h"
#include "ReplayData.h"
#include "CommonMetrics.h"
#include "ThemeManager.h"
#include "RageFile.h"
#include "GameManager.h"
#include "GameState.h"
#include "ScreenFootnotes.h"
#include "LuaManager.h"
#include "MessageManager.h"
#include "NoteData.h"
#include "PrefsManager.h"
#include "PlayerState.h"
#include "RageFileManager.h"
#include "RageLog.h"
#include "RageSoundReader_Chain.h"
#include "RageThreads.h"
#include "RageUtil.h"
#include "Song.h"
#include "Steps.h"
#include "arch/ArchHooks/ArchHooks.h"
#include <cassert>
#include <chrono>
#include <thread>

class TestTheme : public ThemeManager {
public:
	void Load() { LoadThemeMetrics("test", "en"); }
};

class Tone : public RageSoundReader
{
public:
	explicit Tone(int rate): rate(rate) {}
	int GetLength() const override { return 100; }
	int GetSampleRate() const override { return rate; }
	unsigned GetNumChannels() const override { return 1; }
	int GetNextSourceFrame() const override { return position; }
	float GetStreamToSourceRatio() const override { return 1; }
	RString GetError() const override { return ""; }
	Tone* Copy() const override { return new Tone(*this); }
	int SetPosition(int frame) override { position = frame; return 1; }
	int Read(float* buffer, int frames) override {
		const int count = std::min(frames, rate / 10 - position);
		if(count <= 0) return END_OF_FILE;
		std::fill(buffer, buffer + count, .25f);
		position += count;
		return count;
	}
private:
	int rate, position = 0;
};

// Exercise the embedded engine's error path without allocating a huge chart.
class PlannerErrorTest : public FootnotesEngine
{
public:
	void Prepare() override
	{
		runtime = JS_NewRuntime();
		ctx = JS_NewContext(runtime);
		assert(!Check(JS_ThrowTypeError(ctx, "Invalid chart")));
		assert(error.find("Invalid chart") != RString::npos);
		JS_SetMemoryLimit(runtime, 1);
		assert(!Check(JS_ThrowOutOfMemory(ctx)));
		assert(error.find("out of memory") != RString::npos);
	}
};

static void CheckFootingPlanner()
{
	RString bundle, checks;
	assert(GetFileContents("/Data/Footnotes/dancer.js", bundle));
	assert(GetFileContents("/Utils/Footnotes/test-planner.js", checks));
	JSRuntime* runtime = JS_NewRuntime();
	JSContext* ctx = JS_NewContext(runtime);
	auto evaluate = [&](const RString& script, const char* name) {
		JSValue result = JS_Eval(ctx, script.data(), script.size(), name, JS_EVAL_TYPE_GLOBAL);
		if(JS_IsException(result)) {
			JSValue error = JS_GetException(ctx);
			const char* message = JS_ToCString(ctx, error);
			fprintf(stderr, "%s: %s\n", name, message ? message : "JavaScript exception");
			JS_FreeCString(ctx, message);
			JS_FreeValue(ctx, error);
			abort();
		}
		JS_FreeValue(ctx, result);
	};
	evaluate(bundle, "reference dancer.js");
	evaluate("var referenceFootnotes = Footnotes", "reference");
	JSValue global = JS_GetGlobalObject(ctx);
	assert(RegisterFootnotesLandings(ctx, global));
	JS_FreeValue(ctx, global);
	evaluate("var nativeCalls = 0, relax = footnotesRelaxLandings;"
		"globalThis.footnotesRelaxLandings = (...args) => { ++nativeCalls; return relax(...args) }",
		"count native comparisons");
	evaluate(bundle, "native dancer.js");
	evaluate(checks, "test-planner.js");
	evaluate("if (!nativeCalls) throw Error('Native landing search was never called')", "native coverage");
	JS_FreeContext(ctx);
	JS_FreeRuntime(runtime);
}

static void CheckPreviewPeak()
{
	// A jump contributes two presses. The four-second endpoint is exclusive,
	// and an equally busy later passage must not move the preview target.
	assert(FootnotesNoteField::DensestFourSeconds({1, 5, 5, 9, 9}, 1) == 5);
	assert(FootnotesNoteField::DensestFourSeconds({1, 5, 5, 9, 9}, 1.25f) == 5);
	assert(FootnotesNoteField::DensestFourSeconds({1, 5, 5, 12, 12}, 1.25f) == 1);
	assert(FootnotesNoteField::DensestFourSeconds({-1, 0, 2, 2, 2.5f}, .5f) == 2);
	assert(FootnotesNoteField::DensestFourSeconds({-1, 0, 6}, 1) == -1);
}

static void CheckPadConversion()
{
	Song song;
	song.SetSongDir("Songs/Test/Keyboard/");
	song.m_fMusicLengthSeconds = 15;
	song.m_SongTiming.AddSegment(BPMSegment(0, 160));
	Steps* source = song.CreateSteps();
	source->m_StepsType = StepsType_dance_single;
	source->m_StepsTypeStr = "dance-single";
	source->SetDifficultyAndDescription(Difficulty_Edit, "Keyboard");
	source->SetChartName("Studio Mix 13");
	source->SetMeter(13);
	source->SetCredit("original author");
	source->SetMusicFile("keys.ogg");
	source->m_Timing.AddSegment(BPMSegment(0, 120));
	source->m_Timing.AddSegment(StopSegment(BeatToNoteRow(4), .5f));
	source->m_Timing.TidyUpData(false);
	NoteData notes;
	notes.SetNumTracks(4);
	TapNote keyed = TAP_ORIGINAL_LIFT;
	keyed.iKeysoundIndex = 3;
	notes.SetTapNote(0, BeatToNoteRow(1), keyed);
	notes.AddHoldNote(3, BeatToNoteRow(3), BeatToNoteRow(4.5f), TAP_ORIGINAL_ROLL_HEAD);
	notes.SetTapNote(0, BeatToNoteRow(4), TAP_ORIGINAL_TAP);
	for(int col : {0,3}) notes.SetTapNote(col, BeatToNoteRow(7), TAP_ORIGINAL_TAP);
	for(int col : {1,2}) notes.SetTapNote(col, BeatToNoteRow(7.125f), TAP_ORIGINAL_TAP);
	notes.SetTapNote(2, BeatToNoteRow(9), TAP_ORIGINAL_FAKE);
	notes.SetTapNote(3, BeatToNoteRow(9), TAP_ORIGINAL_AUTO_KEYSOUND);
	notes.SetTapNote(0, BeatToNoteRow(12), TAP_ORIGINAL_TAP);
	source->SetNoteData(notes);
	song.AddSteps(source);

	auto convert = [&](PadChartConversion& job, float rate) {
		assert(job.ProgressPercent() == 0);
		job.Begin(*source, rate);
		int previous = 0;
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
		while(!job.Done() && std::chrono::steady_clock::now() < deadline) {
			const int percent = job.ProgressPercent();
			assert(percent >= previous && percent < 100);
			previous = percent;
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		assert(job.Done() && job.ProgressPercent() == 99);
		Steps* out = job.Publish(*source);
		if(!out) fprintf(stderr, "Pad conversion failed: %s\n", job.error.c_str());
		assert(out && job.error.empty() && job.ProgressPercent() == 100);
		return out;
	};
	PadChartConversion cancelled;
	cancelled.Begin(*source, 1);
	cancelled.Stop();
	assert(!cancelled.Publish(*source) && cancelled.ProgressPercent() < 100);

	PadChartConversion first;
	Steps* out = convert(first, 1);
	assert(out != source && out->IsAutogen() && !source->IsAutogen());
	assert(out->padVersion.source == source && out->padVersion.rate == 1);
	assert(first.Matches(1) && out->padVersion.Matches(1));
	assert(out->padVersion.limits.sustained == 4 && out->padVersion.limits.burst == 6);
	assert(out->GetDisplayDescription() == "Keyboard - S4 B6");
	assert(out->padVersion.ChartName(PadChartConversion::SourceLabel(*source)) == out->GetDisplayDescription());
	// Rows 1, 3, 4, 7, 7.125 and 12 have presses. Row 9 has only a fake and a keysound.
	assert(out->padVersion.totalRows == 6 && out->padVersion.retainedRows == 5);
	assert(out->padVersion.limits.AllowsPeaks(out->padVersion.peakSecond, out->padVersion.peakFourSeconds));
	assert(source->GetDisplayDescription() == "Keyboard");
	assert(out->GetDescription() == "Pad 1.00x [" + first.Key().substr(0, 12) + "] Keyboard");
	assert(out->GetMusicFile() == source->GetMusicFile() && out->GetCredit() == source->GetCredit());
	assert(out->GetTimingData()->GetElapsedTimeFromBeatNoOffset(6) == source->GetTimingData()->GetElapsedTimeFromBeatNoOffset(6));
	assert(out->padVersion.summary.find("0 fast beats") != RString::npos);
	NoteData result;
	out->GetNoteData(result);
	const TapNote& tap = result.GetTapNote(0, BeatToNoteRow(1));
	assert(tap.type == TapNoteType_Tap && tap.iKeysoundIndex == 3);
	const TapNote& hold = result.GetTapNote(3, BeatToNoteRow(3));
	assert(hold.type == TapNoteType_HoldHead && hold.subType == TapNoteSubType_Hold && hold.iDuration == BeatToNoteRow(1.5f));
	assert(result.GetTapNote(2, BeatToNoteRow(9)).type == TapNoteType_Fake);
	assert(result.GetTapNote(3, BeatToNoteRow(9)).type == TapNoteType_AutoKeysound);
	NoteData unchanged;
	source->GetNoteData(unchanged);
	assert(ReplayData::Chart(unchanged) == ReplayData::Chart(notes));
	assert(unchanged.GetTapNote(0, BeatToNoteRow(1)).iKeysoundIndex == 3);
	StepsID originalID, padID;
	originalID.FromSteps(source);
	padID.FromSteps(out);
	assert(!(originalID == padID) && padID.ToSteps(&song, true) == out);

	const RString cache = "Cache/PadCharts/" + first.Key() + ".json";
	RString saved;
	assert(GetFileContents(cache, saved));
	// Older builds left only this verified memoization file.
	assert(FILEMAN->Remove(out->padVersion.savedPath));
	PadChartConversion cached;
	assert(convert(cached, 1) == out && cached.Key() == first.Key());
	assert(FILEMAN->IsAFile(out->padVersion.savedPath));
	RageFile broken;
	assert(broken.Open(cache, RageFile::WRITE));
	broken.Write("truncated");
	broken.Close();
	PadChartConversion repaired;
	assert(convert(repaired, 1) == out);
	RString restored;
	assert(GetFileContents(cache, restored) && restored == saved);

	PadChartConversion faster;
	Steps* atRate = convert(faster, 1.25f);
	assert(atRate != out && faster.Key() != first.Key() && atRate->padVersion.rate == 1.25f);
	assert(atRate->GetDisplayDescription() == "Keyboard - S4 B6 1.25x");
	PadChartConversion slower;
	assert(convert(slower, .75f)->GetDisplayDescription() == "Keyboard - S4 B6 0.75x");
	StepsID rateID; rateID.FromSteps(atRate);
	assert(!(rateID == padID));

	source->m_Timing.AddSegment(DelaySegment(BeatToNoteRow(5), .4f));
	PadChartConversion retimed;
	assert(convert(retimed, 1) != out && retimed.Key() != first.Key());
	// An already playable source can produce byte-identical notes. Its
	// recording and the generated version still have separate identities.
	NoteData easy;
	easy.SetNumTracks(4);
	easy.SetTapNote(0, BeatToNoteRow(1), TAP_ORIGINAL_TAP);
	easy.SetTapNote(3, BeatToNoteRow(4), TAP_ORIGINAL_TAP);
	source->SetDifficultyAndDescription(Difficulty_Hard, "Author comment");
	source->SetMeter(9);
	source->SetNoteData(easy);
	PadChartConversion identical;
	Steps* copy = convert(identical, 1);
	copy->GetNoteData(result);
	assert(ReplayData::Chart(easy) == ReplayData::Chart(result));
	assert(ReplayData::Fingerprint(easy, *source->GetTimingData(), source->padVersion.key) !=
		ReplayData::Fingerprint(result, *copy->GetTimingData(), copy->padVersion.key));
	// Rapid same-panel taps have almost no foot travel. Changing either cap
	// must reverify them at the same music rate and select a different cache key.
	NoteData jacks;
	jacks.SetNumTracks(4);
	for(int i=0; i<64; ++i) jacks.SetTapNote(0, BeatToNoteRow(32) + 6*i, TAP_ORIGINAL_TAP);
	source->SetNoteData(jacks);
	PadChartConversion defaults;
	Steps* normal = convert(defaults, 1);
	auto* sustained = Preference<int>::GetPreferenceByName("PadConversionSustainedRate");
	auto* burst = Preference<int>::GetPreferenceByName("PadConversionBurstRate");
	assert(sustained && burst);
	sustained->Set(2);
	assert(!defaults.Matches(1) && normal->padVersion.Matches(1));
	PadChartConversion lowerDensity;
	Steps* lower = convert(lowerDensity, 1);
	assert(lowerDensity.Key() != defaults.Key() && lower != normal);
	burst->Set(3);
	assert(lower->padVersion.Matches(1) && !lowerDensity.Matches(1));
	PadChartConversion lowerFrequency;
	Steps* limited = convert(lowerFrequency, 1);
	assert(lowerFrequency.Key() != lowerDensity.Key() && limited != lower);
	assert(limited->padVersion.Matches(1));
	assert(limited->GetDisplayDescription() == "Hard - S2 B3");
	limited->GetNoteData(result);
	vector<float> presses;
	FOREACH_NONEMPTY_ROW_ALL_TRACKS(result, row) {
		const float second = limited->GetTimingData()->GetElapsedTimeFromBeatNoOffset(NoteRowToBeat(row));
		if(!presses.empty()) assert(second - presses.back() >= 1.f/3 - .00001f);
		for(int col=0; col<4; ++col) if(result.GetTapNote(col,row).type == TapNoteType_Tap) presses.push_back(second);
	}
	assert(presses.size() > 1 && presses.size() < 64);
	for(float t : presses) {
		const auto inWindow = [&](float w) {
			return std::count_if(presses.begin(), presses.end(), [&](float s) { return s <= t && t-s < w-.00001f; });
		};
		assert(inWindow(1) <= 3 && inWindow(4) <= 8);
	}
	PadChartConversion again;
	assert(convert(again, 1) == limited);
	sustained->Set(4); burst->Set(6);
	assert(normal->padVersion.Matches(1) && limited->padVersion.Matches(1));
	// A fresh song object has no generated Steps or conversion cache. All three
	// density settings should reappear from Save with their original identities.
	StepsID limitedID;
	limitedID.FromSteps(limited);
	auto reload = [&](Song& fresh) {
		fresh.SetSongDir(song.GetSongDir());
		fresh.m_fMusicLengthSeconds = song.m_fMusicLengthSeconds;
		fresh.m_SongTiming = song.m_SongTiming;
		Steps* original = fresh.CreateSteps();
		original->m_StepsType = source->m_StepsType;
		original->SetDifficultyAndDescription(source->GetDifficulty(), source->GetDescription());
		original->SetMeter(source->GetMeter());
		original->m_Timing = source->m_Timing;
		original->SetNoteData(jacks);
		fresh.AddSteps(original);
		PadChartConversion::RestoreSaved(fresh);
		return original;
	};
	for(const Steps* version : {normal, lower, limited})
		assert(FILEMAN->Remove("Cache/PadCharts/" + version->padVersion.key + ".json"));
	Song reopened;
	Steps* authored = reload(reopened);
	assert(reopened.GetAllSteps().size() == 4);
	Steps* restoredLimited = limitedID.ToSteps(&reopened, true);
	assert(restoredLimited && restoredLimited->padVersion.source == authored);
	assert(restoredLimited->padVersion.peakSecond == limited->padVersion.peakSecond);
	assert(restoredLimited->padVersion.peakFourSeconds == limited->padVersion.peakFourSeconds);
	assert(restoredLimited->padVersion.retainedRows == limited->padVersion.retainedRows);
	assert(restoredLimited->padVersion.totalRows == limited->padVersion.totalRows);
	// A wheel request can override both preferences without changing them.
	PadChartConversion wheel;
	wheel.Begin(*authored, 1, limited->padVersion.limits);
	assert(wheel.Limits() == limited->padVersion.limits && !wheel.Matches(1));
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
	while(!wheel.Done() && std::chrono::steady_clock::now() < deadline)
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	assert(wheel.Done() && wheel.Publish(*authored) == restoredLimited);
	assert(PadChartLimits::Current() == normal->padVersion.limits);
	assert(restoredLimited->GetDisplayDescription() == limited->GetDisplayDescription());
	auto* showNormalRate = Preference<bool>::GetPreferenceByName("PadConversionShowNormalRate");
	assert(showNormalRate && !showNormalRate->Get());
	showNormalRate->Set(true);
	assert(out->GetDisplayDescription() == "Keyboard - S4 B6 1.00x");
	assert(restoredLimited->GetDisplayDescription() == "Hard - S2 B3 1.00x");
	assert(atRate->GetDisplayDescription() == "Keyboard - S4 B6 1.25x");
	assert(source->GetChartName() == "Studio Mix 13");
	assert(limitedID.ToSteps(&reopened, true) == restoredLimited);
	assert(padID.ToSteps(&song, true) == out);
	showNormalRate->Set(false);
	assert(restoredLimited->GetDisplayDescription() == "Hard - S2 B3");
	assert(restoredLimited->padVersion.summary == limited->padVersion.summary);
	assert(ReplayData::Chart(restoredLimited->GetNoteData()) == ReplayData::Chart(result));
	PadChartConversion::RestoreSaved(reopened);
	assert(reopened.GetAllSteps().size() == 4);
	assert(!PadChartConversion::DeleteSaved(*authored));
	assert(PadChartConversion::DeleteSaved(*restoredLimited));
	assert(!PadChartConversion::DeleteSaved(*restoredLimited));
	assert(!FILEMAN->IsAFile(limited->padVersion.savedPath));
	assert(limitedID.ToSteps(&reopened, true) == nullptr);
	assert(restoredLimited->GetDisplayDescription() == limited->GetDisplayDescription()); // stage history
	Song afterDeletion;
	reload(afterDeletion);
	assert(afterDeletion.GetAllSteps().size() == 3 && !limitedID.ToSteps(&afterDeletion, true));
	assert(FILEMAN->IsAFile(lower->padVersion.savedPath) && FILEMAN->IsAFile(normal->padVersion.savedPath));
	RageFile damaged;
	assert(damaged.Open(lower->padVersion.savedPath, RageFile::WRITE));
	damaged.Write("truncated");
	damaged.Close();
	Song partial;
	reload(partial);
	assert(partial.GetAllSteps().size() == 2);
	assert(partial.GetAllSteps().back()->padVersion.key == normal->padVersion.key);
	song.DeleteSteps(source, false);
	assert(song.GetStepsByStepsType(StepsType_dance_single).empty());
}

int main(int argc, char** argv)
{
	assert(argc == 2);
	RageThreadRegister thread("Footnotes engine test");
	SetCommandlineArguments(argc, argv);
	HOOKS = ArchHooks::Create(); HOOKS->Init();
	LUA = new LuaManager;
	FILEMAN = new RageFileManager(argv[0]);
	FILEMAN->Mount("dir", argv[1], "/");
	const RString root = Dirname(Dirname(Dirname(RString(__FILE__))));
	FILEMAN->Mount("dir", root + "Data/Footnotes", "/Data/Footnotes/");
	FILEMAN->Mount("dir", root + "Utils/Footnotes", "/Utils/Footnotes/");
	PlannerErrorTest().Prepare();
	CheckFootingPlanner();
	LOG = new RageLog; LOG->SetLogToDisk(false);
	MESSAGEMAN = new MessageManager;
	PREFSMAN = new PrefsManager;
	GAMEMAN = new GameManager;
	RageFile metrics;
	assert(metrics.Open("/Themes/test/metrics.ini", RageFile::WRITE));
	metrics.Write("[Global]\nFallbackTheme=\n[Common]\nImageCache=\"\"\n");
	metrics.Close();
	auto* theme = new TestTheme;
	theme->Load();
	CommonMetrics::IMAGES_TO_CACHE.Read();

	// Block-sized audio timestamps can repeat. A prolonged stall must still
	// run at the selected rate, and the first new timestamp must restore sync.
	FootnotesPlaybackClock clock(-.5f);
	assert(clock.Update(-.5f, .125f, 1.5f) == -.5f);
	assert(clock.Update(-.25f, .125f, 1.5f) == -.25f);
	assert(clock.Update(-.25f, .5f, 1.5f) == -.25f);
	assert(clock.Update(-.25f, .25f, 1.5f) == .125f);
	assert(clock.Update(.0625f, .125f, 1.5f) == .0625f);
	assert(clock.Update(.25f, .125f, 1.5f) == .25f);

	RageSoundReader_Chain mix;
	const int key = mix.LoadSound(new Tone(24000));
	mix.AddSound(key, 0, 0);
	mix.AddSound(key, .15f, 0);
	mix.AddSound(mix.LoadSound(new Tone(16000)), .15f, 0);
	mix.Finish();
	assert(mix.GetLength() >= 249 && mix.GetLength() <= 251);
	for(int replay = 0; replay < 2; ++replay) {
		mix.SetPosition(0);
		float samples[64];
		assert(mix.Read(samples, 64) == 64);
		assert(*std::max_element(samples, samples+64) > .15f);
	}

	Song song;
	song.m_SongTiming.AddSegment(BPMSegment(0, 240));
	Steps steps(&song);
	steps.m_StepsType = StepsType_dance_single;
	steps.m_Timing.AddSegment(BPMSegment(0, 120)); // This chart overrides the song BPM.
	steps.m_Timing.AddSegment(StopSegment(BeatToNoteRow(2), 1));
	steps.m_Timing.AddSegment(FakeSegment(BeatToNoteRow(19), 2.f));
	NoteData notes;
	notes.SetNumTracks(4);
	notes.AddHoldNote(0, BeatToNoteRow(1), BeatToNoteRow(3.5f), TAP_ORIGINAL_HOLD_HEAD);
	notes.SetTapNote(3, BeatToNoteRow(2), TAP_ORIGINAL_TAP);
	notes.SetTapNote(1, BeatToNoteRow(6), TAP_ORIGINAL_TAP);
	notes.SetTapNote(2, BeatToNoteRow(20), TAP_ORIGINAL_TAP);
	steps.SetNoteData(notes);

	GAMESTATE = new GameState;
	GAMESTATE->m_pCurGame.Set(GAMEMAN->StringToGame("dance"));
	GAMESTATE->m_PlayMode.Set(PLAY_MODE_REGULAR);
	GAMESTATE->m_bSideIsJoined[PLAYER_2] = true;
	GAMESTATE->SetMasterPlayerNumber(PLAYER_2);
	GAMESTATE->m_pCurSong.Set(&song);
	GAMESTATE->m_pCurSteps[PLAYER_2].Set(&steps);
	assert(ScreenFootnotes::SelectedSteps() == &steps);

	// The lane uses the same resolved second as the dancer, even on repeated
	// timestamps, during a chart-only stop, and after rewinding for replay.
	PREFSMAN->m_fGlobalOffsetSeconds.Set(0);
	const auto& lane = GAMESTATE->m_pPlayerState[PLAYER_2]->m_Position;
	for(float second : {1.25f, 1.25f, .5f}) {
		GAMESTATE->UpdateSongPosition(second, song.m_SongTiming, RageZeroTimer, GameState::ExactSongPosition);
		assert(lane.m_fMusicSeconds == second);
		assert(lane.m_fSongBeat == (second == .5f ? 1.f : 2.f));
		assert(lane.m_bFreeze == (second == 1.25f));
		assert(GAMESTATE->m_Position.m_fSongBeat == 4 * second);
	}
	GAMESTATE->m_pCurSteps[PLAYER_2].Set(nullptr);
	assert(ScreenFootnotes::SelectedSteps() == nullptr);

	PREFSMAN->m_fGlobalOffsetSeconds.Set(.125f);
	FootnotesDancer dancer;
	dancer.Start(steps, 1, 0);
	dancer.Close(); // Back during planning.
	dancer.Start(steps, 1, 0);
	auto waitForDancer = [&] {
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
		while(dancer.Poll() == FootnotesDancer::Loading && std::chrono::steady_clock::now() < deadline)
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		assert(dancer.Poll() == FootnotesDancer::Ready);
	};
	waitForDancer();
	assert(dancer.FirstStepTime() == .375f);
	assert(dancer.StartTime() == -.625f);
	assert(dancer.RestTime() > 4 && dancer.RestTime() < 6.5f);
	assert(dancer.Sample(1.5f));
	assert(dancer.Sample(dancer.RestTime()));
	assert(dancer.Warning().empty());
	dancer.Close();

	// The count-in follows the first playable panel after the opening mine and fake.
	NoteData late;
	late.SetNumTracks(4);
	late.SetTapNote(2, BeatToNoteRow(1), TAP_ORIGINAL_MINE);
	late.SetTapNote(0, BeatToNoteRow(20), TAP_ORIGINAL_TAP);
	late.SetTapNote(3, BeatToNoteRow(32), TAP_ORIGINAL_TAP);
	// Two jumps one chart row apart force a fast step regardless of the chosen feet.
	const int jump = BeatToNoteRow(34);
	late.SetTapNote(0, jump, TAP_ORIGINAL_TAP);
	late.SetTapNote(3, jump, TAP_ORIGINAL_TAP);
	late.SetTapNote(1, jump + 1, TAP_ORIGINAL_TAP);
	late.SetTapNote(2, jump + 1, TAP_ORIGINAL_TAP);
	steps.SetNoteData(late);
	dancer.Start(steps, 1.5f, 30);
	waitForDancer();
	const float first = 16.f + 1.f - 1.5f * .125f; // 32 beats, a stop, and the calibrated offset.
	assert(dancer.FirstStepTime() == first);
	assert(dancer.StartTime() == first - 1.5f);
	assert(dancer.Sample(dancer.StartTime()));
	assert(dancer.Warning().empty());
	assert(dancer.Sample(dancer.FirstStepTime()));
	const float jumpSecond = steps.GetTimingData()->GetElapsedTimeFromBeatNoOffset(NoteRowToBeat(jump + 1));
	assert(dancer.Sample(jumpSecond - 1.5f * .125f));
	assert(!dancer.Warning().empty());
	assert(dancer.Sample(dancer.RestTime()));
	assert(dancer.Warning().empty());
	dancer.Close();
	CheckPreviewPeak();
	CheckPadConversion();
	return 0;
}
