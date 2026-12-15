#pragma once

/**
 * @file i18n.hpp
 * @brief Compile-time localization selector.
 *
 * Define MURIS_LANG_EN for English or MURIS_LANG_FR (default) for French.
 * All UI strings are inline constexpr constants with zero runtime overhead.
 */

#define I18N_STR inline constexpr const char*

#if defined(MURIS_LANG_EN)
#include "i18n/en.hpp"
#else
#include "i18n/fr.hpp"
#endif

#undef I18N_STR
