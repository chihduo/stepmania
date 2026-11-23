#ifndef FOOTNOTES_DANCER_H
#define FOOTNOTES_DANCER_H

#include "Actor.h"
#include <memory>

class Quad;
class Steps;

class FootnotesDancer : public Actor
{
public:
	FootnotesDancer();
	~FootnotesDancer() override;
	enum Status { Loading, Ready, Failed };
	static const char* Layout(const Steps& steps);
	void Start(Steps& steps, float rate, float songEnd);
	void Close();
	Status Poll();
	bool Sample(float second);
	float FirstStepTime() const;
	float StartTime() const;
	float RestTime() const;
	const RString& Error() const;
	const RString& Coaching() const;
	const RString& Warning() const;
	void Orbit(float azimuth, float elevation);
	void Zoom(float factor);
	void ResetCamera();
	void SetViewport(const RectF& bounds, const RectF& noteBounds);
protected:
	void DrawPrimitives() override;
private:
	struct Session;
	std::unique_ptr<Session> m_Session;
	RectF m_Viewport;
	std::unique_ptr<Quad> m_NoteFieldMask;
	float m_Azimuth, m_Elevation, m_Zoom;
};
#endif
