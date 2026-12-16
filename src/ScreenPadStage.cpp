#include "global.h"
#include "ScreenSplash.h"
#include "BitmapText.h"
#include "RageLog.h"
#include "ScreenDimensions.h"
#include "ThemeManager.h"
#include "GameState.h"
#include "PadChartConversion.h"
#include "LocalizedString.h"
#include "ScreenManager.h"
#include "Song.h"
#include "Steps.h"
#include <memory>

static LocalizedString VERIFYING_PAD_VERSION("ScreenPadStage", "VerifyingPadVersion");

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
		if(!job) return;
		if(!job->Done()) { UpdateProgress(); return; }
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
	void UpdateProgress()
	{
		const int percent = job->ProgressPercent();
		if(percent == lastPercent) return;
		lastPercent = percent;
		status.SetText(ssprintf(VERIFYING_PAD_VERSION.GetValue(), job->Rate(), percent));
	}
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
				status.SetName("PadConversionStatus");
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
			lastPercent = -1;
			UpdateProgress();
			status.SetVisible(true);
			LOG->Info("Verifying pad version at %.2fx...", rate);
			break;
		}
	}
	BitmapText status;
	int lastPercent = -1;
	PlayerNumber player = PLAYER_INVALID;
	Steps* selected = nullptr;
	std::unique_ptr<PadChartConversion> job;
	bool deferredPrepare = false, deferredAdvance = false;
};
REGISTER_SCREEN_CLASS(ScreenPadStage);
