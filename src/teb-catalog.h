/*
 * Total Effect Bundle - catalog of what each effect module offers, for the
 * dock. Implemented inside each module (src/<module>/teb-catalog-*.c) so the
 * names come from that module's own locale.
 */
#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --- registration (called from obs_module_load) --- */
void teb_font_register(void);       /* flame_text_source            */
void teb_screen_register(void);     /* sfx_* / set_* video filters  */
void teb_background_register(void); /* background_effect_source     */
void teb_transition_register(void); /* teb_tr_* scene transitions   */

/* Source / filter ids used by the dock. */
#define TEB_FONT_SOURCE_ID "flame_text_source"
#define TEB_BACKGROUND_SOURCE_ID "background_effect_source"

/* --- Font Effect Tools: effects of flame_text_source ("effect" setting) --- */
size_t teb_font_effect_count(void);
const char *teb_font_effect_id(size_t i);
const char *teb_font_effect_name(size_t i);

/* --- Background Effect Tools: effects of background_effect_source --- */
size_t teb_background_effect_count(void);
const char *teb_background_effect_id(size_t i);
const char *teb_background_effect_name(size_t i);

/* --- Transitions (short_edit_b layouts): one OBS transition type each --- */
size_t teb_transition_count(void);
const char *teb_transition_id(size_t i);
const char *teb_transition_name(size_t i);

/* --- Screen Effect Tools: one OBS filter per effect --- */
size_t teb_screen_filter_count(void);
const char *teb_screen_filter_id(size_t i); /* obs_source_info.id */

#ifdef __cplusplus
}
#endif
