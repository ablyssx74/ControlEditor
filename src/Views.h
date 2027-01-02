#ifndef CE_VIEWS_H
#define CE_VIEWS_H

#include <Bitmap.h>
#include <View.h>

class BMessageRunner;
class EditorLook;

#include "Theme.h"

enum {
	kMsgWellClicked = 'well',
	kMsgPicked = 'pick'
};

// Draws a sample of each control with the renderer into a bitmap, shown enlarged
// with hard pixel edges. Nothing system wide is involved.
class PreviewView : public BView {
public:
							PreviewView();
	virtual					~PreviewView();

			void			Update(const Theme& theme);
			// what programs look like now, instead of a theme from the editor
			void			ShowCurrent();
			void			SetZoom(int32 zoom);
			// shows the theme's animations for a few seconds
			void			Play();
			// pulses an outline around what is drawn in a color of this role
			void			Highlight(int32 role);
	virtual	void			MessageReceived(BMessage* message);
			BBitmap*		Bitmap() const { return fBitmap; }

	virtual	void			Draw(BRect updateRect);
	virtual	void			FrameResized(float width, float height);
	virtual	void			AttachedToWindow();
	virtual	BSize			MinSize();

private:
			void			_Render();
			void			_Text(BView* view, const char* text, BPoint where, rgb_color color);
			void			_ScrollRange();
			int32			_Places(int32 role, BRect* places) const;
			void			_DrawHighlight();

			Theme			fTheme;
			BBitmap*		fBitmap;
			BView*			fCanvas;
			int32			fZoom;
			EditorLook*		fLook;
			BMessageRunner*	fPlayer;
			bigtime_t		fTime;		// while playing, else -1
			bool			fCurrent;	// ShowCurrent()
			bool			fSystem;	// draw with the system's control look
			BMessageRunner*	fPulser;
			int32			fHighlight;	// a role, or -1
			bigtime_t		fPulseTime;
};

// A color over a checkerboard, so that transparency shows.
class ColorWell : public BView {
public:
							ColorWell(const char* name, int32 index);

			void			SetColor(rgb_color color);
			void			SetSelected(bool selected);

	virtual	void			Draw(BRect updateRect);
	virtual	void			MouseDown(BPoint where);

private:
			rgb_color		fColor;
			int32			fIndex;
			bool			fSelected;
};

// Press here, move anywhere on the screen, release: that pixel is picked.
class EyeDropper : public BView {
public:
							EyeDropper();

	virtual	void			Draw(BRect updateRect);
	virtual	void			MouseDown(BPoint where);
	virtual	void			MouseUp(BPoint where);

private:
			bool			fPicking;
};

#endif
