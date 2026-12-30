// A theme is plain data: colors (a foreground and a background per role) and a
// few shape values. The add-on only ever reads it; unknown names are ignored.
#ifndef CE_THEME_H
#define CE_THEME_H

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
enum { kArrowTriangle, kArrowChevron, kArrowStyles };

enum {
	kAnimate = 1,	// the switch for all of them
	kAnimMarks = 2, kAnimHover = 4, kAnimPulse = 8, kAnimStripes = 16,
	kAnimAll = 31
};

// A mark drawn by the user: points on a grid of 0..kMarkGrid, as lines or, when
// filled, as shapes.
static const int32 kMarkGrid = 12;
static const int32 kMarkPoints = 32;

struct Mark {
	int32	count;
	uint8	x[kMarkPoints];
	uint8	y[kMarkPoints];
	uint8	start[kMarkPoints];	// 1 where a new line begins
	int32	filled;

	void	Add(int px, int py, bool newLine)
	{
		if (count >= kMarkPoints)
			return;
		x[count] = px < 0 ? 0 : (px > kMarkGrid ? kMarkGrid : px);
		y[count] = py < 0 ? 0 : (py > kMarkGrid ? kMarkGrid : py);
		start[count] = newLine || count == 0;
		count++;
	}
};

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
