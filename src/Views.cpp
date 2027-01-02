#include "Views.h"

#include <Message.h>
#include <MessageRunner.h>
#include <Region.h>
#include <Messenger.h>
#include <Screen.h>
#include <ScrollBar.h>
#include <Window.h>

#include <algorithm>
#include <math.h>
#include <stdio.h>

#include "Apply.h"
#include "EditorLook.h"

static const float kWidth = 420;
static const float kHeight = 392;
// the highlight: a few slow pulses, then gone, so that it does not sit over the
// color being judged
static const bigtime_t kPulse = 700000;
static const int32 kPulses = 3;
static const int32 kMaxPlaces = 24;


// The sample is laid out for a 12 point font. With a larger one (HiDPI) every
// position grows with it, so that the text still fits its boxes.
static float
FontScale()
{
	return std::max(1.0f, be_plain_font->Size() / 12.0f);
}


static float
PreviewWidth()
{
	return ceilf(kWidth * FontScale());
}


static float
PreviewHeight()
{
	return ceilf(kHeight * FontScale());
}


// Positions in the sample are those of a 12 point font; these grow them.
// (Plain functions: gcc 2.95 has no lambdas.)
static float
S(float n)
{
	return roundf(n * FontScale());
}


static BPoint
P(float x, float y)
{
	return BPoint(S(x), S(y));
}


// edges are whole pixels: the far ones take the whole of their last pixel
static BRect
R(float left, float top, float right, float bottom)
{
	return BRect(S(left), S(top), S(right + 1) - 1, S(bottom + 1) - 1);
}


PreviewView::PreviewView()
	:
	BView("preview", B_WILL_DRAW | B_FRAME_EVENTS),
	fBitmap(new BBitmap(BRect(0, 0, PreviewWidth() - 1, PreviewHeight() - 1), B_RGBA32, true)),
	fCanvas(new BView(fBitmap->Bounds(), "canvas", B_FOLLOW_NONE, B_WILL_DRAW)),
	fZoom(1),
	fLook(NULL),
	fPlayer(NULL),
	fTime(-1),
	fCurrent(false),
	fSystem(false),
	fPulser(NULL),
	fHighlight(-1),
	fPulseTime(0)
{
	LoadTemplate(0, fTheme);
	fBitmap->AddChild(fCanvas);
}


PreviewView::~PreviewView()
{
	delete fPlayer;
	delete fPulser;
	delete fLook;
	delete fBitmap;
}


void
PreviewView::Play()
{
	delete fPlayer;
	fTime = 0;
	if (fLook != NULL)
		fLook->ForgetMotion();
	_Render();
	BMessage tick('tick');
	fPlayer = new BMessageRunner(BMessenger(this), &tick, 40000);
}


void
PreviewView::Highlight(int32 role)
{
	delete fPulser;
	fHighlight = role;
	fPulseTime = 0;
	BMessage tick('glow');
	fPulser = new BMessageRunner(BMessenger(this), &tick, 40000);
	Invalidate();
}


void
PreviewView::MessageReceived(BMessage* message)
{
	if (message->what == 'glow') {
		fPulseTime += 40000;
		if (fPulseTime >= kPulse * kPulses) {
			delete fPulser;
			fPulser = NULL;
			fHighlight = -1;
		}
		Invalidate();
		return;
	}
	if (message->what == B_COLORS_UPDATED && fCurrent) {
		ShowCurrent();
		return;
	}
	if (message->what != 'tick') {
		BView::MessageReceived(message);
		return;
	}
	if (fTime < 0)
		return;
	fTime += 40000;
	if (fTime > 4800000) {
		delete fPlayer;
		fPlayer = NULL;
		fTime = -1;
		if (fLook != NULL)
			fLook->ForgetMotion();
	}
	_Render();
	Invalidate();
}


BSize
PreviewView::MinSize()
{
	const BRect screen = BScreen().Frame();
	// the rest of it can be scrolled to
	return BSize(std::min(PreviewWidth(), std::max(kWidth, screen.Width() * 0.4f)) - 1,
		std::min(PreviewHeight(), std::max(kHeight, screen.Height() * 0.6f)) - 1);
}


void
PreviewView::AttachedToWindow()
{
	SetViewColor(B_TRANSPARENT_COLOR);
	_Render();
	_ScrollRange();
}


void
PreviewView::ShowCurrent()
{
	fSystem = !CurrentTheme(fTheme);
	fCurrent = true;
	_Render();
	Invalidate();
}


void
PreviewView::Update(const Theme& theme)
{
	fCurrent = false;
	fSystem = false;
	fTheme = theme;
	_Render();
	Invalidate();
}


void
PreviewView::SetZoom(int32 zoom)
{
	fZoom = zoom;
	ScrollTo(0, 0);
	_ScrollRange();
	Invalidate();
}


void
PreviewView::FrameResized(float width, float height)
{
	_ScrollRange();
	Invalidate();
}


void
PreviewView::_ScrollRange()
{
	for (int i = 0; i < 2; i++) {
		BScrollBar* bar = ScrollBar(i == 0 ? B_HORIZONTAL : B_VERTICAL);
		if (bar == NULL)
			continue;
		float full = (i == 0 ? PreviewWidth() : PreviewHeight()) * fZoom;
		float shown = (i == 0 ? Bounds().Width() : Bounds().Height()) + 1;
		bar->SetRange(0, std::max(0.0f, full - shown));
		bar->SetProportion(std::min(1.0f, shown / full));
		bar->SetSteps(16, shown);
	}
}


void
PreviewView::Draw(BRect updateRect)
{
	BRect target(0, 0, PreviewWidth() * fZoom - 1, PreviewHeight() * fZoom - 1);
	SetHighColor(fTheme.bg[kPanel]);
	FillRect(Bounds());
	// no filter flag: enlarged pixels stay sharp
	DrawBitmap(fBitmap, fBitmap->Bounds(), target);
	_DrawHighlight();
}


// where Render() puts things in a color of "role"
int32
PreviewView::_Places(int32 role, BRect* places) const
{
	int32 n = 0;
	const BRect list = R(8, 208, 196, 308);
	switch (role) {
		case kPanel:
			places[n++] = R(0, 43, kWidth - 1, kHeight - 1);
			break;
		case kDocument:
			places[n++] = R(8, 144, 132, 168);
			places[n++] = R(142, 144, 266, 168);
			places[n++] = R(240, 250, 408, 308);
			break;
		case kControl:
			for (int i = 0; i < 4; i++)
				places[n++] = R(8 + i * 64, 52, 66 + i * 64, 82);
			places[n++] = R(276, 144, 412, 168);
			places[n++] = R(8, 178, 87, 201);
			places[n++] = R(162, 355, 178, 374);
			break;
		case kMenu:
			places[n++] = R(0, 22, kWidth - 1, 42);
			places[n++] = R(270, 43, 412, 120);
			break;
		case kSelection:
			places[n++] = R(271, 68, 411, 86);
			places[n++] = BRect(list.left, list.top + S(20), list.right, list.top + S(40) - 1);
			break;
		case kList:
			places[n++] = list;
			break;
		case kTooltip:
			places[n++] = R(240, 214, 408, 240);
			break;
		case kWindowTab:
			places[n++] = R(0, 0, 150, 22);
			break;
		case kAccent:
			if (fTheme.buttonCaps > 0 && fTheme.capColor.alpha == 0) {
				places[n++] = R(8, 52, 66, 82);
				places[n++] = R(136, 52, 194, 82);
				places[n++] = R(200, 52, 258, 82);
			}
			places[n++] = R(72, 52, 130, 82);	// default button
			for (int i = 1; i < 4; i++)
				places[n++] = R(10 + i * 64, 94, 25 + i * 64, 109);
			for (int i = 1; i < 3; i++)
				places[n++] = R(10 + i * 64, 118, 25 + i * 64, 133);
			places[n++] = R(142, 144, 266, 168);	// focused field
			places[n++] = R(8, 197, 87, 201);		// line under the tab
			places[n++] = R(248, 277, 320, 295);	// link
			places[n++] = R(8, 322, 268, 338);		// progress
			places[n++] = R(8, 361, 178, 368);		// slider
			break;
		case kBorder:
			for (int i = 0; i < 4; i++)
				places[n++] = R(8 + i * 64, 52, 66 + i * 64, 82);
			places[n++] = R(10, 94, 25, 109);
			places[n++] = R(10, 118, 25, 133);
			places[n++] = R(8, 144, 132, 168);
			places[n++] = R(276, 144, 412, 168);
			places[n++] = R(270, 43, 412, 120);
			places[n++] = R(88, 197, 247, 201);
			places[n++] = list.InsetByCopy(-1, -1);
			break;
		case kScrollBar:
		{
			const float left = list.right + S(2);
			places[n++] = BRect(left, list.top, left + fTheme.scrollWidth, list.bottom);
			places[n++] = R(8, 322, 412, 338);	// trough of the progress bar
			break;
		}
		case kMark:
			for (int i = 1; i < 4; i++)
				places[n++] = R(10 + i * 64, 94, 25 + i * 64, 109);
			for (int i = 1; i < 3; i++)
				places[n++] = R(10 + i * 64, 118, 25 + i * 64, 133);
			break;
	}
	return n;
}


void
PreviewView::_DrawHighlight()
{
	if (fHighlight < 0)
		return;
	const float wave = sinf((float)(fPulseTime % kPulse) / kPulse * 3.14159265f);
	const uint8 alpha = (uint8)(255 * wave);

	BRect places[kMaxPlaces];
	const int32 count = _Places(fHighlight, places);
	PushState();
	SetDrawingMode(B_OP_ALPHA);
	SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	for (int32 i = 0; i < count; i++) {
		const BRect& place = places[i];
		const BRect r(place.left * fZoom, place.top * fZoom,
			(place.right + 1) * fZoom - 1, (place.bottom + 1) * fZoom - 1);
		// bright inside a dark edge: one of the two shows on any theme
		SetHighColor(255, 40, 170, alpha);
		StrokeRect(r.InsetByCopy(-1, -1));
		StrokeRect(r.InsetByCopy(-2, -2));
		SetHighColor(0, 0, 0, alpha);
		StrokeRect(r.InsetByCopy(-3, -3));
		SetHighColor(255, 255, 255, alpha);
		StrokeRect(r);
	}
	PopState();
}


void
PreviewView::_Text(BView* view, const char* text, BPoint where, rgb_color color)
{
	view->PushState();
	view->SetDrawingMode(B_OP_OVER);
	view->SetHighColor(color);
	view->DrawString(text, where);
	view->PopState();
}


// What a real check box or radio button lets a mark reach: its view starts at
// the box's left edge and two pixels above it.
static void
_ClipLikeAControl(BView* view, BRect box)
{
	const float s = FontScale();
	BRegion region(BRect(box.left, box.top - roundf(2 * s), box.right + roundf(40 * s),
		box.bottom + roundf(3 * s)));
	view->ConstrainClippingRegion(&region);
}


void
PreviewView::_Render()
{
	if (!fBitmap->Lock())
		return;

	if (fLook == NULL)
		fLook = new EditorLook(fTheme, false);
	fLook->SetTheme(fTheme);
	fLook->SetClock(fTime);
	BControlLook& look = fSystem ? *be_control_look
		: *static_cast<BControlLook*>(fLook);
	// while playing, things get switched on and off so there is something to see
	const bool playing = fTime >= 0;
	const bool touched = playing && fTime / 800000 % 2 == 1;
	BView* v = fCanvas;
	const Theme& t = fTheme;
	const BRect all = fBitmap->Bounds();
	const rgb_color panel = t.bg[kPanel];
	const rgb_color control = t.bg[kControl];
	const uint32 borders = BControlLook::B_ALL_BORDERS;

	v->SetFont(be_plain_font);
	v->SetHighColor(panel);
	v->FillRect(all);
	v->SetLowColor(panel);

	// window tab
	v->SetHighColor(t.bg[kWindowTab]);
	v->FillRect(R(0, 0, 150, 22));
	_Text(v, t.name, P(10, 15), t.fg[kWindowTab]);

	// menu bar and an open menu
	BRect r = R(0, 22, kWidth - 1, 42);
	look.DrawMenuBarBackground(v, r, all, panel, 0, borders);
	_Text(v, "File", P(10, 36), t.fg[kMenu]);
	_Text(v, "Edit", P(46, 36), t.fg[kMenu]);
	BRect menu = R(270, 43, 412, 120);
	r = menu;
	look.DrawMenuBackground(v, r, all, panel, 0, borders);
	v->SetHighColor(t.bg[kBorder]);
	v->StrokeRect(menu);
	// (while playing the highlight goes back and forth, to show how it arrives)
	const bool upper = touched && (fTheme.animations & kAnimMenuFade) != 0;
	r = upper ? R(271, 48, 411, 66) : R(271, 68, 411, 86);
	look.DrawMenuItemBackground(v, r, all, panel, BControlLook::B_ACTIVATED, borders);
	_Text(v, "Open", P(284, 61), upper ? t.fg[kSelection] : t.fg[kMenu]);
	_Text(v, "Recent", P(284, 81), upper ? t.fg[kMenu] : t.fg[kSelection]);
	r = R(398, 72, 406, 82);
	look.DrawArrowShape(v, r, all, upper ? t.fg[kMenu] : t.fg[kSelection],
		BControlLook::B_RIGHT_ARROW, 0, B_NO_TINT);
	v->SetHighColor(t.bg[kBorder]);
	v->StrokeLine(P(278, 94), P(404, 94));
	_Text(v, "Quit", P(284, 112), t.fg[kMenu]);

	// buttons: normal, default, pressed, disabled
	const uint32 states[] = { 0, BControlLook::B_DEFAULT_BUTTON, BControlLook::B_ACTIVATED,
		BControlLook::B_DISABLED };
	const char* const labels[] = { "Button", "Default", "Pressed", "Off" };
	for (int i = 0; i < 4; i++) {
		r = R(8 + i * 64, 52, 66 + i * 64, 82);
		uint32 state = states[i];
		if (i == 0 && touched)
			state |= BControlLook::B_HOVER;
		// (a press to show the ripple)
		if (i == 2 && playing && fTime % 800000 > 400000)
			state = 0;
		look.DrawButtonFrame(v, r, all, control, panel, state, borders);
		look.DrawButtonBackground(v, r, all, control, state, borders);
		rgb_color text = t.fg[kControl];
		if (states[i] == BControlLook::B_DISABLED)
			text.alpha = 110;
		v->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		v->PushState();
		v->SetDrawingMode(B_OP_ALPHA);
		v->SetHighColor(text);
		v->DrawString(labels[i],
			BPoint((r.left + r.right - v->StringWidth(labels[i])) / 2,
				S(71)));
		v->PopState();
	}

	// check boxes and radio buttons: off, on, partial or disabled
	const uint32 checks[] = { 0, BControlLook::B_ACTIVATED,
		BControlLook::B_PARTIALLY_ACTIVATED,
		BControlLook::B_ACTIVATED | BControlLook::B_DISABLED };
	const char* const checkLabels[] = { "Off", "On", "Part", "Locked" };
	for (int i = 0; i < 4; i++) {
		r = R(10 + i * 64, 94, 25 + i * 64, 109);
		_ClipLikeAControl(v, r);
		look.DrawCheckBox(v, r, all, panel,
			i == 0 && touched ? (uint32)BControlLook::B_ACTIVATED : checks[i]);
		v->ConstrainClippingRegion(NULL);
		_Text(v, checkLabels[i], P(30 + i * 64, 106), t.fg[kPanel]);
	}
	for (int i = 0; i < 3; i++) {
		r = R(10 + i * 64, 118, 25 + i * 64, 133);
		uint32 state = i == 0 ? 0 : (i == 1 ? (uint32)BControlLook::B_ACTIVATED
			: BControlLook::B_ACTIVATED | BControlLook::B_DISABLED);
		if (playing && i < 2)
			state = (i == 0) == touched ? (uint32)BControlLook::B_ACTIVATED : 0;
		_ClipLikeAControl(v, r);
		look.DrawRadioButton(v, r, all, panel, state);
		v->ConstrainClippingRegion(NULL);
		_Text(v, i == 0 ? "One" : (i == 1 ? "Two" : "Three"), P(30 + i * 64, 130),
			t.fg[kPanel]);
	}

	// text field, focused text field, menu field
	for (int i = 0; i < 2; i++) {
		r = R(8 + i * 134, 144, 132 + i * 134, 168);
		look.DrawTextControlBorder(v, r, all, panel,
			i == 1 ? BControlLook::B_FOCUSED : 0, borders);
		v->SetHighColor(t.bg[kDocument]);
		v->FillRect(r);
		_Text(v, i == 0 ? "Text field" : "Focused", BPoint(r.left + S(6), S(160)),
			t.fg[kDocument]);
	}
	r = R(276, 144, 412, 168);
	look.DrawMenuFieldFrame(v, r, all, control, panel, 0, borders);
	look.DrawMenuFieldBackground(v, r, all, control, true, 0);
	_Text(v, "Pop-up choice", BPoint(r.left + S(6), S(160)), t.fg[kControl]);

	// tabs
	for (int i = 0; i < 3; i++) {
		r = R(8 + i * 80, 178, 87 + i * 80, 201);
		// (the selected tab changes while playing, if its line slides)
		const int selected = touched && (fTheme.animations & kAnimTabSlide) != 0 ? 2 : 0;
		if (i == selected)
			look.DrawActiveTab(v, r, all, panel, 0, borders);
		else
			look.DrawInactiveTab(v, r, all, panel, 0, borders);
		_Text(v, i == 0 ? "General" : (i == 1 ? "Colors" : "More"),
			P(24 + i * 80, 194), i == selected ? t.fg[kControl] : t.fg[kPanel]);
	}

	// list with a scroll bar
	BRect list = R(8, 208, 196, 308);
	v->SetHighColor(t.bg[kList]);
	v->FillRect(list);
	v->SetHighColor(t.bg[kBorder]);
	v->StrokeRect(list.InsetByCopy(-1, -1));
	for (int i = 0; i < 5; i++) {
		if (i == 1) {
			v->SetHighColor(t.bg[kSelection]);
			v->FillRect(BRect(list.left, list.top + S(20), list.right, list.top + S(40) - 1));
		}
		char row[32];
		snprintf(row, sizeof(row), "List item %d", i + 1);
		_Text(v, row, BPoint(S(16), list.top + S(14 + i * 20)),
			i == 1 ? t.fg[kSelection] : t.fg[kList]);
	}
	// the scroll bar is as wide as the theme says, as on the system, and
	// goes by the list, which is placed already
	float width = t.scrollWidth;
	float left = list.right + S(2);
	r.Set(left, list.top, left + width, list.top + width);
	look.DrawScrollBarButton(v, r, all, panel, panel, 0, BControlLook::B_UP_ARROW,
		B_VERTICAL);
	r.Set(left, list.bottom - width, left + width, list.bottom);
	look.DrawScrollBarButton(v, r, all, panel, panel, 0, BControlLook::B_DOWN_ARROW,
		B_VERTICAL);
	r.Set(left, list.top + width + 1, left + width, list.bottom - width - 1);
	look.DrawScrollBarBackground(v, r, all, panel, 0, B_VERTICAL);
	r.bottom = r.top + S(40);
	look.DrawScrollBarThumb(v, r, all, panel, 0, B_VERTICAL);

	// tooltip
	r = R(240, 214, 408, 240);
	v->SetHighColor(t.bg[kTooltip]);
	v->FillRoundRect(r, S(4), S(4));
	_Text(v, "A helpful tooltip", P(250, 231), t.fg[kTooltip]);

	// accent link and document
	r = R(240, 250, 408, 308);
	v->SetHighColor(t.bg[kDocument]);
	v->FillRect(r);
	_Text(v, "Document text", P(250, 270), t.fg[kDocument]);
	_Text(v, "and a link", P(250, 290), t.bg[kAccent]);

	// progress and slider
	r = R(8, 322, 412, 338);
	look.DrawStatusBar(v, r, all, panel, ui_color(B_STATUS_BAR_COLOR), S(260));
	r = R(8, 362, 412, 367);
	look.DrawSliderBar(v, r, all, panel, t.bg[kAccent], t.bg[kBorder], 0.4f, 0,
		B_HORIZONTAL);
	r = R(162, 355, 178, 374);
	look.DrawSliderThumb(v, r, all, control, 0, B_HORIZONTAL);

	v->Sync();
	fBitmap->Unlock();
}


// #pragma mark - ColorWell


ColorWell::ColorWell(const char* name, int32 index)
	:
	BView(name, B_WILL_DRAW),
	fColor(make_color(0, 0, 0)),
	fIndex(index),
	fSelected(false)
{
	SetExplicitMinSize(BSize(56, 30));
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, 30));
}


void
ColorWell::SetColor(rgb_color color)
{
	fColor = color;
	Invalidate();
}


void
ColorWell::SetSelected(bool selected)
{
	fSelected = selected;
	Invalidate();
}


void
ColorWell::Draw(BRect updateRect)
{
	BRect bounds = Bounds();
	for (int y = 0; y <= bounds.Height() / 8; y++) {
		for (int x = 0; x <= bounds.Width() / 8; x++) {
			SetHighColor((x + y) % 2 == 0 ? make_color(255, 255, 255)
				: make_color(190, 190, 190));
			FillRect(BRect(x * 8, y * 8, x * 8 + 7, y * 8 + 7));
		}
	}
	SetDrawingMode(B_OP_ALPHA);
	SetHighColor(fColor);
	FillRect(bounds);
	SetDrawingMode(B_OP_COPY);
	SetHighColor(ui_color(fSelected ? B_KEYBOARD_NAVIGATION_COLOR : B_CONTROL_BORDER_COLOR));
	StrokeRect(bounds);
	if (fSelected)
		StrokeRect(bounds.InsetByCopy(1, 1));
}


void
ColorWell::MouseDown(BPoint where)
{
	BMessage message(kMsgWellClicked);
	message.AddInt32("index", fIndex);
	Window()->PostMessage(&message);
}


// #pragma mark - EyeDropper


EyeDropper::EyeDropper()
	:
	BView("eyedropper", B_WILL_DRAW),
	fPicking(false)
{
	SetExplicitMinSize(BSize(30, 30));
	SetExplicitMaxSize(BSize(30, 30));
	SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	SetToolTip("Press, move to any pixel on the screen, release");
}


void
EyeDropper::Draw(BRect updateRect)
{
	SetPenSize(3);
	SetHighUIColor(B_PANEL_TEXT_COLOR);
	StrokeLine(BPoint(7, 23), BPoint(17, 13));
	FillEllipse(BPoint(21, 9), 5, 5);
	SetPenSize(1);
	StrokeLine(BPoint(14, 9), BPoint(21, 16));
}


void
EyeDropper::MouseDown(BPoint where)
{
	fPicking = true;
	SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
}


void
EyeDropper::MouseUp(BPoint where)
{
	if (!fPicking)
		return;
	fPicking = false;

	ConvertToScreen(&where);
	BRect pixel(where.x, where.y, where.x, where.y);
	BBitmap* shot = NULL;
	BScreen screen(Window());
	if (screen.GetBitmap(&shot, false, &pixel) != B_OK || shot == NULL)
		return;
	if (shot->ColorSpace() == B_RGB32 || shot->ColorSpace() == B_RGBA32) {
		const uint8* bits = (const uint8*)shot->Bits();
		rgb_color color = make_color(bits[2], bits[1], bits[0]);
		BMessage message(kMsgPicked);
		message.AddData("color", B_RGB_COLOR_TYPE, &color, sizeof(color));
		Window()->PostMessage(&message);
	}
	delete shot;
}
