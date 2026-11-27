#include "JazzTheme.h"

#include <display/ui/default/eez/fonts.h>
#include <display/ui/default/eez/screens.h>

namespace {

struct JazzPalette {
    uint32_t textPrimary;  // warm cream / deep botanical ink
    uint32_t bg;           // deep forest green / warm linen / velvet noir
    uint32_t accent;       // vibrant retro orange / terracotta
    uint32_t mint;         // botanical mint / forest mint
    uint32_t textMuted;    // sage green / muted moss
    uint32_t marigold;     // warm marigold highlight
    uint32_t cardBg;       // recessed pine card surface
    uint32_t cardBorder;   // subtle pine hairline
    uint32_t ctaIcon;      // crisp cream icon inside orange CTA medallions
    uint32_t tickColor;    // outer gauge tick mark
};

constexpr JazzPalette PALETTES[3] = {
    // 0: Deep Forest Green & Retro Orange (Coffee Jazz v2)
    {
        0xf4efe6, // textPrimary
        0x0d1c16, // bg
        0xf06529, // accent (Retro Orange)
        0x52b788, // mint (Botanical Mint)
        0x7fa394, // textMuted (Sage)
        0xf4c430, // marigold (Yellow Brew Cup)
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
        0xc98f0e, // marigold (Warm Ochre Yellow Brew Cup)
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
        0xf4c430, // marigold (Yellow Brew Cup)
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

lv_obj_t *s_standbyDot = nullptr;
lv_obj_t *s_standbyCaption = nullptr;
lv_obj_t *s_standbyWifiLbl = nullptr;
lv_obj_t *s_standbyBtLbl = nullptr;
lv_obj_t *s_standbyUpdateLbl = nullptr;
MedallionLink s_medallions[6] = {};
bool s_initialized = false;
int s_currentTheme = 0;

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

    // Hide wide raster GaggiMate logo for an uncluttered minimal dial
    if (objects.obj3) {
        lv_obj_add_flag(objects.obj3, LV_OBJ_FLAG_HIDDEN);
    }

    // Top status icons (replace tiny 20x20 ALPHA_8BIT icons with crisp 34px LVGL symbol labels)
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

    // Modern geometric hero clock centered cleanly
    if (objects.time) {
        lv_obj_set_pos(objects.time, 0, -28);
        lv_obj_set_size(objects.time, 360, LV_SIZE_CONTENT);
        lv_obj_set_style_text_font(objects.time, &ui_font_jazz_hero_56, LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    // Single playful retro-orange dot below the clock
    s_standbyDot = lv_obj_create(screen);
    lv_obj_set_size(s_standbyDot, 12, 12);
    lv_obj_set_pos(s_standbyDot, 0, 18);
    lv_obj_set_style_align(s_standbyDot, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(s_standbyDot, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(s_standbyDot, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(s_standbyDot, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(s_standbyDot, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    // Prominent calm caption below the retro-orange dot
    s_standbyCaption = lv_label_create(screen);
    lv_obj_set_pos(s_standbyCaption, 0, 56);
    lv_obj_set_size(s_standbyCaption, 280, LV_SIZE_CONTENT);
    lv_obj_set_style_align(s_standbyCaption, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(s_standbyCaption, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(s_standbyCaption, &ui_font_jazz_display_26, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(s_standbyCaption, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_static(s_standbyCaption, "Tranquilo");
    lv_obj_clear_flag(s_standbyCaption, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    // Subtle status & touch cue (keep native 256 zoom for ALPHA_8BIT icon)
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
    styleHeaderLabel(objects.obj5, -142);

    if (objects.mode_switch) {
        lv_obj_set_size(objects.mode_switch, 188, 44);
        lv_obj_set_style_radius(objects.mode_switch, 22, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(objects.mode_switch, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_left(objects.mode_switch, 14, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_right(objects.mode_switch, 14, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (objects.weight_label) {
        lv_obj_set_style_text_font(objects.weight_label, &ui_font_jazz_sans_22, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(objects.weight_label, LV_SIZE_CONTENT);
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
        lv_obj_set_pos(objects.obj0, 0, 66);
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
        if (objects.pause_button)
            s_medallions[1] = {createAccentMedallion(objects.progress_view, objects.pause_button, 0, 130, 66),
                               objects.pause_button};
        if (objects.check_button)
            s_medallions[2] = {createAccentMedallion(objects.progress_view, objects.check_button, 0, 130, 66),
                               objects.check_button};
    }
    if (objects.chart_view) {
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

void applyPersistentAccents(const JazzPalette &pal) {
    // Keep solid retro-orange CTA button icons crisp Cream/Ivory
    for (const auto &m : s_medallions) {
        if (m.target != nullptr) {
            lv_obj_set_style_img_recolor(m.target, lv_color_hex(pal.ctaIcon), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }

    // Playful retro-orange accents on scale, weight & water icons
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

    // Playful color-coded radial menu buttons (Brew yellow, Steam mint, Water orange; Grind hidden)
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

    // Brew screen accents
    if (objects.obj4)
        lv_obj_set_style_border_color(objects.obj4, lv_color_hex(pal.cardBorder), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.obj5)
        lv_obj_set_style_text_color(objects.obj5, lv_color_hex(pal.mint), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.obj6)
        lv_obj_set_style_text_color(objects.obj6, lv_color_hex(pal.textMuted), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.mode_switch) {
        lv_obj_set_style_bg_color(objects.mode_switch, lv_color_hex(pal.cardBg), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(objects.mode_switch, lv_color_hex(pal.cardBorder), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (objects.profile_name)
        lv_obj_set_style_bg_opa(objects.profile_name, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (objects.confirm_dialog)
        lv_obj_set_style_border_color(objects.confirm_dialog, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);

    // Status & sub-screen labels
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

    // Solid retro-orange CTA medallions
    for (const auto &m : s_medallions) {
        if (m.ring != nullptr) {
            lv_obj_set_style_bg_color(m.ring, lv_color_hex(pal.accent), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
    applyPersistentAccents(pal);

    // Refresh outer gauge tick colors across all screens
    lv_obj_t *const screens[] = {
        objects.brew_screen,  objects.status_screen, objects.menu_screen_new, objects.steam_screen,
        objects.water_screen, objects.info_screen,   objects.new_profile_screen,
    };
    for (lv_obj_t *scr : screens) {
        recolorAllMeters(scr, pal);
    }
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
