#include "EditorLook.h"

#include <MenuField.h>
#include <Autolock.h>
#include <MenuBar.h>
#include <GradientLinear.h>
#include <Region.h>
#include <Shape.h>
#include <View.h>

#include <algorithm>
#include <math.h>
#include <sys/stat.h>
#include <unistd.h>


static rgb_color
Mix(rgb_color a, rgb_color b, float amount)
{
	rgb_color result;
	result.red = (uint8)(a.red + (b.red - a.red) * amount);
	result.green = (uint8)(a.green + (b.green - a.green) * amount);
	result.blue = (uint8)(a.blue + (b.blue - a.blue) * amount);
	result.alpha = a.alpha;
	return result;
}


enum { kMotionCheck, kMotionRadio, kMotionHover, kMotionPulse, kMotionStripes,
	kMotionCheckSpill, kMotionRadioSpill, kMotionPress, kMotionCap, kMotionTab, kMotionGlint,
	kMotionItem };

static const rgb_color kWhite = { 255, 255, 255, 255 };
static const rgb_color kBlack = { 0, 0, 0, 255 };


EditorLook::EditorLook(const Theme& theme, bool follow)
	:
	fTheme(theme),
	fLock("control editor look"),
	fFollow(follow),
	fOff(false),
	fChecked(0),
	fSeenPanel(),
	fModified()
{
}


// True when the user reverted: a running app then draws the stock look again.
bool
EditorLook::_Off()
{
	if (!fFollow)
		return false;

	BAutolock lock(fLock);
	bigtime_t now = system_time();
	// Apply and Revert write their files first and then set the colors, so a
	// changed color means: look now, the redraws it causes are the only ones
	rgb_color panel = ui_color(B_PANEL_BACKGROUND_COLOR);
	if (now - fChecked > 1000000 || panel != fSeenPanel) {
		fChecked = now;
		fSeenPanel = panel;
		fOff = access(SettingsPath("off").String(), F_OK) == 0;
		struct stat info;
		BString path = SettingsPath("active.theme");
		if (stat(path.String(), &info) == 0 && (info.st_mtim.tv_sec != fModified.tv_sec
				|| info.st_mtim.tv_nsec != fModified.tv_nsec)) {
			fModified = info.st_mtim;
			LoadTheme(path.String(), fTheme);
		}
	}
	return fOff;
}


bool
EditorLook::_Animates(uint32 which) const
{
	return (fTheme.animations & kAnimate) != 0 && (fTheme.animations & which) != 0;
}


// several threads draw at once, so Motion is used under the lock
float
EditorLook::_Change(BView* view, int32 kind, BRect where, bool value, bigtime_t duration)
{
	BAutolock lock(fLock);
	return fMotion.Change(view, kind, where, value, duration);
}


float
EditorLook::_Loop(BView* view, int32 kind, BRect where, bigtime_t period)
{
	BAutolock lock(fLock);
	return fMotion.Loop(view, kind, where, period);
}


void
EditorLook::ForgetMotion()
{
	BAutolock lock(fLock);
	fMotion.Forget();
	fTabs.clear();
	fItems.clear();
}


// Follows the one selected thing of a view. "selected" tells where it is now;
// other callers only ask. Returns how far (0..1) it has come from where it was,
// and in "now" the place in between.
float
EditorLook::_Follow(Slides& slides, BView* view, int32 kind, BRect target, bool selected,
	bigtime_t duration, BRect& now)
{
	BAutolock lock(fLock);
	Slides::iterator found = slides.find(view);
	if (found == slides.end()) {
		if (!selected) {
			now = BRect();
			return 1;
		}
		if (slides.size() >= 50)
			slides.clear();
		Slide slide = { target, target, false };
		found = slides.insert(std::make_pair(view, slide)).first;
	}
	Slide& slide = found->second;
	const BRect key(0, 0, 0, 0);
	float done = fMotion.Change(view, kind, key, slide.flip, duration);
	if (selected && slide.to != target) {
		// from wherever it had got to
		slide.from = BRect(
			slide.from.left + (slide.to.left - slide.from.left) * done,
			slide.from.top + (slide.to.top - slide.from.top) * done,
			slide.from.right + (slide.to.right - slide.from.right) * done,
			slide.from.bottom + (slide.to.bottom - slide.from.bottom) * done);
		slide.to = target;
		slide.flip = !slide.flip;
		done = fMotion.Change(view, kind, key, slide.flip, duration);
	}
	// ease out
	const float t = 1 - (1 - done) * (1 - done);
	now.Set(roundf(slide.from.left + (slide.to.left - slide.from.left) * t),
		roundf(slide.from.top + (slide.to.top - slide.from.top) * t),
		roundf(slide.from.right + (slide.to.right - slide.from.right) * t),
		roundf(slide.from.bottom + (slide.to.bottom - slide.from.bottom) * t));
	return done;
}


// A circle of the accent spreads from where a button was pressed.
void
EditorLook::_Ripple(BView* view, BRect rect, uint32 flags)
{
	const bool pressed = (flags & (B_ACTIVATED | B_CLICKED)) != 0;
	float done;
	{
		BAutolock lock(fLock);
		done = fMotion.Since(view, kMotionPress, rect, pressed, 420000);
	}
	if (done >= 1 || !rect.IsValid())
		return;

	// from the pointer, or from the middle when the keyboard did it
	BPoint center((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
	if (fFollow && view->Window() != NULL) {
		BPoint where;
		uint32 buttons;
		view->GetMouse(&where, &buttons, false);
		if (rect.Contains(where))
			center = where;
	}
	const float dx = std::max(center.x - rect.left, rect.right - center.x);
	const float dy = std::max(center.y - rect.top, rect.bottom - center.y);
	const float radius = 2 + done * hypotf(dx, dy);

	view->PushState();
	view->ClipToRect(rect.InsetByCopy(1, 1));
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	rgb_color color = fTheme.bg[kAccent];
	color.alpha = (uint8)(140 * (1 - done));
	view->SetHighColor(color);
	view->FillEllipse(center, radius, radius);
	view->PopState();
}


// Now and then a light band crosses the default button.
void
EditorLook::_Glint(BView* view, BRect rect)
{
	float phase = _Loop(view, kMotionGlint, rect, 3000000);
	if (phase < 0 || phase > 0.3f || !rect.IsValid())
		return;
	const float band = std::max(8.0f, rect.Height() * 0.6f);
	const float slant = rect.Height() / 2;
	const float x = rect.left - band - slant
		+ (phase / 0.3f) * (rect.Width() + band + 2 * slant);

	view->PushState();
	view->ClipToRect(rect.InsetByCopy(1, 1));
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	view->SetHighColor(255, 255, 255, 140);
	BPoint points[4] = { BPoint(x + slant, rect.top), BPoint(x + slant + band, rect.top),
		BPoint(x + band, rect.bottom), BPoint(x, rect.bottom) };
	view->FillPolygon(points, 4);
	view->PopState();
}


// how far a mark that bounces has been drawn, and how big it is just then
static float
Bounce(float done, float& drawn)
{
	drawn = std::min(1.0f, done / 0.55f);
	return done > 0.55f && done < 1
		? 1 + 0.22f * sinf((done - 0.55f) / 0.45f * M_PI) : 1;
}


static BRect
Grown(BRect box, float by)
{
	return box.InsetByCopy(-box.Width() * (by - 1) / 2, -box.Height() * (by - 1) / 2);
}


// The part "amount" (0..1) of a mark: lines are drawn along, shapes grow.
void
EditorLook::DrawMark(BView* view, const Mark& mark, BRect box, float amount, float pen)
{
	if (mark.count == 0 || amount <= 0)
		return;
	// The box covers its last row and column of pixels too, and the points must
	// not be rounded to whole ones: either puts a mark off the middle, by up to
	// a pixel, differently at every size.
	box.right++;
	box.bottom++;
	float scaleX = box.Width() / kMarkGrid, scaleY = box.Height() / kMarkGrid;
	BPoint points[kMarkPoints];
	for (int32 i = 0; i < mark.count; i++) {
		points[i].Set(box.left + mark.x[i] * scaleX, box.top + mark.y[i] * scaleY);
		if (mark.filled) {
			BPoint center((box.left + box.right) / 2, (box.top + box.bottom) / 2);
			points[i].x = center.x + (points[i].x - center.x) * amount;
			points[i].y = center.y + (points[i].y - center.y) * amount;
		}
	}

	view->PushState();
	const uint32 flags = view->Flags();
	view->SetFlags(flags | B_SUBPIXEL_PRECISE);
	view->SetPenSize(pen > 0 ? pen : std::max(2.0f, floorf((box.Width() - 1) / 6)));
	view->SetLineMode(B_ROUND_CAP, B_ROUND_JOIN);

	if (mark.filled) {
		for (int32 first = 0; first < mark.count;) {
			int32 end = first + 1;
			while (end < mark.count && !mark.start[end])
				end++;
			if (end - first >= 3)
				view->FillPolygon(points + first, end - first);
			else
				view->StrokeLine(points[first], points[end - 1]);
			first = end;
		}
	} else {
		float total = 0;
		for (int32 i = 1; i < mark.count; i++) {
			if (!mark.start[i])
				total += hypotf(points[i].x - points[i - 1].x, points[i].y - points[i - 1].y);
		}
		float left = total * amount;
		for (int32 i = 0; i < mark.count; i++) {
			if (mark.start[i]) {
				// a lone point is a dot
				if (i + 1 == mark.count || mark.start[i + 1])
					view->StrokeLine(points[i], points[i]);
				continue;
			}
			float length = hypotf(points[i].x - points[i - 1].x,
				points[i].y - points[i - 1].y);
			if (left <= 0)
				break;
			float part = length > 0 ? std::min(1.0f, left / length) : 1;
			view->StrokeLine(points[i - 1], BPoint(
				points[i - 1].x + (points[i].x - points[i - 1].x) * part,
				points[i - 1].y + (points[i].y - points[i - 1].y) * part));
			left -= length;
		}
	}
	view->SetFlags(flags);
	view->PopState();
}


// A soft shadow below a shape that is drawn afterwards.
void
EditorLook::_Shadow(BView* view, BRect rect, float radius)
{
	if (fTheme.shadow <= 0)
		return;
	for (int i = 2; i >= 1; i--) {
		_Round(view, rect.OffsetByCopy(0, i), radius,
			(rgb_color){ 0, 0, 0, (uint8)(100 * fTheme.shadow / i) });
	}
}


// A mark may reach outside its box. Check boxes and radio buttons invalidate only
// the box when their value changes, so what lies around it is invalidated too,
// once per change, to draw or clear the rest. It ends where the view does.
void
EditorLook::_Spill(BView* view, int32 kind, BRect rect, BRect box, const BRect& updateRect,
	const Mark& mark, bool shown)
{
	{
		BAutolock lock(fLock);
		if (!fMotion.Changed(view, kind, rect, shown))
			return;
	}
	float scaleX = box.Width() / kMarkGrid, scaleY = box.Height() / kMarkGrid;
	BRect around(rect);
	for (int32 i = 0; i < mark.count; i++) {
		BPoint point(box.left + mark.x[i] * scaleX, box.top + mark.y[i] * scaleY);
		around = around | BRect(point, point);
	}
	// the pen and the shadow reach a little further
	around.InsetBy(-4, -4);
	around = around & view->Bounds();
	if (around.IsValid() && !updateRect.Contains(around))
		view->Invalidate(around);
}


// the mark with its shadow, if the theme has shadows
void
EditorLook::_Mark(BView* view, const Mark& mark, BRect box, float amount, rgb_color color,
	float shadow)
{
	if (shadow > 0) {
		view->SetHighColor(0, 0, 0, (uint8)(110 * shadow));
		DrawMark(view, mark, box.OffsetByCopy(1, 1), amount);
	}
	view->SetHighColor(color);
	DrawMark(view, mark, box, amount);
}


// Controls get the theme's color; a color an app chose itself is kept.
rgb_color
EditorLook::_Fill(const rgb_color& base) const
{
	if (base == ui_color(B_CONTROL_BACKGROUND_COLOR)
		|| base == ui_color(B_PANEL_BACKGROUND_COLOR)) {
		return fTheme.bg[kControl];
	}
	return base;
}


void
EditorLook::_Round(BView* view, BRect rect, float radius, rgb_color color, float gradient)
{
	if (!rect.IsValid())
		return;
	view->PushState();
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	radius = std::max(0.0f, std::min(radius, std::min(rect.Width(), rect.Height()) / 2));
	if (gradient > 0) {
		BGradientLinear shade;
		shade.SetStart(rect.LeftTop());
		shade.SetEnd(rect.LeftBottom());
		shade.AddColor(Mix(color, kWhite, gradient), 0);
		shade.AddColor(Mix(color, kBlack, gradient * 0.6f), 255);
		view->FillRoundRect(rect, radius, radius, shade);
	} else {
		view->SetHighColor(color);
		view->FillRoundRect(rect, radius, radius);
	}
	view->PopState();
}


// #pragma mark - buttons and fields


// The body of a button or scroll thumb: its corners (round, or the drawn one
// mirrored four times) and its shading (painted, the glossy one, or the theme's
// gradient). Thumbs that stand upright are shaded from left to right. The
// second bands run the other way and lie over the first, light or dark.
void
EditorLook::_Body(BView* view, BRect rect, float radius, rgb_color color, float gradient,
	int32 style, bool corner, bool across)
{
	if (!rect.IsValid())
		return;
	static const int8 kGloss[kShadeRows] = { 4, 3, 1, 0, -2, -2, -1, 0, 1 };
	const int8* shade = NULL;
	for (int32 i = 0; i < kShadeRows; i++) {
		if (fTheme.shade[i] != 0)
			shade = fTheme.shade;
	}
	if (shade == NULL && style == kBodyGlossy)
		shade = kGloss;

	const float half = std::min(rect.Width(), rect.Height()) / 2;
	if (style == kBodyPill || (style == kBodyGlossy && across))
		radius = half;
	const Mark& edge = fTheme.cornerMark;
	const bool drawn = corner && edge.count >= 2;
	bool other = false;
	for (int32 i = 0; i < kShadeRows; i++)
		other |= fTheme.shadeAcross[i] != 0;
	// nothing special: the plain rounded rect
	if (shade == NULL && !drawn && !other) {
		_Round(view, rect, radius, color, gradient);
		return;
	}

	BGradientLinear paint;
	paint.SetStart(rect.LeftTop());
	paint.SetEnd(across ? rect.RightTop() : rect.LeftBottom());
	if (shade != NULL) {
		for (int32 i = 0; i < kShadeRows; i++) {
			float step = shade[i];
			paint.AddColor(step > 0 ? Mix(color, kWhite, step * 0.12f)
				: Mix(color, kBlack, -step * 0.09f), i * 255.0f / (kShadeRows - 1));
		}
	} else {
		paint.AddColor(Mix(color, kWhite, gradient), 0);
		paint.AddColor(Mix(color, kBlack, gradient * 0.6f), 255);
	}
	// white or black, as see-through as the band is strong: the same steps as
	// above, and what is under them still shows
	BGradientLinear over;
	if (other) {
		over.SetStart(rect.LeftTop());
		over.SetEnd(across ? rect.LeftBottom() : rect.RightTop());
		const int8* bands = fTheme.shadeAcross;
		for (int32 i = 0; i < kShadeRows; i++) {
			int step = bands[i];
			// an untouched band fades its neighbor's color out, not through gray
			int hue = step;
			for (int32 j = 1; hue == 0 && j < kShadeRows; j++) {
				hue = i - j >= 0 ? bands[i - j] : 0;
				if (hue == 0 && i + j < kShadeRows)
					hue = bands[i + j];
			}
			rgb_color ink = hue > 0 ? kWhite : kBlack;
			ink.alpha = (uint8)(255 * (step > 0 ? step * 0.12f : -step * 0.09f) * color.alpha
				/ 255);
			over.AddColor(ink, i * 255.0f / (kShadeRows - 1));
		}
	}
	view->PushState();
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	if (!drawn) {
		radius = std::max(0.0f, std::min(radius, half));
		view->FillRoundRect(rect, radius, radius, paint);
		if (other)
			view->FillRoundRect(rect, radius, radius, over);
	} else {
		float size = std::min(std::max(radius, 5.0f), half);
		const bool backwards = edge.x[0] > edge.x[edge.count - 1];
		BPoint points[4 * kMarkPoints];
		int32 count = 0;
		// top left, top right, bottom right, bottom left, going round
		for (int32 turn = 0; turn < 4; turn++) {
			for (int32 i = 0; i < edge.count; i++) {
				int32 at = (turn % 2 == 0) != backwards ? i : edge.count - 1 - i;
				float x = std::max(0, std::min((int)edge.x[at], (int)kMarkGrid)) * size
					/ kMarkGrid;
				float y = std::max(0, std::min((int)edge.y[at], (int)kMarkGrid)) * size
					/ kMarkGrid;
				points[count++].Set(turn == 0 || turn == 3 ? rect.left + x : rect.right - x,
					turn < 2 ? rect.top + y : rect.bottom - y);
			}
		}
		view->FillPolygon(points, count, paint);
		if (other)
			view->FillPolygon(points, count, over);
	}
	view->PopState();
}


// Leaves rect inset as the stock look does, so layouts do not move. A thicker
// border takes its "thicker" pixels from the inside.
void
EditorLook::_Frame(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& background, uint32 flags, uint32 borders, float thicker)
{
	float left, top, right, bottom;
	Stock::GetFrameInsets(B_BUTTON_FRAME, flags, left, top, right, bottom);
	// a row is given up to the shadow, also while pressed, so nothing jumps
	const bool shadowed = fTheme.shadow > 0 && borders == B_ALL_BORDERS
		&& (flags & B_FLAT) == 0;
	if (ShouldDraw(view, rect, updateRect)) {
		view->PushState();
		view->SetHighColor(background);
		view->FillRect(rect);
		view->PopState();

		if ((flags & B_FLAT) == 0 || (flags & (B_HOVER | B_ACTIVATED | B_CLICKED)) != 0) {
			rgb_color edge = (flags & (B_DEFAULT_BUTTON | B_FOCUSED)) != 0
				? fTheme.bg[kAccent] : fTheme.bg[kBorder];
			if ((flags & B_DISABLED) != 0)
				edge = Mix(edge, background, 0.5f);
			BRect outline(rect);
			outline.left += std::max(0.0f, left - 1);
			outline.top += std::max(0.0f, top - 1);
			outline.right -= std::max(0.0f, right - 1);
			outline.bottom -= std::max(0.0f, bottom - 1);
			const bool whole = borders == B_ALL_BORDERS;
			float radius = whole ? fTheme.radius : 0;
			if (whole && fTheme.buttonStyle == kBodyPill)
				radius = outline.Height() / 2;
			if ((flags & B_DEFAULT_BUTTON) != 0) {
				uint8 glow = 70;
				if (_Animates(kAnimPulse) && (flags & B_DISABLED) == 0) {
					float phase = _Loop(view, kMotionPulse, rect, 1600000);
					if (phase >= 0)
						glow = (uint8)(30 + 130 * (0.5f - 0.5f * cosf(phase * 2 * M_PI)));
				}
				_Round(view, rect, radius + 1,
					(rgb_color){ edge.red, edge.green, edge.blue, glow });
			}
			if (shadowed) {
				outline.bottom -= 1;
				if ((flags & (B_ACTIVATED | B_CLICKED | B_DISABLED)) == 0)
					_Shadow(view, outline, radius);
			}
			if (whole && fTheme.cornerMark.count >= 2)
				_Body(view, outline, radius, edge, 0, kBodyFlat, true);
			else
				_Round(view, outline, radius, edge);
		}
	}
	rect.left += left;
	rect.top += top;
	rect.right -= right;
	rect.bottom -= bottom + (shadowed ? 1 : 0);
	// not on the sides that join a neighbor
	if ((borders & B_LEFT_BORDER) != 0)
		rect.left += thicker;
	if ((borders & B_TOP_BORDER) != 0)
		rect.top += thicker;
	if ((borders & B_RIGHT_BORDER) != 0)
		rect.right -= thicker;
	if ((borders & B_BOTTOM_BORDER) != 0)
		rect.bottom -= thicker;
}


void
EditorLook::_Face(BView* view, BRect& rect, const BRect& updateRect, const rgb_color& base,
	uint32 flags, uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;
	if ((flags & B_FLAT) != 0 && (flags & (B_HOVER | B_ACTIVATED | B_CLICKED)) == 0)
		return;

	rgb_color fill = _Fill(base);
	bool hover = (flags & B_HOVER) != 0;
	float light = hover ? 1 : 0;
	if (_Animates(kAnimHover)) {
		float done = _Change(view, kMotionHover, rect, hover, 160000);
		light = hover ? done : 1 - done;
	}
	if ((flags & (B_ACTIVATED | B_CLICKED)) != 0)
		fill = Mix(fill, fTheme.fg[kControl], 0.18f);
	else
		fill = Mix(fill, fTheme.bg[kAccent], 0.16f * light);
	if ((flags & B_DISABLED) != 0)
		fill = Mix(fill, fTheme.bg[kPanel], 0.5f);
	const bool whole = borders == B_ALL_BORDERS;
	const float radius = whole ? std::max(0.0f, fTheme.radius - fTheme.borderWidth) : 0;
	const int32 style = whole ? fTheme.buttonStyle : kBodyFlat;
	_Body(view, rect, radius, fill, fTheme.gradient, style, whole);
	// (not on a button that is one part of a row of them)
	if (whole && fTheme.buttonCaps > 0) {
		float glow = 0;
		if (_Animates(kAnimCapGlow) && (flags & B_DISABLED) == 0) {
			float done = _Change(view, kMotionCap, rect, hover, 180000);
			glow = hover ? done : 1 - done;
		}
		_Caps(view, rect, style == kBodyPill
			? std::min(rect.Width(), rect.Height()) / 2 : radius, flags, glow);
	}
	if ((flags & B_DISABLED) == 0) {
		if (_Animates(kAnimRipple))
			_Ripple(view, rect, flags);
		if ((flags & B_DEFAULT_BUTTON) != 0 && _Animates(kAnimGlint))
			_Glint(view, rect);
	}
}


// the rounded rect as a shape, to cut drawings to it
static void
_Outline(BShape& shape, BRect r, float radius)
{
	const float right = r.right + 1, bottom = r.bottom + 1;
	const float k = radius * 0.45f;
	shape.MoveTo(BPoint(r.left + radius, r.top));
	shape.LineTo(BPoint(right - radius, r.top));
	shape.BezierTo(BPoint(right - k, r.top), BPoint(right, r.top + k),
		BPoint(right, r.top + radius));
	shape.LineTo(BPoint(right, bottom - radius));
	shape.BezierTo(BPoint(right, bottom - k), BPoint(right - k, bottom),
		BPoint(right - radius, bottom));
	shape.LineTo(BPoint(r.left + radius, bottom));
	shape.BezierTo(BPoint(r.left + k, bottom), BPoint(r.left, bottom - k),
		BPoint(r.left, bottom - radius));
	shape.LineTo(BPoint(r.left, r.top + radius));
	shape.BezierTo(BPoint(r.left, r.top + k), BPoint(r.left + k, r.top),
		BPoint(r.left + radius, r.top));
	shape.Close();
}


// Something in the accent, or in a color of its own, at the ends of a button:
// a block, or a drawn shape that is mirrored to the other end, cut to the
// button's corners.
void
EditorLook::_Caps(BView* view, BRect rect, float radius, uint32 flags, float glow)
{
	const float width = rect.Width() + 1;
	float cap = std::min(fTheme.buttonCaps, floorf(width / 5));
	// a small, square button needs the room for its picture
	if (width <= rect.Height() + 5)
		cap = std::min(cap, 3.0f);
	if (!rect.IsValid() || cap < 1)
		return;
	// under the pointer they reach a little further and light up
	cap += roundf(2 * glow);

	const rgb_color& panel = fTheme.bg[kPanel];
	const bool light = (panel.red * 299 + panel.green * 587 + panel.blue * 114) / 1000 >= 128;
	rgb_color body = fTheme.capColor;
	if (body.alpha == 0) {
		body = light ? Mix(fTheme.bg[kAccent], kBlack, 0.17f)
			: Mix(fTheme.bg[kAccent], kWhite, 0.16f);
	}
	if ((flags & (B_ACTIVATED | B_CLICKED)) != 0)
		body = Mix(body, kBlack, 0.2f);
	if ((flags & B_DISABLED) != 0)
		body = Mix(body, panel, 0.5f);
	body = Mix(body, kWhite, 0.25f * glow);

	const bool flat = fTheme.capFlat != 0;
	BGradientLinear shade;
	shade.SetStart(rect.LeftTop());
	shade.SetEnd(rect.LeftBottom());
	shade.AddColor(flat ? body : Mix(body, kWhite, 0.22f), 0);
	shade.AddColor(body, 128);
	shade.AddColor(flat ? body : Mix(body, kBlack, 0.18f), 255);

	const Mark& mark = fTheme.capMark;
	const bool drawn = mark.count >= 2;
	radius = std::max(0.0f, std::min(radius, std::min(rect.Width(), rect.Height()) / 2));
	for (int side = 0; side < 2; side++) {
		if (fTheme.capEnds == (side == 0 ? kCapsRight : kCapsLeft))
			continue;
		BRect strip(rect);
		if (side == 0)
			strip.right = strip.left + cap - 1;
		else
			strip.left = strip.right - cap + 1;
		view->PushState();
		view->SetDrawingMode(B_OP_ALPHA);
		view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		if (!drawn) {
			view->ClipToRect(strip);
			view->FillRoundRect(rect, radius, radius, shade);
		} else {
			// the shape may reach further than a block would, but not over the
			// button's edge
			BShape round;
			_Outline(round, rect, radius);
			view->ClipToShape(&round);
			const float scaleX = (strip.Width() + 1) / kMarkGrid;
			const float scaleY = (rect.Height() + 1) / kMarkGrid;
			BPoint points[kMarkPoints];
			for (int32 i = 0; i < mark.count; i++) {
				const float x = mark.x[i] * scaleX;
				points[i].Set(side == 0 ? rect.left + x : rect.right + 1 - x,
					rect.top + mark.y[i] * scaleY);
			}
			view->SetFlags(view->Flags() | B_SUBPIXEL_PRECISE);
			view->SetPenSize(1.6f);
			view->SetLineMode(B_ROUND_CAP, B_ROUND_JOIN);
			view->SetHighColor(body);
			for (int32 first = 0; first < mark.count;) {
				int32 end = first + 1;
				while (end < mark.count && !mark.start[end])
					end++;
				if (mark.filled && end - first >= 3)
					view->FillPolygon(points + first, end - first, shade);
				else {
					for (int32 i = first + 1; i < end; i++)
						view->StrokeLine(points[i - 1], points[i]);
				}
				first = end;
			}
		}
		view->PopState();

		if (drawn || flat)
			continue;
		const float inner = side == 0 ? strip.right + 1 : strip.left - 1;
		view->PushState();
		view->SetDrawingMode(B_OP_ALPHA);
		view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		view->SetHighColor(255, 255, 255, 100);
		view->StrokeLine(BPoint(inner, rect.top + 1), BPoint(inner, rect.bottom - 1));
		view->PopState();
	}
}


void
EditorLook::DrawButtonFrame(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, const rgb_color& background, uint32 flags, uint32 borders)
{
	if (_Off()) {
		Stock::DrawButtonFrame(view, rect, updateRect, base, background, flags, borders);
		return;
	}
	_Frame(view, rect, updateRect, background, flags, borders, fTheme.borderWidth - 1);
}


void
EditorLook::DrawButtonFrame(BView* view, BRect& rect, const BRect& updateRect, float radius,
	const rgb_color& base, const rgb_color& background, uint32 flags, uint32 borders)
{
	if (_Off()) {
		Stock::DrawButtonFrame(view, rect, updateRect, radius, base, background, flags, borders);
		return;
	}
	_Frame(view, rect, updateRect, background, flags, borders, fTheme.borderWidth - 1);
}


void
EditorLook::DrawButtonFrame(BView* view, BRect& rect, const BRect& updateRect,
	float leftTopRadius, float rightTopRadius, float leftBottomRadius, float rightBottomRadius,
	const rgb_color& base, const rgb_color& background, uint32 flags, uint32 borders)
{
	if (_Off()) {
		Stock::DrawButtonFrame(view, rect, updateRect, leftTopRadius, rightTopRadius,
			leftBottomRadius, rightBottomRadius, base, background, flags, borders);
		return;
	}
	_Frame(view, rect, updateRect, background, flags, borders, fTheme.borderWidth - 1);
}


void
EditorLook::DrawButtonBackground(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags, uint32 borders, orientation direction)
{
	if (_Off()) {
		Stock::DrawButtonBackground(view, rect, updateRect, base, flags, borders, direction);
		return;
	}
	_Face(view, rect, updateRect, base, flags, borders);
}


void
EditorLook::DrawButtonBackground(BView* view, BRect& rect, const BRect& updateRect,
	float radius, const rgb_color& base, uint32 flags, uint32 borders, orientation direction)
{
	if (_Off()) {
		Stock::DrawButtonBackground(view, rect, updateRect, radius, base, flags, borders,
			direction);
		return;
	}
	_Face(view, rect, updateRect, base, flags, borders);
}


void
EditorLook::DrawButtonBackground(BView* view, BRect& rect, const BRect& updateRect,
	float leftTopRadius, float rightTopRadius, float leftBottomRadius, float rightBottomRadius,
	const rgb_color& base, uint32 flags, uint32 borders, orientation direction)
{
	if (_Off()) {
		Stock::DrawButtonBackground(view, rect, updateRect, leftTopRadius, rightTopRadius,
			leftBottomRadius, rightBottomRadius, base, flags, borders, direction);
		return;
	}
	_Face(view, rect, updateRect, base, flags, borders);
}


void
EditorLook::DrawTextControlBorder(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags, uint32 borders)
{
	if (_Off()) {
		Stock::DrawTextControlBorder(view, rect, updateRect, base, flags, borders);
		return;
	}
	if (ShouldDraw(view, rect, updateRect)) {
		rgb_color edge = (flags & B_FOCUSED) != 0 ? fTheme.bg[kAccent] : fTheme.bg[kBorder];
		if ((flags & B_INVALID) != 0)
			edge = ui_color(B_FAILURE_COLOR);
		view->PushState();
		view->SetHighColor(base);
		view->StrokeRect(rect);
		view->SetHighColor(fTheme.bg[kDocument]);
		view->StrokeRect(rect.InsetByCopy(1, 1));
		view->SetDrawingMode(B_OP_ALPHA);
		if (fTheme.shadow > 0) {
			// sunk in: the shadow lies along the top
			for (int i = 1; i <= 2; i++) {
				view->SetHighColor(0, 0, 0, (uint8)(90 * fTheme.shadow / i));
				view->StrokeLine(BPoint(rect.left + 2, rect.top + i),
					BPoint(rect.right - 2, rect.top + i));
			}
		}
		view->SetHighColor(edge);
		float radius = std::min(fTheme.radius, 4.0f);
		view->StrokeRoundRect(rect, radius, radius);
		// the text inside starts 2 pixels in, so there is room for one more only
		if (fTheme.borderWidth > 1) {
			radius = std::max(0.0f, radius - 1);
			view->StrokeRoundRect(rect.InsetByCopy(1, 1), radius, radius);
		}
		view->PopState();
	}
	rect.InsetBy(2, 2);
}


// #pragma mark - pop-up menu fields


// The face and, with an indicator, the mark on the right; rect is left as the
// room for the label.
void
EditorLook::_Field(BView* view, BRect& rect, const BRect& updateRect, const rgb_color& base,
	bool popupIndicator, uint32 flags)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;
	// A BMenuField draws this in an inner view of its own. What the round corners
	// leave of it is filled like the window around the field, not left square.
	BMenuField* field = dynamic_cast<BMenuField*>(view->Parent());
	if (field != NULL) {
		view->PushState();
		view->SetHighColor(field->LowColor());
		view->FillRect(rect);
		view->PopState();
	}
	// outlined here: the field's inner view covers most of the frame
	_Body(view, rect, fTheme.buttonStyle == kBodyPill ? rect.Height() / 2 : fTheme.radius - 1,
		(flags & B_FOCUSED) != 0 ? fTheme.bg[kAccent] : fTheme.bg[kBorder], 0, kBodyFlat, true);
	BRect face = rect.InsetByCopy(fTheme.borderWidth, fTheme.borderWidth);
	_Face(view, face, updateRect, base, flags, B_ALL_BORDERS);
	if (!popupIndicator)
		return;
	// the same widths the stock look uses
	float width = ComposeSpacing(11);
	float spacing = width <= 11 ? 1 : roundf(width / 11);
	BRect mark(rect);
	mark.left = mark.right - (width - spacing * 2);
	// clear of the round end
	mark.OffsetBy(-floorf((fTheme.buttonStyle == kBodyPill ? rect.Height() / 2 : fTheme.radius)
		* 0.3f), 0);
	float inset = std::max(1.0f, floorf(mark.Width() * 0.2f));
	rgb_color color = fTheme.arrowColor.alpha > 0 ? fTheme.arrowColor : fTheme.fg[kControl];
	if ((flags & B_DISABLED) != 0)
		color = Mix(color, _Fill(base), 0.5f);
	_Arrow(view, mark.InsetByCopy(inset, std::max(0.0f, (mark.Height() - mark.Width()) / 2
		+ inset)), B_DOWN_ARROW, color);
	rect.right -= width - spacing;
}


void
EditorLook::DrawMenuFieldFrame(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, const rgb_color& background,
	uint32 flags, uint32 borders)
{
	if (_Off()) {
		Stock::DrawMenuFieldFrame(view, rect, updateRect, base, background, flags, borders);
		return;
	}
	_Frame(view, rect, updateRect, background, flags, borders);
}


void
EditorLook::DrawMenuFieldFrame(BView* view, BRect& rect, const BRect& updateRect,
	float radius, const rgb_color& base,
	const rgb_color& background, uint32 flags, uint32 borders)
{
	if (_Off()) {
		Stock::DrawMenuFieldFrame(view, rect, updateRect, radius, base, background, flags, borders);
		return;
	}
	_Frame(view, rect, updateRect, background, flags, borders);
}


void
EditorLook::DrawMenuFieldFrame(BView* view, BRect& rect, const BRect& updateRect,
	float leftTopRadius,
	float rightTopRadius, float leftBottomRadius, float rightBottomRadius,
	const rgb_color& base, const rgb_color& background, uint32 flags, uint32 borders)
{
	if (_Off()) {
		Stock::DrawMenuFieldFrame(view, rect, updateRect, leftTopRadius, rightTopRadius,
			leftBottomRadius, rightBottomRadius, base, background, flags, borders);
		return;
	}
	_Frame(view, rect, updateRect, background, flags, borders);
}


void
EditorLook::DrawMenuFieldBackground(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, bool popupIndicator, uint32 flags)
{
	if (_Off()) {
		Stock::DrawMenuFieldBackground(view, rect, updateRect, base, popupIndicator, flags);
		return;
	}
	_Field(view, rect, updateRect, base, popupIndicator, flags);
}


void
EditorLook::DrawMenuFieldBackground(BView* view, BRect& rect, const BRect& updateRect,
	float radius, const rgb_color& base,
	bool popupIndicator, uint32 flags)
{
	if (_Off()) {
		Stock::DrawMenuFieldBackground(view, rect, updateRect, radius, base, popupIndicator, flags);
		return;
	}
	_Field(view, rect, updateRect, base, popupIndicator, flags);
}


void
EditorLook::DrawMenuFieldBackground(BView* view, BRect& rect, const BRect& updateRect,
	float leftTopRadius,
	float rightTopRadius, float leftBottomRadius, float rightBottomRadius,
	const rgb_color& base, bool popupIndicator, uint32 flags)
{
	if (_Off()) {
		Stock::DrawMenuFieldBackground(view, rect, updateRect, leftTopRadius, rightTopRadius,
			leftBottomRadius, rightBottomRadius, base, popupIndicator, flags);
		return;
	}
	_Field(view, rect, updateRect, base, popupIndicator, flags);
}


void
EditorLook::DrawMenuFieldBackground(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags, uint32 borders)
{
	if (_Off()) {
		Stock::DrawMenuFieldBackground(view, rect, updateRect, base, flags, borders);
		return;
	}
	_Face(view, rect, updateRect, base, flags, borders);
}


// #pragma mark - check boxes and radio buttons


void
EditorLook::DrawCheckBox(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags)
{
	if (_Off()) {
		Stock::DrawCheckBox(view, rect, updateRect, base, flags);
		return;
	}
	if (!ShouldDraw(view, rect, updateRect))
		return;

	bool on = (flags & (B_ACTIVATED | B_PARTIALLY_ACTIVATED)) != 0;
	float radius = std::min(fTheme.radius, 4.0f);
	rgb_color edge = on || (flags & B_FOCUSED) != 0 ? fTheme.bg[kAccent] : fTheme.bg[kBorder];
	// the mark colors are for checked ones; unchecked is a plain field
	rgb_color fill = on ? fTheme.bg[kMark] : fTheme.bg[kDocument];
	rgb_color mark = fTheme.checkColor.alpha > 0 ? fTheme.checkColor : fTheme.fg[kMark];
	if ((flags & B_CLICKED) != 0)
		fill = Mix(fill, mark, 0.2f);
	if ((flags & B_DISABLED) != 0) {
		edge = Mix(edge, fTheme.bg[kPanel], 0.5f);
		mark = Mix(mark, fill, 0.5f);
	}

	BRect box = rect.InsetByCopy(1, 1);
	const bool custom = fTheme.checkStyle == kCheckCustom;
	if (custom) {
		_Spill(view, kMotionCheckSpill, rect, box, updateRect, fTheme.checkMark,
			on && (flags & B_PARTIALLY_ACTIVATED) == 0);
	}
	_Shadow(view, box, radius);
	_Round(view, box, radius, edge);
	_Round(view, box.InsetByCopy(1, 1), radius - 1, fill);
	float drawn = 1;
	BRect markBox = box;
	const bool bounce = _Animates(kAnimBounce);
	if (_Animates(kAnimMarks) || bounce) {
		float done = _Change(view, kMotionCheck, rect, on, bounce ? 360000 : 200000);
		if (bounce)
			markBox = Grown(box, Bounce(done, drawn));
		else
			drawn = done;
	}
	if (!on)
		return;

	view->PushState();
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetHighColor(mark);
	const float shadow = fTheme.checkShadow >= 0 ? fTheme.checkShadow : fTheme.shadow;
	if ((flags & B_PARTIALLY_ACTIVATED) != 0) {
		Mark dash = EmptyMark();
		ParseMark("3,6 9,6", dash);
		_Mark(view, dash, markBox, drawn, mark, shadow);
	} else if (fTheme.checkStyle == kCheckBlock) {
		// whole pixels, or the block is not in the middle
		float inset = floorf(box.Width() * (0.5f - 0.23f * drawn * markBox.Width() / box.Width())
			+ 0.5f);
		if (shadow > 0) {
			view->SetHighColor(0, 0, 0, (uint8)(110 * shadow));
			view->FillRoundRect(box.InsetByCopy(inset, inset).OffsetByCopy(1, 1), radius / 2,
				radius / 2);
			view->SetHighColor(mark);
		}
		view->FillRoundRect(box.InsetByCopy(inset, inset), radius / 2, radius / 2);
	} else if (custom) {
		_Mark(view, fTheme.checkMark, markBox, drawn, mark, shadow);
	} else {
		Mark built = EmptyMark();
		ParseMark(fTheme.checkStyle == kCheckTick
			? "3,6 5,9 9,3" : "3,3 9,9 ; 9,3 3,9", built);
		_Mark(view, built, markBox, drawn, mark, shadow);
	}
	view->PopState();
}


void
EditorLook::DrawRadioButton(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags)
{
	if (_Off()) {
		Stock::DrawRadioButton(view, rect, updateRect, base, flags);
		return;
	}
	if (!ShouldDraw(view, rect, updateRect))
		return;

	bool on = (flags & B_ACTIVATED) != 0;
	rgb_color edge = on || (flags & B_FOCUSED) != 0 ? fTheme.bg[kAccent] : fTheme.bg[kBorder];
	// the mark colors are for checked ones; unchecked is a plain field
	rgb_color fill = on ? fTheme.bg[kMark] : fTheme.bg[kDocument];
	rgb_color mark = fTheme.radioColor.alpha > 0 ? fTheme.radioColor : fTheme.fg[kMark];
	if ((flags & B_CLICKED) != 0)
		fill = Mix(fill, mark, 0.2f);
	if ((flags & B_DISABLED) != 0) {
		edge = Mix(edge, fTheme.bg[kPanel], 0.5f);
		mark = Mix(mark, fill, 0.5f);
	}

	view->PushState();
	view->SetDrawingMode(B_OP_ALPHA);
	BRect knob = rect.InsetByCopy(1, 1);
	if (fTheme.radioStyle == kRadioCustom)
		_Spill(view, kMotionRadioSpill, rect, knob, updateRect, fTheme.radioMark, on);
	_Shadow(view, knob, knob.Width() / 2);
	view->SetHighColor(edge);
	view->FillEllipse(knob);
	view->SetHighColor(fill);
	view->FillEllipse(knob.InsetByCopy(1, 1));
	float grown = 1;
	const bool bounce = _Animates(kAnimBounce);
	if (_Animates(kAnimMarks) || bounce) {
		float done = _Change(view, kMotionRadio, rect, on, bounce ? 340000 : 180000);
		if (bounce) {
			float drawn;
			float by = Bounce(done, drawn);
			grown = drawn * by;
		} else
			grown = done;
	}
	if (on) {
		view->SetHighColor(mark);
		// whole pixels, or the dot is not in the middle
		float inset = floorf(knob.Width() * (0.5f - 0.22f * grown) + 0.5f);
		BRect dot = knob.InsetByCopy(inset, inset);
		const float shadow = fTheme.radioShadow >= 0 ? fTheme.radioShadow : fTheme.shadow;
		if (shadow > 0
			&& (fTheme.radioStyle == kRadioDot || fTheme.radioStyle == kRadioSquare)) {
			view->SetHighColor(0, 0, 0, (uint8)(110 * shadow));
			if (fTheme.radioStyle == kRadioSquare)
				view->FillRect(dot.OffsetByCopy(1, 1));
			else
				view->FillEllipse(dot.OffsetByCopy(1, 1));
			view->SetHighColor(mark);
		}
		if (fTheme.radioStyle == kRadioSquare)
			view->FillRect(dot);
		else if (fTheme.radioStyle == kRadioRing) {
			view->FillEllipse(knob.InsetByCopy(1, 1));
			view->SetHighColor(fill);
			view->FillEllipse(dot);
		} else if (fTheme.radioStyle == kRadioCustom)
			_Mark(view, fTheme.radioMark, knob, grown, mark,
				fTheme.radioShadow >= 0 ? fTheme.radioShadow : fTheme.shadow);
		else
			view->FillEllipse(dot);
	}
	view->PopState();
}


// #pragma mark - menus


void
EditorLook::DrawMenuBarBackground(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags, uint32 borders)
{
	if (_Off()) {
		Stock::DrawMenuBarBackground(view, rect, updateRect, base, flags, borders);
		return;
	}
	if (!ShouldDraw(view, rect, updateRect))
		return;
	_Round(view, rect, 0, fTheme.bg[kMenu], fTheme.gradient);
	view->PushState();
	view->SetHighColor(fTheme.bg[kBorder]);
	view->StrokeLine(rect.LeftBottom(), rect.RightBottom());
	view->PopState();
	rect.bottom -= 1;
}


void
EditorLook::DrawMenuBackground(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags, uint32 borders)
{
	if (_Off()) {
		Stock::DrawMenuBackground(view, rect, updateRect, base, flags, borders);
		return;
	}
	if (ShouldDraw(view, rect, updateRect))
		_Round(view, rect, 0, fTheme.bg[kMenu]);
}


void
EditorLook::DrawMenuItemBackground(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags, uint32 borders)
{
	if (_Off() || (flags & B_ACTIVATED) == 0) {
		Stock::DrawMenuItemBackground(view, rect, updateRect, base, flags, borders);
		return;
	}
	if (ShouldDraw(view, rect, updateRect)) {
		BMenuBar* bar = dynamic_cast<BMenuBar*>(view);
		if (bar != NULL && fTheme.gradient > 0) {
			// around the round corners goes the bar's own shade, as DrawMenuBarBackground
			// painted it, not a flat block: the whole bar, cut to this item
			BRect behind = rect;
			behind.bottom = std::min(behind.bottom, bar->Bounds().bottom - 1);
			BRegion clip(behind);
			view->PushState();
			view->ConstrainClippingRegion(&clip);
			_Round(view, bar->Bounds(), 0, fTheme.bg[kMenu], fTheme.gradient);
			view->PopState();
		} else
			_Round(view, rect, 0, fTheme.bg[kMenu]);
	}
	// how much of the highlight is there; it fades in as it moves to an item
	float shown = 1;
	if (_Animates(kAnimMenuFade)) {
		BRect place;
		shown = _Follow(fItems, view, kMotionItem, rect, true, 160000, place);
	}
	if (ShouldDraw(view, rect, updateRect)) {
		rgb_color highlight = fTheme.bg[kSelection];
		highlight.alpha = (uint8)(highlight.alpha * shown);
		_Round(view, rect.InsetByCopy(2, 0), std::min(fTheme.radius, 6.0f), highlight);
	}
	view->SetLowColor(Mix(fTheme.bg[kMenu], fTheme.bg[kSelection], shown));
	view->SetHighColor(Mix(fTheme.fg[kMenu], fTheme.fg[kSelection], shown));
}


// #pragma mark - bars


void
EditorLook::DrawStatusBar(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, const rgb_color& barColor, float progressPosition)
{
	if (_Off()) {
		Stock::DrawStatusBar(view, rect, updateRect, base, barColor, progressPosition);
		return;
	}
	if (!ShouldDraw(view, rect, updateRect))
		return;
	float radius = fTheme.radius;
	_Round(view, rect, radius, fTheme.bg[kBorder]);
	BRect inner = rect.InsetByCopy(1, 1);
	_Round(view, inner, radius - 1, fTheme.bg[kScrollBar]);
	if (progressPosition > inner.left) {
		inner.right = std::min(progressPosition, inner.right);
		// an app's own bar color (a warning, a full disk) is kept
		rgb_color bar = barColor == ui_color(B_STATUS_BAR_COLOR) ? fTheme.bg[kAccent] : barColor;
		_Round(view, inner, radius - 1, bar, fTheme.gradient);

		// a bar that is not full yet moves
		if (_Animates(kAnimStripes) && inner.right < rect.right - 2 && inner.Width() > 4) {
			float phase = _Loop(view, kMotionStripes, rect, 800000);
			if (phase >= 0) {
				float step = std::max(12.0f, inner.Height());
				BRegion clip(inner.InsetByCopy(1, 1));
				view->PushState();
				view->ConstrainClippingRegion(&clip);
				view->SetDrawingMode(B_OP_ALPHA);
				view->SetHighColor(255, 255, 255, 60);
				view->SetPenSize(step / 3);
				for (float x = inner.left - step + phase * step; x < inner.right + step;
						x += step) {
					view->StrokeLine(BPoint(x, inner.bottom + 2),
						BPoint(x + inner.Height(), inner.top - 2));
				}
				view->PopState();
			}
		}
	}
}


void
EditorLook::DrawScrollBarBackground(BView* view, BRect& rect1, BRect& rect2,
	const BRect& updateRect, const rgb_color& base, uint32 flags, orientation direction)
{
	DrawScrollBarBackground(view, rect1, updateRect, base, flags, direction);
	DrawScrollBarBackground(view, rect2, updateRect, base, flags, direction);
}


void
EditorLook::DrawScrollBarBackground(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags, orientation direction)
{
	if (_Off()) {
		Stock::DrawScrollBarBackground(view, rect, updateRect, base, flags, direction);
		return;
	}
	if (ShouldDraw(view, rect, updateRect))
		_Round(view, rect, 0, fTheme.bg[kScrollBar]);
}


void
EditorLook::DrawScrollBarButton(BView* view, BRect rect, const BRect& updateRect,
	const rgb_color& base, const rgb_color& text, uint32 flags, int32 arrow,
	orientation direction, bool down)
{
	if (_Off()) {
		Stock::DrawScrollBarButton(view, rect, updateRect, base, text, flags, arrow, direction,
			down);
		return;
	}
	if (!ShouldDraw(view, rect, updateRect))
		return;
	_Round(view, rect, 0, fTheme.bg[kScrollBar]);
	// hidden arrows keep their place (BScrollBar reserves it) and still work
	if (!fTheme.scrollArrows)
		return;
	if (down)
		_Round(view, rect.InsetByCopy(1, 1), 3, fTheme.bg[kBorder]);
	rgb_color color = fTheme.scrollColor.alpha > 0 ? fTheme.scrollColor
		: fTheme.arrowColor.alpha > 0 ? fTheme.arrowColor : fTheme.fg[kScrollBar];
	if ((flags & B_DISABLED) != 0)
		color = Mix(color, fTheme.bg[kScrollBar], 0.5f);
	float size = floorf(std::min(rect.Width(), rect.Height()) * 0.28f);
	_Arrow(view, rect.InsetByCopy(size, size), arrow, color, &fTheme.scrollMark);
}


void
EditorLook::DrawScrollBarThumb(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags, orientation direction, uint32 knobStyle)
{
	if (_Off()) {
		Stock::DrawScrollBarThumb(view, rect, updateRect, base, flags, direction, knobStyle);
		return;
	}
	if (!ShouldDraw(view, rect, updateRect))
		return;
	_Round(view, rect, 0, fTheme.bg[kScrollBar]);
	rgb_color color = fTheme.fg[kScrollBar];
	if ((flags & B_CLICKED) != 0)
		color = fTheme.bg[kAccent];
	else if ((flags & B_HOVER) != 0)
		color = Mix(color, fTheme.bg[kAccent], 0.4f);
	if ((flags & B_DISABLED) != 0)
		color = Mix(color, fTheme.bg[kScrollBar], 0.6f);
	const bool upright = direction == B_VERTICAL;
	const float track = (upright ? rect.Width() : rect.Height()) + 1;
	const float side = std::max(0.0f, roundf(track * (1 - fTheme.thumbFill) / 2));
	BRect thumb = rect.InsetByCopy(upright ? side : 2, upright ? 2 : side);
	_Shadow(view, thumb, fTheme.scrollStyle == kBodyFlat ? std::min(fTheme.radius, 4.0f)
		: std::min(thumb.Width(), thumb.Height()) / 2);
	if (fTheme.scrollStyle == kBodyGlossy) {
		_Body(view, thumb, fTheme.radius, Mix(color, kBlack, 0.25f), 0, kBodyPill, false);
		thumb.InsetBy(1, 1);
	}
	_Body(view, thumb, fTheme.radius, color, 0, fTheme.scrollStyle, false, upright);

	// the grip, if the thumb is long enough to hold it
	// a square half again as wide as the thumb, so lines drawn inside it stay apart
	float size = std::max(6.0f, roundf(std::min(thumb.Width(), thumb.Height()) * 1.5f));
	if (fTheme.gripMark.count > 0 && std::max(thumb.Width(), thumb.Height()) >= size + 4) {
		float x = floorf((thumb.left + thumb.right - size) / 2);
		float y = floorf((thumb.top + thumb.bottom - size) / 2);
		view->PushState();
		view->ClipToRect(thumb);
		view->SetDrawingMode(B_OP_ALPHA);
		view->SetHighColor(fTheme.gripColor.alpha > 0 ? fTheme.gripColor : fTheme.bg[kScrollBar]);
		const float pen = std::max(1.0f, floorf(size / 8));
		if (fTheme.shadow > 0) {
			const rgb_color ink = view->HighColor();
			view->SetHighColor(0, 0, 0, (uint8)(110 * fTheme.shadow));
			DrawMark(view, fTheme.gripMark, BRect(x + 1, y + 1, x + size + 1, y + size + 1), 1,
				pen);
			view->SetHighColor(ink);
		}
		// thin lines: a few pixels must hold the whole drawing
		DrawMark(view, fTheme.gripMark, BRect(x, y, x + size, y + size), 1, pen);
		view->PopState();
	}
}


float
EditorLook::GetScrollBarWidth(orientation direction)
{
	if (_Off())
		return Stock::GetScrollBarWidth(direction);
	return fTheme.scrollWidth;
}


// #pragma mark - arrows, sliders, tabs


void
EditorLook::_Arrow(BView* view, BRect rect, uint32 arrow, rgb_color color, const Mark* own)
{
	// the scroll bar arrows (own given) may have their own shadow, else the arrows' count
	float shadow = fTheme.arrowShadow >= 0 ? fTheme.arrowShadow : fTheme.shadow;
	if (own != NULL && fTheme.scrollShadow >= 0)
		shadow = fTheme.scrollShadow;
	float cx = (rect.left + rect.right) / 2, cy = (rect.top + rect.bottom) / 2;
	float half = std::min(rect.Width(), rect.Height()) / 2;
	float depth = half * 0.6f;
	BPoint a, tip, b;
	switch (arrow) {
		case B_LEFT_ARROW:
			a.Set(cx + depth, cy - half);
			tip.Set(cx - depth, cy);
			b.Set(cx + depth, cy + half);
			break;
		case B_RIGHT_ARROW:
			a.Set(cx - depth, cy - half);
			tip.Set(cx + depth, cy);
			b.Set(cx - depth, cy + half);
			break;
		case B_UP_ARROW:
			a.Set(cx - half, cy + depth);
			tip.Set(cx, cy - depth);
			b.Set(cx + half, cy + depth);
			break;
		default:
			a.Set(cx - half, cy - depth);
			tip.Set(cx, cy + depth);
			b.Set(cx + half, cy - depth);
			break;
	}
	const Mark* drawn = NULL;
	if (own != NULL && own->count > 0)
		drawn = own;
	else if (fTheme.arrowStyle == kArrowCustom && fTheme.arrowMark.count > 0)
		drawn = &fTheme.arrowMark;
	Mark turned = EmptyMark();
	if (drawn != NULL) {
		// drawn pointing up: turn it a quarter, half or three quarters
		turned = *drawn;
		for (int32 i = 0; i < turned.count; i++) {
			int8 x = turned.x[i], y = turned.y[i];
			if (arrow == B_DOWN_ARROW) {
				turned.x[i] = kMarkGrid - x;
				turned.y[i] = kMarkGrid - y;
			} else if (arrow == B_RIGHT_ARROW) {
				turned.x[i] = kMarkGrid - y;
				turned.y[i] = x;
			} else if (arrow == B_LEFT_ARROW) {
				turned.x[i] = y;
				turned.y[i] = kMarkGrid - x;
			}
		}
	}
	view->PushState();
	view->SetDrawingMode(B_OP_ALPHA);
	// with shadows: first a dark copy a pixel down and right
	for (int pass = shadow > 0 ? 0 : 1; pass < 2; pass++) {
		const BPoint off = pass == 0 ? BPoint(1, 1) : BPoint(0, 0);
		if (pass == 0)
			view->SetHighColor(0, 0, 0, (uint8)(110 * shadow));
		else
			view->SetHighColor(color);
		if (drawn != NULL) {
			DrawMark(view, turned, BRect(cx - half, cy - half, cx + half, cy + half)
				.OffsetByCopy(off.x, off.y), 1);
		} else if (fTheme.arrowStyle != kArrowTriangle) {
			view->SetPenSize(2);
			view->SetLineMode(B_ROUND_CAP, B_ROUND_JOIN);
			view->StrokeLine(a + off, tip + off);
			view->StrokeLine(tip + off, b + off);
		} else
			view->FillTriangle(a + off, tip + off, b + off);
	}
	view->PopState();
}


static bool
SameColor(const rgb_color& a, const rgb_color& b)
{
	return a.red == b.red && a.green == b.green && a.blue == b.blue;
}


void
EditorLook::DrawArrowShape(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 arrow, uint32 flags, float tint)
{
	// the diagonal arrows (a list latch half way) stay stock
	if (_Off() || arrow > B_DOWN_ARROW) {
		Stock::DrawArrowShape(view, rect, updateRect, base, arrow, flags, tint);
		return;
	}
	// on a selected menu item a color of one's own could vanish: left to the item there
	const bool selected = SameColor(base, fTheme.bg[kSelection])
		|| SameColor(base, fTheme.fg[kSelection]);
	rgb_color color = fTheme.arrowColor.alpha > 0 && !selected
		? fTheme.arrowColor : tint_color(base, tint);
	if ((flags & B_DISABLED) != 0)
		color = Mix(color, base, 0.5f);
	_Arrow(view, rect.InsetByCopy(rect.Width() * 0.2f, rect.Height() * 0.2f), arrow, color);
}


void
EditorLook::DrawSliderBar(BView* view, BRect rect, const BRect& updateRect,
	const rgb_color& base, rgb_color leftFillColor, rgb_color rightFillColor, float sliderScale,
	uint32 flags, orientation direction)
{
	if (_Off()) {
		Stock::DrawSliderBar(view, rect, updateRect, base, leftFillColor, rightFillColor,
			sliderScale, flags, direction);
		return;
	}
	if (!ShouldDraw(view, rect, updateRect))
		return;
	BRect fill(rect);
	if (direction == B_HORIZONTAL)
		fill.right = rect.left + rect.Width() * sliderScale;
	else
		fill.top = rect.bottom - rect.Height() * sliderScale;
	_Round(view, rect, 6, fTheme.bg[kBorder]);
	_Round(view, fill, 6, (flags & B_DISABLED) != 0
		? Mix(fTheme.bg[kAccent], fTheme.bg[kPanel], 0.5f) : fTheme.bg[kAccent]);
}


void
EditorLook::DrawSliderBar(BView* view, BRect rect, const BRect& updateRect,
	const rgb_color& base, rgb_color fillColor, uint32 flags, orientation direction)
{
	if (_Off()) {
		Stock::DrawSliderBar(view, rect, updateRect, base, fillColor, flags, direction);
		return;
	}
	if (ShouldDraw(view, rect, updateRect))
		_Round(view, rect, 6, fTheme.bg[kBorder]);
}


void
EditorLook::DrawSliderThumb(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags, orientation direction)
{
	if (_Off()) {
		Stock::DrawSliderThumb(view, rect, updateRect, base, flags, direction);
		return;
	}
	if (!ShouldDraw(view, rect, updateRect))
		return;
	float radius = std::max(fTheme.radius, 2.0f);
	rgb_color edge = (flags & B_FOCUSED) != 0 ? fTheme.bg[kAccent] : fTheme.bg[kBorder];
	rgb_color fill = fTheme.bg[kControl];
	if ((flags & B_DISABLED) != 0)
		fill = Mix(fill, fTheme.bg[kPanel], 0.5f);
	BRect thumb(rect);
	if (fTheme.shadow > 0) {
		thumb.bottom -= 2;
		_Shadow(view, thumb, radius);
	}
	_Round(view, thumb, radius, edge);
	_Round(view, thumb.InsetByCopy(1, 1), radius - 1, fill, fTheme.gradient);
}


void
EditorLook::_Tab(BView* view, BRect& rect, const BRect& updateRect, bool active, uint32 side)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;
	_Round(view, rect, 0, fTheme.bg[kPanel]);
	BRect tab = rect.InsetByCopy(1, 1);
	_Round(view, tab, std::min(fTheme.radius, 6.0f),
		active ? fTheme.bg[kControl] : fTheme.bg[kPanel], active ? fTheme.gradient : 0);

	// One line runs under all the tabs: BTabView has us draw a tab the size of the
	// whole row first, and each real tab then paints over its part of it. So the
	// line has to reach both ends of the rect. The selected one is marked on it.
	BRect line(rect.left, tab.bottom - 1, rect.right, tab.bottom);
	BRect mark(tab.left + 4, line.top, tab.right - 4, line.bottom);
	if (side == B_BOTTOM_BORDER) {
		line.OffsetTo(line.left, tab.top);
		mark.OffsetTo(mark.left, tab.top);
	} else if (side == B_LEFT_BORDER) {
		line.Set(tab.right - 1, rect.top, tab.right, rect.bottom);
		mark.Set(line.left, tab.top + 4, line.right, tab.bottom - 4);
	} else if (side == B_RIGHT_BORDER) {
		line.Set(tab.left, rect.top, tab.left + 1, rect.bottom);
		mark.Set(line.left, tab.top + 4, line.right, tab.bottom - 4);
	}
	_Round(view, line, 0, fTheme.bg[kBorder]);
	if (_Animates(kAnimTabSlide)) {
		// on its way to the selected tab it crosses the others, each of which
		// draws its own part of it
		BRect moving;
		_Follow(fTabs, view, kMotionTab, mark, active, 220000, moving);
		if (moving.IsValid() && (moving & line).IsValid())
			_Round(view, moving & line, 0, fTheme.bg[kAccent]);
	} else if (active)
		_Round(view, mark, 0, fTheme.bg[kAccent]);
}


void
EditorLook::DrawActiveTab(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags, uint32 borders, uint32 side, int32 index,
	int32 selected, int32 first, int32 last)
{
	if (_Off()) {
		Stock::DrawActiveTab(view, rect, updateRect, base, flags, borders, side, index,
			selected, first, last);
		return;
	}
	_Tab(view, rect, updateRect, true, side);
}


void
EditorLook::DrawInactiveTab(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags, uint32 borders, uint32 side, int32 index,
	int32 selected, int32 first, int32 last)
{
	if (_Off()) {
		Stock::DrawInactiveTab(view, rect, updateRect, base, flags, borders, side, index,
			selected, first, last);
		return;
	}
	_Tab(view, rect, updateRect, false, side);
}
