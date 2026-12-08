/*
 * The 128x32 OLED, read in portrait (32x128) in labelled blocks.
 *
 * Right half:
 *   BAT  [bolt]   this half's battery, big, then the left half's
 *   BT n / USB    LINKED, SEARCH or PAIR / WIRED
 *   LAYER         highest active layer's name
 *   MODS          CTL OPT CMD SFT, lit while held
 *
 * Left half:
 *   BAT  [bolt]   this half's battery, big
 *   LINK          OK or LOST
 */

#include <stdio.h>
#include <string.h>

#include <zephyr/sys/util.h>

#include "draw.h"
#include "layout.h"

static const struct {
    const char *label;
    const struct glyph *icon;
    uint8_t mods;
} mod_rows[] = {
    {"CTL", &icon_ctl, STATUS_MOD_CTL},
    {"OPT", &icon_opt, STATUS_MOD_OPT},
    {"CMD", &icon_cmd, STATUS_MOD_CMD},
    {"SFT", &icon_sft, STATUS_MOD_SFT},
};

static void draw_battery(const struct central_status *s) {
    draw_header("BAT", 0, NULL, s->charging);
    draw_big_percent(s->battery, 11);

    char text[8];
    if (s->peripheral_battery > 0) {
        snprintf(text, sizeof(text), "L %u%%", s->peripheral_battery);
    } else {
        strcpy(text, "L --");
    }
    draw_text_centered(text, 22, true);
}

static void draw_output(const struct central_status *s) {
    if (s->output == STATUS_OUTPUT_USB) {
        draw_header("USB", 28, NULL, false);
        draw_text_centered("WIRED", 40, true);
        return;
    }

    char profile[12];
    snprintf(profile, sizeof(profile), "%d", s->profile);
    draw_header("BT", 28, profile, false);

    if (s->output == STATUS_OUTPUT_BT_LINKED) {
        draw_text_centered("LINKED", 40, true);
    } else if (s->output == STATUS_OUTPUT_BT_PAIR) {
        draw_text_centered("PAIR", 40, true);
    } else {
        draw_text_centered("SEARCH", 40, true);
    }
}

static void draw_layer(const struct central_status *s) {
    draw_header("LAYER", 52, NULL, false);

    char text[12];
    layout_layer_text(s->layer_name, s->layer_index, 1, SCREEN_W, text, sizeof(text));
    draw_text_centered(text, 64, true);
}

static void draw_mods(const struct central_status *s) {
    draw_header("MODS", 76, NULL, false);

    for (size_t i = 0; i < ARRAY_SIZE(mod_rows); i++) {
        int y = 88 + i * 10;
        bool held = s->mods & mod_rows[i].mods;

        if (held) {
            draw_rect(0, y - 1, SCREEN_W, 9, true);
        }
        draw_glyph(mod_rows[i].icon, 2, y - 1, !held);
        draw_text(mod_rows[i].label, 15, y + 1, !held);
    }
}

void layout_central(const struct central_status *status) {
    draw_battery(status);
    draw_output(status);
    draw_layer(status);
    draw_mods(status);
}

void layout_peripheral(const struct peripheral_status *status) {
    draw_header("BAT", 0, NULL, status->charging);
    draw_big_percent(status->battery, 12);

    draw_header("LINK", 28, NULL, false);
    draw_text_centered(status->linked ? "OK" : "LOST", 40, true);
}
