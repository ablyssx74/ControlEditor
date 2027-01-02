// Put in front of every source file (see Makefile).
//
// The applied look is a copy of the add-on that stays installed when the package
// is updated, and it is loaded into the editor like into any program. Where the
// two had a function of the same name, the old copy called the editor's new one,
// with a Theme of another size: the editor froze as it started. Up to 0.1.8 the
// add-on exported these names, so the editor must not define them ever again.
#ifndef CE_NAMES_H
#define CE_NAMES_H

#define Theme			CeTheme
#define Mark			CeMark
#define EmptyMark		ce_empty_mark
#define EditorLook		CeLook
#define Motion			CeMotion
#define CountTemplates	ce_count_templates
#define TemplateName	ce_template_name
#define LoadTemplate	ce_load_template
#define ParseMark		ce_parse_mark
#define MarkText		ce_mark_text
#define LoadTheme		ce_load_theme
#define SaveTheme		ce_save_theme
#define SettingsPath	ce_settings_path
#define kRoleNames		ce_role_names

#endif
