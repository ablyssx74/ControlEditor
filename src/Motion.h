// Timing for the animations. No threads and no filters: a view is redrawn by
// B_INVALIDATE messages from a BMessageRunner with a limited count, so nothing
// keeps ticking once a view stops drawing, and a deleted view is harmless.
#ifndef CE_MOTION_H
#define CE_MOTION_H

#include <OS.h>
#include <Rect.h>
#include <SupportDefs.h>

#include <map>
#include <utility>

class BMessageRunner;
class BView;

class Motion {
public:
							Motion();
							~Motion();

			// For the editor's preview: time comes from the caller, which also
			// redraws. A negative time goes back to the real clock.
			void			SetClock(bigtime_t now);
			void			Forget();

			// How far (0..1) the change to "value" has come.
			float			Change(BView* view, int32 kind, BRect where, bool value,
								bigtime_t duration);
			// How far (0..1) since "value" last turned true; turning false does not
			// start over, so what began with a press goes on after the release.
			float			Since(BView* view, int32 kind, BRect where, bool value,
								bigtime_t duration);
			// Whether "value" differs from the last time it was asked.
			bool			Changed(BView* view, int32 kind, BRect where, bool value);
			// Where (0..1) in an endless loop, or -1 when it should not move.
			float			Loop(BView* view, int32 kind, BRect where, bigtime_t period);

private:
			struct State {
				bool			value;
				bigtime_t		since;
				bigtime_t		runUntil;
				BMessageRunner*	runner;
			};
			typedef std::pair<BView*, uint64> Key;

			bool			_Visible(BView* view) const;
			State&			_State(BView* view, int32 kind, BRect where, bool& isNew);
			void			_Run(State& state, BView* view, bigtime_t interval,
								bigtime_t duration);

			std::map<Key, State> fStates;
			bigtime_t		fClock;
};

#endif
