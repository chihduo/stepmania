#ifndef FOOTNOTES_NOTE_FIELD_H
#define FOOTNOTES_NOTE_FIELD_H

#include "ActorFrame.h"
#include "AutoActor.h"
#include "NoteData.h"
#include "NoteField.h"
#include "PlayerState.h"

class Steps;

// A gameplay note field with its own note results. Only the preview clock advances it.
class FootnotesNoteField : public Actor
{
public:
	FootnotesNoteField(Steps& steps, PlayerNumber pn, const RectF& sideBounds);
	~FootnotesNoteField() override;
	void SetLayout(const RectF& bounds, bool dancerAbove);
	void Sample(float second, float delta, bool seeking = false);
	float PeakStart(float rate) const;
	static float DensestFourSeconds(const vector<float>& pressSeconds, float rate);
protected:
	void DrawPrimitives() override;
private:
	struct Event {
		float second;
		int row, column;
		bool release;
	};
	void ResetHits();
	void Apply(const Event& event, bool flash);

	TimingData& m_Timing;
	PlayerState m_Player;
	NoteData m_Notes;
	NoteField m_Field;
	ActorFrame m_Feedback;
	AutoActor m_Judgment, m_Combo;
	vector<Event> m_Events;
	vector<int> m_HeldRows;
	size_t m_NextEvent = 0;
	bool m_ComboPerRow;
	int m_ComboCount = 0, m_LastComboRow = -1;
	TapNoteScore m_Score;
	float m_StandardY, m_ReverseY; // Receptor offsets in the native note field.
	float m_Second = -FLT_MAX;
};
#endif
