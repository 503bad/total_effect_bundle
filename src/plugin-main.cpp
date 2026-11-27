/*
 * Total Effect Bundle for OBS Studio
 *
 * One plugin that contains:
 *   - Font Effect Tools       (input source  flame_text_source)
 *   - Screen Effect Tools     (15 video filters  sfx_* / set_*)
 *   - Background Effect Tools (input source  background_effect_source, beta effects removed)
 *   - StreamView Editor       (overlay parts served by a bundled Node core)
 * plus a dock that lists everything as cards that can be dragged into OBS.
 *
 * GPLv2, see LICENSE.
 */
#include <obs-module.h>
#include <obs-frontend-api.h>
#include <util/text-lookup.h>

#include "plugin-support.h"
#include "teb-module.h"
#include "teb-catalog.h"
#include "dock/teb-dock.hpp"
#include "dock/teb-streamview.hpp"

OBS_DECLARE_MODULE()

/* --- locale: the bundle's own strings (data/locale) + each module's ------- */
static lookup_t *g_bundle_lookup = nullptr;

MODULE_EXPORT void obs_module_set_locale(const char *locale)
{
	if (g_bundle_lookup)
		text_lookup_destroy(g_bundle_lookup);
	g_bundle_lookup = obs_module_load_locale(obs_current_module(), "en-US", locale);
	teb_sub_locale_load(locale);
}

MODULE_EXPORT void obs_module_free_locale(void)
{
	text_lookup_destroy(g_bundle_lookup);
	g_bundle_lookup = nullptr;
	teb_sub_locale_free();
}

const char *obs_module_text(const char *val)
{
	const char *out = val;
	text_lookup_getstr(g_bundle_lookup, val, &out);
	return out;
}

MODULE_EXPORT bool obs_module_get_string(const char *val, const char **out)
{
	return text_lookup_getstr(g_bundle_lookup, val, out);
}

MODULE_EXPORT const char *obs_module_name(void)
{
	return "Total Effect Bundle";
}

MODULE_EXPORT const char *obs_module_description(void)
{
	return "Font / screen / background effects and StreamView overlay parts with a drag & drop dock.";
}

/* --- lifecycle ------------------------------------------------------------ */
static void on_frontend_event(enum obs_frontend_event event, void *)
{
	switch (event) {
	case OBS_FRONTEND_EVENT_FINISHED_LOADING:
		teb::StreamView::instance().start();
		teb::createDock();
		break;
	case OBS_FRONTEND_EVENT_EXIT:
		teb::StreamView::instance().stop();
		break;
	default:
		break;
	}
}

bool obs_module_load(void)
{
	teb_font_register();
	teb_screen_register();
	teb_background_register();
	teb_transition_register();

	obs_frontend_add_event_callback(on_frontend_event, nullptr);
	obs_log(LOG_INFO, "total-effect-bundle loaded (version %s)", PLUGIN_VERSION);
	return true;
}

/* Start the StreamView server as early as possible: browser sources of the
 * scene collection (loaded right after this) point at it. Sources that still
 * loaded before it was up are reloaded once it is ready (see StreamView). */
MODULE_EXPORT void obs_module_post_load(void)
{
	teb::StreamView::instance().start();
}

void obs_module_unload(void)
{
	obs_frontend_remove_event_callback(on_frontend_event, nullptr);
	teb::StreamView::instance().stop();
	obs_log(LOG_INFO, "total-effect-bundle unloaded");
}
