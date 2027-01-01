#include "ComicDriveEffect.hpp"
#include <cmath>

namespace cbdos {
namespace ui {

void ComicDriveEffect::init(int width, int height) {
    (void)width;
    (void)height;
}

void ComicDriveEffect::update(int width, int height, bool isTouchPressed, const lv_point_t& touchPoint) {
    (void)width;
    (void)height;
    (void)isTouchPressed;
    (void)touchPoint;
}

void ComicDriveEffect::draw(lv_layer_t* layer, int width, int height, uint32_t tick) {
    // 1. Cielo Nocturno y Luna Neón
    lv_draw_rect_dsc_t moon_dsc;
    lv_draw_rect_dsc_init(&moon_dsc);
    moon_dsc.radius = LV_RADIUS_CIRCLE;
    moon_dsc.bg_color = lv_color_hex(0xfff3b0);
    moon_dsc.bg_opa = LV_OPA_COVER;

    int32_t moonX = (int32_t)(width * 0.80f);
    int32_t moonY = (int32_t)(height * 0.14f);
    lv_area_t moon_area = { (int16_t)(moonX - 22), (int16_t)(moonY - 22), (int16_t)(moonX + 22), (int16_t)(moonY + 22) };
    lv_draw_rect(layer, &moon_dsc, &moon_area);

    // Halo de la luna
    moon_dsc.bg_opa = LV_OPA_30;
    lv_area_t halo_area = { (int16_t)(moonX - 32), (int16_t)(moonY - 32), (int16_t)(moonX + 32), (int16_t)(moonY + 32) };
    lv_draw_rect(layer, &moon_dsc, &halo_area);

    // 2. Estrellas brillantes en el cielo
    lv_draw_rect_dsc_t star_dsc;
    for (int i = 0; i < 10; i++) {
        lv_draw_rect_dsc_init(&star_dsc);
        star_dsc.radius = LV_RADIUS_CIRCLE;
        star_dsc.bg_color = lv_color_hex(0xffffff);
        float starPulse = sinf(tick * 0.08f + i * 1.5f) * 0.4f + 0.6f;
        star_dsc.bg_opa = (lv_opa_t)(starPulse * 200.0f);

        int32_t sx = (i * 47 + 23) % width;
        int32_t sy = (i * 29 + 15) % (int32_t)(height * 0.35f);
        lv_area_t star_area = { (int16_t)(sx - 2), (int16_t)(sy - 2), (int16_t)(sx + 2), (int16_t)(sy + 2) };
        lv_draw_rect(layer, &star_dsc, &star_area);
    }

    // 3. Montañas lejanas en Parallax Lento (0.4 px/frame)
    lv_draw_rect_dsc_t mountain_dsc;
    lv_draw_rect_dsc_init(&mountain_dsc);
    mountain_dsc.bg_color = lv_color_hex(0x1f1435);
    mountain_dsc.bg_opa = LV_OPA_COVER;
    mountain_dsc.radius = 16;

    int horizonY = (int)(height * 0.68f);
    float mountainOffset = fmodf(tick * 0.4f, 160.0f);
    for (int i = -1; i < 4; i++) {
        int32_t mx = (int32_t)(i * 150 - mountainOffset);
        int32_t my = horizonY - 90;
        lv_area_t m_area = { (int16_t)mx, (int16_t)my, (int16_t)(mx + 140), (int16_t)horizonY };
        lv_draw_rect(layer, &mountain_dsc, &m_area);
    }

    // 4. Objetos del Camino (Casitas y Cactus en Parallax Medio - 1.8 px/frame)
    float midOffset = fmodf(tick * 1.8f, (float)(width + 120));

    int32_t cactusX = (int32_t)(width + 60 - midOffset);
    if (cactusX > -40 && cactusX < width + 40) {
        lv_draw_rect_dsc_t cactus_dsc;
        lv_draw_rect_dsc_init(&cactus_dsc);
        cactus_dsc.bg_color = lv_color_hex(0x2d6a4f);
        cactus_dsc.bg_opa = LV_OPA_COVER;
        cactus_dsc.radius = 4;

        lv_area_t c_main = { (int16_t)cactusX, (int16_t)(horizonY - 50), (int16_t)(cactusX + 12), (int16_t)horizonY };
        lv_draw_rect(layer, &cactus_dsc, &c_main);
        lv_area_t c_arm1 = { (int16_t)(cactusX - 10), (int16_t)(horizonY - 38), (int16_t)cactusX, (int16_t)(horizonY - 26) };
        lv_draw_rect(layer, &cactus_dsc, &c_arm1);
        lv_area_t c_arm2 = { (int16_t)(cactusX + 12), (int16_t)(horizonY - 44), (int16_t)(cactusX + 22), (int16_t)(horizonY - 30) };
        lv_draw_rect(layer, &cactus_dsc, &c_arm2);
    }

    float houseOffset = fmodf(tick * 1.8f + 240.0f, (float)(width + 120));
    int32_t houseX = (int32_t)(width + 60 - houseOffset);
    if (houseX > -60 && houseX < width + 60) {
        lv_draw_rect_dsc_t house_dsc;
        lv_draw_rect_dsc_init(&house_dsc);
        house_dsc.bg_color = lv_color_hex(0x3a2e39);
        house_dsc.bg_opa = LV_OPA_COVER;
        house_dsc.radius = 4;

        lv_area_t h_body = { (int16_t)houseX, (int16_t)(horizonY - 45), (int16_t)(houseX + 48), (int16_t)horizonY };
        lv_draw_rect(layer, &house_dsc, &h_body);

        house_dsc.bg_color = lv_color_hex(0x6d2e46);
        lv_area_t h_roof = { (int16_t)(houseX - 4), (int16_t)(horizonY - 58), (int16_t)(houseX + 52), (int16_t)(horizonY - 43) };
        lv_draw_rect(layer, &house_dsc, &h_roof);

        house_dsc.bg_color = lv_color_hex(0xffd166);
        lv_area_t h_win = { (int16_t)(houseX + 16), (int16_t)(horizonY - 35), (int16_t)(houseX + 30), (int16_t)(horizonY - 22) };
        lv_draw_rect(layer, &house_dsc, &h_win);
    }

    // 5. Carretera Asfaltada y Líneas Centrales (Parallax Rápido - 7 px/frame)
    lv_draw_rect_dsc_t road_dsc;
    lv_draw_rect_dsc_init(&road_dsc);
    road_dsc.bg_color = lv_color_hex(0x16161d);
    road_dsc.bg_opa = LV_OPA_COVER;
    lv_area_t road_area = { 0, (int16_t)horizonY, (int16_t)width, (int16_t)height };
    lv_draw_rect(layer, &road_dsc, &road_area);

    lv_draw_line_dsc_t edge_dsc;
    lv_draw_line_dsc_init(&edge_dsc);
    edge_dsc.color = lv_color_hex(0x444455);
    edge_dsc.width = 2;
    edge_dsc.p1.x = 0; edge_dsc.p1.y = horizonY;
    edge_dsc.p2.x = width; edge_dsc.p2.y = horizonY;
    lv_draw_line(layer, &edge_dsc);

    float lineOffset = fmodf(tick * 7.0f, 60.0f);
    lv_draw_rect_dsc_t dash_dsc;
    lv_draw_rect_dsc_init(&dash_dsc);
    dash_dsc.bg_color = lv_color_hex(0xffd166);
    dash_dsc.bg_opa = LV_OPA_COVER;
    int dashY = horizonY + 35;
    for (int lx = -60; lx < width + 60; lx += 60) {
        int32_t dashX = (int32_t)(lx - lineOffset);
        lv_area_t d_area = { (int16_t)dashX, (int16_t)dashY, (int16_t)(dashX + 32), (int16_t)(dashY + 5) };
        lv_draw_rect(layer, &dash_dsc, &d_area);
    }

    // 6. El Carrito Cómic 2D
    float bounce = sinf(tick * 0.35f) * 1.5f;
    int32_t carX = (int32_t)(width * 0.26f);
    int32_t carY = (int32_t)(horizonY + 12 + bounce);

    lv_draw_rect_dsc_t smoke_dsc;
    for (int s = 0; s < 3; s++) {
        lv_draw_rect_dsc_init(&smoke_dsc);
        smoke_dsc.radius = LV_RADIUS_CIRCLE;
        smoke_dsc.bg_color = lv_color_hex(0xaaaaaa);
        float sPhase = fmodf(tick * 0.15f + s * 1.0f, 3.0f);
        smoke_dsc.bg_opa = (lv_opa_t)((1.0f - (sPhase / 3.0f)) * 160.0f);

        int32_t smX = (int32_t)(carX - 10 - sPhase * 18.0f);
        int32_t smY = (int32_t)(carY + 12 - sPhase * 4.0f);
        float smR = 3.0f + sPhase * 3.0f;
        lv_area_t sm_area = { (int16_t)(smX - smR), (int16_t)(smY - smR), (int16_t)(smX + smR), (int16_t)(smY + smR) };
        lv_draw_rect(layer, &smoke_dsc, &sm_area);
    }

    lv_draw_line_dsc_t beam_dsc;
    lv_draw_line_dsc_init(&beam_dsc);
    beam_dsc.color = lv_color_hex(0xffea00);
    beam_dsc.width = 10;
    beam_dsc.opa = LV_OPA_30;
    beam_dsc.p1.x = carX + 75; beam_dsc.p1.y = carY + 14;
    beam_dsc.p2.x = carX + 160; beam_dsc.p2.y = carY + 24;
    lv_draw_line(layer, &beam_dsc);

    lv_draw_rect_dsc_t body_dsc;
    lv_draw_rect_dsc_init(&body_dsc);

    body_dsc.bg_color = lv_color_hex(0xff9f1c);
    body_dsc.bg_opa = LV_OPA_COVER;
    body_dsc.radius = 10;
    lv_area_t rear_hood = { (int16_t)(carX - 6), (int16_t)(carY + 2), (int16_t)(carX + 26), (int16_t)(carY + 22) };
    lv_draw_rect(layer, &body_dsc, &rear_hood);

    lv_area_t front_hood = { (int16_t)(carX + 48), (int16_t)(carY + 4), (int16_t)(carX + 76), (int16_t)(carY + 22) };
    lv_draw_rect(layer, &body_dsc, &front_hood);

    body_dsc.radius = 18;
    lv_area_t roof_area = { (int16_t)(carX + 14), (int16_t)(carY - 14), (int16_t)(carX + 60), (int16_t)(carY + 14) };
    lv_draw_rect(layer, &body_dsc, &roof_area);

    body_dsc.bg_color = lv_color_hex(0xe056fd);
    body_dsc.radius = 8;
    lv_area_t f1_area = { (int16_t)(carX + 2), (int16_t)(carY + 12), (int16_t)(carX + 26), (int16_t)(carY + 24) };
    lv_draw_rect(layer, &body_dsc, &f1_area);
    lv_area_t f2_area = { (int16_t)(carX + 46), (int16_t)(carY + 12), (int16_t)(carX + 70), (int16_t)(carY + 24) };
    lv_draw_rect(layer, &body_dsc, &f2_area);

    body_dsc.bg_color = lv_color_hex(0xa8ded0);
    body_dsc.radius = 5;
    lv_area_t win1 = { (int16_t)(carX + 22), (int16_t)(carY - 9), (int16_t)(carX + 35), (int16_t)(carY + 4) };
    lv_draw_rect(layer, &body_dsc, &win1);
    lv_area_t win2 = { (int16_t)(carX + 39), (int16_t)(carY - 9), (int16_t)(carX + 54), (int16_t)(carY + 4) };
    lv_draw_rect(layer, &body_dsc, &win2);

    body_dsc.bg_color = lv_color_hex(0xffea00);
    body_dsc.radius = LV_RADIUS_CIRCLE;
    lv_area_t light_area = { (int16_t)(carX + 73), (int16_t)(carY + 6), (int16_t)(carX + 81), (int16_t)(carY + 14) };
    lv_draw_rect(layer, &body_dsc, &light_area);

    body_dsc.bg_color = lv_color_hex(0xe0e0e0);
    body_dsc.radius = 2;
    lv_area_t bump_front = { (int16_t)(carX + 75), (int16_t)(carY + 18), (int16_t)(carX + 83), (int16_t)(carY + 23) };
    lv_draw_rect(layer, &body_dsc, &bump_front);
    lv_area_t bump_rear = { (int16_t)(carX - 10), (int16_t)(carY + 18), (int16_t)(carX - 2), (int16_t)(carY + 23) };
    lv_draw_rect(layer, &body_dsc, &bump_rear);

    lv_draw_rect_dsc_t wheel_dsc;
    lv_draw_rect_dsc_init(&wheel_dsc);
    wheel_dsc.bg_color = lv_color_hex(0x111111);
    wheel_dsc.bg_opa = LV_OPA_COVER;
    wheel_dsc.radius = LV_RADIUS_CIRCLE;

    int32_t w1X = carX + 14;
    int32_t w2X = carX + 58;
    int32_t wY = carY + 22;
    const int wheelR = 10;

    lv_area_t w1_area = { (int16_t)(w1X - wheelR), (int16_t)(wY - wheelR), (int16_t)(w1X + wheelR), (int16_t)(wY + wheelR) };
    lv_draw_rect(layer, &wheel_dsc, &w1_area);
    lv_area_t w2_area = { (int16_t)(w2X - wheelR), (int16_t)(wY - wheelR), (int16_t)(w2X + wheelR), (int16_t)(wY + wheelR) };
    lv_draw_rect(layer, &wheel_dsc, &w2_area);

    wheel_dsc.bg_color = lv_color_hex(0xdddddd);
    const int capR = 4;
    lv_area_t c1_area = { (int16_t)(w1X - capR), (int16_t)(wY - capR), (int16_t)(w1X + capR), (int16_t)(wY + capR) };
    lv_draw_rect(layer, &wheel_dsc, &c1_area);
    lv_area_t c2_area = { (int16_t)(w2X - capR), (int16_t)(wY - capR), (int16_t)(w2X + capR), (int16_t)(wY + capR) };
    lv_draw_rect(layer, &wheel_dsc, &c2_area);

    lv_draw_line_dsc_t spoke_dsc;
    lv_draw_line_dsc_init(&spoke_dsc);
    spoke_dsc.color = lv_color_hex(0x666666);
    spoke_dsc.width = 2;

    float angle = tick * 0.35f;
    float cosA = cosf(angle) * 7.0f;
    float sinA = sinf(angle) * 7.0f;

    spoke_dsc.p1.x = (int32_t)(w1X - cosA); spoke_dsc.p1.y = (int32_t)(wY - sinA);
    spoke_dsc.p2.x = (int32_t)(w1X + cosA); spoke_dsc.p2.y = (int32_t)(wY + sinA);
    lv_draw_line(layer, &spoke_dsc);

    spoke_dsc.p1.x = (int32_t)(w2X - cosA); spoke_dsc.p1.y = (int32_t)(wY - sinA);
    spoke_dsc.p2.x = (int32_t)(w2X + cosA); spoke_dsc.p2.y = (int32_t)(wY + sinA);
    lv_draw_line(layer, &spoke_dsc);
}

} // namespace ui
} // namespace cbdos
