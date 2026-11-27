/*
 * Forced-include header for the "background" effect module (see CMakeLists.txt).
 * Redirects obs_module_file()/obs_module_text() to data/background/ so this module's
 * effect files and locale keys stay separate from the other modules.
 */
#pragma once

#include <obs-module.h>
#include "teb-module.h"

#undef obs_module_file
#define obs_module_file(file) teb_sub_file(TEB_SUB_BACKGROUND, file)
#define obs_module_text(key) teb_sub_text(TEB_SUB_BACKGROUND, key)
