// A theme is plain data: colors (a foreground and a background per role) and a
// few shape values. The add-on only ever reads it; unknown names are ignored.
#ifndef CE_THEME_H
#define CE_THEME_H

#include <string.h>
#include <GraphicsDefs.h>
#include <String.h>
#include <SupportDefs.h>

enum ce_role {
	kPanel, kDocument, kControl, kMenu, kSelection, kList, kTooltip, kWindowTab,
	kAccent, kBorder, kScrollBar, kMark,
	kRoleCount
};

enum { kCheckTick, kCheckCross, kCheckBlock, kCheckCustom, kCheckStyles };
enum { kRadioDot, kRadioSquare, kRadioRing, kRadioCustom, kRadioStyles };
enum { kArrowTriangle, kArrowChevron, kArrowCustom, kArrowStyles };
enum { kDrawCheck, kDrawRadio, kDrawArrow, kDrawScroll, kDrawCorner, kDrawGrip, kDrawCap };
enum { kCapsBoth, kCapsLeft, kCapsRight, kCapEnds };
// buttons and scroll bar thumbs
enum { kBodyFlat, kBodyPill, kBodyGlossy, kBodyStyles };
// painted shading: bands from top to bottom (and from left to right), each -kShadeSteps (dark) .. kShadeSteps
static const int32 kShadeRows = 9;
static const int32 kShadeSteps = 4;

enum {
	kAnimate = 1,	// the switch for all of them
	kAnimMarks = 2, kAnimHover = 4, kAnimPulse = 8, kAnimStripes = 16,
	kAnimRipple = 32, kAnimCapGlow = 64, kAnimTabSlide = 128, kAnimGlint = 256,
	kAnimBounce = 512, kAnimMenuFade = 1024,
	kAnimAll = 2047
};

// A mark drawn by the user: points on a grid where 0..kMarkGrid is the box, as
// lines or, when filled, as shapes.
static const int32 kMarkGrid = 12;
static const int32 kMarkPoints = 32;
// how far a mark may reach outside its box, on every side
static const int32 kMarkOver = 6;

struct Mark {
	int32	count;
	int8	x[kMarkPoints];
	int8	y[kMarkPoints];
	uint8	start[kMarkPoints];	// 1 where a new line begins
	int32	filled;

	void	Add(int px, int py, bool newLine)
	{
		if (count >= kMarkPoints)
			return;
		const int low = -kMarkOver, high = kMarkGrid + kMarkOver;
		x[count] = px < low ? low : (px > high ? high : px);
		y[count] = py < low ? low : (py > high ? high : py);
		start[count] = newLine || count == 0;
		count++;
	}
};

// (gcc 2.95 knows no Mark{})
inline Mark
EmptyMark()
{
	Mark mark;
	memset(&mark, 0, sizeof(mark));
	return mark;
}

struct Theme {
	char		name[64];
	rgb_color	bg[kRoleCount];
	rgb_color	fg[kRoleCount];
	float		radius;			// 0..12
	float		gradient;		// 0..0.4
	float		scrollWidth;	// 8..24
	int32		checkStyle;
	int32		radioStyle;
	int32		arrowStyle;
	int32		scrollArrows;	// 0 or 1
	int32		animations;		// kAnim... bits
	Mark		checkMark;		// used by the custom styles
	Mark		radioMark;
	float		shadow;			// 0 none .. 1 strong
	Mark		arrowMark;		// drawn pointing up, turned for the other ways
	int32		buttonStyle;	// kBody...
	int32		scrollStyle;
	float		thumbFill;		// 0.3..1 of the scroll bar's width
	int8		shade[kShadeRows];	// all 0: the style's own shading
	Mark		cornerMark;		// a button's top left corner; empty: round
	Mark		gripMark;		// in the middle of a scroll thumb
	rgb_color	gripColor;		// alpha 0: the track color
	rgb_color	checkColor;		// alpha 0: the "Check mark" text color
	rgb_color	radioColor;		// alpha 0: the same
	rgb_color	arrowColor;		// alpha 0: the text color where the arrow is
	rgb_color	scrollColor;	// scroll bar arrows; alpha 0: arrowColor, else the thumb's
	float		checkShadow;	// 0..1 for the mark itself; below 0: as "shadow"
	float		radioShadow;
	float		arrowShadow;
	float		scrollShadow;	// scroll bar arrows; below 0: as the arrows
	Mark		scrollMark;		// scroll bar arrows; empty: like the other arrows
	int8		shadeAcross[kShadeRows];	// bands the other way, over "shade"; all 0: none
	float		borderWidth;	// 1..3, of buttons, text fields and pop-up menus
	float		buttonCaps;		// 0 none .. 8: a block of the accent at each end of a button
	rgb_color	capColor;		// alpha 0: the accent
	int32		capEnds;		// kCaps...
	int32		capFlat;		// no light from the top, no line beside it
	Mark		capMark;		// the left end's shape, mirrored to the right; empty: a block
};

extern const char* const kRoleNames[kRoleCount];

int32		CountTemplates();
const char*	TemplateName(int32 index);
void		LoadTemplate(int32 index, Theme& theme);

// "x,y x,y ; x,y x,y"
void		ParseMark(const char* text, Mark& mark);
BString		MarkText(const Mark& mark);

status_t	LoadTheme(const char* path, Theme& theme);
status_t	SaveTheme(const char* path, const Theme& theme);

// ~/config/settings/ControlEditor[/leaf], the folder is created
BString		SettingsPath(const char* leaf = NULL);

#endif
