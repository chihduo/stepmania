#include "global.h"
#include "FootnotesDancer.h"
#include "FootnotesEngine.h"
#include "Quad.h"
#include "RageDisplay.h"
#include "RageMath.h"
#include "RageUtil.h"
#include "ScreenDimensions.h"
#include "Steps.h"

namespace {
using Value = FootnotesValue;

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


}

struct FootnotesDancer::Session : FootnotesEngine
{
	using FootnotesEngine::firstStep;
	using FootnotesEngine::rate;
	RString warning;
	float rest = 0;
	JSValue sample = JS_UNDEFINED;
	vector<Mesh> meshes;
	vector<float> transforms;
	vector<RageSpriteVertex> triangles;

	~Session() override
	{
		Stop();
		if(ctx) JS_FreeValue(ctx, sample);
	}

	void Prepare() override
	{
		if(!Open()) return;
		Value result(ctx, Call("prepare"));
		double restTime;
		if(!Check(result.v) || cancel) return;
		if(JS_ToFloat64(ctx, &restTime, result.v) || !std::isfinite(restTime)) {
			error = "The chart has no complete movement plan."; return;
		}
		rest = float(restTime);
		Value global(ctx, JS_GetGlobalObject(ctx));
		Value api(ctx, JS_GetPropertyStr(ctx, global.v, "Footnotes"));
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
		Value speed(ctx, JS_GetPropertyUint32(ctx, frame.v, 2));
		if(!ReadBuffer(ctx, buffer.v, transforms) || transforms.size() != meshes.size() * 20) {
			error = "Could not read the Footnotes pose."; return false;
		}
		warning = FootnotesString(ctx, speed.v);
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
	m_Session->Start(steps, Layout(steps), rate, songEnd);
}

void FootnotesDancer::Close() { m_Session.reset(); }
FootnotesDancer::Status FootnotesDancer::Poll()
{
	if(!m_Session->Done()) return Loading;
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
const RString& FootnotesDancer::Warning() const { return m_Session->warning; }

void FootnotesDancer::SetViewport(const RectF& bounds, const RectF& noteBounds)
{
	m_Viewport = bounds;
	// Keep even a close-up of the dancer out of the note field already on screen.
	if(!m_NoteFieldMask) {
		m_NoteFieldMask.reset(new Quad);
		m_NoteFieldMask->SetZ(999);
		m_NoteFieldMask->SetBlendMode(BLEND_NO_EFFECT);
		m_NoteFieldMask->SetUseZBuffer(true);
	}
	m_NoteFieldMask->StretchTo(noteBounds);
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
	if(!m_NoteFieldMask || !m_Session || !m_Session->Done() || m_Session->transforms.empty()) return;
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
	m_NoteFieldMask->Draw();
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
