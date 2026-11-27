/*
 * Total Effect Bundle - per-module data / locale namespaces.
 *
 * The bundle contains three formerly separate plugins (font, screen,
 * background). Each keeps its own data folder (data/<name>/effects,
 * data/<name>/locale) so that effect files and locale keys that share a name
 * never clash. The forced-include headers in src/ns/ redirect each module's
 * obs_module_file() / obs_module_text() calls here.
 */
#pragma once

#include <obs-module.h>

#ifdef __cplusplus
extern "C" {
#endif

enum teb_sub {
	TEB_SUB_FONT = 0,
	TEB_SUB_SCREEN,
	TEB_SUB_BACKGROUND,
	TEB_SUB_TRANSITION,
	TEB_SUB_COUNT,
};

/* Like obs_module_file(), but under data/<sub>/ . Caller bfree()s. */
char *teb_sub_file(enum teb_sub sub, const char *file);

/* Like obs_module_text(), using data/<sub>/locale/*.ini . Never NULL. */
const char *teb_sub_text(enum teb_sub sub, const char *key);

/* Called from obs_module_set_locale / obs_module_free_locale. */
void teb_sub_locale_load(const char *locale);
void teb_sub_locale_free(void);

#ifdef __cplusplus
}
#endif
