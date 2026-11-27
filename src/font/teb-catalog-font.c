/* Total Effect Bundle: Font Effect Tools entry points (see teb-catalog.h). */
#include "teb-catalog.h"
#include "flametext-source.h"
#include "effect-base.h"
#include "effect-registry.h"

void teb_font_register(void)
{
	flametext_register_source();
}

size_t teb_font_effect_count(void)
{
	size_t n = 0;
	fx_registry(&n);
	return n;
}

const char *teb_font_effect_id(size_t i)
{
	size_t n = 0;
	const struct text_effect *const *e = fx_registry(&n);
	return i < n ? e[i]->id : NULL;
}

const char *teb_font_effect_name(size_t i)
{
	size_t n = 0;
	const struct text_effect *const *e = fx_registry(&n);
	return i < n ? obs_module_text(e[i]->name_key) : NULL;
}
