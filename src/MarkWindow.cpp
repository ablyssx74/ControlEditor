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

static const float kStep = 15;
static const int32 kSquares = kMarkGrid + 2 * kMarkOver;
static const float kMargin = 12;


class MarkCanvas : public BView {
public:
	MarkCanvas(const Mark* mark)
		:
		BView("canvas", B_WILL_DRAW),
		fMark(mark)
	{
		BSize size(kSquares * kStep + 2 * kMargin, kSquares * kStep + 2 * kMargin);
		SetExplicitMinSize(size);
		SetExplicitMaxSize(size);
	}

	virtual void Draw(BRect updateRect)
	{
		BRect grid(kMargin, kMargin, kMargin + kSquares * kStep,
			kMargin + kSquares * kStep);
		BRect box = grid.InsetByCopy(kMarkOver * kStep, kMarkOver * kStep);
		SetHighColor(236, 236, 240);
		FillRect(Bounds());
		SetHighColor(255, 255, 255);
		FillRect(box);
		SetHighColor(210, 210, 218);
		for (int32 i = 0; i <= kSquares; i++) {
			StrokeLine(BPoint(grid.left + i * kStep, grid.top),
				BPoint(grid.left + i * kStep, grid.bottom));
			StrokeLine(BPoint(grid.left, grid.top + i * kStep),
				BPoint(grid.right, grid.top + i * kStep));
		}
		SetDrawingMode(B_OP_ALPHA);
		SetHighColor(40, 90, 200, 170);
		EditorLook::DrawMark(this, *fMark, box, 1);
		SetDrawingMode(B_OP_COPY);

		// the bounds of the check box or radio button, dashed
		SetHighColor(200, 40, 40);
		SetPenSize(2);
		for (float at = 0; at < box.Width(); at += 10) {
			float end = std::min(at + 5, box.Width());
			StrokeLine(BPoint(box.left + at, box.top), BPoint(box.left + end, box.top));
			StrokeLine(BPoint(box.left + at, box.bottom),
				BPoint(box.left + end, box.bottom));
			StrokeLine(BPoint(box.left, box.top + at), BPoint(box.left, box.top + end));
			StrokeLine(BPoint(box.right, box.top + at), BPoint(box.right, box.top + end));
		}
		SetPenSize(1);

		SetHighColor(20, 30, 60);
		for (int32 i = 0; i < fMark->count; i++) {
			FillEllipse(BPoint(box.left + fMark->x[i] * kStep,
				box.top + fMark->y[i] * kStep), 3, 3);
		}
	}

	virtual void MouseDown(BPoint where)
	{
		BMessage message(kMsgPoint);
		message.AddInt32("x", (int32)roundf((where.x - kMargin) / kStep) - kMarkOver);
		message.AddInt32("y", (int32)roundf((where.y - kMargin) / kStep) - kMarkOver);
		Window()->PostMessage(&message);
	}

private:
	const Mark* fMark;
};


MarkWindow::MarkWindow(const Mark& mark, int32 kind, BMessenger editor, BRect over)
	:
	BWindow(BRect(0, 0, 100, 100),
		kind == kDrawCorner ? "Button corner" : kind == kDrawGrip ? "Thumb grip"
			: kind == kDrawScroll ? "Scroll bar arrow" : kind == kDrawArrow ? "Arrow" : kind == kDrawRadio ? "Radio mark" : "Check mark", B_FLOATING_WINDOW_LOOK,
		B_NORMAL_WINDOW_FEEL,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_NOT_RESIZABLE
			| B_ASYNCHRONOUS_CONTROLS | B_CLOSE_ON_ESCAPE),
	fMark(mark),
	fKind(kind),
	fNewLine(false),
	fEditor(editor)
{
	fCanvas = new MarkCanvas(&fMark);
	fFilled = new BCheckBox("filled", "Filled shape", new BMessage(kMsgFilled));
	fFilled->SetValue(fMark.filled ? B_CONTROL_ON : B_CONTROL_OFF);

	const bool arrow = kind == kDrawArrow || kind == kDrawScroll;
	const char* lines[3] = {
		arrow ? "Click to add points. Draw it pointing up;"
			: "Click to add points. Dashed line: the box.",
		arrow ? "it is turned for the other directions."
			: "Outside it there is most room up and right;",
		arrow ? (kind == kDrawScroll ? "Left empty, the other arrows are used."
				: "Dashed line: the usual size of an arrow.")
			: "programs usually cut off the left side."
	};
	if (kind == kDrawCorner) {
		lines[0] = "The dashed square is a button's top left corner.";
		lines[1] = "Click its edge from the left side up to the top;";
		lines[2] = "it is mirrored to the other corners. Empty: round.";
		fFilled->SetEnabled(false);
	} else if (kind == kDrawGrip) {
		lines[0] = "Click to add points. Dashed line: the grip.";
		lines[1] = "It sits in the middle of the scroll thumb, only a";
		lines[2] = "few pixels: stay a little inside. Empty: none.";
	}
	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(new BStringView(NULL, lines[0]))
		.Add(new BStringView(NULL, lines[1]))
		.Add(new BStringView(NULL, lines[2]))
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
	message.AddInt32("kind", fKind);
	message.AddData("mark", B_RAW_TYPE, &fMark, sizeof(fMark));
	fEditor.SendMessage(&message);
}
