// The only part that changes anything outside the editor.
#ifndef CE_APPLY_H
#define CE_APPLY_H

#include <String.h>

#include "Theme.h"

// Both say what went wrong in "error".
status_t	ApplyTheme(const Theme& theme, const char* addOnSource, BString& error);
status_t	RevertTheme(BString& error);
// What programs look like right now. True: the applied theme, drawn by our look.
// False: another control look; only the colors and sizes in the theme are set.
bool		CurrentTheme(Theme& theme);

#endif
