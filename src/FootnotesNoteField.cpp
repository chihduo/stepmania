#include "global.h"
#include "FootnotesNoteField.h"
#include "ArrowEffects.h"
#include "Game.h"
#include "GameState.h"
#include "LuaManager.h"
#include "Player.h"
#include "ScreenDimensions.h"
#include "Sprite.h"
#include "Steps.h"
#include "Style.h"
#include "ThemeManager.h"

FootnotesNoteField::FootnotesNoteField(Steps& steps, PlayerNumber pn, const RectF& sideBounds):
	m_Timing(*steps.GetTimingData()), m_ComboPerRow(THEME->GetMetricB("Gameplay", "ComboIsPerRow"))
{
	const Style& style = *GAMESTATE->GetCurrentStyle(pn);
	m_Player.m_PlayerOptions = GAMESTATE->m_pPlayerState[pn]->m_PlayerOptions;
	m_Player.SetPlayerNumber(pn);
	m_Player.m_fReadBPM = Player::GetReadBPM(pn);
	m_Player.m_Position.Reset();
	m_Timing.PrepareLookup();

	NoteData original;
	steps.GetNoteData(original);
	style.GetTransformedNoteDataForStyle(pn, original, m_Notes);
	Player::CacheNoteFieldData(&m_Player, m_Notes);
	m_HeldRows.assign(m_Notes.GetNumTracks(), -1);
	for(auto it = m_Notes.GetTapNoteRangeAllTracks(0, MAX_NOTE_ROW); !it.IsAtEnd(); ++it) {
		const int row = it.Row(), col = it.Track();
		if(!m_Timing.IsJudgableAtRow(row)) continue;
		switch(it->type) {
			case TapNoteType_HoldHead:
				m_Events.push_back({m_Timing.GetElapsedTimeFromBeat(NoteRowToBeat(row + it->iDuration)), row, col, true});
				break;
			case TapNoteType_Tap: case TapNoteType_Lift: case TapNoteType_Attack: break;
			default: continue;
		}
		m_Events.push_back({m_Timing.GetElapsedTimeFromBeat(NoteRowToBeat(row)), row, col, false});
	}
	std::stable_sort(m_Events.begin(), m_Events.end(), [](const Event& a, const Event& b) {
		if(a.second != b.second) return a.second < b.second;
		if(a.row != b.row) return a.row < b.row; // End an older hold before the next head.
		return a.release < b.release;
	});

	// Load the skin once at the side-by-side geometry. Moving this live field
	// between panes preserves receptor animations, held notes and judgments.
	const float sideZoom = std::min(1.f, (sideBounds.GetWidth() - 20) / style.GetWidth(pn));
	const float heightScale = sideBounds.GetHeight() / (SCREEN_HEIGHT * sideZoom);
	m_StandardY = THEME->GetMetricF("Player", "ReceptorArrowsYStandard") * heightScale;
	m_ReverseY = THEME->GetMetricF("Player", "ReceptorArrowsYReverse") * heightScale;
	m_Field.Init(&m_Player, m_ReverseY - m_StandardY, false);
	const int before = std::max(THEME->GetMetricI("Player", "DrawDistanceBeforeTargetsPixels"),
		int(std::ceil(sideBounds.GetHeight() / sideZoom)));
	m_Field.Load(&m_Notes, THEME->GetMetricI("Player", "DrawDistanceAfterTargetsPixels"), before);

	m_Score = GAMESTATE->GetCurrentGame()->MapTapNoteScore(TNS_W1);
	if(m_Score == TNS_W1 && !GAMESTATE->ShowW1()) m_Score = TNS_W2;
	LuaThreadVariable player("Player", LuaReference::Create(pn));
	LuaThreadVariable multiPlayer("MultiPlayer", LuaReference::Create(MultiPlayer_Invalid));
	m_Combo.Load(THEME->GetPathG("Player", "combo"));
	m_Judgment.Load(THEME->GetPathG("Judgment", "Normal"));
	if(auto* sprite = dynamic_cast<Sprite*>(&*m_Judgment)) {
		sprite->StopAnimating();
		const int frame = int(TNS_W1) - int(m_Score);
		sprite->SetState(std::min(sprite->GetNumStates() - 1, frame * (sprite->GetNumStates() == 12 ? 2 : 1)));
	}
	m_Judgment->AddCommand("Hit", THEME->GetMetricA("Judgment", "Judgment" + TapNoteScoreToString(m_Score) + "Command"));
	m_Judgment->SetVisible(false);
	m_Combo->SetY(40);
	m_Feedback.AddChild(m_Judgment);
	m_Feedback.AddChild(m_Combo);
	m_Feedback.PlayCommand("On");
}

FootnotesNoteField::~FootnotesNoteField()
{
	m_Timing.ReleaseLookup();
	// NoteField installs its options in ArrowEffects when updating and drawing.
	ArrowEffects::SetCurrentOptions(&GAMESTATE->m_pPlayerState[m_Player.m_PlayerNumber]->m_PlayerOptions.GetCurrent());
}

void FootnotesNoteField::SetLayout(const RectF& bounds, bool dancerAbove)
{
	const PlayerNumber pn = m_Player.m_PlayerNumber;
	const float laneWidth = GAMESTATE->GetCurrentStyle(pn)->GetWidth(pn);
	const float centerX = bounds.GetCenterX(), centerY = bounds.GetCenterY();
	const auto& options = m_Player.m_PlayerOptions.GetCurrent();
	bool allUp = true, allDown = true;
	for(int col = 0; col < m_Notes.GetNumTracks(); ++col) {
		const float reversed = options.GetReversePercentForColumn(col);
		allUp &= reversed < .5f;
		allDown &= reversed > .5f;
	}

	float zoom, fieldY, feedbackX, feedbackY, feedbackZoom;
	if(dancerAbove) {
		// Leave room beside the columns for feedback and below the pad for a full receptor.
		const float span = m_ReverseY - m_StandardY;
		zoom = std::min({1.f, bounds.GetWidth() * .66f / laneWidth,
			(bounds.GetHeight() - 24) / (fabsf(span) + ARROW_SIZE)});
		const float inset = 12 + ARROW_SIZE * zoom / 2;
		fieldY = feedbackY = centerY;
		if(allUp) {
			feedbackY = bounds.top + inset;
			fieldY = feedbackY + span * zoom / 2;
		} else if(allDown) {
			feedbackY = bounds.bottom - inset;
			fieldY = feedbackY - span * zoom / 2;
		}
		const float gutter = (bounds.GetWidth() - laneWidth * zoom) / 2;
		feedbackX = bounds.left + gutter / 2;
		feedbackZoom = std::min(zoom, (gutter - 12) / std::max(200.f, m_Judgment->GetUnzoomedWidth()));
	} else {
		zoom = std::min(1.f, (bounds.GetWidth() - 20) / laneWidth);
		fieldY = centerY + (m_StandardY + m_ReverseY) * zoom / 2;
		feedbackX = centerX;
		feedbackY = centerY;
		if(allUp) feedbackY = (bounds.top + centerY + m_StandardY * zoom) / 2;
		if(allDown) feedbackY = (bounds.bottom + centerY + m_ReverseY * zoom) / 2;
		feedbackZoom = zoom;
	}
	m_Field.SetXY(centerX, fieldY);
	m_Field.SetZoom(zoom);
	m_Feedback.SetXY(feedbackX, feedbackY - 20 * feedbackZoom);
	m_Feedback.SetZoom(feedbackZoom);
}

void FootnotesNoteField::ResetHits()
{
	for(size_t i = 0; i < m_NextEvent; ++i) {
		const auto& event = m_Events[i];
		auto& note = m_Notes.FindTapNote(event.column, event.row)->second;
		note.result = TapNoteResult();
		note.HoldResult = HoldNoteResult();
	}
	std::fill(m_HeldRows.begin(), m_HeldRows.end(), -1);
	m_NextEvent = 0;
	m_ComboCount = 0;
	m_LastComboRow = -1;
	m_Judgment->FinishTweening();
	m_Judgment->SetVisible(false);
}

void FootnotesNoteField::Apply(const Event& event, bool flash)
{
	auto& note = m_Notes.FindTapNote(event.column, event.row)->second;
	if(event.release) {
		note.HoldResult.bActive = note.HoldResult.bHeld = false;
		note.HoldResult.hns = HNS_Held;
		m_HeldRows[event.column] = -1;
		if(flash) m_Field.DidHoldNote(event.column, HNS_Held, false);
		return;
	}
	note.result.tns = m_Score;
	note.result.bHidden = true;
	if(note.type == TapNoteType_HoldHead) {
		m_HeldRows[event.column] = event.row;
		note.HoldResult.bActive = note.HoldResult.bHeld = true;
	}
	if(!m_ComboPerRow || event.row != m_LastComboRow)
		m_ComboCount += m_Timing.GetComboAtRow(event.row);
	m_LastComboRow = event.row;
	if(flash) {
		m_Field.Step(event.column, m_Score);
		m_Field.DidTapNote(event.column, m_Score, false);
		m_Judgment->FinishTweening();
		m_Judgment->SetVisible(true);
		m_Judgment->PlayCommand("Hit");
	}
}

float FootnotesNoteField::DensestFourSeconds(const vector<float>& pressSeconds, float rate)
{
	// Match the converter's half-open rolling window on the playback clock.
	// Strictly larger counts win so ties always jump to the earliest passage.
	size_t first = 0, best = 0;
	float start = 0;
	for(size_t last = 0; last < pressSeconds.size(); ++last) {
		while(first < last && (double(pressSeconds[last]) - pressSeconds[first]) / rate >= 4.0 - 1e-7)
			++first;
		if(last - first + 1 > best) {
			best = last - first + 1;
			start = pressSeconds[first];
		}
	}
	return start;
}

float FootnotesNoteField::PeakStart(float rate) const
{
	// Events are sorted by chart time, with one head per panel of a jump.
	vector<float> presses;
	for(const auto& event : m_Events)
		if(!event.release) presses.push_back(event.second);
	return DensestFourSeconds(presses, rate);
}

void FootnotesNoteField::Sample(float second, float delta, bool seeking)
{
	const int oldCombo = m_ComboCount;
	const bool rewound = seeking || second < m_Second;
	if(rewound) ResetHits();
	m_Second = second;
	m_Player.m_Position = GAMESTATE->m_pPlayerState[m_Player.m_PlayerNumber]->m_Position;
	ArrowEffects::Update();
	m_Field.Update(delta);
	m_Feedback.Update(delta);
	// Audio positions may advance by several frames at once. Flash recent hits
	// once, and silently rebuild older hits when seeking.
	const float flashWindow = std::max(.12f, delta) * GAMESTATE->m_SongOptions.GetCurrent().m_fMusicRate;
	while(m_NextEvent < m_Events.size() && m_Events[m_NextEvent].second <= second) {
		const auto& event = m_Events[m_NextEvent++];
		Apply(event, !rewound && second - event.second <= flashWindow);
	}
	const int row = BeatToNoteRowNotRounded(m_Player.m_Position.m_fSongBeatVisible);
	for(int col = 0; col < m_Notes.GetNumTracks(); ++col) {
		const int head = m_HeldRows[col];
		if(head < 0) continue;
		auto& note = m_Notes.FindTapNote(col, head)->second;
		note.HoldResult.iLastHeldRow = clamp(row, head, head + note.iDuration);
		m_Field.SetPressed(col);
	}
	if(m_ComboCount != oldCombo || rewound) {
		Message combo("Combo");
		combo.SetParam("Player", m_Player.m_PlayerNumber);
		combo.SetParam("Combo", m_ComboCount);
		m_Combo->HandleMessage(combo);
	}
}

void FootnotesNoteField::DrawPrimitives()
{
	if(m_Second == -FLT_MAX) return;
	m_Field.DrawBoardPrimitive();
	m_Field.Draw();
	m_Feedback.Draw();
}
