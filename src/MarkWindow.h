// A small grid to draw a check mark, radio mark or arrow on. Every change is sent to the
// editor right away.
#ifndef CE_MARK_WINDOW_H
#define CE_MARK_WINDOW_H

#include <Messenger.h>
#include <Window.h>

#include "Theme.h"

enum { kMsgMarkChanged = 'mark', kMsgMarkColor = 'mkcl',
	kMsgMarkShadow = 'mksh' };

class BCheckBox;
class BColorControl;
class BSlider;
class BView;

class MarkWindow : public BWindow {
public:
							// color: the one chosen (alpha 0: none), shown: what it
							// draws with then, back: what it is drawn on. shadow: its
							// own (below 0: none chosen), usual: the theme's
							MarkWindow(const Mark& mark, int32 kind, BMessenger editor,
								BRect over, rgb_color color, rgb_color shown, rgb_color back,
								float shadow, float usual);

	virtual	void			MessageReceived(BMessage* message);

private:
			void			_Changed();
			void			_SendColor();
			void			_SendShadow();

			Mark			fMark;
			int32			fKind;
			bool			fNewLine;
			BMessenger		fEditor;
			BView*			fCanvas;
			BCheckBox*		fFilled;
			BColorControl*	fPicker;
			rgb_color		fColor;
			rgb_color		fShown;
			rgb_color		fInk;
			rgb_color		fBack;
			BCheckBox*		fOwnShadow;
			BSlider*		fShadow;
			float			fUsual;
			float			fShadowNow;		// what the grid shows
};

#endif
