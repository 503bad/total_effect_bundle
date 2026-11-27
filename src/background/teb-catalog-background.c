/* Total Effect Bundle: Background Effect Tools entry points (see teb-catalog.h). */
#include "teb-catalog.h"
#include "bgfx-source.h"
#include "bgfx-effect.h"
#include "bgfx-registry.h"

void teb_background_register(void)
{
	bgfx_register_source();
}

size_t teb_background_effect_count(void)
{
	size_t n = 0;
	bg_registry(&n);
	return n;
}

const char *teb_background_effect_id(size_t i)
{
	size_t n = 0;
	const struct bg_effect *const *e = bg_registry(&n);
	return i < n ? e[i]->id : NULL;
}

const char *teb_background_effect_name(size_t i)
{
	size_t n = 0;
	const struct bg_effect *const *e = bg_registry(&n);
	return i < n ? obs_module_text(e[i]->name_key) : NULL;
}
