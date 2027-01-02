#include "Motion.h"

#include <Message.h>
#include <MessageRunner.h>
#include <Messenger.h>
#include <View.h>
#include <Window.h>

#include <algorithm>
#include <new>


Motion::Motion()
	:
	fClock(-1)
{
}


Motion::~Motion()
{
	Forget();
}


void
Motion::Forget()
{
	for (std::map<Key, State>::iterator it = fStates.begin(); it != fStates.end(); ++it)
		delete it->second.runner;
	fStates.clear();
}


void
Motion::SetClock(bigtime_t now)
{
	fClock = now;
}


// never for offscreen bitmaps, hidden or minimized windows
bool
Motion::_Visible(BView* view) const
{
	if (fClock >= 0)
		return true;
	BWindow* window = view->Window();
	return window != NULL && !window->IsHidden() && !window->IsMinimized();
}


Motion::State&
Motion::_State(BView* view, int32 kind, BRect where, bool& isNew)
{
	// one view can draw several controls
	Key key(view, (uint64)(uint32)kind << 48
		| (uint64)((uint32)(int32)where.left & 0xffffff) << 24
		| (uint64)((uint32)(int32)where.top & 0xffffff));
	std::map<Key, State>::iterator found = fStates.find(key);
	isNew = found == fStates.end();
	if (!isNew)
		return found->second;
	if (fStates.size() >= 200)
		Forget();
	State state = { false, 0, 0, NULL };
	return fStates.insert(std::make_pair(key, state)).first->second;
}


void
Motion::_Run(State& state, BView* view, bigtime_t interval, bigtime_t duration)
{
	if (fClock >= 0)
		return;
	delete state.runner;
	BMessage redraw(B_INVALIDATE);
	state.runner = new(std::nothrow) BMessageRunner(BMessenger(view), &redraw, interval,
		(int32)(duration / interval) + 2);
	state.runUntil = system_time() + duration;
}


float
Motion::Change(BView* view, int32 kind, BRect where, bool value, bigtime_t duration)
{
	if (view == NULL || !_Visible(view))
		return 1;
	bigtime_t now = fClock >= 0 ? fClock : system_time();
	bool isNew;
	State& state = _State(view, kind, where, isNew);
	if (isNew) {
		// how it first appears is not a change
		state.value = value;
		state.since = now - duration;
		return 1;
	}
	if (state.value != value) {
		state.value = value;
		state.since = now;
		_Run(state, view, 30000, duration);
	}
	return std::max(0.0f, std::min(1.0f, (float)(now - state.since) / duration));
}


float
Motion::Since(BView* view, int32 kind, BRect where, bool value, bigtime_t duration)
{
	if (view == NULL || !_Visible(view))
		return 1;
	bigtime_t now = fClock >= 0 ? fClock : system_time();
	bool isNew;
	State& state = _State(view, kind, where, isNew);
	if (isNew) {
		state.value = value;
		state.since = now - duration;
		return 1;
	}
	if (value && !state.value) {
		state.since = now;
		_Run(state, view, 30000, duration);
	}
	state.value = value;
	return std::max(0.0f, std::min(1.0f, (float)(now - state.since) / duration));
}


bool
Motion::Changed(BView* view, int32 kind, BRect where, bool value)
{
	if (view == NULL || !_Visible(view))
		return false;
	bool isNew;
	State& state = _State(view, kind, where, isNew);
	bool changed = !isNew && state.value != value;
	state.value = value;
	return changed;
}


float
Motion::Loop(BView* view, int32 kind, BRect where, bigtime_t period)
{
	if (view == NULL || !_Visible(view))
		return -1;
	if (fClock < 0 && !view->Window()->IsActive())
		return -1;
	bigtime_t now = fClock >= 0 ? fClock : system_time();
	bool isNew;
	State& state = _State(view, kind, where, isNew);
	// renewed only from drawing: no drawing, and it runs out within a second
	if (now > state.runUntil - 100000)
		_Run(state, view, 50000, 1000000);
	return (float)(now % period) / period;
}
