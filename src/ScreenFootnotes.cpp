#include "global.h"
#include "ScreenFootnotes.h"
#include "Difficulty.h"
#include "GameSoundManager.h"
#include "GameState.h"
#include "InputEventPlus.h"
#include "PrefsManager.h"
#include "RageDisplay.h"
#include "RageLog.h"
#include "RageSoundManager.h"
#include "RageSoundReader_Chain.h"
#include "RageSoundReader_Extend.h"
#include "RageSoundReader_PitchChange.h"
#include "RageSoundReader_PostBuffering.h"
#include "RageSoundReader_ThreadedBuffer.h"
#include "NoteData.h"
#include "ScreenDimensions.h"
#include "ScreenManager.h"
#include "Song.h"
#include "Steps.h"
#include "ThemeManager.h"

REGISTER_SCREEN_CLASS(ScreenFootnotes);

namespace {
bool LoadChartAudio(Steps& steps, RageSound& music)
{
	const Song& song = *steps.m_pSong;
	vector<RString> tracks;
	if(!steps.GetMusicPath().empty()) tracks.push_back(steps.GetMusicPath());
	FOREACH_ENUM(InstrumentTrack, instrument)
		if(song.HasInstrumentTrack(instrument)) tracks.push_back(song.GetInstrumentTrackPath(instrument));

	if(song.m_vsKeysoundFile.empty() && tracks.size() == 1) {
		RageSoundLoadParams load;
		load.m_bSupportRateChanging = true;
		return music.Load(tracks.front(), false, &load);
	}

	// The demo performs all playable keys as well as the automatic background keys.
	// Use the same sound chain and chart timing as the game's keysound player.
	std::unique_ptr<RageSoundReader_Chain> mix(new RageSoundReader_Chain);
	mix->SetPreferredSampleRate(SOUNDMAN->GetDriverSampleRate());
	for(const auto& path: tracks) mix->AddSound(mix->LoadSound(path), 0, 0);
	if(!song.m_vsKeysoundFile.empty()) {
		NoteData notes;
		steps.GetNoteData(notes);
		const auto* timing = steps.GetTimingData();
		vector<int> loaded(song.m_vsKeysoundFile.size(), -2);
		FOREACH_NONEMPTY_ROW_ALL_TRACKS(notes, row) {
			for(int col = 0; col < notes.GetNumTracks(); ++col) {
				const auto& note = notes.GetTapNote(col, row);
				const int key = note.iKeysoundIndex;
				if(key < 0 || size_t(key) >= loaded.size()) continue;
				if(note.type != TapNoteType_AutoKeysound && (note.type == TapNoteType_Fake ||
					note.type == TapNoteType_Mine || !timing->IsJudgableAtRow(row))) continue;
				if(loaded[key] == -2)
					loaded[key] = mix->LoadSound(Song::GetSongAssetPath(song.m_vsKeysoundFile[key], song.GetSongDir()));
				mix->AddSound(loaded[key], timing->GetElapsedTimeFromBeatNoOffset(NoteRowToBeat(row)), 0);
			}
		}
	}
	if(!mix->GetNumSounds()) return false;
	mix->Finish();
	RageSoundReader* reader = new RageSoundReader_Extend(mix.release());
	reader = new RageSoundReader_ThreadedBuffer(reader);
	reader = new RageSoundReader_PostBuffering(reader);
	music.LoadSoundReader(new RageSoundReader_PitchChange(reader));
	return true;
}
}

float FootnotesPlaybackClock::Update(float audioSecond, float delta, float rate)
{
	if(std::isfinite(audioSecond) && audioSecond > m_LastAudioSecond) {
		m_LastAudioSecond = audioSecond;
		m_StalledSeconds = 0;
	} else {
		m_StalledSeconds += delta;
	}
	// Drivers report positions in blocks. Wait out normal buffering before
	// advancing visually, then follow the source again when audio advances.
	const float bufferAllowance = .5f;
	return m_LastAudioSecond + std::max(0.f, m_StalledSeconds - bufferAllowance) * rate;
}

Steps* ScreenFootnotes::SelectedSteps()
{
	const PlayerNumber pn = GAMESTATE->GetMasterPlayerNumber();
	if(GAMESTATE->IsCourseMode() || !GAMESTATE->m_pCurSong || pn == PLAYER_INVALID) return nullptr;
	Steps* steps = GAMESTATE->m_pCurSteps[pn];
	return steps && steps->m_pSong == GAMESTATE->m_pCurSong ? steps : nullptr;
}

void ScreenFootnotes::Init()
{
	ScreenWithMenuElements::Init();
	m_Backdrop.StretchTo(FullScreenRectF);
	m_Backdrop.SetDiffuse(RageColor(.05f, .08f, .12f, 1));
	m_Backdrop.SetDrawOrder(1000);
	AddChild(&m_Backdrop);
	m_Dancer.SetDrawOrder(1001);
	AddChild(&m_Dancer);
	auto label = [this](BitmapText& text, float y, float zoom, RageColor color) {
		text.LoadFromFont(THEME->GetPathF("Common", "Normal"));
		text.SetXY(SCREEN_CENTER_X, y);
		text.SetZoom(zoom);
		text.SetMaxWidth((SCREEN_WIDTH - 32) / zoom);
		text.SetDiffuse(color);
		text.SetShadowLength(1);
		text.SetDrawOrder(1002);
		AddChild(&text);
	};
	const RageColor white(1, 1, 1, 1), muted(.72f, .82f, .86f, 1);
	label(m_Title, SCREEN_TOP + 24, .85f, white);
	label(m_Chart, SCREEN_TOP + 47, .53f, muted);
	label(m_Cue, SCREEN_BOTTOM - 60, .7f, white);
	label(m_Warning, SCREEN_BOTTOM - 40, .52f, RageColor(1, .77f, .35f, 1));
	label(m_Help, SCREEN_BOTTOM - 16, .46f, muted);
	SortByDrawOrder();
}

void ScreenFootnotes::BeginScreen()
{
	ScreenWithMenuElements::BeginScreen();
	SOUND->StopMusic();
	m_Leaving = m_Dragging = false;
	m_State = Preparing;
	Steps* steps = SelectedSteps();
	if(!steps || !FootnotesDancer::Layout(*steps)) { Fail("Select a Dance or Pump single or double chart."); return; }
	m_Title.SetText(GAMESTATE->m_pCurSong->GetDisplayFullTitle());
	const RString difficulty = CustomDifficultyToLocalizedString(StepsToCustomDifficulty(steps));
	m_Chart.SetText(ssprintf("Footnotes   /   %s   /   %s %d", FootnotesDancer::Layout(*steps), difficulty.c_str(), steps->GetMeter())
		+ (steps->GetDifficulty() == Difficulty_Edit ? "   " + steps->GetDescription() : ""));
	if(!LoadChartAudio(*steps, m_Music)) { Fail("Could not open the music for this chart."); return; }
	m_Rate = GAMESTATE->m_SongOptions.GetCurrent().m_fMusicRate;
	m_Dancer.ResetCamera();
	m_Dancer.Start(*steps, m_Rate, m_Music.GetLengthSeconds());
	m_Cue.SetText("Planning the footwork...");
	m_Warning.SetText("");
	RefreshHelp();
}

void ScreenFootnotes::Play()
{
	RageSoundParams params;
	params.m_StartSecond = m_Dancer.StartTime();
	params.m_fSpeed = m_Rate;
	// Continue the hardware clock beyond EOF to cover late notes and the walk home.
	params.StopMode = RageSoundParams::M_CONTINUE;
	params.m_bIsCriticalSound = true;
	m_Clock = FootnotesPlaybackClock(params.m_StartSecond);
	m_Music.Play(false, &params);
	m_State = Playing;
	RefreshHelp();
}

void ScreenFootnotes::Fail(const RString& message)
{
	m_State = Error;
	m_Music.Stop();
	m_Cue.SetText(message);
	m_Warning.SetText("");
	LOG->Warn("Footnotes: %s", message.c_str());
	RefreshHelp();
}

void ScreenFootnotes::RefreshHelp()
{
	RString help = "Esc / Back returns";
	if(m_State != Error && m_State != Preparing) {
		const char* action = m_State == Finished ? "replays" : m_State == Paused ? "resumes" : "pauses";
		help = ssprintf("Start / Space %s     |     Drag to rotate     |     Wheel to zoom     |     Home resets     |     ", action) + help;
	}
	m_Help.SetText(help);
}

void ScreenFootnotes::Update(float delta)
{
	ScreenWithMenuElements::Update(delta);
	if(m_Leaving || m_State == Error) return;
	if(m_State == Preparing) {
		const auto status = m_Dancer.Poll();
		if(status == FootnotesDancer::Loading) return;
		if(status == FootnotesDancer::Failed) { Fail(m_Dancer.Error()); return; }
		LOG->Trace("Footnotes ready: %s (%s), %.2fx, %.2f seconds including return.",
			m_Title.GetText().c_str(), m_Chart.GetText().c_str(), m_Rate, m_Dancer.RestTime());
		Play();
	}
	if(m_Dragging) {
		const float x = INPUTFILTER->GetCursorX(), y = INPUTFILTER->GetCursorY();
		const auto mode = DISPLAY->GetActualVideoModeParams();
		m_Dancer.Orbit((m_DragX - x) * 5.f / std::max(1, mode.width),
			(y - m_DragY) * 3.f / std::max(1, mode.height));
		m_DragX = x; m_DragY = y;
	}
	if(m_State != Playing) return;
	const float second = m_Clock.Update(m_Music.GetPositionSeconds(), delta, m_Rate);
	const float end = m_Dancer.RestTime();
	if(!m_Dancer.Sample(std::min(second, end))) { Fail(m_Dancer.Error()); return; }
	const char* cue = second < m_Dancer.FirstStepTime() ? "Get ready" : m_Dancer.Coaching().c_str();
	if(m_Cue.GetText() != cue) m_Cue.SetText(cue);
	if(m_Warning.GetText() != m_Dancer.Warning()) m_Warning.SetText(m_Dancer.Warning());
	if(second >= end) {
		m_Music.Stop();
		m_State = Finished;
		RefreshHelp();
	}
}

bool ScreenFootnotes::InputShortcut(const InputEventPlus& input)
{
	// Let global volume, screenshots and display shortcuts reach the engine.
	const auto key = input.DeviceI.button;
	if(input.DeviceI.device == DEVICE_MOUSE || input.MenuI != GameButton_Invalid ||
		(input.DeviceI.device == DEVICE_KEYBOARD && (key == KEY_ESC || key == KEY_SPACE ||
		key == KEY_ENTER || key == KEY_HOME || key == KEY_F10))) return Input(input);
	return false;
}

bool ScreenFootnotes::Input(const InputEventPlus& input)
{
	const bool keyboard = input.DeviceI.device == DEVICE_KEYBOARD;
	const auto button = input.DeviceI.button;
	if(input.DeviceI.device == DEVICE_MOUSE && button == MOUSE_LEFT) {
		if(input.type == IET_FIRST_PRESS) {
			m_Dragging = true;
			m_DragX = INPUTFILTER->GetCursorX(); m_DragY = INPUTFILTER->GetCursorY();
		} else if(input.type == IET_RELEASE) m_Dragging = false;
		return true;
	}
	if(input.type != IET_FIRST_PRESS || m_Leaving) return true;
	if((keyboard && button == KEY_ESC) || input.MenuI == GAME_BUTTON_BACK) {
		m_Leaving = true;
		SCREENMAN->PopTopScreen(SM_None);
	} else if(input.DeviceI.device == DEVICE_MOUSE) {
		if(button == MOUSE_WHEELUP) m_Dancer.Zoom(1.15f);
		if(button == MOUSE_WHEELDOWN) m_Dancer.Zoom(1/1.15f);
	} else if(keyboard && button == KEY_HOME) m_Dancer.ResetCamera();
	else if((keyboard && (button == KEY_SPACE || button == KEY_ENTER)) || input.MenuI == GAME_BUTTON_START) {
		if(m_State == Finished) Play();
		else if(m_State == Playing || m_State == Paused) {
			const bool pause = m_State == Playing;
			if(!m_Music.IsPlaying() || m_Music.Pause(pause)) {
				m_State = pause ? Paused : Playing;
				RefreshHelp();
			}
		}
	}
	return true;
}

void ScreenFootnotes::EndScreen()
{
	m_Dragging = false;
	m_Music.Stop();
	m_Dancer.Close();
	ScreenWithMenuElements::EndScreen();
}
