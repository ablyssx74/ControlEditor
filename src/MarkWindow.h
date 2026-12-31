// A small grid to draw a check mark, radio mark or arrow on. Every change is sent to the
// editor right away.
#ifndef CE_MARK_WINDOW_H
#define CE_MARK_WINDOW_H

#include <Messenger.h>
#include <Window.h>

#include "Theme.h"

enum { kMsgMarkChanged = 'mark' };

class BCheckBox;
class BView;

class MarkWindow : public BWindow {
public:
							MarkWindow(const Mark& mark, int32 kind, BMessenger editor,
								BRect over);

	virtual	void			MessageReceived(BMessage* message);

private:
			void			_Changed();

			Mark			fMark;
			int32			fKind;
			bool			fNewLine;
			BMessenger		fEditor;
			BView*			fCanvas;
			BCheckBox*		fFilled;
};

#endif
