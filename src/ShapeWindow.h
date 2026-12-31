// Button and scroll bar shapes: their styles, the thumb's thickness, and a grid
// to paint the light and dark bands on. Every change goes to the editor at once;
// the corner and the grip are drawn in a MarkWindow the editor opens.
#ifndef CE_SHAPE_WINDOW_H
#define CE_SHAPE_WINDOW_H

#include <Messenger.h>
#include <Window.h>

#include "Theme.h"

enum { kMsgShapesChanged = 'shch', kMsgDrawCorner = 'dcrn', kMsgDrawGrip = 'dgrp',
	kMsgShapeColor = 'shcl', kMsgShapeColors = 'shcs' };

// the colors this window can set
enum { kShapeButton, kShapeText, kShapeThumb, kShapeTrack, kShapeGrip, kShapeColors };

// where a theme keeps one of them, and the color it shows as
rgb_color&	ShapeColorOf(Theme& theme, int32 which);
rgb_color	ShownShapeColor(const Theme& theme, int32 which);

class BColorControl;
class BMenuField;
class BPopUpMenu;
class BSlider;
class BView;

class ShapeWindow : public BWindow {
public:
							ShapeWindow(const Theme& theme, BMessenger editor, BRect over);

	virtual	void			MessageReceived(BMessage* message);

private:
			void			_Changed();

			int8			fShade[kShadeRows];
			int8			fShadeAcross[kShadeRows];
			BMessenger		fEditor;
			BPopUpMenu*		fButton;
			BPopUpMenu*		fScroll;
			BSlider*		fFill;
			BView*			fCanvas;
			BView*			fAcrossCanvas;
			BPopUpMenu*		fWhich;
			BColorControl*	fPicker;
			rgb_color		fColors[kShapeColors];
			void			_ShowColor();
};

#endif
