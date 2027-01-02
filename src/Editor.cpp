// ControlEditor: make your own control look without touching the system libraries.
#include <Alert.h>
#include <image.h>
#include <Application.h>
#include <Button.h>
#include <CheckBox.h>
#include <ColorControl.h>
#include <Directory.h>
#include <Entry.h>
#include <LayoutBuilder.h>
#include <List.h>
#include <ListView.h>
#include <MenuBar.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <Roster.h>
#include <ScrollView.h>
#include <Slider.h>
#include <StringItem.h>
#include <StringView.h>
#include <TabView.h>
#include <TextControl.h>
#include <TranslationUtils.h>
#include <TranslatorFormats.h>
#include <TranslatorRoster.h>
#include <BitmapStream.h>
#include <File.h>
#include <FilePanel.h>
#include <GroupView.h>
#include <Path.h>
#include <Window.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Apply.h"
#include "CompareWindow.h"
#include "MarkWindow.h"
#include "ShapeWindow.h"
#include "Theme.h"
#include "Views.h"

static const char* const kSignature = "application/x-vnd.ablyss-ControlEditor";

enum {
	kMsgRole = 'role', kMsgColor = 'colr', kMsgAlpha = 'alph', kMsgHex = 'hexc',
	kMsgShape = 'shap', kMsgZoom = 'zoom', kMsgTemplate = 'tmpl', kMsgMockup = 'mock',
	kMsgSave = 'save', kMsgApply = 'aply', kMsgRevert = 'rvrt', kMsgDrawCheck = 'dchk',
	kMsgDrawRadio = 'drad', kMsgDrawArrow = 'darr',
	kMsgDrawScroll = 'dscr', kMsgAbout = 'abou', kMsgShapeWindow = 'shwn', kMsgPlay = 'play',
	kMsgCompare = 'cmpw',
	kMsgDelete = 'delm', kMsgImport = 'impt', kMsgExport = 'expt', kMsgDrawCap = 'dcap'
};


static BString
AddOnSource()
{
	int32 cookie = 0;
	image_info info;
	while (get_next_image_info(B_CURRENT_TEAM, &cookie, &info) == B_OK) {
		if (info.type != B_APP_IMAGE)
			continue;
		BPath path(info.name);
		if (path.GetParent(&path) != B_OK || path.Append("ControlEditorLook") != B_OK)
			break;
		return BString(path.Path());
	}
	return BString();
}


// a template by name, or a theme file
static status_t
FindTheme(const char* name, Theme& theme)
{
	for (int32 i = 0; i < CountTemplates(); i++) {
		if (strcasecmp(name, TemplateName(i)) == 0) {
			LoadTemplate(i, theme);
			return B_OK;
		}
	}
	return LoadTheme(name, theme);
}


// the switch for all of them, and one check box per animation bit of a theme
static const int32 kAnimations = 11;


class EditorWindow : public BWindow {
public:
	EditorWindow()
		:
		BWindow(BRect(80, 80, 980, 640), "ControlEditor", B_TITLED_WINDOW,
			B_AUTO_UPDATE_SIZE_LIMITS | B_QUIT_ON_WINDOW_CLOSE | B_ASYNCHRONOUS_CONTROLS),
		fEditForeground(false),
		fZoom(1),
		fImportPanel(NULL),
		fExportPanel(NULL)
	{
		// carry on with the theme that is applied, if there is one
		LoadTemplate(0, fTheme);
		Theme applied;
		const bool resumed = CurrentTheme(applied);
		if (resumed)
			fTheme = applied;

		fTemplates = new BPopUpMenu("Choose");
		for (int32 i = 0; i < CountTemplates(); i++) {
			BMessage* message = new BMessage(kMsgTemplate);
			message->AddInt32("index", i);
			BMenuItem* item = new BMenuItem(TemplateName(i), message);
			item->SetMarked(!resumed && i == 0);
			fTemplates->AddItem(item);
		}
		fMockups = new BPopUpMenu("Choose");
		fDelete = new BButton("Delete", new BMessage(kMsgDelete));
		_ListMockups();

		fRoles = new BListView("roles");
		fRoles->SetSelectionMessage(new BMessage(kMsgRole));
		for (int i = 0; i < kRoleCount; i++)
			fRoles->AddItem(new BStringItem(kRoleNames[i]));
		BScrollView* roleScroll = new BScrollView("roleScroll", fRoles, 0, false, true);
		roleScroll->SetExplicitMinSize(BSize(130,
			kRoleCount * (be_plain_font->Size() + 9)));

		fBackground = new ColorWell("background", 0);
		fForeground = new ColorWell("foreground", 1);
		fBackground->SetSelected(true);
		fPicker = new BColorControl(B_ORIGIN, B_CELLS_32x8, 6, "picker",
			new BMessage(kMsgColor));
		fAlpha = _Slider("alpha", "Opacity", kMsgAlpha, 0, 255);
		fHex = new BTextControl("hex", "Hex:", "", new BMessage(kMsgHex));

		fName = new BTextControl("name", "Name:", "", NULL);
		// room for a template's name, however many buttons share the row
		fName->TextView()->SetExplicitMinSize(BSize(
			be_plain_font->StringWidth("Glass Harbor (2)"), B_SIZE_UNSET));
		fRadius = _Slider("radius", "Roundness", kMsgShape, 0, 12);
		fGradient = _Slider("gradient", "Gradient", kMsgShape, 0, 40);
		fShadow = _Slider("shadow", "Shadows", kMsgShape, 0, 100);
		fScrollWidth = _Slider("width", "Scroll bar width", kMsgShape, 8, 24);
		fBorderWidth = _Slider("border", "Border width", kMsgShape, 1, 3);
		fButtonCaps = _Slider("caps", "Button end caps", kMsgShape, 0, 8);
		const char* const ends[] = { "Both ends", "Left", "Right" };
		fCapEnds = _Choice(ends, kCapEnds);
		fCapFlat = new BCheckBox("capflat", "Flat", new BMessage(kMsgShape));
		const char* const checks[] = { "Tick", "Cross", "Block", "Your own" };
		const char* const radios[] = { "Dot", "Square", "Ring", "Your own" };
		const char* const arrows[] = { "Triangle", "Chevron", "Your own" };
		fCheck = _Choice(checks, 4);
		fRadio = _Choice(radios, 4);
		const char* const animations[] = { "Animations", "Marks draw in",
			"Buttons fade on hover", "Default button pulses", "Progress bars move",
			"Ripple when pressed", "End caps glow on hover", "Tab line slides",
			"Default button glints", "Check marks bounce", "Menu highlight fades in" };
		for (int i = 0; i < kAnimations; i++) {
			BString name("animation");
			name << i;
			fAnimations[i] = new BCheckBox(name.String(), animations[i],
				new BMessage(kMsgShape));
		}
		fArrow = _Choice(arrows, 3);
		fScrollArrows = new BCheckBox("arrows", "Show scroll bar arrows",
			new BMessage(kMsgShape));

		fPreview = new PreviewView();
		BScrollView* previewScroll = new BScrollView("previewScroll", fPreview, 0, true, true);
		BPopUpMenu* zoom = new BPopUpMenu("zoom");
		for (int i = 1; i <= 4; i++) {
			BString label;
			label << i * 100 << "%";
			BMessage* message = new BMessage(kMsgZoom);
			message->AddInt32("zoom", i);
			BMenuItem* item = new BMenuItem(label.String(), message);
			item->SetMarked(i == 1);
			zoom->AddItem(item);
		}

		fStatus = new BStringView("status", "Nothing is changed until you press Apply.");
		fStatus->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
		fStatus->SetTruncation(B_TRUNCATE_END);

		// the colors and the shapes are unrelated, so each has its own tab
		BGroupView* colorsTab = new BGroupView("Colors", B_VERTICAL, 0);
		BLayoutBuilder::Group<>(colorsTab, B_VERTICAL, B_USE_SMALL_SPACING)
			.SetInsets(B_USE_SMALL_INSETS)
			.Add(roleScroll)
			.AddGrid(B_USE_SMALL_SPACING, 0)
				.Add(new BStringView(NULL, "Background"), 0, 0)
				.Add(new BStringView(NULL, "Foreground"), 1, 0)
				.Add(fBackground, 0, 1)
				.Add(fForeground, 1, 1)
			.End()
			.Add(fPicker)
			.Add(fAlpha)
			.AddGroup(B_HORIZONTAL)
				.Add(fHex)
				.Add(new EyeDropper())
			.End();

		BGroupView* shapesTab = new BGroupView("Shapes", B_VERTICAL, 0);
		BLayoutBuilder::Group<>(shapesTab, B_VERTICAL, B_USE_SMALL_SPACING)
			.SetInsets(B_USE_SMALL_INSETS)
			.Add(fRadius)
			.Add(fGradient)
			.Add(fShadow)
			.Add(fScrollWidth)
			.Add(fBorderWidth)
			.Add(fButtonCaps)
			.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
				.Add(new BMenuField("Caps:", fCapEnds))
				.Add(fCapFlat)
				.Add(new BButton("Draw" B_UTF8_ELLIPSIS, new BMessage(kMsgDrawCap)))
			.End()
			.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
				.Add(new BMenuField("Check mark:", fCheck))
				.Add(new BButton("Draw" B_UTF8_ELLIPSIS,
					new BMessage(kMsgDrawCheck)))
			.End()
			.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
				.Add(new BMenuField("Radio mark:", fRadio))
				.Add(new BButton("Draw" B_UTF8_ELLIPSIS,
					new BMessage(kMsgDrawRadio)))
			.End()
			.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
				.Add(new BMenuField("Arrows:", fArrow))
				.Add(new BButton("Draw" B_UTF8_ELLIPSIS,
					new BMessage(kMsgDrawArrow)))
			.End()
			.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
				.Add(fScrollArrows)
				.Add(new BButton("Draw" B_UTF8_ELLIPSIS,
					new BMessage(kMsgDrawScroll)))
			.End()
			.Add(new BButton("Buttons and scroll bars" B_UTF8_ELLIPSIS,
				new BMessage(kMsgShapeWindow)))
			.AddGlue();

		BGroupView* motionTab = new BGroupView("Animations", B_VERTICAL, 0);
		BLayoutBuilder::Group<>(motionTab, B_VERTICAL, B_USE_SMALL_SPACING)
			.SetInsets(B_USE_SMALL_INSETS)
			.Add(fAnimations[0])
			.AddGroup(B_VERTICAL, 0, 0)
				.SetInsets(B_USE_DEFAULT_SPACING, 0, 0, 0)
				.Add(fAnimations[1])
				.Add(fAnimations[2])
				.Add(fAnimations[3])
				.Add(fAnimations[4])
				.Add(fAnimations[5])
				.Add(fAnimations[6])
				.Add(fAnimations[7])
				.Add(fAnimations[8])
				.Add(fAnimations[9])
				.Add(fAnimations[10])
			.End()
			.AddGlue();

		BTabView* tabs = new BTabView("tabs", B_WIDTH_FROM_LABEL);
		tabs->AddTab(colorsTab);
		tabs->AddTab(shapesTab);
		tabs->AddTab(motionTab);

		BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
			.SetInsets(B_USE_WINDOW_INSETS)
			.AddGroup(B_HORIZONTAL)
				.Add(new BMenuField("Template:", fTemplates))
				.Add(new BMenuField("Mockup:", fMockups))
				.Add(fDelete)
				.Add(new BButton("Import" B_UTF8_ELLIPSIS, new BMessage(kMsgImport)))
				.Add(new BButton("Export" B_UTF8_ELLIPSIS, new BMessage(kMsgExport)))
				.AddGlue()
				.Add(fName)
				.Add(new BButton("Save mockup", new BMessage(kMsgSave)))
			.End()
			.AddGroup(B_HORIZONTAL)
				.Add(tabs, 0)
				.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING, 1)
					.AddGroup(B_HORIZONTAL)
						.Add(new BMenuField("Zoom:", zoom))
						.Add(new BButton("Play animations", new BMessage(kMsgPlay)))
						.Add(new BButton("Compare" B_UTF8_ELLIPSIS,
							new BMessage(kMsgCompare)))
						.AddGlue()
					.End()
					.Add(previewScroll)
				.End()
			.End()
			.AddGroup(B_HORIZONTAL)
				.Add(fStatus)
				.Add(new BButton("About ControlEditor", new BMessage(kMsgAbout)))
				.Add(new BButton("Revert", new BMessage(kMsgRevert)))
				.Add(new BButton("Apply to system", new BMessage(kMsgApply)))
			.End();

		fRoles->Select(0);
		_Show();
		if (resumed) {
			fStatus->SetText("Showing the applied theme. Nothing changes until you press "
				"Apply.");
		}
	}

	virtual ~EditorWindow()
	{
		delete fImportPanel;
		delete fExportPanel;
	}

	virtual void MessageReceived(BMessage* message)
	{
		switch (message->what) {
			case kMsgRole:
				_ShowColor();
				fPreview->Highlight(_Role());
				break;
			case kMsgWellClicked:
				fEditForeground = message->GetInt32("index", 0) == 1;
				fBackground->SetSelected(!fEditForeground);
				fForeground->SetSelected(fEditForeground);
				_ShowColor();
				fPreview->Highlight(_Role());
				break;
			case kMsgColor:
			{
				rgb_color color = fPicker->ValueAsColor();
				color.alpha = fAlpha->Value();
				_SetColor(color);
				break;
			}
			case kMsgAlpha:
			{
				rgb_color color = _Color();
				color.alpha = fAlpha->Value();
				_SetColor(color);
				break;
			}
			case kMsgPicked:
			{
				const void* data;
				ssize_t size;
				if (message->FindData("color", B_RGB_COLOR_TYPE, &data, &size) == B_OK) {
					rgb_color color = *(const rgb_color*)data;
					color.alpha = fAlpha->Value();
					_SetColor(color);
				}
				break;
			}
			case kMsgHex:
			{
				unsigned r, g, b, a = fAlpha->Value();
				const char* text = fHex->Text();
				if (*text == '#')
					text++;
				if (sscanf(text, "%2x%2x%2x%2x", &r, &g, &b, &a) >= 3) {
					rgb_color color = make_color(r, g, b, a);
					_SetColor(color);
				} else
					_ShowColor();
				break;
			}
			case kMsgShape:
				fTheme.radius = fRadius->Value();
				fTheme.gradient = fGradient->Value() / 100.0f;
				fTheme.shadow = fShadow->Value() / 100.0f;
				fTheme.scrollWidth = fScrollWidth->Value();
				fTheme.borderWidth = fBorderWidth->Value();
				fTheme.buttonCaps = fButtonCaps->Value();
				fTheme.capEnds = fCapEnds->FindMarkedIndex();
				fTheme.capFlat = fCapFlat->Value() == B_CONTROL_ON;
				fTheme.checkStyle = fCheck->FindMarkedIndex();
				fTheme.radioStyle = fRadio->FindMarkedIndex();
				fTheme.arrowStyle = fArrow->FindMarkedIndex();
				fTheme.scrollArrows = fScrollArrows->Value() == B_CONTROL_ON;
				fTheme.animations = 0;
				for (int i = 0; i < kAnimations; i++) {
					if (fAnimations[i]->Value() == B_CONTROL_ON)
						fTheme.animations |= 1 << i;
				}
				_EnableAnimations();
				fPreview->Update(fTheme);
				break;
			case kMsgDrawCheck:
			case kMsgDrawRadio:
				_Draw(message->what == kMsgDrawRadio ? kDrawRadio : kDrawCheck);
				break;
			case kMsgDrawArrow:
				_Draw(kDrawArrow);
				break;
			case kMsgDrawScroll:
				_Draw(kDrawScroll);
				break;
			case kMsgDrawCap:
				_Draw(kDrawCap);
				break;
			case kMsgShapeWindow:
			{
				_CloseShapeWindow();
				BWindow* window = new ShapeWindow(fTheme, BMessenger(this), Frame());
				fShapeWindow = BMessenger(window);
				window->Show();
				break;
			}
			case kMsgDrawCorner:
			case kMsgDrawGrip:
				_Draw(message->what == kMsgDrawGrip ? kDrawGrip : kDrawCorner);
				break;
			case kMsgShapeColor:
			{
				const void* data;
				ssize_t size;
				int32 which = message->GetInt32("which", -1);
				if (which >= 0 && which < kShapeColors
					&& message->FindData("color", B_RGB_COLOR_TYPE, &data, &size) == B_OK) {
					ShapeColorOf(fTheme, which) = *(const rgb_color*)data;
					_ShowColor();
					fPreview->Update(fTheme);
				}
				break;
			}
			case kMsgShapesChanged:
			{
				const void* data;
				ssize_t size;
				if (message->FindData("shade", B_RAW_TYPE, &data, &size) == B_OK
					&& size == sizeof(fTheme.shade)) {
					memcpy(fTheme.shade, data, size);
				}
				if (message->FindData("shade.across", B_RAW_TYPE, &data, &size) == B_OK
					&& size == sizeof(fTheme.shadeAcross)) {
					memcpy(fTheme.shadeAcross, data, size);
				}
				fTheme.buttonStyle = message->GetInt32("button", kBodyFlat);
				fTheme.scrollStyle = message->GetInt32("scroll", kBodyFlat);
				fTheme.thumbFill = message->GetFloat("fill", 0.7f);
				fPreview->Update(fTheme);
				break;
			}
			case kMsgMarkColor:
			{
				const void* data;
				ssize_t size;
				if (message->FindData("color", B_RGB_COLOR_TYPE, &data, &size) != B_OK)
					break;
				const rgb_color color = *(const rgb_color*)data;
				switch (message->GetInt32("kind", kDrawCheck)) {
					case kDrawCheck:
						fTheme.checkColor = color;
						break;
					case kDrawRadio:
						fTheme.radioColor = color;
						break;
					case kDrawArrow:
						fTheme.arrowColor = color;
						break;
					case kDrawScroll:
						fTheme.scrollColor = color;
						break;
					case kDrawCap:
						fTheme.capColor = color;
						_ShowCaps();
						break;
				}
				fPreview->Update(fTheme);
				break;
			}
			case kMsgMarkShadow:
			{
				const float shadow = message->GetFloat("shadow", -1);
				switch (message->GetInt32("kind", kDrawCheck)) {
					case kDrawCheck:
						fTheme.checkShadow = shadow;
						break;
					case kDrawRadio:
						fTheme.radioShadow = shadow;
						break;
					case kDrawArrow:
						fTheme.arrowShadow = shadow;
						break;
					case kDrawScroll:
						fTheme.scrollShadow = shadow;
						break;
				}
				fPreview->Update(fTheme);
				break;
			}
			case kMsgMarkChanged:
			{
				const void* data;
				ssize_t size;
				if (message->FindData("mark", B_RAW_TYPE, &data, &size) != B_OK
					|| size != sizeof(Mark)) {
					break;
				}
				const Mark& mark = *(const Mark*)data;
				switch (message->GetInt32("kind", kDrawCheck)) {
					case kDrawRadio:
						fTheme.radioMark = mark;
						fTheme.radioStyle = kRadioCustom;
						fRadio->ItemAt(kRadioCustom)->SetMarked(true);
						break;
					case kDrawCorner:
						fTheme.cornerMark = mark;
						break;
					case kDrawCap:
						fTheme.capMark = mark;
						_ShowCaps();
						break;
					case kDrawGrip:
						fTheme.gripMark = mark;
						break;
					case kDrawScroll:
						fTheme.scrollMark = mark;
						// a drawing is no use on hidden arrows
						if (mark.count > 0) {
							fTheme.scrollArrows = 1;
							fScrollArrows->SetValue(B_CONTROL_ON);
						}
						break;
					case kDrawArrow:
						fTheme.arrowMark = mark;
						fTheme.arrowStyle = kArrowCustom;
						fArrow->ItemAt(kArrowCustom)->SetMarked(true);
						break;
					default:
						fTheme.checkMark = mark;
						fTheme.checkStyle = kCheckCustom;
						fCheck->ItemAt(kCheckCustom)->SetMarked(true);
				}
				fPreview->Update(fTheme);
				break;
			}
			case kMsgAbout:
			{
				BAlert* about = new BAlert("About ControlEditor",
					"ControlEditor\n"
					"MIT License\n"
					"Version " APP_VERSION "\n"
					"(c) 2026-2027 ablyss\n\n"
					"Enjoy!\n\n",
					"Awesome!", NULL, NULL, B_WIDTH_AS_USUAL, B_INFO_ALERT);
				about->SetFlags(about->Flags() | B_CLOSE_ON_ESCAPE);
				about->Go(NULL);
				break;
			}
			case kMsgPlay:
				if ((fTheme.animations & kAnimate) == 0)
					fStatus->SetText("Animations are switched off in this theme.");
				else
					fPreview->Play();
				break;
			case kMsgCompare:
				if (fCompare.IsValid())
					fCompare.SendMessage(kMsgCompareFront);
				else {
					BWindow* window = new CompareWindow(Frame(), fZoom);
					fCompare = BMessenger(window);
					window->Show();
				}
				break;
			case kMsgZoom:
				fZoom = message->GetInt32("zoom", 1);
				fPreview->SetZoom(fZoom);
				fCompare.SendMessage(message);
				break;
			case kMsgTemplate:
				_CloseMarkWindow();
				_CloseShapeWindow();
				LoadTemplate(message->GetInt32("index", 0), fTheme);
				_Show();
				break;
			case kMsgMockup:
			{
				fDelete->SetEnabled(true);
				_CloseMarkWindow();
				_CloseShapeWindow();
				const char* path;
				if (message->FindString("path", &path) == B_OK
					&& LoadTheme(path, fTheme) == B_OK) {
					_Show();
				} else
					fStatus->SetText("That mockup could not be read.");
				break;
			}
			case kMsgImport:
				_ShowImport();
				break;
			case kMsgExport:
				_ShowExport();
				break;
			case B_REFS_RECEIVED:
				_Import(message);
				break;
			case B_SAVE_REQUESTED:
				_Export(message);
				break;
			case kMsgDelete:
				_Delete();
				break;
			case kMsgSave:
				_Save();
				break;
			case kMsgApply:
				_Apply();
				break;
			case kMsgRevert:
			{
				BString error;
				fStatus->SetText(RevertTheme(error) == B_OK
					? "Reverted to what you had before." : error.String());
				fCompare.SendMessage(kMsgCompareRefresh);
				break;
			}
			default:
				BWindow::MessageReceived(message);
		}
	}

private:
	// a color or a shape for the caps is no use while there are none
	void _ShowCaps()
	{
		if (fTheme.buttonCaps > 0)
			return;
		fTheme.buttonCaps = 5;
		fButtonCaps->SetValue(5);
	}

	void _EnableAnimations()
	{
		for (int i = 1; i < kAnimations; i++)
			fAnimations[i]->SetEnabled((fTheme.animations & kAnimate) != 0);
	}

	void _CloseMarkWindow()
	{
		fMarkWindow.SendMessage(B_QUIT_REQUESTED);
		fMarkWindow = BMessenger();
	}

	void _CloseShapeWindow()
	{
		fShapeWindow.SendMessage(B_QUIT_REQUESTED);
		fShapeWindow = BMessenger();
	}

	void _Draw(int32 kind)
	{
		_CloseMarkWindow();
		const Mark& mark = kind == kDrawCap ? fTheme.capMark
			: kind == kDrawCorner ? fTheme.cornerMark
			: kind == kDrawGrip ? fTheme.gripMark
			: kind == kDrawScroll ? fTheme.scrollMark
			: kind == kDrawArrow ? fTheme.arrowMark
			: kind == kDrawRadio ? fTheme.radioMark : fTheme.checkMark;
		rgb_color color = { 0, 0, 0, 0 };
		rgb_color shown = fTheme.fg[kMark], back = fTheme.bg[kMark];
		if (kind == kDrawCap) {
			color = fTheme.capColor;
			shown = fTheme.bg[kAccent];
			back = fTheme.bg[kControl];
		} else if (kind == kDrawCheck)
			color = fTheme.checkColor;
		else if (kind == kDrawRadio)
			color = fTheme.radioColor;
		else if (kind == kDrawArrow) {
			color = fTheme.arrowColor;
			shown = fTheme.fg[kControl];
			back = fTheme.bg[kControl];
		} else if (kind == kDrawScroll) {
			color = fTheme.scrollColor;
			shown = fTheme.arrowColor.alpha > 0 ? fTheme.arrowColor : fTheme.fg[kScrollBar];
			back = fTheme.bg[kScrollBar];
		}
		float shadow = fTheme.checkShadow, usual = fTheme.shadow;
		if (kind == kDrawRadio)
			shadow = fTheme.radioShadow;
		else if (kind == kDrawArrow)
			shadow = fTheme.arrowShadow;
		else if (kind == kDrawScroll) {
			shadow = fTheme.scrollShadow;
			if (fTheme.arrowShadow >= 0)
				usual = fTheme.arrowShadow;
		}
		if (kind == kDrawCap)
			shadow = usual = 0;
		BWindow* window = new MarkWindow(mark, kind,
			BMessenger(this), Frame(), color, shown, back, shadow, usual);
		fMarkWindow = BMessenger(window);
		window->Show();
	}

	BSlider* _Slider(const char* name, const char* label, uint32 what, int32 low, int32 high)
	{
		BSlider* slider = new BSlider(name, label, new BMessage(what), low, high,
			B_HORIZONTAL);
		slider->SetModificationMessage(new BMessage(what));
		slider->SetExplicitMinSize(BSize(150, B_SIZE_UNSET));
		return slider;
	}

	BPopUpMenu* _Choice(const char* const* labels, int32 count)
	{
		BPopUpMenu* menu = new BPopUpMenu("choice");
		for (int32 i = 0; i < count; i++)
			menu->AddItem(new BMenuItem(labels[i], new BMessage(kMsgShape)));
		return menu;
	}

	int32 _Role() const
	{
		int32 role = fRoles->CurrentSelection();
		return role < 0 ? 0 : role;
	}

	rgb_color _Color() const
	{
		return fEditForeground ? fTheme.fg[_Role()] : fTheme.bg[_Role()];
	}

	void _SetColor(rgb_color color)
	{
		(fEditForeground ? fTheme.fg : fTheme.bg)[_Role()] = color;
		_ShowColor();
		_SendShapeColors();
		fPreview->Update(fTheme);
	}

	// the Buttons and scroll bars window shows some of the same colors
	void _SendShapeColors()
	{
		if (!fShapeWindow.IsValid())
			return;
		rgb_color colors[kShapeColors];
		for (int32 i = 0; i < kShapeColors; i++)
			colors[i] = ShownShapeColor(fTheme, i);
		BMessage message(kMsgShapeColors);
		message.AddData("colors", B_RAW_TYPE, colors, sizeof(colors));
		fShapeWindow.SendMessage(&message);
	}

	void _ShowColor()
	{
		rgb_color color = _Color();
		fBackground->SetColor(fTheme.bg[_Role()]);
		fForeground->SetColor(fTheme.fg[_Role()]);
		fPicker->SetValue(color);
		fAlpha->SetValue(color.alpha);
		BString hex;
		hex.SetToFormat("#%02x%02x%02x%02x", color.red, color.green, color.blue, color.alpha);
		fHex->SetText(hex.String());
	}

	void _Show()
	{
		fName->SetText(fTheme.name);
		fRadius->SetValue((int32)fTheme.radius);
		fGradient->SetValue((int32)(fTheme.gradient * 100 + 0.5f));
		fShadow->SetValue((int32)(fTheme.shadow * 100 + 0.5f));
		fScrollWidth->SetValue((int32)fTheme.scrollWidth);
		fBorderWidth->SetValue((int32)fTheme.borderWidth);
		fButtonCaps->SetValue((int32)fTheme.buttonCaps);
		fCapEnds->ItemAt(fTheme.capEnds)->SetMarked(true);
		fCapFlat->SetValue(fTheme.capFlat ? B_CONTROL_ON : B_CONTROL_OFF);
		fCheck->ItemAt(fTheme.checkStyle)->SetMarked(true);
		fRadio->ItemAt(fTheme.radioStyle)->SetMarked(true);
		fArrow->ItemAt(fTheme.arrowStyle)->SetMarked(true);
		fScrollArrows->SetValue(fTheme.scrollArrows ? B_CONTROL_ON : B_CONTROL_OFF);
		for (int i = 0; i < kAnimations; i++) {
			fAnimations[i]->SetValue((fTheme.animations & (1 << i)) != 0
				? B_CONTROL_ON : B_CONTROL_OFF);
		}
		_EnableAnimations();
		_ShowColor();
		fPreview->Update(fTheme);
	}

	void _ListMockups()
	{
		while (fMockups->CountItems() > 0)
			delete fMockups->RemoveItem((int32)0);
		BDirectory directory(SettingsPath("mockups").String());
		BEntry entry;
		while (directory.GetNextEntry(&entry) == B_OK) {
			BPath path;
			if (entry.GetPath(&path) != B_OK)
				continue;
			BString name(path.Leaf());
			if (!name.EndsWith(".theme"))
				continue;
			name.Truncate(name.Length() - 6);
			BMessage* message = new BMessage(kMsgMockup);
			message->AddString("path", path.Path());
			fMockups->AddItem(new BMenuItem(name.String(), message));
		}
		fMockups->SetTargetForItems(this);
		// nothing is marked, so there is nothing to delete
		fDelete->SetEnabled(false);
	}

	// the mockup the menu shows; what is in the editor stays
	void _Delete()
	{
		BMenuItem* item = fMockups->FindMarked();
		const char* path;
		if (item == NULL || item->Message()->FindString("path", &path) != B_OK)
			return;
		const BString name(item->Label());
		BString question;
		question.SetToFormat("Delete the mockup \"%s\"? This cannot be undone.", name.String());
		BAlert* alert = new BAlert("delete", question.String(), "Cancel", "Delete", NULL,
			B_WIDTH_AS_USUAL, B_WARNING_ALERT);
		alert->SetShortcut(0, B_ESCAPE);
		if (alert->Go() != 1)
			return;
		BString text;
		if (BEntry(path).Remove() == B_OK)
			text.SetToFormat("Deleted mockup \"%s\".", name.String());
		else
			text = "The mockup could not be deleted.";
		fStatus->SetText(text.String());
		_ListMockups();
		// the field still shows the old name
		if (fMockups->Superitem() != NULL)
			fMockups->Superitem()->SetLabel("Choose");
		fCompare.SendMessage(kMsgCompareRefresh);
	}

	void _Save()
	{
		BString name(fName->Text());
		name.Trim();
		name.ReplaceAll("/", "-");
		if (name.IsEmpty() || name.StartsWith(".")) {
			fStatus->SetText("Give the mockup a name first.");
			return;
		}
		strlcpy(fTheme.name, name.String(), sizeof(fTheme.name));
		BString folder = SettingsPath("mockups");
		create_directory(folder.String(), 0755);
		BString path(folder);
		path << "/" << name << ".theme";
		if (BEntry(path.String()).Exists()) {
			BAlert* alert = new BAlert("replace", "Replace the mockup with that name?",
				"Cancel", "Replace");
			alert->SetShortcut(0, B_ESCAPE);
			if (alert->Go() != 1)
				return;
		}
		BString text;
		if (SaveTheme(path.String(), fTheme) == B_OK)
			text.SetToFormat("Saved mockup \"%s\".", name.String());
		else
			text = "The mockup could not be saved.";
		fStatus->SetText(text.String());
		_ListMockups();
		BMenuItem* saved = fMockups->FindItem(name.String());
		if (saved != NULL) {
			saved->SetMarked(true);
			fDelete->SetEnabled(true);
		}
		fPreview->Update(fTheme);
		fCompare.SendMessage(kMsgCompareRefresh);
	}

	void _ShowImport()
	{
		if (fImportPanel == NULL) {
			BMessenger target(this);
			fImportPanel = new BFilePanel(B_OPEN_PANEL, &target, NULL, B_FILE_NODE, false);
			fImportPanel->Window()->SetTitle("ControlEditor: Import a mockup");
		}
		fImportPanel->Show();
	}

	void _ShowExport()
	{
		if (fExportPanel == NULL) {
			BMessenger target(this);
			fExportPanel = new BFilePanel(B_SAVE_PANEL, &target, NULL, B_FILE_NODE, false);
			fExportPanel->Window()->SetTitle("ControlEditor: Export this look");
		}
		BString name(fName->Text());
		name.Trim();
		name.ReplaceAll("/", "-");
		if (name.IsEmpty())
			name = "My look";
		name << ".theme";
		fExportPanel->SetSaveText(name.String());
		fExportPanel->Show();
	}

	// a theme file from somewhere else becomes a mockup of the same name
	void _Import(BMessage* message)
	{
		entry_ref ref;
		if (message->FindRef("refs", &ref) != B_OK)
			return;
		BPath source(&ref);
		Theme theme;
		if (source.InitCheck() != B_OK || LoadTheme(source.Path(), theme) != B_OK) {
			fStatus->SetText("That is not a ControlEditor theme file.");
			return;
		}
		BString name(ref.name);
		if (name.EndsWith(".theme"))
			name.Truncate(name.Length() - 6);
		// a leading dot would hide it
		while (name.StartsWith("."))
			name.Remove(0, 1);
		if (name.IsEmpty())
			name = "Imported";
		strlcpy(theme.name, name.String(), sizeof(theme.name));
		BString folder = SettingsPath("mockups");
		create_directory(folder.String(), 0755);
		BString path(folder);
		path << "/" << name << ".theme";
		if (BEntry(path.String()).Exists() && !(BPath(path.String()) == source)) {
			BString question;
			question.SetToFormat("Replace your mockup \"%s\" with the imported one?",
				name.String());
			BAlert* alert = new BAlert("replace", question.String(), "Cancel", "Replace");
			alert->SetShortcut(0, B_ESCAPE);
			if (alert->Go() != 1)
				return;
		}
		if (SaveTheme(path.String(), theme) != B_OK) {
			fStatus->SetText("The mockup could not be saved.");
			return;
		}
		_CloseMarkWindow();
		_CloseShapeWindow();
		fTheme = theme;
		_Show();
		_ListMockups();
		BMenuItem* added = fMockups->FindItem(name.String());
		if (added != NULL) {
			added->SetMarked(true);
			fDelete->SetEnabled(true);
		}
		BString text;
		text.SetToFormat("Imported mockup \"%s\".", name.String());
		fStatus->SetText(text.String());
		fCompare.SendMessage(kMsgCompareRefresh);
	}

	// what the editor shows, saved or not
	void _Export(BMessage* message)
	{
		entry_ref directory;
		const char* leaf;
		if (message->FindRef("directory", &directory) != B_OK
			|| message->FindString("name", &leaf) != B_OK) {
			return;
		}
		BString name(leaf);
		const bool ending = name.EndsWith(".theme");
		if (ending)
			name.Truncate(name.Length() - 6);
		BPath path(&directory);
		BString file(name);
		file << ".theme";
		if (path.InitCheck() != B_OK || path.Append(file.String()) != B_OK) {
			fStatus->SetText("The theme could not be exported.");
			return;
		}
		// the panel asked about the name as typed, not about the one with the ending
		if (!ending && BEntry(path.Path()).Exists()) {
			BString question;
			question.SetToFormat("Replace \"%s\"?", file.String());
			BAlert* alert = new BAlert("replace", question.String(), "Cancel", "Replace");
			alert->SetShortcut(0, B_ESCAPE);
			if (alert->Go() != 1)
				return;
		}
		Theme theme = fTheme;
		strlcpy(theme.name, name.String(), sizeof(theme.name));
		BString text;
		if (SaveTheme(path.Path(), theme) == B_OK)
			text.SetToFormat("Exported to %s", path.Path());
		else
			text = "The theme could not be exported.";
		fStatus->SetText(text.String());
	}

	void _Apply()
	{
		BAlert* alert = new BAlert("apply",
			"Apply this look to the whole system?\n\n"
			"Colors change now. Controls change in programs you start from now on.\n"
			"Revert puts back what you had. From a Terminal: ControlEditor --revert",
			"Cancel", "Apply");
		alert->SetShortcut(0, B_ESCAPE);
		if (alert->Go() != 1)
			return;
		BString error;
		fStatus->SetText(ApplyTheme(fTheme, AddOnSource().String(), error) == B_OK
			? "Applied. Newly started programs use the new controls." : error.String());
		fCompare.SendMessage(kMsgCompareRefresh);
	}

	Theme			fTheme;
	bool			fEditForeground;
	BPopUpMenu*		fTemplates;
	BPopUpMenu*		fMockups;
	BButton*		fDelete;
	BListView*		fRoles;
	ColorWell*		fBackground;
	ColorWell*		fForeground;
	BColorControl*	fPicker;
	BSlider*		fAlpha;
	BTextControl*	fHex;
	BTextControl*	fName;
	BSlider*		fRadius;
	BSlider*		fGradient;
	BSlider*		fShadow;
	BSlider*		fScrollWidth;
	BSlider*		fBorderWidth;
	BSlider*		fButtonCaps;
	BPopUpMenu*		fCapEnds;
	BCheckBox*		fCapFlat;
	BPopUpMenu*		fCheck;
	BPopUpMenu*		fRadio;
	BPopUpMenu*		fArrow;
	BCheckBox*		fScrollArrows;
	BCheckBox*		fAnimations[kAnimations];
	BMessenger		fMarkWindow;
	BMessenger		fShapeWindow;
	BMessenger		fCompare;
	int32			fZoom;
	PreviewView*	fPreview;
	BStringView*	fStatus;
	BFilePanel*		fImportPanel;
	BFilePanel*		fExportPanel;
};


class EditorApp : public BApplication {
public:
	EditorApp() : BApplication(kSignature) {}

	virtual void ReadyToRun()
	{
		(new EditorWindow())->Show();
	}
};


// the preview of a theme as a PNG, for mockups to share and for testing
static int
Render(const char* name, const char* output)
{
	Theme theme;
	if (FindTheme(name, theme) != B_OK) {
		fprintf(stderr, "no such theme: %s\n", name);
		return 1;
	}
	PreviewView preview;
	preview.Update(theme);
	// the window shows the bitmap with B_OP_COPY, but in a file the alpha that
	// drawing leaves behind (on Haiku) would be holes in the picture
	BBitmap* picture = preview.Bitmap();
	uint8* bits = (uint8*)picture->Bits();
	for (int32 i = 3; i < (int32)picture->BitsLength(); i += 4)
		bits[i] = 255;
	BBitmapStream stream(picture);
	BFile file(output, B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	status_t status = file.InitCheck();
	if (status == B_OK) {
		status = BTranslatorRoster::Default()->Translate(&stream, NULL, NULL, &file,
			B_PNG_FORMAT);
	}
	BBitmap* bitmap = NULL;
	stream.DetachBitmap(&bitmap);
	if (status != B_OK)
		fprintf(stderr, "%s: %s\n", output, strerror(status));
	return status == B_OK ? 0 : 1;
}


int
main(int argc, char** argv)
{
	if (argc > 1) {
		// command line use, also the way back if the desktop is hard to use
		BApplication app(kSignature);
		BString error;
		if (strcmp(argv[1], "--revert") == 0) {
			if (RevertTheme(error) == B_OK)
				return 0;
		} else if (strcmp(argv[1], "--apply") == 0 && argc == 3) {
			Theme theme;
			// next to the program itself, however it was started
			BString addOn = AddOnSource();
			if (FindTheme(argv[2], theme) != B_OK)
				error = "no such theme";
			else if (ApplyTheme(theme, addOn.String(), error) == B_OK)
				return 0;
		} else if (strcmp(argv[1], "--render") == 0 && argc == 4) {
			return Render(argv[2], argv[3]);
		} else {
			error = "usage: ControlEditor [--apply theme | --revert | --render theme out.png]";
		}
		fprintf(stderr, "%s\n", error.String());
		return 1;
	}
	EditorApp app;
	// started again (from a Terminal, say): bring the running one forward. The
	// older of two stays, so two started at once do not both leave.
	BList teams;
	be_roster->GetAppList(kSignature, &teams);
	for (int32 i = 0; i < teams.CountItems(); i++) {
		team_id team = (team_id)(addr_t)teams.ItemAt(i);
		if (team < app.Team()) {
			be_roster->ActivateApp(team);
			return 0;
		}
	}
	app.Run();
	return 0;
}
