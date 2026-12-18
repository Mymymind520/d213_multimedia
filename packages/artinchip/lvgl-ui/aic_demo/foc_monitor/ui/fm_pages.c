/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "fm_pages.h"
#include "fm_ui.h"

static const fm_page_desc_t *const s_pages[FM_PAGE_COUNT] = {
    &fm_page_dashboard,
    &fm_page_params,
    &fm_page_scope,
    &fm_page_control,
    &fm_page_selftest,
    &fm_page_settings,
    &fm_page_about,
};

const fm_page_desc_t *fm_page_get(int index)
{
    if (index < 0 || index >= FM_PAGE_COUNT)
        return NULL;
    return s_pages[index];
}
