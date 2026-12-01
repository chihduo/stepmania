#include "global.h"
#include "ScreenFootnotes.h"
#include "FootnotesNoteField.h"
#include "GameManager.h"
#include "Style.h"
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
Preference<bool> g_DancerAboveArrows("FootnotesDancerAboveArrows", true);
constexpr float cameraZoomStep = 1.15f;

bool CursorIn(const RectF& bounds)
{
	const auto& mode = DISPLAY->GetActualVideoModeParams();
	const float x = INPUTFILTER->GetCursorX() * SCREEN_WIDTH / std::max(1, mode.windowWidth);
	const float y = INPUTFILTER->GetCursorY() * SCREEN_HEIGHT / std::max(1, mode.windowHeight);
	return x >= bounds.left && x < bounds.right && y >= bounds.top && y < bounds.bottom;
}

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

ScreenFootnotes::~ScreenFootnotes() = default;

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
	const float header = SCREEN_TOP + 54, footer = SCREEN_BOTTOM - 28;
	m_SideNoteBounds = RectF(SCREEN_LEFT, header, SCREEN_CENTER_X, footer);
	const float buttonWidth = std::min(166.f, SCREEN_WIDTH * .24f);
	m_LayoutButtonBounds = RectF(SCREEN_RIGHT - 10 - buttonWidth, SCREEN_TOP + 9, SCREEN_RIGHT - 10, header - 9);

	const RageColor fieldColor(.035f, .055f, .085f, 1), dancerColor(.05f, .08f, .12f, 1);
	auto panel = [this](Quad& quad, RageColor color, int order) {
		quad.SetDiffuse(color);
		quad.SetDrawOrder(order);
		AddChild(&quad);
	};
	panel(m_Backdrop, fieldColor, 1000);
	m_Backdrop.StretchTo(FullScreenRectF);
	panel(m_DancerBackdrop, dancerColor, 1002);
	m_Dancer.SetDrawOrder(1003);
	AddChild(&m_Dancer);
	panel(m_Header, fieldColor, 1004);
	m_Header.StretchTo(RectF(SCREEN_LEFT, SCREEN_TOP, SCREEN_RIGHT, header));
	panel(m_Footer, fieldColor, 1004);
	m_Footer.StretchTo(RectF(SCREEN_LEFT, footer, SCREEN_RIGHT, SCREEN_BOTTOM));
	panel(m_Divider, RageColor(.16f, .22f, .27f, 1), 1004);
	panel(m_LayoutButton, RageColor(.12f, .20f, .26f, 1), 1004);
	m_LayoutButton.StretchTo(m_LayoutButtonBounds);

	auto label = [this](BitmapText& text, float zoom, RageColor color) {
		text.LoadFromFont(THEME->GetPathF("Common", "Normal"));
		text.SetZoom(zoom);
		text.SetDiffuse(color);
		text.SetShadowLength(1);
		text.SetDrawOrder(1005);
		AddChild(&text);
	};
	const RageColor white(1, 1, 1, 1), muted(.72f, .82f, .86f, 1);
	// Keep the notice, centered song title, and layout button in separate columns.
	const float noticeColumn = std::min(320.f, .30f * SCREEN_WIDTH);
	const float titleWidth = SCREEN_WIDTH - 2 * (noticeColumn + 12);
	label(m_Title, .85f, white);
	m_Title.SetXY(SCREEN_CENTER_X, SCREEN_TOP + 20);
	m_Title.SetMaxWidth(titleWidth / m_Title.GetZoom());
	label(m_Chart, .53f, muted);
	m_Chart.SetXY(SCREEN_CENTER_X, SCREEN_TOP + 41);
	m_Chart.SetMaxWidth(titleWidth / m_Chart.GetZoom());
	label(m_Notice, .55f, RageColor(1, .77f, .35f, 1));
	m_Notice.SetHorizAlign(align_left);
	m_Notice.SetXY(SCREEN_LEFT + 12, (SCREEN_TOP + header) / 2);
	const float noticeWidth = (noticeColumn - 12) / m_Notice.GetZoom();
	m_Notice.SetWrapWidthPixels(int(noticeWidth));
	m_Notice.SetMaxWidth(noticeWidth);
	m_Notice.SetMaxHeight((header - SCREEN_TOP - 8) / m_Notice.GetZoom());
	label(m_Help, .60f, muted);
	m_Help.SetXY(SCREEN_CENTER_X, SCREEN_BOTTOM - 14);
	m_Help.SetMaxWidth((SCREEN_WIDTH - 24) / m_Help.GetZoom());
	label(m_LayoutLabel, .65f, white);
	m_LayoutLabel.SetXY(m_LayoutButtonBounds.GetCenterX(), m_LayoutButtonBounds.GetCenterY());
	m_LayoutLabel.SetMaxWidth((buttonWidth - 16) / m_LayoutLabel.GetZoom());
	ApplyLayout();
	SortByDrawOrder();
}

void ScreenFootnotes::ApplyLayout()
{
	const bool above = g_DancerAboveArrows.Get();
	RectF notes = m_SideNoteBounds;
	RectF dancer(notes.right, notes.top, SCREEN_RIGHT, notes.bottom);
	if(above) {
		dancer.left = SCREEN_LEFT;
		dancer.bottom = dancer.top + .38f * SCREEN_HEIGHT; // Footnotes practice layout.
		notes.top = dancer.bottom;
		notes.right = SCREEN_RIGHT;
		m_Divider.StretchTo(RectF(notes.left, notes.top - .5f, notes.right, notes.top + .5f));
	} else {
		m_Divider.StretchTo(RectF(notes.right - .5f, notes.top, notes.right + .5f, notes.bottom));
	}
	m_DancerBackdrop.StretchTo(dancer);
	m_DancerBounds = dancer;
	// Frame the stacked dancer one wheel increment closer. The full panel accepts mouse input.
	const float standardCameraHeight = dancer.GetHeight() - 46;
	RectF camera = dancer;
	camera.bottom = camera.top + std::min(dancer.GetHeight(), standardCameraHeight * (above ? cameraZoomStep : 1.f));
	m_Dancer.SetViewport(camera, notes);
	m_LayoutLabel.SetText(above ? "Show side by side   [L]" : "Stack above arrows   [L]");
	if(m_Field) m_Field->SetLayout(notes, above);
}

void ScreenFootnotes::ToggleLayout()
{
	m_Dragging = false;
	g_DancerAboveArrows.Set(!g_DancerAboveArrows.Get());
	ApplyLayout();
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
		+ (steps->GetDifficulty() == Difficulty_Edit ? "   " + steps->GetDisplayDescription() : ""));
	if(!LoadChartAudio(*steps, m_Music)) { Fail("Could not open the music for this chart."); return; }
	const PlayerNumber pn = GAMESTATE->GetMasterPlayerNumber();
	m_WheelStyle = GAMESTATE->GetCurrentStyle(pn);
	m_StyleChanged = !m_WheelStyle || m_WheelStyle->m_StepsType != steps->m_StepsType;
	if(m_StyleChanged) {
		// The wheel can highlight a double before it selects a style on Start.
		const Style* style = GAMEMAN->GetFirstCompatibleStyle(GAMESTATE->GetCurrentGame(),
			GAMESTATE->GetNumSidesJoined(), steps->m_StepsType);
		if(!style) { m_StyleChanged = false; Fail("This chart is unavailable for the current play style."); return; }
		GAMESTATE->SetCurrentStyle(style, pn);
	}
	m_WheelSecond = GAMESTATE->m_Position.m_fMusicSeconds;
	m_WheelUsesStepTiming = GAMESTATE->m_bIsUsingStepTiming;
	GAMESTATE->m_bIsUsingStepTiming = true;
	m_Field.reset(new FootnotesNoteField(*steps, pn, m_SideNoteBounds));
	m_Field->SetDrawOrder(1001);
	AddChild(m_Field.get());
	ApplyLayout();
	SortByDrawOrder();
	m_Rate = steps->padVersion.source ? steps->padVersion.rate : GAMESTATE->m_SongOptions.GetCurrent().m_fMusicRate;
	m_Dancer.ResetCamera();
	m_Dancer.Start(*steps, m_Rate, m_Music.GetLengthSeconds());
	m_Notice.SetText("Planning the footwork...");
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
	m_Notice.SetText(message);
	LOG->Warn("Footnotes: %s", message.c_str());
	RefreshHelp();
}

void ScreenFootnotes::RefreshHelp()
{
	RString help = "Esc / Back returns";
	if(m_State != Error && m_State != Preparing) {
		const char* action = m_State == Finished ? "replays" : m_State == Paused ? "resumes" : "pauses";
		help = ssprintf("Start / Space %s     |     Drag dancer to rotate     |     Wheel to zoom     |     Home resets     |     ", action) + help;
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
	const float audioSecond = m_Clock.Update(m_Music.GetPositionSeconds(), delta, m_Rate);
	GAMESTATE->UpdateSongPosition(audioSecond, GAMESTATE->m_pCurSong->m_SongTiming, RageZeroTimer, GameState::ExactSongPosition);
	// The gameplay arrows honor visual delay. Sample the pose and contact effects at that same time.
	const float second = GAMESTATE->m_Position.m_fMusicSecondsVisible;
	m_Field->Sample(second, delta);
	if(!m_Dancer.Sample(second)) { Fail(m_Dancer.Error()); return; }
	const char* notice = second < m_Dancer.FirstStepTime() ? "Get ready" : m_Dancer.Warning().c_str();
	if(m_Notice.GetText() != notice) m_Notice.SetText(notice);
	if(second >= m_Dancer.RestTime()) {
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
		key == KEY_ENTER || key == KEY_HOME || key == KEY_Cl || key == KEY_F10))) return Input(input);
	return false;
}

bool ScreenFootnotes::Input(const InputEventPlus& input)
{
	if(m_Leaving) return true;
	const bool keyboard = input.DeviceI.device == DEVICE_KEYBOARD;
	const bool mouse = input.DeviceI.device == DEVICE_MOUSE;
	const auto button = input.DeviceI.button;
	const bool overDancer = mouse && CursorIn(m_DancerBounds);
	if(mouse && button == MOUSE_LEFT) {
		if(input.type == IET_FIRST_PRESS) {
			if(CursorIn(m_LayoutButtonBounds)) ToggleLayout();
			else if(overDancer) {
				m_Dragging = true;
				m_DragX = INPUTFILTER->GetCursorX(); m_DragY = INPUTFILTER->GetCursorY();
			}
		} else if(input.type == IET_RELEASE) m_Dragging = false;
		return true;
	}
	if(input.type != IET_FIRST_PRESS) return true;
	if((keyboard && button == KEY_ESC) || input.MenuI == GAME_BUTTON_BACK) {
		m_Leaving = true;
		SCREENMAN->PopTopScreen(SM_None);
	} else if((keyboard && button == KEY_Cl) || input.MenuI == GAME_BUTTON_SELECT) {
		ToggleLayout();
	} else if(mouse) {
		if(overDancer && button == MOUSE_WHEELUP) m_Dancer.Zoom(cameraZoomStep);
		if(overDancer && button == MOUSE_WHEELDOWN) m_Dancer.Zoom(1 / cameraZoomStep);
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

void ScreenFootnotes::HandleScreenMessage(const ScreenMessage message)
{
	if(message == SM_GainFocus) SOUND->HandleSongTimer(false);
	else if(message == SM_LoseFocus) SOUND->HandleSongTimer(true);
	ScreenWithMenuElements::HandleScreenMessage(message);
}

void ScreenFootnotes::EndScreen()
{
	m_Dragging = false;
	m_Music.Stop();
	m_Dancer.Close();
	if(m_Field) {
		RemoveChild(m_Field.get());
		m_Field.reset();
		if(m_StyleChanged) GAMESTATE->SetCurrentStyle(m_WheelStyle, GAMESTATE->GetMasterPlayerNumber());
		GAMESTATE->m_bIsUsingStepTiming = m_WheelUsesStepTiming;
		if(GAMESTATE->m_pCurSong) GAMESTATE->UpdateSongPosition(m_WheelSecond, GAMESTATE->m_pCurSong->m_SongTiming, RageZeroTimer, GameState::ExactSongPosition);
	}
	ScreenWithMenuElements::EndScreen();
}
