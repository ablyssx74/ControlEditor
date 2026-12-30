#include "MarkWindow.h"

#include <Button.h>
#include <CheckBox.h>
#include <LayoutBuilder.h>
#include <StringView.h>

#include <algorithm>
#include <math.h>

#include "EditorLook.h"

enum { kMsgPoint = 'mpnt', kMsgNewLine = 'mnew', kMsgUndo = 'mund', kMsgClear = 'mclr',
	kMsgFilled = 'mfil' };

static const float kStep = 18;
static const float kMargin = 12;


class MarkCanvas : public BView {
public:
	MarkCanvas(const Mark* mark)
		:
		BView("canvas", B_WILL_DRAW),
		fMark(mark)
	{
		BSize size(kMarkGrid * kStep + 2 * kMargin, kMarkGrid * kStep + 2 * kMargin);
		SetExplicitMinSize(size);
		SetExplicitMaxSize(size);
	}

	virtual void Draw(BRect updateRect)
	{
		BRect grid(kMargin, kMargin, kMargin + kMarkGrid * kStep,
			kMargin + kMarkGrid * kStep);
		SetHighColor(255, 255, 255);
		FillRect(Bounds());
		SetHighColor(215, 215, 222);
		for (int32 i = 0; i <= kMarkGrid; i++) {
			StrokeLine(BPoint(grid.left + i * kStep, grid.top),
				BPoint(grid.left + i * kStep, grid.bottom));
			StrokeLine(BPoint(grid.left, grid.top + i * kStep),
				BPoint(grid.right, grid.top + i * kStep));
		}
		SetDrawingMode(B_OP_ALPHA);
		SetHighColor(40, 90, 200, 170);
		EditorLook::DrawMark(this, *fMark, grid, 1);
		SetDrawingMode(B_OP_COPY);
		SetHighColor(20, 30, 60);
		for (int32 i = 0; i < fMark->count; i++) {
			FillEllipse(BPoint(grid.left + fMark->x[i] * kStep,
				grid.top + fMark->y[i] * kStep), 3, 3);
		}
	}

	virtual void MouseDown(BPoint where)
	{
		BMessage message(kMsgPoint);
		message.AddInt32("x", (int32)roundf((where.x - kMargin) / kStep));
		message.AddInt32("y", (int32)roundf((where.y - kMargin) / kStep));
		Window()->PostMessage(&message);
	}

private:
	const Mark* fMark;
};


MarkWindow::MarkWindow(const Mark& mark, bool radio, BMessenger editor, BRect over)
	:
	BWindow(BRect(0, 0, 100, 100), radio ? "Radio mark" : "Check mark", B_FLOATING_WINDOW_LOOK,
		B_NORMAL_WINDOW_FEEL,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_NOT_RESIZABLE
			| B_ASYNCHRONOUS_CONTROLS | B_CLOSE_ON_ESCAPE),
	fMark(mark),
	fRadio(radio),
	fNewLine(false),
	fEditor(editor)
{
	fCanvas = new MarkCanvas(&fMark);
	fFilled = new BCheckBox("filled", "Filled shape", new BMessage(kMsgFilled));
	fFilled->SetValue(fMark.filled ? B_CONTROL_ON : B_CONTROL_OFF);

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(new BStringView(NULL, "Click the grid to add points."))
		.Add(fCanvas)
		.Add(fFilled)
		.AddGroup(B_HORIZONTAL)
			.Add(new BButton("New line", new BMessage(kMsgNewLine)))
			.Add(new BButton("Undo", new BMessage(kMsgUndo)))
			.Add(new BButton("Clear", new BMessage(kMsgClear)))
		.End();

	CenterIn(over);
}


void
MarkWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgPoint:
			fMark.Add(message->GetInt32("x", 0), message->GetInt32("y", 0), fNewLine);
			fNewLine = false;
			_Changed();
			break;
		case kMsgNewLine:
			fNewLine = true;
			break;
		case kMsgUndo:
			if (fMark.count > 0)
				fMark.count--;
			fNewLine = false;
			_Changed();
			break;
		case kMsgClear:
			fMark.count = 0;
			_Changed();
			break;
		case kMsgFilled:
			fMark.filled = fFilled->Value() == B_CONTROL_ON;
			_Changed();
			break;
		default:
			BWindow::MessageReceived(message);
	}
}


void
MarkWindow::_Changed()
{
	fCanvas->Invalidate();
	BMessage message(kMsgMarkChanged);
	message.AddBool("radio", fRadio);
	message.AddData("mark", B_RAW_TYPE, &fMark, sizeof(fMark));
	fEditor.SendMessage(&message);
}
