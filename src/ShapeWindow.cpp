#include "ShapeWindow.h"

#include <Button.h>
#include <ColorControl.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <Slider.h>
#include <StringView.h>

#include <algorithm>
#include <math.h>
#include <string.h>

enum { kMsgStyle = 'styl', kMsgShade = 'shad', kMsgClearShade = 'cshd',
	kMsgClearAcross = 'csha', kMsgWhich = 'whch',
	kMsgPick = 'pick' };

static const float kCell = 14;


// One row per band from top to bottom; the further right, the lighter.
// Sideways: one column per band from left to right; the further up, the lighter.
class ShadeCanvas : public BView {
public:
	ShadeCanvas(int8* shade, bool sideways)
		:
		BView("shade", B_WILL_DRAW),
		fShade(shade), fSideways(sideways), fPainting(false)
	{
		const float levels = (2 * kShadeSteps + 1) * kCell;
		const float bands = kShadeRows * kCell;
		BSize size(sideways ? bands : levels, sideways ? levels : bands);
		SetExplicitMinSize(size);
		SetExplicitMaxSize(size);
	}

	virtual void Draw(BRect updateRect)
	{
		// its own backdrop, so the darkest cells show on a dark panel too
		SetHighColor(236, 236, 240);
		FillRect(Bounds());
		for (int32 row = 0; row < kShadeRows; row++) {
			for (int32 column = 0; column <= 2 * kShadeSteps; column++) {
				int32 level = 128 + (column - kShadeSteps) * 26;
				const int32 x = fSideways ? row : column;
				const int32 y = fSideways ? 2 * kShadeSteps - column : row;
				BRect cell(x * kCell, y * kCell, (x + 1) * kCell - 2, (y + 1) * kCell - 2);
				SetHighColor(level, level, level);
				FillRect(cell);
				if (fShade[row] == column - kShadeSteps) {
					SetHighColor(220, 60, 40);
					SetPenSize(2);
					StrokeRect(cell.InsetByCopy(1, 1));
					SetPenSize(1);
				}
			}
		}
	}

	virtual void MouseDown(BPoint where)
	{
		SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
		fPainting = true;
		_Paint(where);
	}

	virtual void MouseMoved(BPoint where, uint32 transit, const BMessage* drag)
	{
		if (fPainting)
			_Paint(where);
	}

	virtual void MouseUp(BPoint where)
	{
		fPainting = false;
	}

private:
	void _Paint(BPoint where)
	{
		int32 row = (int32)floorf((fSideways ? where.x : where.y) / kCell);
		int32 step = fSideways ? kShadeSteps - (int32)floorf(where.y / kCell)
			: (int32)floorf(where.x / kCell) - kShadeSteps;
		if (row < 0 || row >= kShadeRows)
			return;
		step = std::max(-kShadeSteps, std::min(kShadeSteps, step));
		if (fShade[row] == step)
			return;
		fShade[row] = step;
		Invalidate();
		Window()->PostMessage(kMsgShade);
	}

	int8*	fShade;
	bool	fSideways;
	bool	fPainting;
};


rgb_color&
ShapeColorOf(Theme& theme, int32 which)
{
	switch (which) {
		case kShapeButton:
			return theme.bg[kControl];
		case kShapeText:
			return theme.fg[kControl];
		case kShapeThumb:
			return theme.fg[kScrollBar];
		case kShapeTrack:
			return theme.bg[kScrollBar];
		default:
			return theme.gripColor;
	}
}


rgb_color
ShownShapeColor(const Theme& theme, int32 which)
{
	if (which == kShapeGrip && theme.gripColor.alpha == 0)
		return theme.bg[kScrollBar];
	return ShapeColorOf(const_cast<Theme&>(theme), which);
}


static BPopUpMenu*
StyleMenu(int32 marked)
{
	static const char* const kNames[] = { "Flat", "Pill", "Glossy" };
	BPopUpMenu* menu = new BPopUpMenu("style");
	for (int i = 0; i < kBodyStyles; i++) {
		BMenuItem* item = new BMenuItem(kNames[i], new BMessage(kMsgStyle));
		item->SetMarked(i == marked);
		menu->AddItem(item);
	}
	return menu;
}


ShapeWindow::ShapeWindow(const Theme& theme, BMessenger editor, BRect over)
	:
	BWindow(BRect(0, 0, 100, 100), "Buttons and scroll bars", B_FLOATING_WINDOW_LOOK,
		B_NORMAL_WINDOW_FEEL,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_NOT_RESIZABLE
			| B_ASYNCHRONOUS_CONTROLS | B_CLOSE_ON_ESCAPE),
	fEditor(editor)
{
	memcpy(fShade, theme.shade, sizeof(fShade));
	memcpy(fShadeAcross, theme.shadeAcross, sizeof(fShadeAcross));
	fButton = StyleMenu(theme.buttonStyle);
	fScroll = StyleMenu(theme.scrollStyle);
	fFill = new BSlider("fill", "Thumb thickness", new BMessage(kMsgStyle), 30, 100,
		B_HORIZONTAL);
	fFill->SetModificationMessage(new BMessage(kMsgStyle));
	fFill->SetValue((int32)(theme.thumbFill * 100 + 0.5f));
	fCanvas = new ShadeCanvas(fShade, false);
	fAcrossCanvas = new ShadeCanvas(fShadeAcross, true);

	static const char* const kColorNames[] = { "Button face", "Button text", "Scroll thumb",
		"Scroll track", "Thumb grip" };
	fWhich = new BPopUpMenu("color");
	for (int32 i = 0; i < kShapeColors; i++) {
		BMenuItem* item = new BMenuItem(kColorNames[i], new BMessage(kMsgWhich));
		item->SetMarked(i == 0);
		fWhich->AddItem(item);
		fColors[i] = ShownShapeColor(theme, i);
	}
	fPicker = new BColorControl(B_ORIGIN, B_CELLS_32x8, 4, "picker", new BMessage(kMsgPick));
	fPicker->SetValue(fColors[0]);

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.AddGroup(B_HORIZONTAL)
			.Add(new BMenuField("Buttons:", fButton))
			.Add(new BButton("Draw corner" B_UTF8_ELLIPSIS, new BMessage(kMsgDrawCorner)))
		.End()
		.AddGroup(B_HORIZONTAL)
			.Add(new BMenuField("Scroll bar:", fScroll))
			.Add(new BButton("Draw grip" B_UTF8_ELLIPSIS, new BMessage(kMsgDrawGrip)))
		.End()
		.Add(fFill)
		.Add(new BMenuField("Color:", fWhich))
		.Add(fPicker)
		.AddStrut(B_USE_SMALL_SPACING)
		.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
			.Add(new BStringView(NULL, "Top to bottom"), 0, 0)
			.Add(new BStringView(NULL, "Left to right"), 1, 0)
			.Add(fCanvas, 0, 1)
			.Add(fAcrossCanvas, 1, 1)
			.Add(new BButton("Clear", new BMessage(kMsgClearShade)), 0, 2)
			.Add(new BButton("Clear", new BMessage(kMsgClearAcross)), 1, 2)
		.End()
		.Add(new BStringView(NULL, "Lighter is to the right, or up."))
		.Add(new BStringView(NULL, "An upright scroll thumb turns both on their side."));

	// beside the editor's middle, over the colors, so the preview stays in view
	MoveTo(over.left + 20, over.top + 60);
}


void
ShapeWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgStyle:
		case kMsgShade:
			_Changed();
			break;
		case kMsgClearShade:
			memset(fShade, 0, sizeof(fShade));
			fCanvas->Invalidate();
			_Changed();
			break;
		case kMsgClearAcross:
			memset(fShadeAcross, 0, sizeof(fShadeAcross));
			fAcrossCanvas->Invalidate();
			_Changed();
			break;
		case kMsgWhich:
			_ShowColor();
			break;
		case kMsgPick:
		{
			int32 which = fWhich->IndexOf(fWhich->FindMarked());
			rgb_color color = fPicker->ValueAsColor();
			// the opacity set in the editor stays
			color.alpha = fColors[which].alpha > 0 ? fColors[which].alpha : 255;
			fColors[which] = color;
			BMessage picked(kMsgShapeColor);
			picked.AddInt32("which", which);
			picked.AddData("color", B_RGB_COLOR_TYPE, &color, sizeof(color));
			fEditor.SendMessage(&picked);
			break;
		}
		case kMsgShapeColors:
		{
			const void* data;
			ssize_t size;
			if (message->FindData("colors", B_RAW_TYPE, &data, &size) == B_OK
				&& size == sizeof(fColors)) {
				memcpy(static_cast<void*>(fColors), data, size);
				_ShowColor();
			}
			break;
		}
		case kMsgDrawCorner:
		case kMsgDrawGrip:
			fEditor.SendMessage(message->what);
			break;
		default:
			BWindow::MessageReceived(message);
	}
}


void
ShapeWindow::_ShowColor()
{
	fPicker->SetValue(fColors[fWhich->IndexOf(fWhich->FindMarked())]);
}


void
ShapeWindow::_Changed()
{
	BMessage message(kMsgShapesChanged);
	message.AddInt32("button", fButton->IndexOf(fButton->FindMarked()));
	message.AddInt32("scroll", fScroll->IndexOf(fScroll->FindMarked()));
	message.AddFloat("fill", fFill->Value() / 100.0f);
	message.AddData("shade", B_RAW_TYPE, fShade, sizeof(fShade));
	message.AddData("shade.across", B_RAW_TYPE, fShadeAcross, sizeof(fShadeAcross));
	fEditor.SendMessage(&message);
}
