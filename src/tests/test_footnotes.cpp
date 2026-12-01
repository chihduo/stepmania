// Headless checks for the game-facing dancer and the audio chain used by keyed charts.
#include "global.h"
#include "FootnotesDancer.h"
#include "FootnotesLandings.h"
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
	return 0;
}
