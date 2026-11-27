/* Total Effect Bundle: Screen Effect Tools entry points (see teb-catalog.h). */
#include "teb-catalog.h"

/* Each filter lives in its own translation unit and registers itself. */
void sfx_register_sepia(void);
void sfx_register_cartoon(void);
void sfx_register_pixel_art(void);
void sfx_register_insta_grade(void);
void sfx_register_old_film(void);
void sfx_register_vhs(void);
void sfx_register_bloom(void);
void sfx_register_focus(void);
void sfx_register_crunch(void);
void sfx_register_glitch(void);
void sfx_register_rain(void);
void sfx_register_set_rim_light(void);
void sfx_register_set_glow(void);
void sfx_register_set_inner_glow(void);
void sfx_register_set_echo(void);

void teb_screen_register(void)
{
	sfx_register_sepia();
	sfx_register_cartoon();
	sfx_register_pixel_art();
	sfx_register_insta_grade();
	sfx_register_old_film();
	sfx_register_vhs();
	sfx_register_bloom();
	sfx_register_focus();
	sfx_register_crunch();
	sfx_register_glitch();
	sfx_register_rain();
	sfx_register_set_rim_light();
	sfx_register_set_glow();
	sfx_register_set_inner_glow();
	sfx_register_set_echo();
}

static const char *const k_filters[] = {
	"sfx_sepia",       "sfx_cartoon",    "sfx_pixel_art", "sfx_insta_grade",
	"sfx_old_film",    "sfx_vhs",        "sfx_bloom",     "sfx_focus",
	"sfx_crunch",      "sfx_glitch",     "sfx_rain",      "set_rim_light",
	"set_glow",        "set_inner_glow", "set_echo",
};

size_t teb_screen_filter_count(void)
{
	return sizeof(k_filters) / sizeof(k_filters[0]);
}

const char *teb_screen_filter_id(size_t i)
{
	return i < teb_screen_filter_count() ? k_filters[i] : NULL;
}
