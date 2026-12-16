#include "global.h"
#include "PadChartConversion.h"
#include "CryptManager.h"
#include "NoteDataUtil.h"
#include "PrefsManager.h"
#include "RageFile.h"
#include "RageFileManager.h"
#include "RageLog.h"
#include "RageUtil.h"
#include "ReplayData.h"
#include "Song.h"
#include "Steps.h"
#include <cmath>

namespace {
Preference<int> g_PadSustainedRate("PadConversionSustainedRate", PadChartLimits().sustained);
Preference<int> g_PadBurstRate("PadConversionBurstRate", PadChartLimits().burst);
Preference<bool> g_PadShowNormalRate("PadConversionShowNormalRate", false);

RString Digest(const RString& s) { return BinaryToHex(CryptManager::GetSHA256ForString(s)); }
// The progress and memory updates preserve the same chart edits. Keep the
// original chart and score IDs for both LF and CRLF bundles.
RString PadEngineDigest(const RString& script)
{
	const RString digest = Digest(script);
	if (digest == "63a8887c8455e98f461ffea2b47308611822e7bec2c8d77160fbd9ec9d6424b3" ||
		digest == "d97dfa3e2294c62587be69d6da0e31e2fb4b7f38c950bb4578eab11e9b485b58")
		return "34b698204895993a6b33398fa973a27a0575d3c3098358b7d5e04679c2d2d90d";
	if (digest == "9eac3e295ecfee013a95189dbcb7aad74d496d371545f7e3dd91ce99108a7de7" ||
		digest == "48559095ea5666a5c978f1790f3204394ad549eed2db645ad99eae0dba7c9c17")
		return "6349ccd7fa718c5ff7efa0eb44ff919f51e77117d2c0aa69f3d78c05dd606af9";
	return digest;
}

constexpr int verifyStart = 85;
RString CachePath(const RString& key) { return "Cache/PadCharts/" + key + ".json"; }

RString SavedSongDir(const Song& song)
{
	return "Save/PadCharts/" + Digest(song.GetSongDir()) + "/";
}

RString SourcePrefix(const Steps& source)
{
	return DifficultyToString(source.GetDifficulty()) + "-" + Digest(source.GetDescription()).Left(20) + "-";
}

RString Fingerprint(const NoteData& notes, const TimingData& timing)
{
	RString sm;
	NoteDataUtil::GetSMNoteDataString(notes, sm);
	return ReplayData::Fingerprint(notes, timing) + Digest(sm);
}

bool ReadRecord(const RString& path, const RString& key, Json::Value& data)
{
	RString text;
	if(!GetFileContents(path, text) || text.size() < 65 || text[64] != '\n') return false;
	const RString payload = text.substr(65);
	Json::Reader reader;
	return text.substr(0,64) == Digest(key + payload) && reader.parse(payload, data) && data.isObject();
}

bool WriteRecord(const RString& path, const RString& key, const Json::Value& data, bool durable)
{
	const RString payload = Json::FastWriter().write(data);
	const RString text = Digest(key + payload) + "\n" + payload;
	RString saved;
	if(durable && FILEMAN->IsAFile(path) && GetFileContents(path, saved) && saved == text) return true;
	FILEMAN->CreateDir(Dirname(path));
	RageFile file;
	if(!file.Open(path, RageFile::WRITE | (durable ? RageFile::SLOW_FLUSH : 0)) ||
		file.Write(text) != int(text.size()) || file.Flush() == -1) return false;
	file.Close(); // Safe writes replace the destination on close.
	return !durable || (GetFileContents(path, saved) && saved == text);
}

RString RateLabel(float rate)
{
	const RString decimal = ssprintf("%.2f", rate);
	return StringToFloat(decimal) == rate ? decimal : ssprintf("%.9g", rate);
}

RString SavedFilename(const RString& prefix, const RString& key, float rate, PadChartLimits limits)
{
	return prefix + ssprintf("R%s-S%d-B%d-", RateLabel(rate).c_str(), limits.sustained, limits.burst) + key + ".json";
}

bool IntegerProperty(JSContext* ctx, JSValueConst object, const char* key, int& out)
{
	FootnotesValue value(ctx, JS_GetPropertyStr(ctx, object, key));
	return JS_IsNumber(value.v) && JS_ToInt32(ctx, &out, value.v) == 0 && out >= 0;
}
}

RString Steps::PadVersion::ChartName(const RString& sourceLabel) const
{
	RString name = ssprintf("%s - S%d B%d", sourceLabel.c_str(), limits.sustained, limits.burst);
	if (rate != 1.0f || g_PadShowNormalRate.Get())
		name += " " + RateLabel(rate) + "x";
	return name;
}

PadChartLimits PadChartLimits::Current()
{
	PadChartLimits limits;
	limits.sustained = std::max(1, std::min(10, g_PadSustainedRate.Get()));
	limits.burst = std::max(1, std::min(10, g_PadBurstRate.Get()));
	return limits;
}

void PadChartConversion::Begin(Steps& source, float musicRate, PadChartLimits requested)
{
	limits = requested;
	Start(source, source.m_StepsType == StepsType_dance_single ? "dance-single" : nullptr,
		musicRate, source.m_pSong->m_fMusicLengthSeconds);
}

bool PadChartConversion::Apply(const vector<Edit>& edits, NoteData& output) const
{
	output = notes;
	int lastRow = -1, lastCol = -1;
	for(const auto& edit : edits) {
		if(edit.row < 0 || edit.row < lastRow || (edit.row == lastRow && edit.from <= lastCol) ||
			edit.from < 0 || edit.from >= 4 || edit.to < -1 || edit.to >= 4) return false;
		const TapNote& n = notes.GetTapNote(edit.from, edit.row);
		if(n.type == TapNoteType_Empty || (edit.to < 0 && (n.iKeysoundIndex >= 0 || n.type == TapNoteType_Attack)))
			return false;
		output.SetTapNote(edit.from, edit.row, TAP_EMPTY);
		lastRow = edit.row;
		lastCol = edit.from;
	}
	for(const auto& edit : edits) {
		if(edit.to < 0) continue;
		if(output.GetTapNote(edit.to, edit.row).type != TapNoteType_Empty) return false;
		TapNote note = notes.GetTapNote(edit.from, edit.row);
		if(edit.normalize) {
			if(note.type == TapNoteType_Lift) note.type = TapNoteType_Tap;
			else if(note.type == TapNoteType_HoldHead && note.subType == TapNoteSubType_Roll) note.subType = TapNoteSubType_Hold;
			else return false;
		}
		output.SetTapNote(edit.to, edit.row, note);
	}
	return true;
}

bool PadChartConversion::LoadCache()
{
	const RString path = CachePath(key);
	return FILEMAN->IsAFile(path) && ReadRecord(path, key, arrangement) && ApplyArrangement(arrangement);
}

bool PadChartConversion::ApplyArrangement(const Json::Value& data)
{
	if(!data.isObject() || !data["edits"].isArray()) return false;
	for(const char* field : {"total","unchanged","changed","dropped","peakSecond","peakFourSeconds"})
		if(!data[field].isInt() || data[field].asInt() < 0) return false;
	total = data["total"].asInt(); unchanged = data["unchanged"].asInt();
	changed = data["changed"].asInt(); dropped = data["dropped"].asInt();
	peakSecond = data["peakSecond"].asInt(); peakFourSeconds = data["peakFourSeconds"].asInt();
	if(!limits.AllowsPeaks(peakSecond, peakFourSeconds)) return false;
	if(!total || int64_t(unchanged) + changed + dropped != total) return false;
	vector<Edit> edits;
	for(const auto& e : data["edits"]) {
		if(!e.isArray() || e.size()!=4 || !e[0].isInt() || !e[1].isInt() || !e[2].isInt() || !e[3].isBool()) return false;
		edits.push_back({e[0].asInt(), e[1].asInt(), e[2].asInt(), e[3].asBool()});
	}
	NoteData output;
	if(!Apply(edits, output)) return false;
	notes = output;
	return true;
}

void PadChartConversion::SaveCache(const vector<Edit>& edits)
{
	arrangement = Json::Value(Json::objectValue);
	Json::Value& data = arrangement;
	Json::Value list(Json::arrayValue);
	for(const auto& e : edits) {
		Json::Value v(Json::arrayValue);
		v.append(e.row); v.append(e.from); v.append(e.to); v.append(e.normalize);
		list.append(v);
	}
	data["total"]=total; data["unchanged"]=unchanged; data["changed"]=changed; data["dropped"]=dropped;
	data["peakSecond"] = peakSecond; data["peakFourSeconds"] = peakFourSeconds;
	data["edits"]=list;
	WriteRecord(CachePath(key), key, data, false);
}

JSValue PadChartConversion::ReportProgress(JSContext* ctx, JSValueConst, int argc, JSValueConst* argv, int finalCheck)
{
	double fraction;
	if (argc < 1) return JS_ThrowTypeError(ctx, "A progress fraction is required.");
	if (JS_ToFloat64(ctx, &fraction, argv[0])) return JS_EXCEPTION;
	if (!std::isfinite(fraction)) return JS_UNDEFINED;
	auto* job = static_cast<PadChartConversion*>(static_cast<FootnotesEngine*>(JS_GetContextOpaque(ctx)));
	const int from = finalCheck ? verifyStart : 1, to = finalCheck ? 98 : verifyStart - 1;
	const int percent = from + int(std::max(0.0, std::min(1.0, fraction)) * (to - from));
	if (percent > job->ProgressPercent()) job->progress.store(percent, std::memory_order_relaxed);
	return JS_UNDEFINED;
}

void PadChartConversion::Prepare()
{
	// Include keysounds/attacks, split timing, the repair rules and the calibrated
	// rate. Increment the format tag when native materialization semantics change.
	sourceFingerprint = Fingerprint(notes, timing);
	key = Digest("pad-v3/" + layout + ssprintf("/%.9g/%.9g/%d/%d/", rate, offset, limits.sustained, limits.burst) +
		PadEngineDigest(script) + sourceFingerprint);
	if(cancel) return;
	if(LoadCache()) { progress = 99; return; }
	if(!Open()) return;
	FootnotesValue options(ctx, JS_NewObject(ctx));
	FootnotesValue bounds(ctx, JS_NewObject(ctx));
	if(!Check(options.v) || !Check(bounds.v) ||
		JS_SetPropertyStr(ctx, bounds.v, "sustained", JS_NewInt32(ctx, limits.sustained)) < 0 ||
		JS_SetPropertyStr(ctx, bounds.v, "burst", JS_NewInt32(ctx, limits.burst)) < 0 ||
		JS_SetPropertyStr(ctx, options.v, "countOriginalFast", JS_FALSE) < 0 ||
		JS_SetPropertyStr(ctx, options.v, "limits", JS_DupValue(ctx, bounds.v)) < 0) {
		error = "Could not initialize the pad press limits."; return;
	}
	auto run = [&](const char* method, bool finalCheck) {
		progress = finalCheck ? verifyStart : 1;
		JSValue callback = JS_NewCFunctionMagic(ctx, ReportProgress, "onProgress", 1, JS_CFUNC_generic_magic, finalCheck);
		if (JS_IsException(callback) || JS_SetPropertyStr(ctx, options.v, "onProgress", callback) < 0)
			return JS_EXCEPTION;
		return Call(method, options.v);
	};
	FootnotesValue result(ctx, run("convertPad", false));
	if(!Check(result.v) || cancel) return;
	FootnotesValue stats(ctx, JS_GetPropertyStr(ctx, result.v, "stats"));
	FootnotesValue assignment(ctx, JS_GetPropertyStr(ctx, result.v, "assignment"));
	int64_t count = 0;
	if(JS_GetLength(ctx, assignment.v, &count) || count != int64_t(addresses.size()) ||
		!IntegerProperty(ctx,stats.v,"total",total) || !IntegerProperty(ctx,stats.v,"kept",unchanged) ||
		!IntegerProperty(ctx,stats.v,"changed",changed) || !IntegerProperty(ctx,stats.v,"dropped",dropped) ||
		int64_t(unchanged) + changed + dropped != total || total == 0) {
		error = "The pad converter returned an incomplete arrangement."; return;
	}
	FootnotesValue normalized(ctx, JS_GetPropertyStr(ctx, result.v, "normalized"));
	int64_t normalizedCount;
	if(JS_GetLength(ctx, normalized.v, &normalizedCount) || normalizedCount < 0 || normalizedCount > count) {
		error = "Invalid pad note types."; return;
	}
	vector<bool> normalize(addresses.size(), false);
	for(int64_t i = 0; i < normalizedCount; ++i) {
		FootnotesValue value(ctx, JS_GetPropertyUint32(ctx, normalized.v, unsigned(i)));
		int id;
		if(!JS_IsNumber(value.v) || JS_ToInt32(ctx, &id, value.v) || id < 0 || id >= count || normalize[id]) {
			error = "Invalid pad note type change."; return;
		}
		normalize[id] = true;
	}
	vector<Edit> edits;
	for(size_t i = 0; i < addresses.size(); ++i) {
		FootnotesValue value(ctx, JS_GetPropertyUint32(ctx, assignment.v, unsigned(i)));
		int col;
		if(!JS_IsNumber(value.v) || JS_ToInt32(ctx, &col, value.v)) { error = "Invalid pad assignment."; return; }
		if(col != addresses[i].col || normalize[i]) edits.push_back({addresses[i].row, addresses[i].col, col, normalize[i]});
	}
	NoteData output;
	if(!Apply(edits, output)) { error = "The pad edits conflict with another chart event."; return; }
	notes = output;
	// Re-read the exact NoteData gameplay will receive. This also checks native
	// note reconstruction and any events that were preserved outside the search.
	FootnotesValue checked(ctx, run("checkPadChart", true));
	if(!Check(checked.v) || cancel) return;
	FootnotesValue valid(ctx, JS_GetPropertyStr(ctx, checked.v, "valid"));
	FootnotesValue density(ctx, JS_GetPropertyStr(ctx, checked.v, "density"));
	if(!JS_IsBool(valid.v) || !JS_ToBool(ctx, valid.v) ||
		!IntegerProperty(ctx, density.v, "peakSecond", peakSecond) ||
		!IntegerProperty(ctx, density.v, "peakFourSeconds", peakFourSeconds) ||
		!limits.AllowsPeaks(peakSecond, peakFourSeconds)) {
		error = "The final pad chart failed movement or press-rate verification."; return;
	}
	SaveCache(edits);
	progress = 99;
}

Steps* PadChartConversion::Publish(Steps& source)
{
	if(!Done() || cancel) return nullptr;
	Join();
	if(!error.empty()) return nullptr;
	Json::Value data;
	data["format"] = 1;
	data["source"] = sourceFingerprint;
	data["rate"] = double(rate);
	data["sustained"] = limits.sustained;
	data["burst"] = limits.burst;
	data["arrangement"] = arrangement;
	const RString path = SavedSongDir(*source.m_pSong) + SavedFilename(SourcePrefix(source), key, rate, limits);
	if(!WriteRecord(path, key, data, true)) {
		error = "Could not save the generated chart in Save/PadCharts/.";
		return nullptr;
	}
	Steps* result = AddToSong(source, path);
	if (result) progress = 100;
	return result;
}

void PadChartConversion::RestoreSaved(Song& song)
{
	const RString dir = SavedSongDir(song);
	vector<RString> files;
	GetDirListing(dir + "*.json", files);
	if(files.empty()) return;
	// Adding an edit can reallocate the song's list.
	const auto singles = song.GetStepsByStepsType(StepsType_dance_single);
	for(Steps* source : singles) {
		if(source->padVersion.source) continue;
		const RString prefix = SourcePrefix(*source);
		NoteData original;
		RString fingerprint;
		for(const RString& file : files) {
			if(!BeginsWith(file, prefix)) continue;
			const RString id = GetFileNameWithoutExtension(file).Right(64);
			if(id.size() != 64 || id.find_first_not_of("0123456789abcdef") != RString::npos) continue;
			const bool listed = std::any_of(singles.begin(), singles.end(), [&](const Steps* other) {
				return other->padVersion.source == source && other->padVersion.key == id;
			});
			if(listed) continue;
			Json::Value data;
			if(!ReadRecord(dir + file, id, data) || !data["format"].isInt() || data["format"].asInt() != 1 ||
				!data["source"].isString() || !data["rate"].isNumeric() || !data["sustained"].isInt() || !data["burst"].isInt()) continue;
			PadChartConversion saved;
			saved.key = id;
			saved.rate = data["rate"].asFloat();
			saved.limits.sustained = data["sustained"].asInt();
			saved.limits.burst = data["burst"].asInt();
			if(!std::isfinite(saved.rate) || saved.rate <= 0 || saved.limits.sustained < 1 ||
				saved.limits.sustained > 10 || saved.limits.burst < 1 || saved.limits.burst > 10 ||
				file != SavedFilename(prefix, id, saved.rate, saved.limits)) continue;
			if(fingerprint.empty()) {
				source->GetNoteData(original);
				fingerprint = Fingerprint(original, *source->GetTimingData());
			}
			if(data["source"].asString() != fingerprint) continue;
			saved.notes = original;
			if(saved.ApplyArrangement(data["arrangement"])) saved.AddToSong(*source, dir + file);
		}
	}
}

bool PadChartConversion::DeleteSaved(Steps& version)
{
	if(!version.padVersion.source) return false;
	const auto& listed = version.m_pSong->GetStepsByStepsType(StepsType_dance_single);
	if(std::find(listed.begin(), listed.end(), &version) == listed.end()) return false;
	const RString& path = version.padVersion.savedPath;
	if(FILEMAN->DoesFileExist(path) && (!FILEMAN->IsAFile(path) || !FILEMAN->Remove(path))) return false;
	version.m_pSong->UnlistPadVersion(version);
	return true;
}

RString PadChartConversion::SourceLabel(const Steps& source)
{
	if(source.GetDifficulty() == Difficulty_Edit && !source.GetDescription().empty())
		return source.GetDescription();
	return DifficultyToString(source.GetDifficulty());
}

Steps* PadChartConversion::AddToSong(Steps& source, const RString& path) const
{
	Song& song = *source.m_pSong;
	for(auto* existing : song.GetStepsByStepsType(StepsType_dance_single))
		if(existing->padVersion.source == &source && existing->padVersion.key == key) return existing;
	auto* out = song.CreateSteps();
	out->m_StepsType = StepsType_dance_single;
	out->m_StepsTypeStr = "dance-single";
	out->m_Timing = source.m_Timing;
	out->SetMusicFile(source.GetMusicFile());
	out->m_Attacks = source.m_Attacks;
	out->m_sAttackString = source.m_sAttackString;
	out->SetCredit(source.GetCredit());
	out->SetDisplayBPM(source.GetDisplayBPM());
	out->SetMinBPM(source.GetMinBPM());
	out->SetMaxBPM(source.GetMaxBPM());
	out->SetNoteData(notes);
	const RString label = source.GetDifficulty() == Difficulty_Edit ? source.GetDescription() : DifficultyToString(source.GetDifficulty());
	out->SetChartName(SourceLabel(source));
	// Profiles use the Edit description below to identify scores from earlier versions.
	out->SetDifficultyAndDescription(Difficulty_Edit, ssprintf("Pad %.2fx [", rate) + key.substr(0,12) + "] " + label);
	out->CalculateRadarValues(song.m_fMusicLengthSeconds);
	out->SetMeter(std::max(1, int(std::lround(out->PredictMeter()))));
	out->padVersion.source = &source;
	out->padVersion.key = key;
	out->padVersion.savedPath = path;
	out->padVersion.rate = rate;
	out->padVersion.limits = limits;
	out->padVersion.peakSecond = peakSecond;
	out->padVersion.peakFourSeconds = peakFourSeconds;
	out->padVersion.retainedRows = total - dropped;
	out->padVersion.totalRows = total;
	out->padVersion.summary = ssprintf("Pad %.2fx | 0 fast beats | peak %d presses/1s, %d/4s | %d/%d rows retained (%d changed, %d dropped).",
		rate, peakSecond, peakFourSeconds, total-dropped, total, changed, dropped);
	song.AddSteps(out);
	LOG->Info("%s %s", song.GetDisplayFullTitle().c_str(), out->padVersion.summary.c_str());
	return out;
}
