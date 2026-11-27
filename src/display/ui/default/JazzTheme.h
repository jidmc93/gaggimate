#ifndef JAZZ_THEME_H
#define JAZZ_THEME_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

LV_FONT_DECLARE(ui_font_jazz_hero_56);
LV_FONT_DECLARE(ui_font_jazz_display_34);
LV_FONT_DECLARE(ui_font_jazz_display_26);
LV_FONT_DECLARE(ui_font_jazz_sans_22);
LV_FONT_DECLARE(ui_font_jazz_sans_18);
LV_FONT_DECLARE(ui_font_jazz_sans_16);
LV_FONT_DECLARE(ui_font_jazz_sans_14);

#ifdef __cplusplus
}
#endif

namespace JazzTheme {

void init();
void applyTheme(int themeIndex);
void syncDynamicState();

} // namespace JazzTheme

#endif // JAZZ_THEME_H
