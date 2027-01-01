#ifndef CE_COMPARE_WINDOW_H
#define CE_COMPARE_WINDOW_H

#include <String.h>
#include <Window.h>

class BPopUpMenu;
class PreviewView;

enum {
	kMsgCompareFront = 'cfrn',	// come forward
	kMsgCompareRefresh = 'crfs'	// something was applied, reverted or saved
};

// A second preview to hold against the editor's: what is applied now, a
// template or a saved mockup.
class CompareWindow : public BWindow {
public:
							CompareWindow(BRect over, int32 zoom);

	virtual	void			MessageReceived(BMessage* message);

private:
			void			_FillMenu();
			void			_Show();

			BPopUpMenu*		fChoices;
			PreviewView*	fPreview;
			int32			fTemplate;	// -1: not a template
			BString			fPath;		// of a mockup; both unset: what is applied
};

#endif
