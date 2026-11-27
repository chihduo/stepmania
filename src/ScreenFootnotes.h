#ifndef SCREEN_FOOTNOTES_H
#define SCREEN_FOOTNOTES_H

#include "ScreenWithMenuElements.h"
#include "BitmapText.h"
#include "FootnotesDancer.h"
#include "Quad.h"
#include "RageSound.h"

class Steps;
struct Style;
class FootnotesNoteField;

class FootnotesPlaybackClock
{
public:
	explicit FootnotesPlaybackClock(float start = 0): m_LastAudioSecond(start) {}
	float Update(float audioSecond, float delta, float rate);
private:
	float m_LastAudioSecond, m_StalledSeconds = 0;
};

class ScreenFootnotes : public ScreenWithMenuElements
{
public:
	static Steps* SelectedSteps();
	~ScreenFootnotes() override;
	void Init() override;
	void BeginScreen() override;
	void EndScreen() override;
	void HandleScreenMessage(const ScreenMessage message) override;
	void Update(float delta) override;
	bool InputShortcut(const InputEventPlus& input) override;
	bool Input(const InputEventPlus& input) override;
private:
	enum State { Preparing, Playing, Paused, Finished, Error };
	void Play();
	void Fail(const RString& message);
	void RefreshHelp();
	void ApplyLayout();
	void ToggleLayout();
	RectF m_SideNoteBounds, m_DancerBounds, m_LayoutButtonBounds;
	Quad m_Backdrop, m_DancerBackdrop, m_Header, m_Footer, m_CueBackdrop, m_Divider, m_LayoutButton;
	std::unique_ptr<FootnotesNoteField> m_Field;
	const Style* m_WheelStyle = nullptr;
	bool m_StyleChanged = false, m_WheelUsesStepTiming = true;
	float m_WheelSecond = 0;
	BitmapText m_Title, m_Chart, m_Cue, m_Warning, m_Help, m_LayoutLabel;
	FootnotesDancer m_Dancer;
	RageSound m_Music;
	FootnotesPlaybackClock m_Clock;
	State m_State = Preparing;
	float m_Rate = 1, m_DragX = 0, m_DragY = 0;
	bool m_Dragging = false, m_Leaving = false;
};
#endif
