#include "global.h"
#include "ScreenSplash.h"
#include "BitmapText.h"
#include "RageLog.h"
#include "ScreenDimensions.h"
#include "ThemeManager.h"
#include "GameState.h"
#include "PadChartConversion.h"
#include "ScreenManager.h"
#include "Song.h"
#include "Steps.h"
#include <memory>

// Options can change the song rate after the player leaves the wheel. Delay
// gameplay preloading until every selected pad version matches the stage rate.
class ScreenPadStage : public ScreenSplash
{
public:
	void BeginScreen() override
	{
		ScreenSplash::BeginScreen();
		CheckSelected();
	}
	void Update(float dt) override
	{
		ScreenSplash::Update(dt);
		if(!job || !job->Done()) return;
		Steps* result = job->Publish(*selected->padVersion.source);
		const RString error = job->error;
		job.reset();
		if(!result) {
			GAMESTATE->m_pCurSteps[player].Set(selected->padVersion.source);
			SCREENMAN->SystemMessage(error);
			SCREENMAN->SetNewScreen(GetPrevScreen());
			return;
		}
		GAMESTATE->m_pCurSteps[player].Set(result);
		CheckSelected();
		if(!job) {
			status.SetVisible(false);
			if(deferredPrepare) ScreenSplash::HandleScreenMessage(SM_DoneFadingIn);
			if(deferredAdvance) StartTransitioningScreen(SM_GoToNextScreen);
		}
	}
	void HandleScreenMessage(const ScreenMessage message) override
	{
		if(job) {
			if(message == SM_DoneFadingIn) { deferredPrepare = true; return; }
			if(message == SM_MenuTimer || message == SM_GoToNextScreen) { deferredAdvance = true; return; }
		}
		ScreenSplash::HandleScreenMessage(message);
	}
	bool MenuStart(const InputEventPlus& input) override { return job ? true : ScreenSplash::MenuStart(input); }
	bool MenuBack(const InputEventPlus& input) override { job.reset(); return ScreenSplash::MenuBack(input); }
private:
	void CheckSelected()
	{
		const float rate = GAMESTATE->m_SongOptions.GetPreferred().m_fMusicRate;
		FOREACH_HumanPlayer(pn) {
			Steps* s = GAMESTATE->m_pCurSteps[pn];
			if(!s || !s->padVersion.source || s->padVersion.Matches(rate)) continue;
			player = pn;
			selected = s;
			job.reset(new PadChartConversion);
			job->Begin(*s->padVersion.source, rate, s->padVersion.limits);
			if(!status.GetParent()) {
				status.LoadFromFont(THEME->GetPathF("Common", "Normal"));
				status.SetXY(SCREEN_CENTER_X, SCREEN_BOTTOM - 32);
				status.SetZoom(.78f);
				status.SetMaxWidth((SCREEN_WIDTH - 32) / .78f);
				status.SetStrokeColor(RageColor(0, 0, 0, 1));
				status.SetShadowLength(2);
				status.SetDrawOrder(1000);
				AddChild(&status);
				SortByDrawOrder();
			}
			const RString message = ssprintf("Verifying pad version at %.2fx...", rate);
			status.SetText(message + "   Back to cancel");
			status.SetVisible(true);
			LOG->Info("%s", message.c_str());
			break;
		}
	}
	BitmapText status;
	PlayerNumber player = PLAYER_INVALID;
	Steps* selected = nullptr;
	std::unique_ptr<PadChartConversion> job;
	bool deferredPrepare = false, deferredAdvance = false;
};
REGISTER_SCREEN_CLASS(ScreenPadStage);
