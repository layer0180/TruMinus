#include "stil.h"

#include <string.h>

void text(lv_obj_t *o, const char *t)
{
    if (strcmp(lv_label_get_text(o), t) != 0) lv_label_set_text(o, t);
}

void farbe(lv_obj_t *o, uint32_t f)
{
    lv_color_t c = lv_color_hex(f);
    if (!lv_color_eq(lv_obj_get_style_text_color(o, LV_PART_MAIN), c)) lv_obj_set_style_text_color(o, c, 0);
}

void hintergrund(lv_obj_t *o, uint32_t f)
{
    lv_color_t c = lv_color_hex(f);
    if (!lv_color_eq(lv_obj_get_style_bg_color(o, LV_PART_MAIN), c)) lv_obj_set_style_bg_color(o, c, 0);
}

void rahmen(lv_obj_t *o, uint32_t f, int breite)
{
    if (lv_obj_get_style_border_width(o, LV_PART_MAIN) != breite) lv_obj_set_style_border_width(o, breite, 0);
    lv_color_t c = lv_color_hex(f);
    if (!lv_color_eq(lv_obj_get_style_border_color(o, LV_PART_MAIN), c)) lv_obj_set_style_border_color(o, c, 0);
}

void sichtbar(lv_obj_t *o, bool an)
{
    if (an == lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) lv_obj_set_flag(o, LV_OBJ_FLAG_HIDDEN, !an);
}

lv_obj_t *flaeche(lv_obj_t *eltern, int x, int y, int b, int h, uint32_t f)
{
    lv_obj_t *o = lv_obj_create(eltern);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, b, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(f), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

lv_obj_t *label(lv_obj_t *eltern, const lv_font_t *schrift, uint32_t f)
{
    lv_obj_t *o = lv_label_create(eltern);
    lv_obj_set_style_text_font(o, schrift, 0);
    lv_obj_set_style_text_color(o, lv_color_hex(f), 0);
    lv_label_set_text(o, "");
    return o;
}

lv_obj_t *knopf(lv_obj_t *eltern, int x, int y, int b, int h, lv_event_cb_t beiTippen, void *wert)
{
    lv_obj_t *o = flaeche(eltern, x, y, b, h, KACHEL);
    lv_obj_set_style_radius(o, 12, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(GRUEN), 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(KACHEL_GEDRUECKT), LV_STATE_PRESSED);
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o, beiTippen, LV_EVENT_CLICKED, wert);
    return o;
}

lv_obj_t *knopfText(lv_obj_t *eltern, int x, int y, int b, int h, const lv_font_t *schrift, const char *t,
                    lv_event_cb_t beiTippen, void *wert, lv_obj_t **knopfAus)
{
    lv_obj_t *k = knopf(eltern, x, y, b, h, beiTippen, wert);
    lv_obj_t *l = label(k, schrift, TEXT);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(l);
    if (knopfAus) *knopfAus = k;
    return l;
}
