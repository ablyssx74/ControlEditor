// The control look add-on. Returning NULL makes the Interface Kit use the stock
// look, which is what happens without a usable theme or with the "off" file.
#include "EditorLook.h"

#include <image.h>
#include <new>
#include <unistd.h>

extern "C" _EXPORT BPrivate::BControlLook*
instantiate_control_look(image_id id)
{
	if (access(SettingsPath("off").String(), F_OK) == 0)
		return NULL;
	Theme theme;
	if (LoadTheme(SettingsPath("active.theme").String(), theme) != B_OK)
		return NULL;
	return new(std::nothrow) EditorLook(theme, true);
}
