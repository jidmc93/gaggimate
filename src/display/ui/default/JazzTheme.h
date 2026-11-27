#ifndef JAZZ_THEME_H
#define JAZZ_THEME_H

#include <cstdint>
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

struct Telemetry {
    float currentTemp = 0.0f;
    float targetTemp = 0.0f;
    float targetSteamTemp = 0.0f;
    int mode = 0;
    bool brewSettingsVisible = false;
    bool profileIsVolumetric = false;
    float profileTemp = 0.0f;
    float profileTargetWeight = 0.0f;
    unsigned long profileDurationMs = 0;
    float profileDose = 0.0f;
    char profileId[48] = {};
    bool shotValid = false;
    bool shotActive = false;
    bool shotComplete = false;
    bool chartMode = false;
    unsigned long shotStartedMs = 0;
    unsigned long shotElapsedMs = 0;
    float shotYieldG = 0.0f;
    float shotMaxBar = 0.0f;
    float shotAvgFlow = 0.0f;
    bool volumetricAvailable = false;
    int localHour = -1;
};

void init();
void applyTheme(int themeIndex);
void syncDynamicState();
void updateTelemetry(const Telemetry &t);
void setNightPreview(bool enabled);

} // namespace JazzTheme

#endif // JAZZ_THEME_H
