// Headless regression for the shipped Assist choices and the engine flags they set.
#include "global.h"
#include "ActorUtil.h"
#include "Command.h"
#include "LuaManager.h"
#include "MessageManager.h"
#include "RageFileManager.h"
#include "RageLog.h"
#include "RageSoundReader_FileReader.h"
#include "RageThreads.h"
#include "RageUtil.h"
#include "SongOptions.h"
#include "ThemeManager.h"
#include "arch/ArchHooks/ArchHooks.h"
#include <cassert>
#include <cstdio>
#include <memory>

class AssistTestTheme : public ThemeManager
{
public:
	void Load() { LoadThemeMetrics("default", "en"); }
};

int main(int argc, char** argv)
{
	assert(argc == 2);
	RageThreadRegister thread("Gameplay Assist test");
	SetCommandlineArguments(argc, argv);
	HOOKS = ArchHooks::Create();
	HOOKS->Init();
	ActorUtil::InitFileTypeLists();
	LUA = new LuaManager;
	FILEMAN = new RageFileManager(argv[0]);
	FILEMAN->Mount("dir", argv[1], "/");
	FILEMAN->Mount("dir", Dirname(__FILE__) + "../../Themes", "/Themes");
	LOG = new RageLog;
	MESSAGEMAN = new MessageManager;
	auto theme = new AssistTestTheme;
	theme->Load();

	assert(THEME->GetMetric("ScreenOptionsMaster", "Assist") == "3;together;selectmultiple");
	const auto modArgs = [](const RString& metric) {
		const auto commands = ParseCommands(THEME->GetMetric("ScreenOptionsMaster", metric));
		assert(commands.v.at(0).GetName() == "mod");
		return join(",", commands.v[0].m_vsArgs.begin() + 1, commands.v[0].m_vsArgs.end());
	};
	const RString clear = modArgs("AssistDefault");
	const RString choices[] = {modArgs("Assist,1"), modArgs("Assist,2"), modArgs("Assist,3")};
	assert(THEME->GetString("OptionNames", "StepClick") == "Step Click");
	SongOptions so;
	assert(!so.m_bAssistStepClick);
	// Start each export from all-on to catch options that cannot be deselected.
	for(int mask = 0; mask < 8; ++mask)
	{
		so.FromString("clap,metronome,stepclick,1.5xmusic");
		so.FromString(clear);
		for(int i = 0; i < 3; ++i)
			if(mask & (1 << i)) so.FromString(choices[i]);
		assert(so.m_bAssistClap == bool(mask & 1));
		assert(so.m_bAssistMetronome == bool(mask & 2));
		assert(so.m_bAssistStepClick == bool(mask & 4));
		assert(so.m_fMusicRate == 1.5f);
		SongOptions saved;
		saved.FromString(so.GetString());
		assert(saved == so);
		saved.m_bAssistStepClick = !so.m_bAssistStepClick;
		assert(saved != so);
		saved.Approach(so, 0);
		assert(saved == so);
	}
	so.Init();
	assert(!so.m_bAssistStepClick);
	const RString click = THEME->GetPathS("GameplayAssist", "step click");
	assert(click != THEME->GetPathS("GameplayAssist", "clap"));
	RString error;
	std::unique_ptr<RageSoundReader_FileReader> sound(RageSoundReader_FileReader::OpenFile(click, error));
	assert(sound && sound->GetNumChannels() == 1 && sound->GetLength() <= 50);
	float attack[44]; // First millisecond of the bundled click.
	assert(sound->Read(attack, ARRAYLEN(attack)) == ARRAYLEN(attack));
	bool audible = false;
	for(float sample : attack) audible |= fabsf(sample) > .05f;
	assert(audible);
	std::puts("All eight Assist combinations, modifier round-trips and the click sample passed.");
}
