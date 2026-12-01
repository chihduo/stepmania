#ifndef FOOTNOTES_ENGINE_H
#define FOOTNOTES_ENGINE_H

#include "NoteData.h"
#include "TimingData.h"
#include "../extern/quickjs/quickjs.h"
#include <atomic>
#include <thread>

class Steps;

// A job owns a note/timing snapshot and an independent QuickJS context.
// Derived jobs stop their worker before destroying their own result buffers.
class FootnotesEngine
{
public:
	virtual ~FootnotesEngine();
	void Start(Steps& source, const char* layoutName, float musicRate, float songEnd);
	void Stop();
	bool Done() const { return complete.load(); }
	void Join();
	RString error;
protected:
	virtual void Prepare() = 0;
	bool Open();
	JSValue Call(const char* method, JSValueConst options = JS_UNDEFINED);
	bool Check(JSValueConst result);
	JSValue Chart();
	static JSValue ConvertTime(JSContext*, JSValueConst, int, JSValueConst*, int);
	struct Address { int col, row; };
	vector<Address> addresses;
	NoteData notes;
	TimingData timing;
	RString layout, script;
	float rate = 1, end = 0, offset = 0, firstStep = 0;
	std::atomic<bool> cancel{false};
	JSRuntime* runtime = nullptr;
	JSContext* ctx = nullptr;
private:
	std::atomic<bool> complete{false};
	std::thread worker;
};

class FootnotesValue
{
public:
	FootnotesValue(JSContext* context, JSValue value): ctx(context), v(value) {}
	~FootnotesValue() { JS_FreeValue(ctx, v); }
	FootnotesValue(const FootnotesValue&) = delete;
	JSContext* ctx;
	JSValue v;
};
RString FootnotesString(JSContext*, JSValueConst);
#endif
