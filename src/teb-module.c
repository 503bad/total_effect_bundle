#include "teb-module.h"

#include <util/dstr.h>
#include <util/text-lookup.h>
#include <util/bmem.h>

static const char *const k_sub_dir[TEB_SUB_COUNT] = {
	"font",
	"screen",
	"background",
	"transition",
};

static lookup_t *g_lookup[TEB_SUB_COUNT];

char *teb_sub_file(enum teb_sub sub, const char *file)
{
	if (sub < 0 || sub >= TEB_SUB_COUNT || !file)
		return NULL;
	struct dstr path = {0};
	dstr_printf(&path, "%s/%s", k_sub_dir[sub], file);
	char *found = obs_find_module_file(obs_current_module(), path.array);
	dstr_free(&path);
	return found;
}

static lookup_t *load_sub_lookup(enum teb_sub sub, const char *locale)
{
	struct dstr rel = {0};
	dstr_printf(&rel, "%s/locale/en-US.ini", k_sub_dir[sub]);
	char *def = obs_find_module_file(obs_current_module(), rel.array);
	lookup_t *lk = def ? text_lookup_create(def) : NULL;
	bfree(def);

	if (lk && locale && *locale && strcmp(locale, "en-US") != 0) {
		dstr_printf(&rel, "%s/locale/%s.ini", k_sub_dir[sub], locale);
		char *loc = obs_find_module_file(obs_current_module(), rel.array);
		if (loc)
			text_lookup_add(lk, loc);
		bfree(loc);
	}
	dstr_free(&rel);
	return lk;
}

void teb_sub_locale_load(const char *locale)
{
	teb_sub_locale_free();
	for (int i = 0; i < TEB_SUB_COUNT; ++i)
		g_lookup[i] = load_sub_lookup((enum teb_sub)i, locale);
}

void teb_sub_locale_free(void)
{
	for (int i = 0; i < TEB_SUB_COUNT; ++i) {
		text_lookup_destroy(g_lookup[i]);
		g_lookup[i] = NULL;
	}
}

const char *teb_sub_text(enum teb_sub sub, const char *key)
{
	const char *out = key;
	if (sub >= 0 && sub < TEB_SUB_COUNT && g_lookup[sub])
		text_lookup_getstr(g_lookup[sub], key, &out);
	return out ? out : "";
}
