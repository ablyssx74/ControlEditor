#include "Theme.h"

#include <Directory.h>
#include <FindDirectory.h>
#include <Path.h>

#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char* const kRoleNames[kRoleCount] = {
	"Panel", "Document", "Control", "Menu", "Selection", "List", "Tooltip",
	"Window tab", "Accent", "Border", "Scroll bar", "Check mark"
};

static const char* const kRoleKeys[kRoleCount] = {
	"panel", "document", "control", "menu", "selection", "list", "tooltip",
	"tab", "accent", "border", "scrollbar", "mark"
};

// name, then background/foreground per role in ce_role order
struct Template {
	const char*	name;
	uint32		colors[kRoleCount][2];	// 0xRRGGBB
	float		radius, gradient, scrollWidth;
	int32		check, radio, arrow, arrows;
};

static const Template kTemplates[] = {
	{ "Glass Harbor",
		{ { 0xeceef2, 0x1c1e24 }, { 0xffffff, 0x1c1e24 }, { 0xfdfdfe, 0x1c1e24 },
		  { 0xf4f5f8, 0x1c1e24 }, { 0x2f7cf0, 0xffffff }, { 0xffffff, 0x1c1e24 },
		  { 0xfbfbfc, 0x1c1e24 }, { 0xdfe3ea, 0x1c1e24 }, { 0x2f7cf0, 0xffffff },
		  { 0xb9bec9, 0x000000 }, { 0xf1f2f5, 0x9ea4b0 }, { 0xffffff, 0x2f7cf0 } },
		7, 0.10f, 12, kCheckTick, kRadioDot, kArrowChevron, 0 },
	{ "Slate Panel",
		{ { 0x2b3036, 0xe6e9ec }, { 0x1e2226, 0xe6e9ec }, { 0x353b43, 0xeef1f4 },
		  { 0x2f353c, 0xe6e9ec }, { 0x1fa6c9, 0x0b1215 }, { 0x1e2226, 0xe6e9ec },
		  { 0x353b43, 0xe6e9ec }, { 0x3b424b, 0xeef1f4 }, { 0x1fa6c9, 0x0b1215 },
		  { 0x5b646f, 0x000000 }, { 0x24282d, 0x6c7783 }, { 0x1e2226, 0x35c4e6 } },
		3, 0.04f, 13, kCheckTick, kRadioDot, kArrowTriangle, 1 },
	{ "Quiet Paper",
		{ { 0xf7f5f2, 0x2e2b28 }, { 0xfffefc, 0x2e2b28 }, { 0xe9e5e0, 0x2e2b28 },
		  { 0xfffefc, 0x2e2b28 }, { 0xe4ded7, 0x2e2b28 }, { 0xfffefc, 0x2e2b28 },
		  { 0x3a3733, 0xf7f5f2 }, { 0xebe7e2, 0x2e2b28 }, { 0x9a5bb5, 0xffffff },
		  { 0xd6d0c9, 0x000000 }, { 0xf7f5f2, 0xb8b1a9 }, { 0x9a5bb5, 0xffffff } },
		9, 0.0f, 10, kCheckTick, kRadioRing, kArrowChevron, 0 },
	{ "Blank Slate",
		{ { 0xd8d8d8, 0x000000 }, { 0xffffff, 0x000000 }, { 0xf5f5f5, 0x000000 },
		  { 0xd8d8d8, 0x000000 }, { 0x737373, 0xffffff }, { 0xffffff, 0x000000 },
		  { 0xffffd8, 0x000000 }, { 0xffcb00, 0x000000 }, { 0x6698cb, 0xffffff },
		  { 0x8c8c8c, 0x000000 }, { 0xc8c8c8, 0xf0f0f0 }, { 0xffffff, 0x0000e5 } },
		3, 0.18f, 14, kCheckCross, kRadioDot, kArrowTriangle, 1 },
	// the look of the SnakeTracker control look, as far as a theme can say it
	// (see _LikeSnake() for what does not fit in this table)
	{ "Dan0 Light",
		{ { 0xd8d8d8, 0x000000 }, { 0xffffff, 0x000000 }, { 0xebeef5, 0x000000 },
		  { 0xd1dbf1, 0x000000 }, { 0x466ec8, 0xffffff }, { 0xffffff, 0x000000 },
		  { 0xffffd8, 0x000000 }, { 0xffcb00, 0x000000 }, { 0x466ec8, 0xffffff },
		  { 0x8c8c8c, 0x000000 }, { 0xd0d0d0, 0x466ec8 }, { 0x9a9da4, 0x2b447c } },
		7, 0.16f, 14, kCheckCustom, kRadioDot, kArrowChevron, 0 },
	{ "Dan0 Dark",
		{ { 0x2b2b2b, 0xeaeaea }, { 0x1d1d1d, 0xeaeaea }, { 0x3a3c42, 0xf0f0f0 },
		  { 0x2f3547, 0xeaeaea }, { 0x466ec8, 0xffffff }, { 0x1d1d1d, 0xeaeaea },
		  { 0x3c3c30, 0xf0f0f0 }, { 0x3d3f46, 0xf0f0f0 }, { 0x466ec8, 0xffffff },
		  { 0x5e5e5e, 0x000000 }, { 0x232323, 0x466ec8 }, { 0x484a52, 0x8aa6e8 } },
		7, 0.10f, 14, kCheckCustom, kRadioDot, kArrowChevron, 0 },
};


int32
CountTemplates()
{
	return sizeof(kTemplates) / sizeof(kTemplates[0]);
}


const char*
TemplateName(int32 index)
{
	return kTemplates[index].name;
}


static rgb_color
Hex(uint32 value)
{
	rgb_color color = { (uint8)(value >> 16), (uint8)(value >> 8), (uint8)value, 255 };
	return color;
}


// its curved check mark, two strokes side by side to be as heavy, running out of
// the box to the top right and with a shadow; the thumb a glossy pill
static void
_LikeSnake(Theme& theme)
{
	theme.animations = 0;
	ParseMark("2,7 4,9 5,10 7,6 11,1 15,-3 ; 3,7 5,9 6,9 8,6 12,1 15,-2",
		theme.checkMark);
	theme.checkShadow = 0.7f;
	theme.scrollStyle = kBodyGlossy;
	theme.buttonCaps = 5;
}


void
LoadTemplate(int32 index, Theme& theme)
{
	const Template& t = kTemplates[index];
	memset(&theme, 0, sizeof(theme));
	strlcpy(theme.name, t.name, sizeof(theme.name));
	for (int i = 0; i < kRoleCount; i++) {
		theme.bg[i] = Hex(t.colors[i][0]);
		theme.fg[i] = Hex(t.colors[i][1]);
	}
	theme.radius = t.radius;
	theme.gradient = t.gradient;
	theme.shadow = 0;
	theme.borderWidth = 1;
	theme.buttonCaps = 0;
	theme.capColor.set_to(0, 0, 0, 0);
	theme.capEnds = kCapsBoth;
	theme.capFlat = 0;
	theme.capMark = EmptyMark();
	theme.scrollWidth = t.scrollWidth;
	theme.checkStyle = t.check;
	theme.radioStyle = t.radio;
	theme.arrowStyle = t.arrow;
	theme.scrollArrows = t.arrows;
	// the quiet ones: they only move when something is touched
	theme.animations = strcmp(t.name, "Blank Slate") == 0
		? 0 : kAnimate | kAnimMarks | kAnimHover;
	ParseMark("3,6 5,9 9,3", theme.checkMark);
	ParseMark("6,3 9,6 6,9 3,6", theme.radioMark);
	theme.radioMark.filled = 1;
	ParseMark("2,8 6,3 10,8", theme.arrowMark);
	theme.scrollMark = EmptyMark();
	theme.buttonStyle = kBodyFlat;
	theme.scrollStyle = kBodyFlat;
	theme.thumbFill = 0.7f;
	memset(theme.shade, 0, sizeof(theme.shade));
	memset(theme.shadeAcross, 0, sizeof(theme.shadeAcross));
	theme.cornerMark = EmptyMark();
	theme.gripMark = EmptyMark();
	theme.gripColor.set_to(0, 0, 0, 0);
	theme.checkShadow = theme.radioShadow = theme.arrowShadow = theme.scrollShadow = -1;
	if (strncmp(t.name, "Dan0 ", 5) == 0)
		_LikeSnake(theme);
}


void
ParseMark(const char* text, Mark& mark)
{
	int32 filled = mark.filled;
	mark = EmptyMark();
	mark.filled = filled;
	bool newLine = true;
	while (*text != '\0') {
		int x, y, used;
		if (*text == ';') {
			newLine = true;
			text++;
		} else if (sscanf(text, " %d,%d%n", &x, &y, &used) == 2) {
			mark.Add(x, y, newLine);
			newLine = false;
			text += used;
		} else
			text++;
	}
}


BString
MarkText(const Mark& mark)
{
	BString text;
	for (int32 i = 0; i < mark.count; i++) {
		if (i > 0)
			text << (mark.start[i] ? " ; " : " ");
		text << (int32)mark.x[i] << "," << (int32)mark.y[i];
	}
	return text;
}


static bool
ParseColor(const char* text, rgb_color& color)
{
	unsigned r, g, b, a = 255;
	if (sscanf(text, "#%2x%2x%2x%2x", &r, &g, &b, &a) < 3)
		return false;
	color.set_to(r, g, b, a);
	return true;
}


static float
Bounded(const char* text, float low, float high)
{
	float value = atof(text);
	if (!(value >= low))	// also catches NaN
		return low;
	return std::min(value, high);
}


status_t
LoadTheme(const char* path, Theme& theme)
{
	FILE* file = fopen(path, "r");
	if (file == NULL)
		return B_ENTRY_NOT_FOUND;

	Theme result;
	LoadTemplate(0, result);
	bool known = false;
	char line[512];
	while (fgets(line, sizeof(line), file) != NULL) {
		line[strcspn(line, "\r\n")] = '\0';
		char* value = strchr(line, ' ');
		if (value == NULL)
			continue;
		*value++ = '\0';

		if (strcmp(line, "name") == 0)
			strlcpy(result.name, value, sizeof(result.name));
		else if (strcmp(line, "radius") == 0)
			result.radius = Bounded(value, 0, 12);
		else if (strcmp(line, "gradient") == 0)
			result.gradient = Bounded(value, 0, 0.4f);
		else if (strcmp(line, "shadow") == 0)
			result.shadow = Bounded(value, 0, 1);
		else if (strcmp(line, "border.width") == 0)
			result.borderWidth = roundf(Bounded(value, 1, 3));
		else if (strcmp(line, "button.caps") == 0)
			result.buttonCaps = roundf(Bounded(value, 0, 8));
		else if (strcmp(line, "button.caps.color") == 0)
			ParseColor(value, result.capColor);
		else if (strcmp(line, "button.caps.ends") == 0)
			result.capEnds = (int32)Bounded(value, 0, kCapEnds - 1);
		else if (strcmp(line, "button.caps.flat") == 0)
			result.capFlat = atoi(value) != 0;
		else if (strcmp(line, "button.caps.mark") == 0)
			ParseMark(value, result.capMark);
		else if (strcmp(line, "button.caps.filled") == 0)
			result.capMark.filled = atoi(value) != 0;
		else if (strcmp(line, "scroll.width") == 0)
			result.scrollWidth = (int)Bounded(value, 8, 24);
		else if (strcmp(line, "scroll.arrows") == 0)
			result.scrollArrows = atoi(value) != 0;
		else if (strcmp(line, "animations") == 0)
			result.animations = atoi(value) & kAnimAll;
		else if (strcmp(line, "check.mark") == 0)
			ParseMark(value, result.checkMark);
		else if (strcmp(line, "radio.mark") == 0)
			ParseMark(value, result.radioMark);
		else if (strcmp(line, "arrow.mark") == 0)
			ParseMark(value, result.arrowMark);
		else if (strcmp(line, "arrow.filled") == 0)
			result.arrowMark.filled = atoi(value) != 0;
		else if (strcmp(line, "button.style") == 0)
			result.buttonStyle = (int32)Bounded(value, 0, kBodyStyles - 1);
		else if (strcmp(line, "scroll.style") == 0)
			result.scrollStyle = (int32)Bounded(value, 0, kBodyStyles - 1);
		else if (strcmp(line, "thumb.fill") == 0)
			result.thumbFill = Bounded(value, 0.3f, 1);
		else if (strcmp(line, "shade") == 0 || strcmp(line, "shade.across") == 0) {
			int8* bands = line[5] == '.' ? result.shadeAcross : result.shade;
			const char* next = value;
			for (int32 i = 0; i < kShadeRows; i++) {
				int step = 0, used = 0;
				if (sscanf(next, " %d%n", &step, &used) != 1)
					break;
				bands[i] = std::max(-(int)kShadeSteps, std::min(step, (int)kShadeSteps));
				next += used;
			}
		} else if (strcmp(line, "button.corner") == 0)
			ParseMark(value, result.cornerMark);
		else if (strcmp(line, "thumb.grip") == 0)
			ParseMark(value, result.gripMark);
		else if (strcmp(line, "thumb.grip.filled") == 0)
			result.gripMark.filled = atoi(value) != 0;
		else if (strcmp(line, "check.shadow") == 0)
			result.checkShadow = Bounded(value, -1, 1);
		else if (strcmp(line, "radio.shadow") == 0)
			result.radioShadow = Bounded(value, -1, 1);
		else if (strcmp(line, "arrow.shadow") == 0)
			result.arrowShadow = Bounded(value, -1, 1);
		else if (strcmp(line, "scroll.shadow") == 0)
			result.scrollShadow = Bounded(value, -1, 1);
		else if (strcmp(line, "check.color") == 0)
			ParseColor(value, result.checkColor);
		else if (strcmp(line, "radio.color") == 0)
			ParseColor(value, result.radioColor);
		else if (strcmp(line, "arrow.color") == 0)
			ParseColor(value, result.arrowColor);
		else if (strcmp(line, "scroll.color") == 0)
			ParseColor(value, result.scrollColor);
		else if (strcmp(line, "thumb.grip.color") == 0)
			ParseColor(value, result.gripColor);
		else if (strcmp(line, "scroll.mark") == 0)
			ParseMark(value, result.scrollMark);
		else if (strcmp(line, "scroll.filled") == 0)
			result.scrollMark.filled = atoi(value) != 0;
		else if (strcmp(line, "check.filled") == 0)
			result.checkMark.filled = atoi(value) != 0;
		else if (strcmp(line, "radio.filled") == 0)
			result.radioMark.filled = atoi(value) != 0;
		else if (strcmp(line, "check.style") == 0)
			result.checkStyle = (int32)Bounded(value, 0, kCheckStyles - 1);
		else if (strcmp(line, "radio.style") == 0)
			result.radioStyle = (int32)Bounded(value, 0, kRadioStyles - 1);
		else if (strcmp(line, "arrow.style") == 0)
			result.arrowStyle = (int32)Bounded(value, 0, kArrowStyles - 1);
		else {
			char* dot = strchr(line, '.');
			if (dot == NULL)
				continue;
			*dot++ = '\0';
			for (int i = 0; i < kRoleCount; i++) {
				if (strcmp(line, kRoleKeys[i]) != 0)
					continue;
				if (strcmp(dot, "bg") == 0)
					known |= ParseColor(value, result.bg[i]);
				else if (strcmp(dot, "fg") == 0)
					known |= ParseColor(value, result.fg[i]);
			}
		}
	}
	fclose(file);

	if (!known)
		return B_BAD_DATA;
	theme = result;
	return B_OK;
}


status_t
SaveTheme(const char* path, const Theme& theme)
{
	BString temporary(path);
	temporary << ".new";
	FILE* file = fopen(temporary.String(), "w");
	if (file == NULL)
		return B_PERMISSION_DENIED;

	fprintf(file, "name %s\n", theme.name);
	for (int i = 0; i < kRoleCount; i++) {
		const rgb_color& b = theme.bg[i];
		const rgb_color& f = theme.fg[i];
		fprintf(file, "%s.bg #%02x%02x%02x%02x\n", kRoleKeys[i], b.red, b.green, b.blue, b.alpha);
		fprintf(file, "%s.fg #%02x%02x%02x%02x\n", kRoleKeys[i], f.red, f.green, f.blue, f.alpha);
	}
	fprintf(file, "radius %g\ngradient %g\nscroll.width %g\nscroll.arrows %d\n", theme.radius,
		theme.gradient, theme.scrollWidth, (int)theme.scrollArrows);
	fprintf(file, "check.style %d\nradio.style %d\narrow.style %d\n", (int)theme.checkStyle,
		(int)theme.radioStyle, (int)theme.arrowStyle);

	fprintf(file, "shadow %g\nborder.width %g\n", theme.shadow, theme.borderWidth);
	fprintf(file, "button.caps %g\n", theme.buttonCaps);
	fprintf(file, "button.caps.color #%02x%02x%02x%02x\n", theme.capColor.red,
		theme.capColor.green, theme.capColor.blue, theme.capColor.alpha);
	fprintf(file, "button.caps.ends %d\nbutton.caps.flat %d\n", (int)theme.capEnds,
		(int)theme.capFlat);
	fprintf(file, "button.caps.mark %s\nbutton.caps.filled %d\n",
		MarkText(theme.capMark).String(), (int)theme.capMark.filled);
	fprintf(file, "button.style %d\nscroll.style %d\nthumb.fill %g\nshade", (int)theme.buttonStyle,
		(int)theme.scrollStyle, theme.thumbFill);
	for (int32 i = 0; i < kShadeRows; i++)
		fprintf(file, " %d", theme.shade[i]);
	fprintf(file, "\nshade.across");
	for (int32 i = 0; i < kShadeRows; i++)
		fprintf(file, " %d", theme.shadeAcross[i]);
	fprintf(file, "\nbutton.corner %s\nthumb.grip %s\nthumb.grip.filled %d\n",
		MarkText(theme.cornerMark).String(), MarkText(theme.gripMark).String(),
		(int)theme.gripMark.filled);
	const char* const keys[] = { "check.color", "radio.color", "arrow.color", "scroll.color" };
	const rgb_color* colors[] = { &theme.checkColor, &theme.radioColor, &theme.arrowColor,
		&theme.scrollColor };
	for (int i = 0; i < 4; i++) {
		fprintf(file, "%s #%02x%02x%02x%02x\n", keys[i], colors[i]->red, colors[i]->green,
			colors[i]->blue, colors[i]->alpha);
	}
	fprintf(file, "check.shadow %g\nradio.shadow %g\narrow.shadow %g\nscroll.shadow %g\n",
		theme.checkShadow, theme.radioShadow, theme.arrowShadow, theme.scrollShadow);
	const rgb_color& grip = theme.gripColor;
	fprintf(file, "thumb.grip.color #%02x%02x%02x%02x\n", grip.red, grip.green, grip.blue, grip.alpha);
	fprintf(file, "animations %d\n", (int)theme.animations);
	fprintf(file, "check.mark %s\ncheck.filled %d\n", MarkText(theme.checkMark).String(),
		(int)theme.checkMark.filled);
	fprintf(file, "radio.mark %s\nradio.filled %d\n", MarkText(theme.radioMark).String(),
		(int)theme.radioMark.filled);
	fprintf(file, "arrow.mark %s\narrow.filled %d\n", MarkText(theme.arrowMark).String(),
		(int)theme.arrowMark.filled);
	fprintf(file, "scroll.mark %s\nscroll.filled %d\n", MarkText(theme.scrollMark).String(),
		(int)theme.scrollMark.filled);

	bool failed = ferror(file) != 0;
	failed |= fclose(file) != 0;
	// swapped in whole, so a running app never reads half a theme
	if (failed || rename(temporary.String(), path) != 0)
		return B_IO_ERROR;
	return B_OK;
}


BString
SettingsPath(const char* leaf)
{
	BPath path;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &path) != B_OK
		|| path.Append("ControlEditor") != B_OK) {
		return BString();
	}
	create_directory(path.Path(), 0755);
	BString result(path.Path());
	if (leaf != NULL)
		result << "/" << leaf;
	return result;
}
