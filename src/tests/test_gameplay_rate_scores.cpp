// Normal score recording after live rate changes, using real engine objects.
#include "global.h"
#include "GameState.h"
#include "GameManager.h"
#include "PlayerState.h"
#include "Profile.h"
#include "Preference.h"
// Configure an isolated persistent profile without loading a real player card.
#define private public
#include "ProfileManager.h"
#undef private
#include "CommonMetrics.h"
#include "CryptManager.h"
#include "LuaManager.h"
#include "PrefsManager.h"
#include "RageFile.h"
#include "RageFileManager.h"
#include "RageLog.h"
#include "RageThreads.h"
#include "Song.h"
#include "StageStats.h"
#include "StatsManager.h"
#include "Steps.h"
#include "ThemeManager.h"
#include "XmlFile.h"
#include "XmlFileUtil.h"
#include "arch/ArchHooks/ArchHooks.h"
#include <cassert>
#include <iostream>

class ScoreTestTheme : public ThemeManager
{
public:
	void Load() { LoadThemeMetrics("test", "en"); }
};

static StageStats Result(Song& song, Steps& steps, unsigned score)
{
	StageStats result;
	result.m_playMode = PLAY_MODE_REGULAR;
	result.m_vpPlayedSongs.push_back(&song);
	result.m_vpPossibleSongs.push_back(&song);
	auto& player = result.m_player[PLAYER_1];
	player.m_bJoined = true;
	player.m_pStyle = GAMESTATE->GetCurrentStyle(PLAYER_1);
	player.m_vpPossibleSteps.push_back(&steps);
	player.m_iStepsPlayed = 1;
	player.m_iScore = score;
	player.m_iTapNoteScores[TNS_W1] = 1;
	player.m_iActualDancePoints = player.m_iPossibleDancePoints = 100;
	// A failing grade at the end still saves a personal score.
	// Using one here avoids needing a graphical theme's grading metrics.
	player.m_bFailed = true;
	return result;
}

static void RoundTrip(Profile& profile, Song& song, Steps& steps, const char* path)
{
	std::unique_ptr<XNode> scores(profile.SaveSongScoresCreateNode());
	assert(XmlFileUtil::SaveToFile(scores.get(), path));
	XNode reloaded;
	assert(XmlFileUtil::LoadFromFileShowErrors(reloaded, path));
	Profile restored;
	restored.LoadSongScoresFromNode(&reloaded);
	const auto& before = profile.GetStepsHighScoreList(&song, &steps).vHighScores;
	const auto& after = restored.GetStepsHighScoreList(&song, &steps).vHighScores;
	assert(!before.empty() && after.size() == before.size());
	assert(restored.GetStepsNumTimesPlayed(&song, &steps) == profile.GetStepsNumTimesPlayed(&song, &steps));
	assert(after.front().GetScore() == before.front().GetScore());
	assert(after.front().GetGrade() == before.front().GetGrade());
	assert(!after.front().GetDisqualified());
}

static void Finish(StageStats& stage)
{
	stage.m_SongCompletion.state = StageStats::SongCompletion::ReachedEnd;
	StatsManager::RecordCompletedSong(stage);
}

static void TestSongCounts(Song& song, Steps& steps, Profile& personal, Profile& machine)
{
	auto check = [&](int plays) {
		for(const auto* profile : {&personal, &machine})
		{
			assert(profile->m_iNumTotalSongsPlayed == plays);
			assert(profile->GetStepsNumTimesPlayed(&song, &steps) == plays);
			assert(profile->m_iNumSongsPlayedByPlayMode[PLAY_MODE_REGULAR] == plays);
			assert(profile->m_iNumSongsPlayedByDifficulty[Difficulty_Easy] == plays);
			assert(profile->m_iNumSongsPlayedByMeter[3] == plays);
		}
	};
	auto uploads = [] {
		vector<RString> files;
		FILEMAN->GetDirListing("/Save/Upload/*.xml", files, false, true);
		return files;
	};
	PREFSMAN->m_DisableUploadDir.Set(false);
	auto partial = Result(song, steps, 9999);
	StatsManager::RecordCompletedSong(partial); // Early failure sends NotesEnded too.
	partial.FinalizeScores(false);
	StatsManager::CommitStatsToProfiles(&partial);
	check(0);
	assert(personal.GetStepsHighScoreList(&song, &steps).vHighScores.empty());
	assert(uploads().empty());

	auto finished = Result(song, steps, 50);
	Finish(finished);
	StatsManager::RecordCompletedSong(finished); // Repeated end notification.
	finished.FinalizeScores(false);
	StatsManager::CommitStatsToProfiles(&finished);
	check(1);
	assert(personal.GetStepsHighScoreList(&song, &steps).GetTopScore().GetScore() == 50);
	const auto files = uploads();
	assert(files.size() == 1);
	XNode xml;
	assert(XmlFileUtil::LoadFromFileShowErrors(xml, files.front()));
	auto recent = xml.GetChild("RecentSongScores");
	assert(recent && recent->GetChild("HighScoreForASongAndSteps"));

	// An unfinished retry must not displace the score or produce another log.
	partial.m_bGaveUp = true;
	partial.FinalizeScores(false);
	StatsManager::CommitStatsToProfiles(&partial);
	check(1);
	assert(uploads() == files);
	assert(personal.GetStepsHighScoreList(&song, &steps).GetTopScore().GetScore() == 50);

	auto demo = Result(song, steps, 101);
	GAMESTATE->m_bDemonstrationOrJukebox = true;
	Finish(demo);
	GAMESTATE->m_bDemonstrationOrJukebox = false;
	check(1);
}

static void TestCourseAndVersusCounts(Song& song, Steps& steps, Profile& personal, Profile& machine)
{
	Song skipped;
	skipped.SetSongDir("/Songs/Test/Skipped/");
	auto other = new Steps(&skipped);
	other->m_StepsType = StepsType_dance_single;
	other->SetDifficulty(Difficulty_Hard);
	other->SetMeter(8);
	skipped.AddSteps(other);

	int start = machine.m_iNumTotalSongsPlayed;
	auto course = Result(song, steps, 10);
	GAMESTATE->m_PlayMode.Set(PLAY_MODE_NONSTOP);
	course.m_playMode = PLAY_MODE_NONSTOP;
	Finish(course);
	// The next entry is abandoned without a stage commit.
	course.m_SongCompletion = {};
	GAMESTATE->m_pCurSong.Set(&skipped);
	GAMESTATE->m_pCurSteps[PLAYER_1].Set(other);
	StatsManager::RecordCompletedSong(course);
	for(const auto* profile : {&personal, &machine})
	{
		assert(profile->m_iNumTotalSongsPlayed == start + 1);
		assert(profile->m_iNumSongsPlayedByPlayMode[PLAY_MODE_NONSTOP] == 1);
		assert(profile->GetStepsNumTimesPlayed(&skipped, other) == 0);
		assert(profile->m_iNumSongsPlayedByDifficulty[Difficulty_Hard] == 0);
	}

	GAMESTATE->m_PlayMode.Set(PLAY_MODE_REGULAR);
	GAMESTATE->m_pCurSong.Set(&song);
	GAMESTATE->m_pCurSteps[PLAYER_1].Set(&steps);
	GAMESTATE->m_pCurSteps[PLAYER_2].Set(&steps);
	GAMESTATE->m_bSideIsJoined[PLAYER_2] = true;
	auto versus = GAMEMAN->GameAndStringToStyle(GAMESTATE->m_pCurGame, "versus");
	GAMESTATE->SetCurrentStyle(versus, PLAYER_1);
	auto both = Result(song, steps, 10);
	both.m_player[PLAYER_1].m_bFailed = false;
	both.m_player[PLAYER_2].m_pStyle = versus;
	int chart = machine.GetStepsNumTimesPlayed(&song, &steps);
	Finish(both);
	assert(machine.m_iNumTotalSongsPlayed == start + 2);
	assert(machine.GetStepsNumTimesPlayed(&song, &steps) == chart + 2);
	assert(personal.m_iNumTotalSongsPlayed == start + 2);

	auto one = both;
	one.m_SongCompletion = {};
	one.m_player[PLAYER_1].m_bFailed = true;
	PO_GROUP_ASSIGN(GAMESTATE->m_pPlayerState[PLAYER_1]->m_PlayerOptions, ModsLevel_Preferred, m_FailType, FailType_Immediate);
	Finish(one);
	assert(machine.m_iNumTotalSongsPlayed == start + 3);
	assert(machine.GetStepsNumTimesPlayed(&song, &steps) == chart + 3);
	assert(personal.m_iNumTotalSongsPlayed == start + 2);
	assert(!one.m_SongCompletion.player[PLAYER_1] && one.m_SongCompletion.player[PLAYER_2]);
	GAMESTATE->m_bSideIsJoined[PLAYER_2] = false;
	GAMESTATE->m_pCurSteps[PLAYER_2].Set(nullptr);
	GAMESTATE->SetCurrentStyle(GAMEMAN->GameAndStringToStyle(GAMESTATE->m_pCurGame, "single"), PLAYER_1);
	// Battery mode removes a dead player's notes even if the music continues.
	auto eliminated = Result(song, steps, 0);
	PO_GROUP_ASSIGN(GAMESTATE->m_pPlayerState[PLAYER_1]->m_PlayerOptions, ModsLevel_Preferred, m_LifeType, LifeType_Battery);
	PO_GROUP_ASSIGN(GAMESTATE->m_pPlayerState[PLAYER_1]->m_PlayerOptions, ModsLevel_Preferred, m_FailType, FailType_ImmediateContinue);
	Finish(eliminated);
	assert(!eliminated.m_SongCompletion.player[PLAYER_1]);
	assert(machine.m_iNumTotalSongsPlayed == start + 3 && personal.m_iNumTotalSongsPlayed == start + 2);
	PO_GROUP_ASSIGN(GAMESTATE->m_pPlayerState[PLAYER_1]->m_PlayerOptions, ModsLevel_Preferred, m_LifeType, LifeType_Bar);
	PO_GROUP_ASSIGN(GAMESTATE->m_pPlayerState[PLAYER_1]->m_PlayerOptions, ModsLevel_Preferred, m_FailType, FailType_EndOfSong);
}

int main(int argc, char** argv)
{
	assert(argc == 2);
	RageThreadRegister thread("Live rate score test");
	SetCommandlineArguments(argc, argv);
	HOOKS = ArchHooks::Create();
	HOOKS->Init();
	LUA = new LuaManager;
	FILEMAN = new RageFileManager(argv[0]);
	FILEMAN->Mount("dir", argv[1], "/");
	LOG = new RageLog;
	LOG->SetLogToDisk(false);
	MESSAGEMAN = new MessageManager;
	PREFSMAN = new PrefsManager;
	GAMESTATE = new GameState;
	GAMEMAN = new GameManager;
	GAMESTATE->m_pCurGame.Set(GAMEMAN->StringToGame("dance"));
	GAMESTATE->m_PlayMode.Set(PLAY_MODE_REGULAR);
	GAMESTATE->m_bMultiplayer = false;
	FOREACH_MultiPlayer(mp)
		GAMESTATE->m_MultiPlayerStatus[mp] = MultiPlayerStatus_NotJoined;
	GAMESTATE->m_bTemporaryEventMode = false;
	GAMESTATE->SetMasterPlayerNumber(PLAYER_1);
	GAMESTATE->m_bSideIsJoined[PLAYER_1] = true;
	GAMESTATE->SetCurrentStyle(GAMEMAN->GameAndStringToStyle(GAMESTATE->m_pCurGame, "single"), PLAYER_1);
	GAMESTATE->m_bFailTypeWasExplicitlySet = true;
	PO_GROUP_ASSIGN(GAMESTATE->m_pPlayerState[PLAYER_1]->m_PlayerOptions, ModsLevel_Preferred, m_FailType, FailType_EndOfSong);
	PREFSMAN->m_bDisqualification.Set(true);
	PREFSMAN->m_bEventMode.Set(false);
	CRYPTMAN = new CryptManager;
	PROFILEMAN = new ProfileManager;
	PROFILEMAN->m_sProfileDir[PLAYER_1] = "/Save/TestPlayer/";
	PROFILEMAN->m_bWasLoadedFromMemoryCard[PLAYER_1] = true;

	RageFile metrics;
	assert(metrics.Open("/Themes/test/metrics.ini", RageFile::WRITE));
	metrics.Write("[Global]\nFallbackTheme=\n[Common]\nImageCache=\"\"\n[RadarValues]\nWriteSimpleValues=true\nWriteComplexValues=true\n");
	metrics.Close();
	auto theme = new ScoreTestTheme;
	theme->Load();
	CommonMetrics::IMAGES_TO_CACHE.Read();
	RadarValues::WRITE_SIMPLE_VALIES.Read();
	RadarValues::WRITE_COMPLEX_VALIES.Read();

	Song song;
	song.SetSongDir("/Songs/Test/LiveRate/");
	Steps& steps = *new Steps(&song);
	steps.m_StepsType = StepsType_dance_single;
	steps.SetDifficulty(Difficulty_Easy);
	steps.SetMeter(3);
	song.AddSteps(&steps); // Song owns the fixture chart.
	GAMESTATE->m_pCurSong.Set(&song);
	GAMESTATE->m_pCurSteps[PLAYER_1].Set(&steps);
	auto personal = PROFILEMAN->GetProfile(PLAYER_1);
	auto machine = PROFILEMAN->GetMachineProfile();
	TestSongCounts(song, steps, *personal, *machine);
	TestCourseAndVersusCounts(song, steps, *personal, *machine);

	// Active overrides, reset-to-normal, and song-end cleanup all retain normal
	// personal saving. Higher scores must replace earlier normal scores.
	unsigned score = 100;
	for(float rate : {0.2f, 0.8f, 1.1f, 3.0f})
	for(int cleanup = 0; cleanup < 3; ++cleanup)
	{
		SongOptions options;
		options.Init();
		GAMESTATE->m_SongOptions.Assign(ModsLevel_Preferred, options);
		assert(GAMESTATE->SetGameplayRate(rate));
		if(cleanup == 1)
			assert(GAMESTATE->SetGameplayRate(1.0f));
		if(cleanup == 2)
			GAMESTATE->ResetGameplayRate();
		auto stage = Result(song, steps, ++score);
		Finish(stage);
		assert(!stage.m_player[PLAYER_1].IsDisqualified());
		stage.FinalizeScores(false);
		assert(stage.m_player[PLAYER_1].m_iPersonalHighScoreIndex == 0);
		assert(personal->GetStepsHighScoreList(&song, &steps).GetTopScore().GetScore() == score);
		assert(!stage.m_player[PLAYER_1].m_HighScore.GetDisqualified());
		GAMESTATE->ResetGameplayRate();
	}
	RoundTrip(*personal, song, steps, "/Save/TestPlayer/SongScores.xml");

	// Successful score insertion and recognition use the normal machine and
	// personal lists while a live override is active. Grade is fixture data.
	assert(GAMESTATE->SetGameplayRate(0.8f));
	auto passed = Result(song, steps, ++score);
	passed.m_player[PLAYER_1].m_bFailed = false;
	Finish(passed);
	HighScore highScore;
	highScore.SetName(RANKING_TO_FILL_IN_MARKER[PLAYER_1]);
	highScore.SetGrade(Grade_Tier01);
	highScore.SetScore(score);
	highScore.SetPercentDP(1.0f);
	PROFILEMAN->AddStepsScore(&song, &steps, PLAYER_1, highScore,
		passed.m_player[PLAYER_1].m_iPersonalHighScoreIndex,
		passed.m_player[PLAYER_1].m_iMachineHighScoreIndex);
	assert(passed.m_player[PLAYER_1].m_iPersonalHighScoreIndex == 0);
	assert(passed.m_player[PLAYER_1].m_iMachineHighScoreIndex == 0);
	assert(passed.PlayerHasHighScore(PLAYER_1));
	RoundTrip(*machine, song, steps, "/Save/MachineProfile/SongScores.xml");

	// Unrelated eligibility rules remain intact.
	for(int restriction = 0; restriction < 3; ++restriction)
	{
		auto blocked = Result(song, steps, 9999);
		Finish(blocked);
		SongOptions options;
		options.Init();
		options.m_bSaveScore = restriction != 0;
		GAMESTATE->m_SongOptions.Assign(ModsLevel_Preferred, options);
		GAMESTATE->ApplyGameplayRate();
		blocked.m_bUsedAutoplay = restriction == 1;
		blocked.m_player[PLAYER_1].m_bDisqualified = restriction == 2;
		blocked.FinalizeScores(false);
		assert(personal->GetStepsHighScoreList(&song, &steps).GetTopScore().GetScore() == score);
	}
	GAMESTATE->ResetGameplayRate();

	StageStats summary;
	summary.AddStats(passed);
	summary.AddStats(Result(song, steps, 1));
	assert(!summary.m_player[PLAYER_1].IsDisqualified());
	assert(!summary.m_bUsedAutoplay);
	assert(summary.m_player[PLAYER_1].m_iScore == score + 1);

	std::cout << "Song completion checks passed: partial attempts, dashboard history, "
		"course cancellation, two players, and duplicate end notifications.\n"
		<< "Live-rate score checks passed: normal personal recording, machine score "
		"insertion/recognition, XML round trips, reset/cleanup, eligibility, and aggregation.\n";
}
