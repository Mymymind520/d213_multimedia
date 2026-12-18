/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * LVGL configuration used by the FOC dual motor monitor.
 *
 * The whole UI is drawn with runtime FreeType faces created from
 * DroidSansFallback.ttf (Chinese, Japanese, Korean, Cyrillic and Latin), so
 * the FreeType integration has to be enabled and the custom configuration
 * hook (CONFIG_LV_USE_CONF_CUSTOM) has to point at this file.
 */

#ifndef LV_CONF_CUSTOM_H
#define LV_CONF_CUSTOM_H

/* Chinese/Japanese/Korean glyph sets do not fit into the 16 bit format. */
#undef LV_FONT_FMT_TXT_LARGE
#define LV_FONT_FMT_TXT_LARGE 1

#undef LV_USE_FREETYPE
#define LV_USE_FREETYPE 1

/* One face is created per UI font size; the glyph cache is shared. */
#undef LV_FREETYPE_CACHE_FT_GLYPH_CNT
#define LV_FREETYPE_CACHE_FT_GLYPH_CNT 192

/* Symbol icons (LV_SYMBOL_*) come from the built-in Montserrat faces. */
#undef LV_FONT_MONTSERRAT_12
#define LV_FONT_MONTSERRAT_12 1
#undef LV_FONT_MONTSERRAT_16
#define LV_FONT_MONTSERRAT_16 1
#undef LV_FONT_MONTSERRAT_20
#define LV_FONT_MONTSERRAT_20 1
#undef LV_FONT_MONTSERRAT_24
#define LV_FONT_MONTSERRAT_24 1

/*
 * The board has no photo assets, only the vector drawn logo, so a small
 * image cache is enough.  Keep it modest: the RGB framebuffers already use
 * most of the CMA budget.
 */
#undef LV_CACHE_DEF_SIZE
#define LV_CACHE_DEF_SIZE (1024 * 1024)

#endif /* LV_CONF_CUSTOM_H */
