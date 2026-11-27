#include "JazzTheme.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <display/ui/default/eez/fonts.h>
#include <display/ui/default/eez/screens.h>

namespace {

constexpr unsigned long HEAT_SOAK_TARGET_MS = 12UL * 60UL * 1000UL;
constexpr int STATUS_DISPLAY_STD = 0;

struct JazzPalette {
    uint32_t textPrimary;  // warm cream / deep botanical ink
    uint32_t bg;           // deep forest green / warm linen / velvet noir
    uint32_t accent;       // vibrant retro orange / terracotta
    uint32_t mint;         // botanical mint / forest mint
    uint32_t textMuted;    // sage green / muted moss
    uint32_t marigold;     // warm yellow
    uint32_t cardBg;       // recessed pine card surface
    uint32_t cardBorder;   // subtle pine hairline
    uint32_t ctaIcon;      // crisp cream icon inside orange CTA medallions
    uint32_t tickColor;    // outer gauge tick mark
};

constexpr JazzPalette PALETTES[3] = {
    // 0: Deep Forest Green & Retro Orange (Coffee Jazz)
    {
        0xf4efe6, // textPrimary
        0x0d1c16, // bg
        0xf06529, // accent (Retro Orange)
        0x52b788, // mint (Botanical Mint)
        0x7fa394, // textMuted (Sage)
        0xf4c430, // marigold (Warm Yellow)
        0x152a21, // cardBg
        0x2c4a3d, // cardBorder
        0xf4efe6, // ctaIcon
        0x233d32, // tickColor
    },
    // 1: Warm Linen & Deep Forest (Light)
    {
        0x122b22, // textPrimary
        0xf5f0e6, // bg
        0xe0561e, // accent (Terracotta Orange)
        0x2d7a59, // mint (Forest Mint)
        0x526d61, // textMuted (Moss)
        0xc98f0e, // marigold (Warm Ochre Yellow)
        0xeae2d3, // cardBg
        0xc8bea9, // cardBorder
        0xfdfbf7, // ctaIcon
        0xd4cec2, // tickColor
    },
    // 2: Velvet Noir & Retro Orange (AMOLED)
    {
        0xf4efe6, // textPrimary
        0x000000, // bg
        0xf06529, // accent
        0x52b788, // mint
        0x7fa394, // textMuted
        0xf4c430, // marigold
        0x101c17, // cardBg
        0x243e33, // cardBorder
        0xf4efe6, // ctaIcon
        0x1a2b24, // tickColor
    },
};

struct MedallionLink {
    lv_obj_t *ring = nullptr;
    lv_obj_t *target = nullptr;
};

// Standby widgets
lv_obj_t *s_standbyDot = nullptr;
lv_obj_t *s_standbyCaption = nullptr;
lv_obj_t *s_standbyWifiLbl = nullptr;
lv_obj_t *s_standbyBtLbl = nullptr;
lv_obj_t *s_standbyUpdateLbl = nullptr;

// Brew / Steam enhancement widgets
lv_obj_t *s_brewStatusBadge = nullptr;
lv_obj_t *s_brewRecipeLabel = nullptr;
lv_obj_t *s_steamStatusBadge = nullptr;

// Status / Summary / Chart enhancement widgets
lv_obj_t *s_liveRatioLabel = nullptr;
lv_obj_t *s_shotSummaryCard = nullptr;
lv_obj_t *s_summaryHeader = nullptr;
lv_obj_t *s_summaryPrimary = nullptr;
lv_obj_t *s_summaryMetrics = nullptr;
lv_obj_t *s_chartSummaryLabel = nullptr;

MedallionLink s_medallions[6] = {};
bool s_initialized = false;
int s_currentTheme = 0;
bool s_nightPreview = false;
bool s_nightActive = false;

// Heat-soak tracking
unsigned long s_heatSoakStartMs = 0;
unsigned long s_heatSoakColdSinceMs = 0;

// Completed shot comparison state
unsigned long s_lastTrackedShotStart = 0;
unsigned long s_prevShotElapsedMs = 0;
char s_prevShotProfileId[48] = {};
int s_currentShotDeltaSec = 0;
bool s_hasCurrentShotDelta = false;
bool s_summaryShowing = false;
bool s_chartSummaryShowing = false;

void setHidden(lv_obj_t *obj, bool hide) {
    if (obj == nullptr)
        return;
    const bool isHidden = lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN);
    if (hide == isHidden)
        return;
    if (hide)
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

const lv_font_t *mapMontserratFont(const lv_font_t *font) {
    if (font == &ui_font_montserrat_symbol)
        return font;
    if (font == &lv_font_montserrat_34)
        return &ui_font_jazz_display_34;
    if (font == &lv_font_montserrat_24)
        return &ui_font_jazz_sans_22;
    if (font == &lv_font_montserrat_20)
        return &ui_font_jazz_sans_22;
    if (font == &lv_font_montserrat_18)
        return &ui_font_jazz_sans_18;
    if (font == &lv_font_montserrat_16)
        return &ui_font_jazz_sans_16;
    if (font == &lv_font_montserrat_14)
        return &ui_font_jazz_sans_14;
    return nullptr;
}

void upgradeTreeFontsAndMeters(lv_obj_t *obj) {
    if (obj == nullptr)
        return;

    if (lv_obj_check_type(obj, &lv_label_class)) {
        const lv_font_t *cur = lv_obj_get_style_text_font(obj, LV_PART_MAIN);
        const lv_font_t *mapped = mapMontserratFont(cur);
        if (mapped != nullptr) {
            lv_obj_set_style_text_font(obj, mapped, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    } else if (lv_obj_check_type(obj, &lv_meter_class)) {
        auto *meter = reinterpret_cast<lv_meter_t *>(obj);
        for (auto *scale = static_cast<lv_meter_scale_t *>(_lv_ll_get_head(&meter->scale_ll)); scale != nullptr;
             scale = static_cast<lv_meter_scale_t *>(_lv_ll_get_next(&meter->scale_ll, scale))) {
            scale->tick_width = 3;
            if (scale->tick_cnt == 25) {
                scale->tick_cnt = 37;
            } else if (scale->tick_cnt == 62) {
                scale->tick_cnt = 75;
            }
        }
        lv_obj_invalidate(obj);
    }

    const uint32_t childCount = lv_obj_get_child_cnt(obj);
    for (uint32_t i = 0; i < childCount; i++) {
        upgradeTreeFontsAndMeters(lv_obj_get_child(obj, i));
    }
}

void styleHeaderLabel(lv_obj_t *label, lv_coord_t yPos) {
    if (label == nullptr)
        return;
    lv_obj_set_pos(label, 0, yPos);
    lv_obj_set_style_text_font(label, &ui_font_jazz_sans_22, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(label, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_height(label, LV_SIZE_CONTENT);
}

lv_obj_t *createAccentMedallion(lv_obj_t *parent, lv_obj_t *targetBtn, lv_coord_t x, lv_coord_t y, lv_coord_t size) {
    if (parent == nullptr || targetBtn == nullptr)
        return nullptr;
    lv_obj_t *ring = lv_obj_create(parent);
    lv_obj_set_size(ring, size, size);
    lv_obj_set_pos(ring, x, y);
    lv_obj_set_style_align(ring, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(ring, size / 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ring, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ring, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(ring, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(ring, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_move_to_index(ring, lv_obj_get_index(targetBtn));
    return ring;
}

void setupMinimalStandby() {
    lv_obj_t *screen = objects.standby_screen;
    if (screen == nullptr)
        return;

    if (objects.obj3) {
        lv_obj_add_flag(objects.obj3, LV_OBJ_FLAG_HIDDEN);
    }

    // Top status icons (34px LVGL vector symbol labels synced with Wi-Fi / BT / OTA)
    if (objects.standby_icons) {
        lv_obj_set_pos(objects.standby_icons, 0, -152);
        lv_obj_set_height(objects.standby_icons, 50);
        lv_obj_set_style_pad_column(objects.standby_icons, 24, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_flag(objects.standby_icons, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(objects.standby_icons, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_style_opa(objects.standby_icons, 235, LV_PART_MAIN | LV_STATE_DEFAULT);

        auto suppressOriginalIcon = [](lv_obj_t *icon) {
            if (icon == nullptr)
                return;
            lv_obj_add_flag(icon, LV_OBJ_FLAG_IGNORE_LAYOUT);
            lv_obj_set_size(icon, 0, 0);
            lv_obj_set_style_border_width(icon, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_img_opa(icon, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        };
        suppressOriginalIcon(objects.wifi_icon);
        suppressOriginalIcon(objects.bluetooth_icon);
        suppressOriginalIcon(objects.update_icon);

        auto createStandbySymbol = [&](const char *sym) {
            lv_obj_t *lbl = lv_label_create(objects.standby_icons);
            lv_label_set_text_static(lbl, sym);
            lv_obj_set_style_text_font(lbl, &lv_font_montserrat_34, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_flag(lbl, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
            return lbl;
        };
        s_standbyWifiLbl = createStandbySymbol(LV_SYMBOL_WIFI);
        s_standbyBtLbl = createStandbySymbol(LV_SYMBOL_BLUETOOTH);
        s_standbyUpdateLbl = createStandbySymbol(LV_SYMBOL_REFRESH);
    }

    if (objects.time) {
        lv_obj_set_pos(objects.time, 0, -28);
        lv_obj_set_size(objects.time, 360, LV_SIZE_CONTENT);
        lv_obj_set_style_text_font(objects.time, &ui_font_jazz_hero_56, LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    s_standbyDot = lv_obj_create(screen);
    lv_obj_set_size(s_standbyDot, 12, 12);
    lv_obj_set_pos(s_standbyDot, 0, 18);
    lv_obj_set_style_align(s_standbyDot, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(s_standbyDot, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(s_standbyDot, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(s_standbyDot, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(s_standbyDot, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    s_standbyCaption = lv_label_create(screen);
    lv_obj_set_pos(s_standbyCaption, 0, 56);
    lv_obj_set_size(s_standbyCaption, 280, LV_SIZE_CONTENT);
    lv_obj_set_style_align(s_standbyCaption, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(s_standbyCaption, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(s_standbyCaption, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(s_standbyCaption, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_static(s_standbyCaption, "Tranquilo");
    lv_obj_clear_flag(s_standbyCaption, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    if (objects.status) {
        lv_obj_set_pos(objects.status, 0, 100);
        lv_obj_set_size(objects.status, 280, LV_SIZE_CONTENT);
        lv_obj_set_style_text_font(objects.status, &ui_font_jazz_sans_16, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (objects.touch_icon) {
        lv_obj_set_pos(objects.touch_icon, 0, 152);
        lv_img_set_zoom(objects.touch_icon, 256);
        lv_obj_set_style_img_opa(objects.touch_icon, 160, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

void setupBrewScreen() {
    if (objects.obj4) {
        lv_obj_set_size(objects.obj4, 362, 362);
        lv_obj_set_style_radius(objects.obj4, 181, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(objects.obj4, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(objects.obj4, 140, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_flag(objects.obj4, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(objects.obj4, LV_SCROLLBAR_MODE_OFF);
    }
    styleHeaderLabel(objects.obj5, -148);

    // Compact heat-soak / cooldown readiness line right below "Brew"
    if (objects.obj4) {
        s_brewStatusBadge = lv_label_create(objects.obj4);
        lv_obj_set_pos(s_brewStatusBadge, 0, -122);
        lv_obj_set_size(s_brewStatusBadge, 240, LV_SIZE_CONTENT);
        lv_obj_set_style_align(s_brewStatusBadge, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(s_brewStatusBadge, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(s_brewStatusBadge, &ui_font_jazz_sans_14, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_letter_space(s_brewStatusBadge, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(s_brewStatusBadge, "");
        lv_obj_clear_flag(s_brewStatusBadge, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    }

    if (objects.control_container) {
        lv_obj_set_pos(objects.control_container, 0, -16);
        lv_obj_set_height(objects.control_container, 204);
    }

    if (objects.mode_switch) {
        lv_obj_set_size(objects.mode_switch, 188, 42);
        lv_obj_set_style_radius(objects.mode_switch, 21, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(objects.mode_switch, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_left(objects.mode_switch, 14, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_right(objects.mode_switch, 14, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (objects.weight_label) {
        lv_obj_set_style_text_font(objects.weight_label, &ui_font_jazz_sans_22, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.weight_label, LV_SIZE_CONTENT);
    }
    if (objects.profile_info) {
        lv_obj_set_height(objects.profile_info, 118);
        lv_obj_set_style_pad_row(objects.profile_info, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_flag(objects.profile_info, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(objects.profile_info, LV_SCROLLBAR_MODE_OFF);
    }
    if (objects.obj6) {
        lv_obj_set_style_text_font(objects.obj6, &ui_font_jazz_sans_22, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_letter_space(objects.obj6, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.obj6, LV_SIZE_CONTENT);
    }
    if (objects.profile_name) {
        lv_obj_set_style_text_font(objects.profile_name, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(objects.profile_name, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.profile_name, LV_SIZE_CONTENT);
    }
    if (objects.profile_info) {
        s_brewRecipeLabel = lv_label_create(objects.profile_info);
        lv_obj_set_size(s_brewRecipeLabel, 280, LV_SIZE_CONTENT);
        lv_obj_set_style_text_align(s_brewRecipeLabel, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(s_brewRecipeLabel, &ui_font_jazz_sans_16, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(s_brewRecipeLabel, "");
        lv_obj_clear_flag(s_brewRecipeLabel, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    }

    if (objects.target_temp) {
        lv_obj_set_style_text_font(objects.target_temp, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.target_temp, LV_SIZE_CONTENT);
    }
    if (objects.target_duration) {
        lv_obj_set_style_text_font(objects.target_duration, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.target_duration, LV_SIZE_CONTENT);
    }
    if (objects.target_weight_1) {
        lv_obj_set_style_text_font(objects.target_weight_1, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.target_weight_1, LV_SIZE_CONTENT);
    }
    if (objects.obj10) {
        lv_obj_set_style_text_font(objects.obj10, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (objects.confirm_dialog) {
        lv_obj_set_style_border_width(objects.confirm_dialog, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(objects.confirm_dialog, 150, LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    if (objects.obj0) {
        lv_obj_set_pos(objects.obj0, 0, 80);
        lv_obj_clear_flag(objects.obj0, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(objects.obj0, LV_SCROLLBAR_MODE_OFF);
    }

    if (objects.obj4 && objects.start_button) {
        s_medallions[0] = {createAccentMedallion(objects.obj4, objects.start_button, 0, 130, 66), objects.start_button};
    }
}

void setupStatusAndSubScreens() {
    if (objects.current_duration) {
        lv_obj_set_style_text_font(objects.current_duration, &ui_font_jazz_display_34, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.current_duration, LV_SIZE_CONTENT);
    }
    if (objects.current_duration_1) {
        lv_obj_set_style_text_font(objects.current_duration_1, &ui_font_jazz_display_34, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.current_duration_1, LV_SIZE_CONTENT);
    }
    if (objects.phase_label) {
        lv_obj_set_style_text_font(objects.phase_label, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.phase_label, LV_SIZE_CONTENT);
    }
    if (objects.phase_label_1) {
        lv_obj_set_style_text_font(objects.phase_label_1, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.phase_label_1, LV_SIZE_CONTENT);
    }
    if (objects.step_label) {
        lv_obj_set_style_text_font(objects.step_label, &ui_font_jazz_sans_14, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_letter_space(objects.step_label, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(objects.step_label, 230, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (objects.phase_progress) {
        lv_obj_set_style_text_opa(objects.phase_progress, 230, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.phase_progress, LV_SIZE_CONTENT);
    }
    if (objects.phase_progress_chart) {
        lv_obj_set_style_text_opa(objects.phase_progress_chart, 230, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.phase_progress_chart, LV_SIZE_CONTENT);
    }
    if (objects.brew_bar) {
        lv_obj_set_height(objects.brew_bar, 6);
        lv_obj_set_style_radius(objects.brew_bar, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(objects.brew_bar, 3, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    }

    if (objects.progress_view) {
        // Live brew ratio above step label when a dose + active yield exist
        s_liveRatioLabel = lv_label_create(objects.progress_view);
        lv_obj_set_pos(s_liveRatioLabel, 0, -90);
        lv_obj_set_size(s_liveRatioLabel, 220, LV_SIZE_CONTENT);
        lv_obj_set_style_align(s_liveRatioLabel, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(s_liveRatioLabel, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(s_liveRatioLabel, &ui_font_jazz_sans_16, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(s_liveRatioLabel, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_liveRatioLabel, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

        // Post-shot summary card shown cleanly upon completion
        s_shotSummaryCard = lv_obj_create(objects.progress_view);
        lv_obj_set_pos(s_shotSummaryCard, 0, 4);
        lv_obj_set_size(s_shotSummaryCard, 304, 138);
        lv_obj_set_style_align(s_shotSummaryCard, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(s_shotSummaryCard, 18, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(s_shotSummaryCard, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(s_shotSummaryCard, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(s_shotSummaryCard, 12, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_row(s_shotSummaryCard, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_layout(s_shotSummaryCard, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_flex_flow(s_shotSummaryCard, LV_FLEX_FLOW_COLUMN, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_flex_main_place(s_shotSummaryCard, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_flex_cross_place(s_shotSummaryCard, LV_FLEX_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_flag(s_shotSummaryCard, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(s_shotSummaryCard, LV_SCROLLBAR_MODE_OFF);
        lv_obj_add_flag(s_shotSummaryCard, LV_OBJ_FLAG_HIDDEN);

        s_summaryHeader = lv_label_create(s_shotSummaryCard);
        lv_obj_set_size(s_summaryHeader, 276, LV_SIZE_CONTENT);
        lv_obj_set_style_text_align(s_summaryHeader, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(s_summaryHeader, &ui_font_jazz_sans_14, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_letter_space(s_summaryHeader, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_static(s_summaryHeader, "SHOT SUMMARY");

        s_summaryPrimary = lv_label_create(s_shotSummaryCard);
        lv_obj_set_size(s_summaryPrimary, 276, LV_SIZE_CONTENT);
        lv_obj_set_style_text_align(s_summaryPrimary, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(s_summaryPrimary, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(s_summaryPrimary, "");

        s_summaryMetrics = lv_label_create(s_shotSummaryCard);
        lv_obj_set_size(s_summaryMetrics, 276, LV_SIZE_CONTENT);
        lv_obj_set_style_text_align(s_summaryMetrics, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(s_summaryMetrics, &ui_font_jazz_sans_16, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(s_summaryMetrics, "");

        if (objects.pause_button)
            s_medallions[1] = {createAccentMedallion(objects.progress_view, objects.pause_button, 0, 130, 66),
                               objects.pause_button};
        if (objects.check_button)
            s_medallions[2] = {createAccentMedallion(objects.progress_view, objects.check_button, 0, 130, 66),
                               objects.check_button};
    }

    if (objects.chart_view) {
        s_chartSummaryLabel = lv_label_create(objects.chart_view);
        lv_obj_set_pos(s_chartSummaryLabel, 0, 140);
        lv_obj_set_size(s_chartSummaryLabel, 328, LV_SIZE_CONTENT);
        lv_obj_set_style_align(s_chartSummaryLabel, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(s_chartSummaryLabel, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(s_chartSummaryLabel, &ui_font_jazz_sans_16, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(s_chartSummaryLabel, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_chartSummaryLabel, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

        if (objects.pause_button_1)
            s_medallions[3] = {createAccentMedallion(objects.chart_view, objects.pause_button_1, 0, 190, 54),
                               objects.pause_button_1};
        if (objects.check_button_1)
            s_medallions[4] = {createAccentMedallion(objects.chart_view, objects.check_button_1, 0, 190, 54),
                               objects.check_button_1};
    }
    if (objects.water_start_button) {
        s_medallions[5] = {
            createAccentMedallion(lv_obj_get_parent(objects.water_start_button), objects.water_start_button, 0, 130, 66),
            objects.water_start_button};
    }

    // Steam screen readiness pill
    if (objects.steam_screen) {
        s_steamStatusBadge = lv_label_create(objects.steam_screen);
        lv_obj_set_pos(s_steamStatusBadge, 0, 66);
        lv_obj_set_size(s_steamStatusBadge, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_align(s_steamStatusBadge, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(s_steamStatusBadge, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(s_steamStatusBadge, &ui_font_jazz_sans_16, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(s_steamStatusBadge, 14, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(s_steamStatusBadge, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(s_steamStatusBadge, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_left(s_steamStatusBadge, 14, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_right(s_steamStatusBadge, 14, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_top(s_steamStatusBadge, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_bottom(s_steamStatusBadge, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(s_steamStatusBadge, "");
        lv_obj_clear_flag(s_steamStatusBadge, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    }

    // Sub-screen headers & hero labels
    styleHeaderLabel(objects.main_label5, -142); // Steam
    styleHeaderLabel(objects.main_label6, -142); // Water
    if (objects.target_temp2) {
        lv_obj_set_style_text_font(objects.target_temp2, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.target_temp2, LV_SIZE_CONTENT);
    }
    if (objects.target_temp3) {
        lv_obj_set_style_text_font(objects.target_temp3, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.target_temp3, LV_SIZE_CONTENT);
    }
    if (objects.target_duration3) {
        lv_obj_set_style_text_font(objects.target_duration3, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.target_duration3, LV_SIZE_CONTENT);
    }
    if (objects.target_duration3_1) {
        lv_obj_set_style_text_font(objects.target_duration3_1, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.target_duration3_1, LV_SIZE_CONTENT);
    }
    if (objects.obj24)
        lv_obj_set_style_text_font(objects.obj24, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.obj30)
        lv_obj_set_style_text_font(objects.obj30, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.obj31)
        lv_obj_set_style_text_font(objects.obj31, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
}

void recolorAllMeters(lv_obj_t *obj, const JazzPalette &pal) {
    if (obj == nullptr)
        return;
    if (lv_obj_check_type(obj, &lv_meter_class)) {
        auto *meter = reinterpret_cast<lv_meter_t *>(obj);
        for (auto *scale = static_cast<lv_meter_scale_t *>(_lv_ll_get_head(&meter->scale_ll)); scale != nullptr;
             scale = static_cast<lv_meter_scale_t *>(_lv_ll_get_next(&meter->scale_ll, scale))) {
            scale->tick_color = lv_color_hex(pal.tickColor);
        }
        lv_obj_invalidate(obj);
    }
    const uint32_t childCount = lv_obj_get_child_cnt(obj);
    for (uint32_t i = 0; i < childCount; i++) {
        recolorAllMeters(lv_obj_get_child(obj, i), pal);
    }
}

void applyStandbyAppearance(const JazzPalette &pal) {
    const bool night = (s_currentTheme == 0) && s_nightActive;
    if (objects.standby_screen) {
        lv_obj_set_style_bg_color(objects.standby_screen, lv_color_hex(night ? 0x000000 : pal.bg),
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (objects.time) {
        lv_obj_set_style_text_opa(objects.time, night ? 205 : 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (objects.standby_icons) {
        lv_obj_set_style_opa(objects.standby_icons, night ? 175 : 235, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (s_standbyCaption) {
        lv_obj_set_style_text_opa(s_standbyCaption, night ? 185 : 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

void applyPersistentAccents(const JazzPalette &pal) {
    for (const auto &m : s_medallions) {
        if (m.target != nullptr) {
            lv_obj_set_style_img_recolor(m.target, lv_color_hex(pal.ctaIcon), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }

    if (objects.bluetooth_scale_icon)
        lv_obj_set_style_img_recolor(objects.bluetooth_scale_icon, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.flow_prediction_icon)
        lv_obj_set_style_img_recolor(objects.flow_prediction_icon, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.obj9)
        lv_obj_set_style_img_recolor(objects.obj9, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.image9)
        lv_obj_set_style_img_recolor(objects.image9, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.image10)
        lv_obj_set_style_img_recolor(objects.image10, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);

    // Distinct Coffee Jazz chart legend colors matching chart series curves
    if (objects.chart_legend_temp)
        lv_obj_set_style_text_color(objects.chart_legend_temp, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.chart_legend_pressure)
        lv_obj_set_style_text_color(objects.chart_legend_pressure, lv_color_hex(pal.mint), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.chart_legend_flow)
        lv_obj_set_style_text_color(objects.chart_legend_flow, lv_color_hex(pal.marigold), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.chart_legend_weight)
        lv_obj_set_style_text_color(objects.chart_legend_weight, lv_color_hex(pal.textPrimary), LV_PART_MAIN | LV_STATE_DEFAULT);

    // Radial menu buttons (Brew yellow, Steam mint, Water orange; Grind hidden)
    if (objects.btn_brew_1)
        lv_obj_set_style_bg_img_recolor(objects.btn_brew_1, lv_color_hex(pal.marigold), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.btn_steam_1)
        lv_obj_set_style_bg_img_recolor(objects.btn_steam_1, lv_color_hex(pal.mint), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.btn_water_1)
        lv_obj_set_style_bg_img_recolor(objects.btn_water_1, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.btn_grind_1) {
        lv_obj_add_flag(objects.btn_grind_1, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(objects.btn_grind_1, LV_OBJ_FLAG_CLICKABLE);
    }
    if (objects.btn_settings_1)
        lv_obj_set_style_bg_img_recolor(objects.btn_settings_1, lv_color_hex(pal.textMuted), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.info_btn)
        lv_obj_set_style_img_recolor(objects.info_btn, lv_color_hex(pal.textMuted), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.standby_btn)
        lv_obj_set_style_img_recolor(objects.standby_btn, lv_color_hex(pal.textMuted), LV_PART_MAIN | LV_STATE_DEFAULT);
}

} // namespace

namespace JazzTheme {

void init() {
    if (s_initialized)
        return;
    s_initialized = true;

    lv_obj_t *const screens[] = {
        objects.standby_screen,     objects.brew_screen,  objects.status_screen, objects.menu_screen_new,
        objects.steam_screen,       objects.water_screen, objects.info_screen,   objects.new_profile_screen,
        objects.welcome_screen,
    };
    for (lv_obj_t *scr : screens) {
        upgradeTreeFontsAndMeters(scr);
    }

    setupMinimalStandby();
    setupBrewScreen();
    setupStatusAndSubScreens();
    applyTheme(0);
    syncDynamicState();
}

void setNightPreview(bool enabled) { s_nightPreview = enabled; }

void applyTheme(int themeIndex) {
    if (!s_initialized)
        return;
    if (themeIndex < 0 || themeIndex > 2)
        themeIndex = 0;
    s_currentTheme = themeIndex;
    const JazzPalette &pal = PALETTES[themeIndex];

    // Minimal standby colors
    if (s_standbyWifiLbl)
        lv_obj_set_style_text_color(s_standbyWifiLbl, lv_color_hex(pal.textPrimary), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (s_standbyBtLbl)
        lv_obj_set_style_text_color(s_standbyBtLbl, lv_color_hex(pal.textPrimary), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (s_standbyUpdateLbl)
        lv_obj_set_style_text_color(s_standbyUpdateLbl, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (s_standbyDot)
        lv_obj_set_style_bg_color(s_standbyDot, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (s_standbyCaption)
        lv_obj_set_style_text_color(s_standbyCaption, lv_color_hex(pal.mint), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.status)
        lv_obj_set_style_text_color(objects.status, lv_color_hex(pal.textMuted), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.touch_icon)
        lv_obj_set_style_img_recolor(objects.touch_icon, lv_color_hex(pal.textMuted), LV_PART_MAIN | LV_STATE_DEFAULT);
    applyStandbyAppearance(pal);

    // Brew screen accents
    if (objects.obj4)
        lv_obj_set_style_border_color(objects.obj4, lv_color_hex(pal.cardBorder), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.obj5)
        lv_obj_set_style_text_color(objects.obj5, lv_color_hex(pal.mint), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.obj6)
        lv_obj_set_style_text_color(objects.obj6, lv_color_hex(pal.textMuted), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (s_brewRecipeLabel)
        lv_obj_set_style_text_color(s_brewRecipeLabel, lv_color_hex(pal.textMuted), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.mode_switch) {
        lv_obj_set_style_bg_color(objects.mode_switch, lv_color_hex(pal.cardBg), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(objects.mode_switch, lv_color_hex(pal.cardBorder), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (objects.profile_name)
        lv_obj_set_style_bg_opa(objects.profile_name, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.confirm_dialog)
        lv_obj_set_style_border_color(objects.confirm_dialog, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);

    // Status, Steam & Water labels
    if (objects.phase_label)
        lv_obj_set_style_text_color(objects.phase_label, lv_color_hex(pal.mint), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.phase_label_1)
        lv_obj_set_style_text_color(objects.phase_label_1, lv_color_hex(pal.mint), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.step_label)
        lv_obj_set_style_text_color(objects.step_label, lv_color_hex(pal.textMuted), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.phase_progress)
        lv_obj_set_style_text_color(objects.phase_progress, lv_color_hex(pal.textMuted), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.phase_progress_chart)
        lv_obj_set_style_text_color(objects.phase_progress_chart, lv_color_hex(pal.textMuted), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.main_label5)
        lv_obj_set_style_text_color(objects.main_label5, lv_color_hex(pal.mint), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.main_label6)
        lv_obj_set_style_text_color(objects.main_label6, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);

    if (s_liveRatioLabel)
        lv_obj_set_style_text_color(s_liveRatioLabel, lv_color_hex(pal.mint), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (s_shotSummaryCard) {
        lv_obj_set_style_bg_color(s_shotSummaryCard, lv_color_hex(pal.cardBg), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(s_shotSummaryCard, lv_color_hex(pal.cardBorder), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (s_summaryHeader)
        lv_obj_set_style_text_color(s_summaryHeader, lv_color_hex(pal.mint), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (s_summaryPrimary)
        lv_obj_set_style_text_color(s_summaryPrimary, lv_color_hex(pal.textPrimary), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (s_summaryMetrics)
        lv_obj_set_style_text_color(s_summaryMetrics, lv_color_hex(pal.marigold), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (s_chartSummaryLabel)
        lv_obj_set_style_text_color(s_chartSummaryLabel, lv_color_hex(pal.textPrimary), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (s_steamStatusBadge)
        lv_obj_set_style_bg_color(s_steamStatusBadge, lv_color_hex(pal.cardBg), LV_PART_MAIN | LV_STATE_DEFAULT);

    for (const auto &m : s_medallions) {
        if (m.ring != nullptr) {
            lv_obj_set_style_bg_color(m.ring, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
    applyPersistentAccents(pal);

    lv_obj_t *const screens[] = {
        objects.brew_screen,  objects.status_screen, objects.menu_screen_new, objects.steam_screen,
        objects.water_screen, objects.info_screen,   objects.new_profile_screen,
    };
    for (lv_obj_t *scr : screens) {
        recolorAllMeters(scr, pal);
    }
}

void updateTelemetry(const Telemetry &t) {
    if (!s_initialized)
        return;
    const JazzPalette &pal = PALETTES[s_currentTheme];
    const unsigned long nowMs = lv_tick_get();

    // 1. Heat-soak tracker (continuous time at brew setpoint)
    if (t.mode == 0) {
        s_heatSoakStartMs = 0;
        s_heatSoakColdSinceMs = 0;
    } else if (t.targetTemp >= 75.0f && t.targetTemp <= 115.0f) {
        if (t.currentTemp >= t.targetTemp - 2.0f) {
            s_heatSoakColdSinceMs = 0;
            if (s_heatSoakStartMs == 0)
                s_heatSoakStartMs = nowMs;
        } else if (t.currentTemp < t.targetTemp - 10.0f) {
            if (s_heatSoakColdSinceMs == 0)
                s_heatSoakColdSinceMs = nowMs;
            else if (nowMs - s_heatSoakColdSinceMs > 15000UL)
                s_heatSoakStartMs = 0;
        } else {
            s_heatSoakColdSinceMs = 0;
        }
    }

    // 2. Brew readiness / cooldown badge & recipe strip
    if (s_brewStatusBadge) {
        setHidden(s_brewStatusBadge, t.brewSettingsVisible);
        if (!t.brewSettingsVisible && t.targetTemp > 0.0f) {
            char buf[32];
            uint32_t colorHex = pal.marigold;
            if (t.currentTemp >= t.targetTemp + 8.0f) {
                snprintf(buf, sizeof(buf), "Flush to cool");
                colorHex = pal.accent;
            } else if (t.currentTemp < t.targetTemp - 2.0f) {
                snprintf(buf, sizeof(buf), "Heating %d\xC2\xB0" "C", static_cast<int>(lroundf(t.currentTemp)));
                colorHex = pal.marigold;
            } else {
                const unsigned long soakedMs = s_heatSoakStartMs > 0 ? (nowMs - s_heatSoakStartMs) : 0;
                if (soakedMs < HEAT_SOAK_TARGET_MS) {
                    const int soakMin = static_cast<int>(soakedMs / 60000UL);
                    snprintf(buf, sizeof(buf), "Soak %d/12m", soakMin);
                    colorHex = pal.marigold;
                } else {
                    snprintf(buf, sizeof(buf), "Ready");
                    colorHex = pal.mint;
                }
            }
            if (std::strcmp(lv_label_get_text(s_brewStatusBadge), buf) != 0)
                lv_label_set_text(s_brewStatusBadge, buf);
            lv_obj_set_style_text_color(s_brewStatusBadge, lv_color_hex(colorHex), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }

    if (s_brewRecipeLabel) {
        char recipe[40];
        const int tempInt = static_cast<int>(lroundf(t.profileTemp));
        if (t.profileIsVolumetric && t.profileTargetWeight > 0.0f) {
            if (t.profileDose > 0.5f) {
                const float ratio = t.profileTargetWeight / t.profileDose;
                snprintf(recipe, sizeof(recipe), "%d\xC2\xB0" "C / %.0fg / 1:%.1f", tempInt,
                         t.profileTargetWeight, ratio);
            } else {
                snprintf(recipe, sizeof(recipe), "%d\xC2\xB0" "C / %.0fg", tempInt, t.profileTargetWeight);
            }
        } else {
            const int secs = static_cast<int>(t.profileDurationMs / 1000UL);
            snprintf(recipe, sizeof(recipe), "%d\xC2\xB0" "C / %d:%02d", tempInt, secs / 60, secs % 60);
        }
        if (std::strcmp(lv_label_get_text(s_brewRecipeLabel), recipe) != 0)
            lv_label_set_text(s_brewRecipeLabel, recipe);
    }

    // 3. Steam readiness badge
    if (s_steamStatusBadge) {
        char buf[32];
        const float steamTarget = t.targetSteamTemp > 0.0f ? t.targetSteamTemp : t.targetTemp;
        const bool ready = steamTarget > 0.0f && t.currentTemp >= steamTarget - 3.0f;
        if (ready) {
            snprintf(buf, sizeof(buf), "Steam Ready");
            lv_obj_set_style_text_color(s_steamStatusBadge, lv_color_hex(pal.mint), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_color(s_steamStatusBadge, lv_color_hex(pal.mint), LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            snprintf(buf, sizeof(buf), "Heating %d\xC2\xB0" "C", static_cast<int>(lroundf(t.currentTemp)));
            lv_obj_set_style_text_color(s_steamStatusBadge, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_color(s_steamStatusBadge, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        if (std::strcmp(lv_label_get_text(s_steamStatusBadge), buf) != 0)
            lv_label_set_text(s_steamStatusBadge, buf);
    }

    // 4. Track completed shot delta vs previous pull on the same profile
    if (t.shotValid && t.shotActive && t.shotStartedMs != 0 && t.shotStartedMs != s_lastTrackedShotStart) {
        s_lastTrackedShotStart = t.shotStartedMs;
        s_hasCurrentShotDelta = false;
    }
    const bool shotFinishedNow = t.shotValid && !t.shotActive && t.shotElapsedMs >= 1000UL;
    if (shotFinishedNow && t.shotStartedMs != 0) {
        static unsigned long s_deltaComputedForStart = 0;
        if (s_deltaComputedForStart != t.shotStartedMs) {
            s_deltaComputedForStart = t.shotStartedMs;
            if (s_prevShotElapsedMs > 0 && t.profileId[0] != '\0' &&
                std::strcmp(s_prevShotProfileId, t.profileId) == 0) {
                s_currentShotDeltaSec =
                    static_cast<int>(lroundf((static_cast<float>(t.shotElapsedMs) - static_cast<float>(s_prevShotElapsedMs)) /
                                             1000.0f));
                s_hasCurrentShotDelta = true;
            } else {
                s_hasCurrentShotDelta = false;
            }
            s_prevShotElapsedMs = t.shotElapsedMs;
            std::snprintf(s_prevShotProfileId, sizeof(s_prevShotProfileId), "%s", t.profileId);
        }
    }

    // 5. Live brew ratio during extraction
    if (s_liveRatioLabel) {
        const bool showRatio =
            t.shotValid && t.shotActive && !t.chartMode && t.volumetricAvailable && t.profileDose > 0.5f && t.shotYieldG > 0.2f;
        setHidden(s_liveRatioLabel, !showRatio);
        if (showRatio) {
            char ratioBuf[24];
            snprintf(ratioBuf, sizeof(ratioBuf), "Ratio 1:%.1f", t.shotYieldG / t.profileDose);
            if (std::strcmp(lv_label_get_text(s_liveRatioLabel), ratioBuf) != 0)
                lv_label_set_text(s_liveRatioLabel, ratioBuf);
        }
    }

    // 6. Post-shot summary card (standard mode) & concise footer (chart mode)
    const bool showStdSummary = shotFinishedNow && !t.chartMode;
    const bool showChartSummary = shotFinishedNow && t.chartMode;

    if (s_shotSummaryCard) {
        setHidden(s_shotSummaryCard, !showStdSummary);
        if (showStdSummary) {
            const int totalSec = static_cast<int>(t.shotElapsedMs / 1000UL);
            char hdrBuf[32];
            if (s_hasCurrentShotDelta && s_currentShotDeltaSec != 0) {
                snprintf(hdrBuf, sizeof(hdrBuf), "SHOT SUMMARY (%+ds)", s_currentShotDeltaSec);
            } else {
                snprintf(hdrBuf, sizeof(hdrBuf), "SHOT SUMMARY");
            }
            if (s_summaryHeader && std::strcmp(lv_label_get_text(s_summaryHeader), hdrBuf) != 0)
                lv_label_set_text(s_summaryHeader, hdrBuf);

            char priBuf[32];
            if (t.volumetricAvailable || t.shotYieldG > 0.1f) {
                snprintf(priBuf, sizeof(priBuf), "%d:%02d / %.1fg", totalSec / 60, totalSec % 60, t.shotYieldG);
            } else {
                snprintf(priBuf, sizeof(priBuf), "%d:%02d", totalSec / 60, totalSec % 60);
            }
            if (s_summaryPrimary && std::strcmp(lv_label_get_text(s_summaryPrimary), priBuf) != 0)
                lv_label_set_text(s_summaryPrimary, priBuf);

            char metBuf[48];
            if ((t.volumetricAvailable || t.shotYieldG > 0.1f) && t.profileDose > 0.5f) {
                snprintf(metBuf, sizeof(metBuf), "%.1f bar / %.1f ml/s / 1:%.1f", t.shotMaxBar, t.shotAvgFlow,
                         t.shotYieldG / t.profileDose);
            } else {
                snprintf(metBuf, sizeof(metBuf), "%.1f bar / %.1f ml/s", t.shotMaxBar, t.shotAvgFlow);
            }
            if (s_summaryMetrics && std::strcmp(lv_label_get_text(s_summaryMetrics), metBuf) != 0)
                lv_label_set_text(s_summaryMetrics, metBuf);
        }
        if (showStdSummary != s_summaryShowing) {
            s_summaryShowing = showStdSummary;
            setHidden(objects.step_label, showStdSummary);
            setHidden(objects.phase_label, showStdSummary);
            setHidden(objects.bar_container, showStdSummary);
            setHidden(objects.phase_progress, showStdSummary);
            setHidden(objects.process_volume, showStdSummary);
            setHidden(objects.current_duration, showStdSummary);
        } else if (showStdSummary) {
            // Guard against EEZ flow unhiding status widgets while summary card is shown
            setHidden(objects.step_label, true);
            setHidden(objects.phase_label, true);
            setHidden(objects.bar_container, true);
            setHidden(objects.phase_progress, true);
            setHidden(objects.process_volume, true);
            setHidden(objects.current_duration, true);
        }
    }

    if (s_chartSummaryLabel) {
        setHidden(s_chartSummaryLabel, !showChartSummary);
        if (showChartSummary) {
            const int totalSec = static_cast<int>(t.shotElapsedMs / 1000UL);
            char cBuf[48];
            if (t.volumetricAvailable || t.shotYieldG > 0.1f) {
                snprintf(cBuf, sizeof(cBuf), "%d:%02d / %.1fg / %.1fb / %.1fml/s", totalSec / 60,
                         totalSec % 60, t.shotYieldG, t.shotMaxBar, t.shotAvgFlow);
            } else {
                snprintf(cBuf, sizeof(cBuf), "%d:%02d / %.1fb / %.1fml/s", totalSec / 60, totalSec % 60,
                         t.shotMaxBar, t.shotAvgFlow);
            }
            if (std::strcmp(lv_label_get_text(s_chartSummaryLabel), cBuf) != 0)
                lv_label_set_text(s_chartSummaryLabel, cBuf);
        }
        if (showChartSummary != s_chartSummaryShowing) {
            s_chartSummaryShowing = showChartSummary;
            setHidden(objects.phase_progress_chart, showChartSummary);
            setHidden(objects.process_volume_1, showChartSummary);
        } else if (showChartSummary) {
            setHidden(objects.phase_progress_chart, true);
            setHidden(objects.process_volume_1, true);
        }
    }

    // 7. Auto-Night Mode on Standby (22:00 - 06:00) when Dark theme is active
    const bool wantNight =
        s_nightPreview || (t.localHour >= 22 || (t.localHour >= 0 && t.localHour < 6));
    if (wantNight != s_nightActive) {
        s_nightActive = wantNight;
        applyStandbyAppearance(pal);
    }
    (void)STATUS_DISPLAY_STD;
}

void syncDynamicState() {
    if (!s_initialized)
        return;
    const JazzPalette &pal = PALETTES[s_currentTheme];
    for (const auto &m : s_medallions) {
        if (m.ring == nullptr || m.target == nullptr)
            continue;
        const bool hidden = lv_obj_has_flag(m.target, LV_OBJ_FLAG_HIDDEN);
        if (hidden != lv_obj_has_flag(m.ring, LV_OBJ_FLAG_HIDDEN)) {
            if (hidden)
                lv_obj_add_flag(m.ring, LV_OBJ_FLAG_HIDDEN);
            else
                lv_obj_clear_flag(m.ring, LV_OBJ_FLAG_HIDDEN);
        }
    }

    auto syncMirrorVisibility = [](lv_obj_t *src, lv_obj_t *dst) {
        if (src == nullptr || dst == nullptr)
            return;
        const bool hidden = lv_obj_has_flag(src, LV_OBJ_FLAG_HIDDEN);
        if (hidden != lv_obj_has_flag(dst, LV_OBJ_FLAG_HIDDEN)) {
            if (hidden)
                lv_obj_add_flag(dst, LV_OBJ_FLAG_HIDDEN);
            else
                lv_obj_clear_flag(dst, LV_OBJ_FLAG_HIDDEN);
        }
    };
    syncMirrorVisibility(objects.wifi_icon, s_standbyWifiLbl);
    syncMirrorVisibility(objects.bluetooth_icon, s_standbyBtLbl);
    syncMirrorVisibility(objects.update_icon, s_standbyUpdateLbl);

    applyPersistentAccents(pal);
}

} // namespace JazzTheme
