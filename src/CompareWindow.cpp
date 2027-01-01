#include "CompareWindow.h"

#include <Directory.h>
#include <Entry.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <Path.h>
#include <PopUpMenu.h>
#include <Screen.h>
#include <ScrollView.h>

#include <algorithm>

#include "Theme.h"
#include "Views.h"

static const uint32 kMsgChoose = 'chse';


CompareWindow::CompareWindow(BRect over, int32 zoom)
	:
	BWindow(BRect(0, 0, 100, 100), "Compare", B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE | B_ASYNCHRONOUS_CONTROLS),
	fTemplate(-1)
{
	fChoices = new BPopUpMenu("Choose");
	_FillMenu();
	fPreview = new PreviewView();
	BScrollView* scroll = new BScrollView("scroll", fPreview, 0, true, true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(new BMenuField("Show:", fChoices))
		.Add(scroll);

	fPreview->SetZoom(zoom);
	_Show();

	// beside the editor if there is room, else as far right as it fits
	Layout(true);
	const BSize size = GetLayout()->PreferredSize();
	ResizeTo(size.width, size.height);
	const BRect screen = BScreen().Frame();
	MoveTo(std::max(screen.left, std::min(over.right + 12, screen.right - size.width - 5)),
		std::max(screen.top + 30, std::min(over.top, screen.bottom - size.height - 5)));
}


void
CompareWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgChoose:
		{
			fTemplate = message->GetInt32("template", -1);
			fPath = message->GetString("path", "");
			_Show();
			break;
		}
		case 'zoom':
			fPreview->SetZoom(message->GetInt32("zoom", 1));
			break;
		case kMsgCompareFront:
			if (IsMinimized())
				Minimize(false);
			Activate();
			break;
		case kMsgCompareRefresh:
			_FillMenu();
			_Show();
			break;
		default:
			BWindow::MessageReceived(message);
	}
}


void
CompareWindow::_FillMenu()
{
	while (fChoices->CountItems() > 0)
		delete fChoices->RemoveItem((int32)0);

	BMenuItem* current = new BMenuItem("Currently applied", new BMessage(kMsgChoose));
	fChoices->AddItem(current);
	BMenuItem* marked = current;

	fChoices->AddSeparatorItem();
	for (int32 i = 0; i < CountTemplates(); i++) {
		BMessage* message = new BMessage(kMsgChoose);
		message->AddInt32("template", i);
		BMenuItem* item = new BMenuItem(TemplateName(i), message);
		fChoices->AddItem(item);
		if (i == fTemplate)
			marked = item;
	}

	bool separated = false;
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
		if (!separated) {
			fChoices->AddSeparatorItem();
			separated = true;
		}
		BMessage* message = new BMessage(kMsgChoose);
		message->AddString("path", path.Path());
		BMenuItem* item = new BMenuItem(name.String(), message);
		fChoices->AddItem(item);
		if (fPath == path.Path())
			marked = item;
	}
	marked->SetMarked(true);
	// new items have no target yet; the menu's own choice is the window
	fChoices->SetTargetForItems(this);
}


void
CompareWindow::_Show()
{
	Theme theme;
	if (fTemplate >= 0) {
		LoadTemplate(fTemplate, theme);
		fPreview->Update(theme);
	} else if (fPath.Length() > 0 && LoadTheme(fPath.String(), theme) == B_OK)
		fPreview->Update(theme);
	else
		fPreview->ShowCurrent();
}
