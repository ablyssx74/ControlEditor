// The one renderer, used by the add-on (in every app) and by the editor's
// preview. It only draws; no filters, timers or threads.
#ifndef CE_EDITOR_LOOK_H
#define CE_EDITOR_LOOK_H

#include <HaikuControlLook.h>
#include <Locker.h>

#include <map>

#include "Motion.h"
#include "Theme.h"

class EditorLook : public BPrivate::HaikuControlLook {
public:
	typedef BPrivate::HaikuControlLook Stock;

							EditorLook(const Theme& theme, bool follow);

			void			SetTheme(const Theme& theme) { fTheme = theme; }
			// the preview's own time, see Motion::SetClock()
			void			SetClock(bigtime_t now) { fMotion.SetClock(now); }
			void			ForgetMotion();

	static	void			DrawMark(BView* view, const Mark& mark, BRect box, float amount,
								float pen = 0);	// 0: by the size of the box

	virtual	void			DrawButtonFrame(BView* view, BRect& rect, const BRect& updateRect,
								const rgb_color& base, const rgb_color& background,
								uint32 flags = 0, uint32 borders = B_ALL_BORDERS);
	virtual	void			DrawButtonFrame(BView* view, BRect& rect, const BRect& updateRect,
								float radius, const rgb_color& base, const rgb_color& background,
								uint32 flags = 0, uint32 borders = B_ALL_BORDERS);
	virtual	void			DrawButtonFrame(BView* view, BRect& rect, const BRect& updateRect,
								float leftTopRadius, float rightTopRadius,
								float leftBottomRadius, float rightBottomRadius,
								const rgb_color& base, const rgb_color& background,
								uint32 flags = 0, uint32 borders = B_ALL_BORDERS);
	virtual	void			DrawButtonBackground(BView* view, BRect& rect,
								const BRect& updateRect, const rgb_color& base,
								uint32 flags = 0, uint32 borders = B_ALL_BORDERS,
								orientation direction = B_HORIZONTAL);
	virtual	void			DrawButtonBackground(BView* view, BRect& rect,
								const BRect& updateRect, float radius, const rgb_color& base,
								uint32 flags = 0, uint32 borders = B_ALL_BORDERS,
								orientation direction = B_HORIZONTAL);
	virtual	void			DrawButtonBackground(BView* view, BRect& rect,
								const BRect& updateRect, float leftTopRadius,
								float rightTopRadius, float leftBottomRadius,
								float rightBottomRadius, const rgb_color& base,
								uint32 flags = 0, uint32 borders = B_ALL_BORDERS,
								orientation direction = B_HORIZONTAL);

	virtual	void			DrawMenuFieldFrame(BView* view, BRect& rect, const BRect& updateRect,
								const rgb_color& base, const rgb_color& background,
								uint32 flags = 0, uint32 borders = B_ALL_BORDERS);
	virtual	void			DrawMenuFieldFrame(BView* view, BRect& rect, const BRect& updateRect,
								float radius, const rgb_color& base, const rgb_color& background,
								uint32 flags = 0, uint32 borders = B_ALL_BORDERS);
	virtual	void			DrawMenuFieldFrame(BView* view, BRect& rect, const BRect& updateRect,
								float leftTopRadius, float rightTopRadius,
								float leftBottomRadius, float rightBottomRadius,
								const rgb_color& base, const rgb_color& background,
								uint32 flags = 0, uint32 borders = B_ALL_BORDERS);
	virtual	void			DrawMenuFieldBackground(BView* view, BRect& rect,
								const BRect& updateRect, const rgb_color& base, bool popupIndicator, uint32 flags = 0);
	virtual	void			DrawMenuFieldBackground(BView* view, BRect& rect,
								const BRect& updateRect, float radius, const rgb_color& base, bool popupIndicator,
								uint32 flags = 0);
	virtual	void			DrawMenuFieldBackground(BView* view, BRect& rect,
								const BRect& updateRect, float leftTopRadius, float rightTopRadius,
								float leftBottomRadius, float rightBottomRadius,
								const rgb_color& base, bool popupIndicator, uint32 flags = 0);
	virtual	void			DrawMenuFieldBackground(BView* view, BRect& rect,
								const BRect& updateRect, const rgb_color& base, uint32 flags = 0,
								uint32 borders = B_ALL_BORDERS);

	virtual	void			DrawMenuBarBackground(BView* view, BRect& rect,
								const BRect& updateRect, const rgb_color& base,
								uint32 flags = 0, uint32 borders = B_ALL_BORDERS);
	virtual	void			DrawMenuBackground(BView* view, BRect& rect,
								const BRect& updateRect, const rgb_color& base,
								uint32 flags = 0, uint32 borders = B_ALL_BORDERS);
	virtual	void			DrawMenuItemBackground(BView* view, BRect& rect,
								const BRect& updateRect, const rgb_color& base,
								uint32 flags = 0, uint32 borders = B_ALL_BORDERS);
	virtual	void			DrawStatusBar(BView* view, BRect& rect, const BRect& updateRect,
								const rgb_color& base, const rgb_color& barColor,
								float progressPosition);
	virtual	void			DrawCheckBox(BView* view, BRect& rect, const BRect& updateRect,
								const rgb_color& base, uint32 flags = 0);
	virtual	void			DrawRadioButton(BView* view, BRect& rect, const BRect& updateRect,
								const rgb_color& base, uint32 flags = 0);

	virtual	void			DrawScrollBarBackground(BView* view, BRect& rect1, BRect& rect2,
								const BRect& updateRect, const rgb_color& base, uint32 flags,
								orientation direction);
	virtual	void			DrawScrollBarBackground(BView* view, BRect& rect,
								const BRect& updateRect, const rgb_color& base, uint32 flags,
								orientation direction);
	virtual	void			DrawScrollBarButton(BView* view, BRect rect,
								const BRect& updateRect, const rgb_color& base,
								const rgb_color& text, uint32 flags, int32 arrow,
								orientation direction, bool down = false);
	virtual	void			DrawScrollBarThumb(BView* view, BRect& rect,
								const BRect& updateRect, const rgb_color& base, uint32 flags,
								orientation direction, uint32 knobStyle = B_KNOB_NONE);
	virtual	float			GetScrollBarWidth(orientation direction = B_VERTICAL);

	virtual	void			DrawArrowShape(BView* view, BRect& rect, const BRect& updateRect,
								const rgb_color& base, uint32 arrow, uint32 flags = 0,
								float tint = B_DARKEN_MAX_TINT);
	virtual	void			DrawSliderBar(BView* view, BRect rect, const BRect& updateRect,
								const rgb_color& base, rgb_color leftFillColor,
								rgb_color rightFillColor, float sliderScale, uint32 flags,
								orientation direction);
	virtual	void			DrawSliderBar(BView* view, BRect rect, const BRect& updateRect,
								const rgb_color& base, rgb_color fillColor, uint32 flags,
								orientation direction);
	virtual	void			DrawSliderThumb(BView* view, BRect& rect, const BRect& updateRect,
								const rgb_color& base, uint32 flags, orientation direction);
	virtual	void			DrawActiveTab(BView* view, BRect& rect, const BRect& updateRect,
								const rgb_color& base, uint32 flags = 0,
								uint32 borders = B_ALL_BORDERS, uint32 side = B_TOP_BORDER,
								int32 index = 0, int32 selected = -1, int32 first = 0,
								int32 last = 0);
	virtual	void			DrawInactiveTab(BView* view, BRect& rect, const BRect& updateRect,
								const rgb_color& base, uint32 flags = 0,
								uint32 borders = B_ALL_BORDERS, uint32 side = B_TOP_BORDER,
								int32 index = 0, int32 selected = -1, int32 first = 0,
								int32 last = 0);
	virtual	void			DrawTextControlBorder(BView* view, BRect& rect,
								const BRect& updateRect, const rgb_color& base,
								uint32 flags = 0, uint32 borders = B_ALL_BORDERS);

private:
			bool			_Off();
			void			_Shadow(BView* view, BRect rect, float radius);
			void			_Spill(BView* view, int32 kind, BRect rect, BRect box,
								const BRect& updateRect, const Mark& mark, bool shown);
			void			_Mark(BView* view, const Mark& mark, BRect box, float amount,
								rgb_color color,
								float shadow);
			// where the selected tab's line and the selected menu item were, per
			// view, so that a change can be told and followed
			struct Slide {
				BRect		from, to;
				bool		flip;
			};
			typedef std::map<BView*, Slide> Slides;

			float			_Follow(Slides& slides, BView* view, int32 kind, BRect target,
								bool selected, bigtime_t duration, BRect& now);
			void			_Ripple(BView* view, BRect rect, uint32 flags);
			void			_Glint(BView* view, BRect rect);
			bool			_Animates(uint32 which) const;
			float			_Change(BView* view, int32 kind, BRect where, bool value,
								bigtime_t duration);
			float			_Loop(BView* view, int32 kind, BRect where, bigtime_t period);
			rgb_color		_Fill(const rgb_color& base) const;
			void			_Round(BView* view, BRect rect, float radius, rgb_color color,
								float gradient = 0);
			void			_Body(BView* view, BRect rect, float radius, rgb_color color,
								float gradient, int32 style, bool corner, bool across = false);
			void			_Frame(BView* view, BRect& rect, const BRect& updateRect,
								const rgb_color& background, uint32 flags, uint32 borders, float thicker = 0);
			void			_Face(BView* view, BRect& rect, const BRect& updateRect,
								const rgb_color& base, uint32 flags, uint32 borders);
			void			_Field(BView* view, BRect& rect, const BRect& updateRect,
								const rgb_color& base, bool popupIndicator, uint32 flags);
			void			_Arrow(BView* view, BRect rect, uint32 arrow, rgb_color color,
								const Mark* own = NULL);
			void			_Caps(BView* view, BRect rect, float radius, uint32 flags,
								float glow);
			void			_Tab(BView* view, BRect& rect, const BRect& updateRect,
								bool active, uint32 side);

			Theme			fTheme;
			BLocker			fLock;
			Motion			fMotion;
			Slides			fTabs;
			Slides			fItems;
			bool			fFollow;	// re-read the applied theme while running
			bool			fOff;
			bigtime_t		fChecked;
			rgb_color		fSeenPanel;
			struct timespec	fModified;
};

#endif
