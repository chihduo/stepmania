#include "global.h"
#include "FootnotesDancer.h"
#include "Quad.h"
#include "NoteData.h"
#include "PrefsManager.h"
#include "RageDisplay.h"
#include "RageMath.h"
#include "RageThreads.h"
#include "RageUtil.h"
#include "ScreenDimensions.h"
#include "Steps.h"
#include "TimingData.h"
#include "../extern/quickjs/quickjs.h"
#include <atomic>
#include <thread>

namespace {
class Value
{
public:
	Value(JSContext* context, JSValue value): ctx(context), v(value) {}
	~Value() { JS_FreeValue(ctx, v); }
	Value(const Value&) = delete;
	Value& operator=(const Value&) = delete;
	JSContext* ctx;
	JSValue v;
};

RString ToString(JSContext* ctx, JSValueConst value)
{
	const char* str = JS_ToCString(ctx, value);
	if(!str) return "";
	RString result(str);
	JS_FreeCString(ctx, str);
	return result;
}

struct Vertex { float x, y, z, nx, ny, nz, r, g, b; };
struct Mesh {
	vector<Vertex> vertices;
	vector<uint32_t> indices;
	vector<RageSpriteVertex> projected;
};

// The array buffers contain only renderer data from the installed Footnotes bundle.
template<class T> bool ReadBuffer(JSContext* ctx, JSValueConst buffer, vector<T>& out)
{
	size_t bytes = 0;
	const uint8_t* data = JS_GetArrayBuffer(ctx, &bytes, buffer);
	if(!data || bytes == 0 || bytes % sizeof(T)) return false;
	out.resize(bytes / sizeof(T));
	memcpy(out.data(), data, bytes);
	return true;
}

const char* FootnoteType(const TapNote& note)
{
	switch(note.type) {
		case TapNoteType_Tap: case TapNoteType_Attack: return "Tap";
		case TapNoteType_HoldHead: return note.subType == TapNoteSubType_Roll ? "Roll" : "Hold";
		case TapNoteType_Lift: return "Lift";
		case TapNoteType_Mine: return "Mine";
		default: return nullptr;
	}
}
}

struct FootnotesDancer::Session
{
	NoteData notes;
	TimingData timing;
	RString layout, script, error, coaching, warning;
	float rate = 1, end = 0, offset = 0, rest = 0, firstStep = 0;
	std::atomic<bool> cancel{false}, complete{false};
	std::thread worker;
	JSRuntime* runtime = nullptr;
	JSContext* ctx = nullptr;
	JSValue sample = JS_UNDEFINED;
	vector<Mesh> meshes;
	vector<float> transforms;
	vector<RageSpriteVertex> triangles;

	~Session()
	{
		cancel = true;
		Join();
		if(ctx) { JS_FreeValue(ctx, sample); JS_FreeContext(ctx); }
		if(runtime) JS_FreeRuntime(runtime);
	}

	void Join()
	{
		if(worker.joinable()) {
			worker.join();
			// Move the detached interpreter from the planner thread to the game thread.
			if(runtime) JS_UpdateStackTop(runtime);
		}
	}

	static int Interrupt(JSContext*, void* p) { return static_cast<Session*>(p)->cancel.load(); }
	static JSValue ConvertTime(JSContext* ctx, JSValueConst, int argc, JSValueConst* argv, int toBeat)
	{
		auto* s = static_cast<Session*>(JS_GetContextOpaque(ctx));
		double value;
		if(argc != 1 || JS_ToFloat64(ctx, &value, argv[0])) return JS_EXCEPTION;
		return JS_NewFloat64(ctx, toBeat ? s->timing.GetBeatFromElapsedTimeNoOffset(float(value) + s->offset)
			: s->timing.GetElapsedTimeFromBeatNoOffset(float(value)) - s->offset);
	}

	bool Check(JSValueConst result)
	{
		if(!JS_IsException(result)) return true;
		Value exception(ctx, JS_GetException(ctx));
		error = ToString(ctx, exception.v);
		if(error.empty()) error = "Footnotes could not prepare this chart.";
		return false;
	}

	JSValue Chart()
	{
		JSValue chart = JS_NewObject(ctx);
		if(JS_IsException(chart)) return chart;
		JSValue entries = JS_NewArray(ctx);
		if(JS_IsException(entries) || JS_SetPropertyStr(ctx, chart, "notes", entries) < 0) {
			JS_FreeValue(ctx, chart);
			return JS_EXCEPTION;
		}
		JS_SetPropertyStr(ctx, chart, "layout", JS_NewString(ctx, layout.c_str()));
		JS_SetPropertyStr(ctx, chart, "rate", JS_NewFloat64(ctx, rate));
		JS_SetPropertyStr(ctx, chart, "end", JS_NewFloat64(ctx, end));
		unsigned count = 0;
		bool hasSteps = false;
		FOREACH_NONEMPTY_ROW_ALL_TRACKS(notes, row) {
			if(cancel) break;
			if(timing.IsWarpAtRow(row)) continue;
			const bool fake = timing.IsFakeAtRow(row);
			const double beat = double(row) / ROWS_PER_BEAT;
			const float second = timing.GetElapsedTimeFromBeatNoOffset(float(beat)) - offset;
			for(int col = 0; col < notes.GetNumTracks(); ++col) {
				const TapNote& n = notes.GetTapNote(col, row);
				const char* type = FootnoteType(n);
				if(!type || (fake && n.type != TapNoteType_Mine)) continue;
				JSValue note = JS_NewObject(ctx);
				if(JS_IsException(note)) { JS_FreeValue(ctx, chart); return note; }
				JS_SetPropertyStr(ctx, note, "beat", JS_NewFloat64(ctx, beat));
				JS_SetPropertyStr(ctx, note, "second", JS_NewFloat64(ctx, second));
				JS_SetPropertyStr(ctx, note, "col", JS_NewInt32(ctx, col));
				JS_SetPropertyStr(ctx, note, "type", JS_NewString(ctx, type));
				if(fake) JS_SetPropertyStr(ctx, note, "fake", JS_TRUE);
				if(n.type == TapNoteType_HoldHead)
					JS_SetPropertyStr(ctx, note, "hold", JS_NewFloat64(ctx, double(n.iDuration) / ROWS_PER_BEAT));
				if(!hasSteps && n.type != TapNoteType_Mine) {
					firstStep = second;
					hasSteps = true;
				}
				if(JS_SetPropertyUint32(ctx, entries, count++, note) < 0) {
					JS_FreeValue(ctx, chart);
					return JS_EXCEPTION;
				}
			}
		}
		if(!hasSteps) error = "This chart has no playable footwork.";
		return chart;
	}

	void Prepare()
	{
		runtime = JS_NewRuntime();
		if(!runtime) { error = "Could not start Footnotes."; return; }
		JS_SetMemoryLimit(runtime, 384u * 1024 * 1024);
		JS_SetMaxStackSize(runtime, 512 * 1024);
		JS_SetInterruptHandler(runtime, Interrupt, this);
		ctx = JS_NewContext(runtime);
		if(!ctx) { error = "Could not start the Footnotes planner."; return; }
		JS_SetContextOpaque(ctx, this);
		Value loaded(ctx, JS_Eval(ctx, script.data(), script.size(), "Footnotes/dancer.js", JS_EVAL_TYPE_GLOBAL));
		RString().swap(script);
		if(!Check(loaded.v) || cancel) return;
		Value global(ctx, JS_GetGlobalObject(ctx));
		Value api(ctx, JS_GetPropertyStr(ctx, global.v, "Footnotes"));
		Value prepare(ctx, JS_GetPropertyStr(ctx, api.v, "prepare"));
		timing.PrepareLookup();
		Value chart(ctx, Chart());
		if(!Check(chart.v) || !error.empty() || cancel) return;
		Value toSecond(ctx, JS_NewCFunctionMagic(ctx, ConvertTime, "secondsFromBeat", 1, JS_CFUNC_generic_magic, 0));
		Value toBeat(ctx, JS_NewCFunctionMagic(ctx, ConvertTime, "beatFromSeconds", 1, JS_CFUNC_generic_magic, 1));
		JSValueConst args[] = {chart.v, toSecond.v, toBeat.v};
		Value result(ctx, JS_Call(ctx, prepare.v, JS_UNDEFINED, 3, args));
		double restTime;
		if(!Check(result.v) || cancel) return;
		if(JS_ToFloat64(ctx, &restTime, result.v) || !std::isfinite(restTime)) {
			error = "The chart has no complete movement plan."; return;
		}
		rest = float(restTime);
		sample = JS_GetPropertyStr(ctx, api.v, "sample");
		Value geometry(ctx, JS_GetPropertyStr(ctx, api.v, "geometry"));
		Value list(ctx, JS_Call(ctx, geometry.v, JS_UNDEFINED, 0, nullptr));
		if(!Check(list.v) || cancel) return;
		int64_t count = 0;
		if(JS_GetLength(ctx, list.v, &count) || count <= 0) { error = "Footnotes returned no model."; return; }
		size_t triangleVertices = 0;
		for(int i = 0; i < count; ++i) {
			if(cancel) return;
			Value pair(ctx, JS_GetPropertyUint32(ctx, list.v, i));
			Value verts(ctx, JS_GetPropertyUint32(ctx, pair.v, 0));
			Value indices(ctx, JS_GetPropertyUint32(ctx, pair.v, 1));
			Mesh mesh;
			if(!ReadBuffer(ctx, verts.v, mesh.vertices) || !ReadBuffer(ctx, indices.v, mesh.indices)
				|| mesh.indices.size() % 3 || *std::max_element(mesh.indices.begin(), mesh.indices.end()) >= mesh.vertices.size()) {
				error = "Could not read the Footnotes dancer mesh."; return;
			}
			triangleVertices += mesh.indices.size();
			mesh.projected.resize(mesh.vertices.size());
			meshes.push_back(std::move(mesh));
		}
		triangles.reserve(triangleVertices);
		JS_RunGC(runtime);
	}

	bool Pose(float second)
	{
		Value time(ctx, JS_NewFloat64(ctx, second));
		Value frame(ctx, JS_Call(ctx, sample, JS_UNDEFINED, 1, &time.v));
		if(!Check(frame.v)) return false;
		Value buffer(ctx, JS_GetPropertyUint32(ctx, frame.v, 0));
		Value cue(ctx, JS_GetPropertyUint32(ctx, frame.v, 1));
		Value speed(ctx, JS_GetPropertyUint32(ctx, frame.v, 2));
		if(!ReadBuffer(ctx, buffer.v, transforms) || transforms.size() != meshes.size() * 20) {
			error = "Could not read the Footnotes pose."; return false;
		}
		coaching = ToString(ctx, cue.v);
		warning = ToString(ctx, speed.v);
		return true;
	}
};

FootnotesDancer::FootnotesDancer() { ResetCamera(); }
FootnotesDancer::~FootnotesDancer() = default;

const char* FootnotesDancer::Layout(const Steps& steps)
{
	switch(steps.m_StepsType) {
		case StepsType_dance_single: return "dance-single";
		case StepsType_dance_double: return "dance-double";
		case StepsType_pump_single: return "pump-single";
		case StepsType_pump_double: return "pump-double";
		default: return nullptr;
	}
}

void FootnotesDancer::Start(Steps& steps, float rate, float songEnd)
{
	m_Session.reset(new Session);
	auto* s = m_Session.get();
	const char* layout = Layout(steps);
	if(!layout || !GetFileContents("Data/Footnotes/dancer.js", s->script)) {
		s->error = layout ? "The installed Footnotes dancer data is missing." : "This pad layout is unsupported.";
		s->complete = true;
		return;
	}
	s->layout = layout;
	s->end = songEnd;
	s->rate = rate;
	s->offset = rate * PREFSMAN->m_fGlobalOffsetSeconds;
	s->timing = *steps.GetTimingData();
	steps.GetNoteData(s->notes);
	s->worker = std::thread([s]() {
		RageThreadRegister thread("Footnotes planner");
		s->Prepare();
		s->complete = true;
	});
}

void FootnotesDancer::Close() { m_Session.reset(); }
FootnotesDancer::Status FootnotesDancer::Poll()
{
	if(!m_Session->complete.load()) return Loading;
	m_Session->Join();
	return m_Session->error.empty() ? Ready : Failed;
}
bool FootnotesDancer::Sample(float second) { return m_Session->Pose(second); }
float FootnotesDancer::FirstStepTime() const { return m_Session->firstStep; }
float FootnotesDancer::StartTime() const
{
	// One real second to get ready, including charts with a pickup before the music.
	return FirstStepTime() - m_Session->rate;
}
float FootnotesDancer::RestTime() const { return m_Session->rest; }
const RString& FootnotesDancer::Error() const { return m_Session->error; }
const RString& FootnotesDancer::Coaching() const { return m_Session->coaching; }
const RString& FootnotesDancer::Warning() const { return m_Session->warning; }

void FootnotesDancer::SetViewport(const RectF& bounds)
{
	m_Viewport = bounds;
	// The note field has already been drawn. Mask its half of the depth buffer
	// so that even a close-up of the model cannot cover the arrows.
	m_LeftMask.reset(new Quad);
	m_LeftMask->StretchTo(RectF(SCREEN_LEFT, SCREEN_TOP, bounds.left, SCREEN_BOTTOM));
	m_LeftMask->SetZ(999);
	m_LeftMask->SetBlendMode(BLEND_NO_EFFECT);
	m_LeftMask->SetUseZBuffer(true);
}

void FootnotesDancer::ResetCamera() { m_Azimuth = 0; m_Elevation = PI / 4; m_Zoom = 1; }
void FootnotesDancer::Orbit(float azimuth, float elevation)
{
	m_Azimuth += azimuth;
	m_Elevation = clamp(m_Elevation + elevation, .06f, float(PI * 5 / 12));
}
void FootnotesDancer::Zoom(float factor) { m_Zoom = clamp(m_Zoom * factor, .55f, 3.f); }

void FootnotesDancer::DrawPrimitives()
{
	if(!m_LeftMask || !m_Session || !m_Session->complete || m_Session->transforms.empty()) return;
	auto& s = *m_Session;
	const float ca = cosf(m_Azimuth), sa = sinf(m_Azimuth);
	const float ce = cosf(m_Elevation), se = sinf(m_Elevation);
	const float scale = m_Zoom * std::min(m_Viewport.GetHeight() * .50f, (m_Viewport.GetWidth() - 16) / 2.25f);
	const float centerX = m_Viewport.GetCenterX(), centerY = m_Viewport.top + m_Viewport.GetHeight() * .72f;
	s.triangles.clear();
	for(size_t i = 0; i < s.meshes.size(); ++i) {
		Mesh& mesh = s.meshes[i];
		const float* m = &s.transforms[i * 20];
		// Inverse-transpose columns keep lighting stable when a limb stretches.
		const float nx[3] = {m[5]*m[10]-m[6]*m[9], m[6]*m[8]-m[4]*m[10], m[4]*m[9]-m[5]*m[8]};
		const float ny[3] = {m[9]*m[2]-m[10]*m[1], m[10]*m[0]-m[8]*m[2], m[8]*m[1]-m[9]*m[0]};
		const float nz[3] = {m[1]*m[6]-m[2]*m[5], m[2]*m[4]-m[0]*m[6], m[0]*m[5]-m[1]*m[4]};
		for(size_t j = 0; j < mesh.vertices.size(); ++j) {
			const Vertex& v = mesh.vertices[j];
			const float x = m[0]*v.x + m[4]*v.y + m[8]*v.z + m[12];
			const float y = m[1]*v.x + m[5]*v.y + m[9]*v.z + m[13];
			const float z = m[2]*v.x + m[6]*v.y + m[10]*v.z + m[14];
			const float along = sa*x + ca*z;
			auto& out = mesh.projected[j];
			out.p = RageVector3(centerX + scale*(ca*x - sa*z), centerY - scale*(ce*y - se*along), 100*(se*y + ce*along));
			const float lx = nx[0]*v.nx + ny[0]*v.ny + nz[0]*v.nz;
			const float ly = nx[1]*v.nx + ny[1]*v.ny + nz[1]*v.nz;
			const float lz = nx[2]*v.nx + ny[2]*v.ny + nz[2]*v.nz;
			const float length = sqrtf(lx*lx + ly*ly + lz*lz);
			const float light = .71f + .29f * std::max(0.f, (-.43f*lx+.77f*ly+.47f*lz) / std::max(length, .000001f));
			out.c = RageColor(v.r*m[16]*light, v.g*m[17]*light, v.b*m[18]*light, m[19]);
		}
		for(auto index: mesh.indices) s.triangles.push_back(mesh.projected[index]);
	}
	DISPLAY->CameraPushMatrix();
	DISPLAY->LoadMenuPerspective(0, SCREEN_WIDTH, SCREEN_HEIGHT, centerX, centerY);
	DISPLAY->SetZWrite(true);
	DISPLAY->ClearZBuffer();
	m_LeftMask->Draw();
	DISPLAY->SetZBias(0);
	DISPLAY->ClearAllTextures();
	DISPLAY->SetCullMode(CULL_NONE);
	DISPLAY->SetBlendMode(BLEND_NORMAL);
	DISPLAY->SetZTestMode(ZTEST_WRITE_ON_PASS);
	DISPLAY->SetZWrite(true);
	DISPLAY->DrawTriangles(s.triangles.data(), int(s.triangles.size()));
	DISPLAY->SetZWrite(false);
	DISPLAY->SetZTestMode(ZTEST_OFF);
	DISPLAY->CameraPopMatrix();
}
