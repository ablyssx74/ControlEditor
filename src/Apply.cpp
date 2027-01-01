#include "Apply.h"

#include <ControlLook.h>
#include <Directory.h>
#include <File.h>
#include <FindDirectory.h>
#include <InterfaceDefs.h>
#include <InterfacePrivate.h>
#include <Message.h>
#include <Path.h>

#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

struct ColorMap {
	color_which	which;
	ce_role		role;
	bool		foreground;
};

// which system colors a theme sets
static const ColorMap kColors[] = {
	{ B_PANEL_BACKGROUND_COLOR, kPanel, false },
	{ B_PANEL_TEXT_COLOR, kPanel, true },
	{ B_DOCUMENT_BACKGROUND_COLOR, kDocument, false },
	{ B_DOCUMENT_TEXT_COLOR, kDocument, true },
	{ B_CONTROL_BACKGROUND_COLOR, kControl, false },
	{ B_CONTROL_TEXT_COLOR, kControl, true },
	{ B_CONTROL_BORDER_COLOR, kBorder, false },
	{ B_CONTROL_HIGHLIGHT_COLOR, kAccent, false },
	{ B_CONTROL_MARK_COLOR, kMark, true },
	{ B_MENU_BACKGROUND_COLOR, kMenu, false },
	{ B_MENU_ITEM_TEXT_COLOR, kMenu, true },
	{ B_MENU_SELECTED_BACKGROUND_COLOR, kSelection, false },
	{ B_MENU_SELECTED_ITEM_TEXT_COLOR, kSelection, true },
	{ B_LIST_BACKGROUND_COLOR, kList, false },
	{ B_LIST_ITEM_TEXT_COLOR, kList, true },
	{ B_LIST_SELECTED_BACKGROUND_COLOR, kSelection, false },
	{ B_LIST_SELECTED_ITEM_TEXT_COLOR, kSelection, true },
	{ B_TOOL_TIP_BACKGROUND_COLOR, kTooltip, false },
	{ B_TOOL_TIP_TEXT_COLOR, kTooltip, true },
	{ B_WINDOW_TAB_COLOR, kWindowTab, false },
	{ B_WINDOW_TEXT_COLOR, kWindowTab, true },
	{ B_SCROLL_BAR_THUMB_COLOR, kScrollBar, true },
	{ B_STATUS_BAR_COLOR, kAccent, false },
	{ B_KEYBOARD_NAVIGATION_COLOR, kAccent, false },
};
static const int32 kColorCount = sizeof(kColors) / sizeof(kColors[0]);


static status_t
Fail(BString& error, const char* what, status_t status)
{
	error.SetToFormat("%s: %s", what, strerror(status));
	return status;
}


// What was there before the first apply; later applies keep it.
static status_t
SaveSnapshot(BString& error)
{
	BString path = SettingsPath("snapshot");
	if (access(path.String(), F_OK) == 0)
		return B_OK;

	BMessage snapshot;
	BString look;
	BPrivate::get_control_look(look);
	snapshot.AddString("look", look);
	for (int32 i = 0; i < kColorCount; i++) {
		rgb_color color = ui_color(kColors[i].which);
		snapshot.AddData("color", B_RGB_COLOR_TYPE, &color, sizeof(color));
	}

	BFile file(path.String(), B_WRITE_ONLY | B_CREATE_FILE | B_FAIL_IF_EXISTS);
	status_t status = file.InitCheck();
	if (status == B_OK)
		status = snapshot.Flatten(&file);
	if (status != B_OK) {
		unlink(path.String());
		return Fail(error, "Could not remember the current settings", status);
	}
	return B_OK;
}


// Copied beside and renamed: running apps have the old file mapped.
static status_t
InstallAddOn(const char* source, BString& target, BString& error)
{
	// Haiku's writable add-on folder is the non-packaged one. V\OS has no such
	// folder and keeps a user's add-ons in ~/config/add-ons.
	BPath path;
	status_t status = find_directory(B_USER_NONPACKAGED_ADDONS_DIRECTORY, &path);
	if (status != B_OK)
		status = find_directory(B_USER_ADDONS_DIRECTORY, &path);
	if (status != B_OK)
		return Fail(error, "No add-on folder", status);
	BString folder(path.Path());
	folder << "/control_look";
	status = create_directory(folder.String(), 0755);
	if (status != B_OK)
		return Fail(error, "No add-on folder", status);
	target = folder;
	target << "/ControlEditorLook";

	BFile in(source, B_READ_ONLY);
	if (in.InitCheck() != B_OK)
		return Fail(error, "ControlEditorLook is not next to the editor", in.InitCheck());
	BString temporary(target);
	temporary << ".new";
	BFile out(temporary.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (out.InitCheck() != B_OK)
		return Fail(error, "Could not install the add-on", out.InitCheck());
	char buffer[65536];
	ssize_t bytes;
	while ((bytes = in.Read(buffer, sizeof(buffer))) > 0) {
		if (out.Write(buffer, bytes) != bytes)
			return Fail(error, "Could not install the add-on", B_IO_ERROR);
	}
	out.SetPermissions(0755);
	out.Unset();
	if (bytes < 0 || rename(temporary.String(), target.String()) != 0)
		return Fail(error, "Could not install the add-on", B_IO_ERROR);
	return B_OK;
}


status_t
ApplyTheme(const Theme& theme, const char* addOnSource, BString& error)
{
	BString addOn;
	status_t status = InstallAddOn(addOnSource, addOn, error);
	if (status != B_OK)
		return status;

	status = SaveTheme(SettingsPath("active.theme").String(), theme);
	if (status != B_OK)
		return Fail(error, "Could not write the theme", status);
	status = SaveSnapshot(error);
	if (status != B_OK)
		return status;
	unlink(SettingsPath("off").String());

	status = BPrivate::set_control_look(addOn);
	if (status != B_OK)
		return Fail(error, "The system did not accept the control look", status);

	for (int32 i = 0; i < kColorCount; i++) {
		rgb_color color = kColors[i].foreground
			? theme.fg[kColors[i].role] : theme.bg[kColors[i].role];
		color.alpha = 255;	// the stock drawing code expects solid system colors
		set_ui_color(kColors[i].which, color);
	}
	return B_OK;
}


status_t
RevertTheme(BString& error)
{
	// running apps that have the add-on loaded draw the stock look from now on
	BFile off(SettingsPath("off").String(), B_WRITE_ONLY | B_CREATE_FILE);
	if (off.InitCheck() != B_OK)
		return Fail(error, "Could not switch the look off", off.InitCheck());

	BString path = SettingsPath("snapshot");
	BFile file(path.String(), B_READ_ONLY);
	BMessage snapshot;
	if (file.InitCheck() != B_OK || snapshot.Unflatten(&file) != B_OK) {
		error = "Nothing to revert: the look is off, no earlier settings are stored.";
		return B_ENTRY_NOT_FOUND;
	}

	BString look;
	snapshot.FindString("look", &look);
	status_t status = BPrivate::set_control_look(look);
	if (status != B_OK)
		return Fail(error, "Could not restore the earlier control look", status);
	for (int32 i = 0; i < kColorCount; i++) {
		const void* data;
		ssize_t size;
		if (snapshot.FindData("color", B_RGB_COLOR_TYPE, i, &data, &size) == B_OK
			&& size == sizeof(rgb_color)) {
			set_ui_color(kColors[i].which, *(const rgb_color*)data);
		}
	}
	unlink(path.String());
	return B_OK;
}


bool
CurrentTheme(Theme& theme)
{
	BString look;
	BPrivate::get_control_look(look);
	if (look.EndsWith("/ControlEditorLook") && access(SettingsPath("off").String(), F_OK) != 0
		&& LoadTheme(SettingsPath("active.theme").String(), theme) == B_OK) {
		return true;
	}

	LoadTemplate(0, theme);
	strlcpy(theme.name, "Currently applied", sizeof(theme.name));
	for (int32 i = 0; i < kColorCount; i++) {
		rgb_color* colors = kColors[i].foreground ? theme.fg : theme.bg;
		colors[kColors[i].role] = ui_color(kColors[i].which);
	}
	theme.scrollWidth = be_control_look->GetScrollBarWidth();
	return false;
}
