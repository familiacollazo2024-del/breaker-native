#include "bn_trail_blitter_bn22.h"
#include "bn_sprite_assets_bn20.h"
#include <stddef.h>

static int bn22_same(const BN22_TrailPosition *a, const BN22_TrailPosition *b)
{
    return a->visible && b->visible && a->x == b->x && a->y == b->y && a->color == b->color;
}

static int bn22_overlap(const BN22_TrailPosition *a, const BN22_TrailPosition *b)
{
    if (!a->visible || !b->visible) return 0;
    return a->x < b->x + 16 && b->x < a->x + 16 &&
           a->y < b->y + 16 && b->y < a->y + 16;
}

static int bn22_add_job(BN22_BlitterRuntime *rt, BN22_JobKind kind,
                        uint8_t bob, uint8_t plane, uintptr_t a,
                        uintptr_t b, uintptr_t c, uintptr_t d,
                        uint16_t con0, uint16_t amod, uint16_t bmod,
                        uint16_t cmod, uint16_t dmod, uint16_t size)
{
    BN22_BlitJob *j;
    if (rt->job_count >= BN22_MAX_JOBS) return -1;
    j = &rt->jobs[rt->job_count++];
    j->a_ptr = a; j->b_ptr = b; j->c_ptr = c; j->d_ptr = d;
    j->con0 = con0; j->con1 = 0u;
    j->a_mod = amod; j->b_mod = bmod; j->c_mod = cmod; j->d_mod = dmod;
    j->size = size;
    j->kind = (uint8_t)kind; j->bob_index = bob; j->plane = plane; j->reserved = 0u;
    return 0;
}

static uint8_t bn22_words(const BN22_TrailPosition *p)
{
    return (uint8_t)(((uint16_t)p->x & 15u) != 0u ? 2u : 1u);
}

static uint16_t bn22_bltsize(uint8_t words)
{
    return (uint16_t)((16u << 6) | words);
}

static uintptr_t bn22_screen_addr(const BN22_BlitterRuntime *rt,
                                  const BN22_TrailPosition *p, uint8_t plane)
{
    return (uintptr_t)(rt->screen.plane[plane] +
        (uint32_t)p->y * rt->screen.row_bytes + ((uint16_t)p->x >> 4) * 2u);
}

static int bn22_make_asset(BN22_TrailStorage *s, uint8_t source_slot,
                           uint8_t color, uint8_t x_shift)
{
    uint8_t canvas[512];
    uint8_t y, x, pen;
    if (bn_msx_compose_trail32(canvas, sizeof(canvas), source_slot, color) != 0)
        return -1;
    pen = bn_msx_sprite_source_color_to_pen[color];
    for (y = 0; y < 16u; ++y) {
        uint32_t mask = 0u;
        uint32_t planes[4] = {0u, 0u, 0u, 0u};
        for (x = 0; x < 16u; ++x) {
            uint8_t opaque = (uint8_t)(canvas[(uint16_t)y * 32u + x] != 0u);
            uint8_t dx = (uint8_t)(x + x_shift);
            uint32_t bit;
            if (!opaque) continue;
            bit = (uint32_t)0x80000000ul >> dx;
            mask |= bit;
            if (pen & 1u) planes[0] |= bit;
            if (pen & 2u) planes[1] |= bit;
            if (pen & 4u) planes[2] |= bit;
            if (pen & 8u) planes[3] |= bit;
        }
        /* Each row is two big-endian words, already shifted for any X modulo 16. */
        s->mask[(uint16_t)y * 4u] = (uint8_t)(mask >> 24);
        s->mask[(uint16_t)y * 4u + 1u] = (uint8_t)(mask >> 16);
        s->mask[(uint16_t)y * 4u + 2u] = (uint8_t)(mask >> 8);
        s->mask[(uint16_t)y * 4u + 3u] = (uint8_t)mask;
        for (x = 0; x < 4u; ++x) {
            uint32_t w = planes[x];
            s->image[x][(uint16_t)y * 4u] = (uint8_t)(w >> 24);
            s->image[x][(uint16_t)y * 4u + 1u] = (uint8_t)(w >> 16);
            s->image[x][(uint16_t)y * 4u + 2u] = (uint8_t)(w >> 8);
            s->image[x][(uint16_t)y * 4u + 3u] = (uint8_t)w;
        }
    }
    {
        uint16_t n;
        for (n = 0; n < BN22_PLANE_BYTES; ++n) s->mask_dma[n] = s->mask[n];
        for (pen = 0; pen < BN22_PLANES; ++pen)
            for (n = 0; n < BN22_PLANE_BYTES; ++n)
                s->image_dma[pen][n] = s->image[pen][n];
    }
    return 0;
}

static int bn22_add_restore(BN22_BlitterRuntime *rt, uint8_t i)
{
    BN22_TrailPosition *old = &rt->current[i];
    uint8_t p, words = bn22_words(old);
    uint16_t bytes = (uint16_t)(words * 2u);
    uint16_t modulo = (uint16_t)(4u - bytes);
    for (p = 0; p < 4u; ++p) {
        uintptr_t screen = bn22_screen_addr(rt, old, p);
        if (bn22_add_job(rt, BN22_JOB_RESTORE, i, p,
                (uintptr_t)rt->storage[i].save[p], 0u, 0u, screen,
                BN22_COPY_MINTERM, modulo, 0u, 0u,
                (uint16_t)(rt->screen.row_bytes - bytes), bn22_bltsize(words)) != 0) return -1;
    }
    return 0;
}

static int bn22_add_save_draw(BN22_BlitterRuntime *rt, uint8_t i,
                              const BN21_TrailBob *req)
{
    BN22_TrailPosition *pos = &rt->pending[i];
    BN22_TrailStorage *s = &rt->storage[i];
    uint8_t p, words = bn22_words(pos);
    uint16_t bytes = (uint16_t)(words * 2u);
    uint16_t modulo = (uint16_t)(4u - bytes);
    uint16_t screen_modulo = (uint16_t)(rt->screen.row_bytes - bytes);
    uint16_t size = bn22_bltsize(words);
    if (bn22_make_asset(s, req->source_slot, req->color, (uint8_t)pos->x & 15u) != 0)
        return -1;
    for (p = 0; p < 4u; ++p) {
        uintptr_t screen = bn22_screen_addr(rt, pos, p);
        if (bn22_add_job(rt, BN22_JOB_SAVE, i, p, screen, 0u, 0u,
                (uintptr_t)s->save[p], BN22_COPY_MINTERM,
                screen_modulo, 0u, 0u, modulo, size) != 0) return -2;
    }
    for (p = 0; p < 4u; ++p) {
        uintptr_t screen = bn22_screen_addr(rt, pos, p);
        if (bn22_add_job(rt, BN22_JOB_DRAW, i, p,
                (uintptr_t)s->mask_dma, (uintptr_t)s->image_dma[p], screen, screen,
                BN22_COOKIECUT_MINTERM, modulo, screen_modulo, modulo,
                screen_modulo, size) != 0) return -3;
    }
    return 0;
}

int bn22_init(BN22_BlitterRuntime *rt, const BN22_Screen *screen,
              const BN22_TrailStorage storage[BN22_TRAIL_COUNT])
{
    uint8_t i, p;
    uint16_t min_row;
    if (rt == 0 || screen == 0 || storage == 0 || screen->width_pixels < 16u ||
        screen->height_pixels < 16u || (screen->width_pixels & 15u) != 0u)
        return -1;
    min_row = (uint16_t)((screen->width_pixels / 16u) * 2u);
    if (screen->row_bytes < min_row || screen->row_bytes < 2u ||
        (screen->row_bytes & 1u) != 0u) return -2;
    for (p = 0; p < 4u; ++p)
        if (screen->plane[p] == 0 || (((uintptr_t)screen->plane[p]) & 1u) != 0u)
            return -3;
    for (i = 0; i < 4u; ++i) {
        uint8_t q;
        if (storage[i].mask_dma == 0 ||
            storage[i].mask_dma_capacity < BN22_PLANE_BYTES ||
            (((uintptr_t)storage[i].mask_dma) & 1u) != 0u) return -6;
        for (q = 0; q < 4u; ++q) {
            uint8_t ii, pp;
            if (storage[i].save[q] == 0 ||
                storage[i].save_capacity[q] < BN22_PLANE_BYTES ||
                (((uintptr_t)storage[i].save[q]) & 1u) != 0u) return -4;
            if (storage[i].image_dma[q] == 0 ||
                storage[i].image_dma_capacity[q] < BN22_PLANE_BYTES ||
                (((uintptr_t)storage[i].image_dma[q]) & 1u) != 0u) return -7;
            for (ii = 0; ii <= i; ++ii) for (pp = 0; pp < 4u; ++pp) {
                if (ii == i && pp >= q) break;
                if (storage[ii].save[pp] == storage[i].save[q]) return -5;
            }
        }
    }
    rt->screen = *screen;
    for (i = 0; i < 4u; ++i) {
        rt->storage[i] = storage[i];
        rt->current[i].visible = 0u;
        rt->pending[i].visible = 0u;
    }
    rt->job_count = 0u;
    rt->plan_ready = 0u;
    return 0;
}

int bn22_plan_frame(BN22_BlitterRuntime *rt,
                    const BN21_TrailBob *requests, uint8_t count)
{
    uint8_t i, j, seen = 0u;
    if (rt == 0 || (count != 0u && requests == 0) || count > 4u || rt->plan_ready)
        return -1;
    rt->job_count = 0u;
    for (i = 0; i < 4u; ++i) rt->pending[i].visible = 0u;
    for (i = 0; i < count; ++i) {
        uint8_t idx;
        BN22_TrailPosition *p;
        if (requests[i].source_slot < 18u || requests[i].source_slot > 21u ||
            (requests[i].color != 9u && requests[i].color != 13u) ||
            requests[i].x < 0 || requests[i].y < 0) return -2;
        idx = (uint8_t)(requests[i].source_slot - 18u);
        if (seen & (uint8_t)(1u << idx)) return -3;
        seen |= (uint8_t)(1u << idx);
        p = &rt->pending[idx];
        p->x = requests[i].x; p->y = requests[i].y;
        p->color = requests[i].color; p->visible = 1u;
        if ((uint32_t)p->x + 16u > rt->screen.width_pixels ||
            (uint32_t)p->y + 16u > rt->screen.height_pixels) return -4;
    }
    for (i = 0; i < 4u; ++i) for (j = (uint8_t)(i + 1u); j < 4u; ++j)
        if (bn22_overlap(&rt->pending[i], &rt->pending[j])) return -5;

    /* Phase 1: restore all old positions that disappear or change. */
    for (i = 0; i < 4u; ++i)
        if (rt->current[i].visible && !bn22_same(&rt->current[i], &rt->pending[i]))
            if (bn22_add_restore(rt, i) != 0) return -6;

    /* Phase 2/3: save the newly exposed background, then draw the new BOB. */
    for (i = 0; i < 4u; ++i) if (rt->pending[i].visible &&
        !bn22_same(&rt->current[i], &rt->pending[i])) {
        BN21_TrailBob req;
        req.x = rt->pending[i].x; req.y = rt->pending[i].y;
        req.source_slot = (uint8_t)(18u + i); req.color = rt->pending[i].color;
        if (bn22_add_save_draw(rt, i, &req) != 0) return -7;
    }
    rt->plan_ready = 1u;
    return 0;
}

const BN22_BlitJob *bn22_jobs(const BN22_BlitterRuntime *rt, uint8_t *count)
{
    if (count != 0) *count = (rt != 0 && rt->plan_ready) ? rt->job_count : 0u;
    return rt != 0 && rt->plan_ready ? rt->jobs : 0;
}

int bn22_commit_frame(BN22_BlitterRuntime *rt)
{
    uint8_t i;
    if (rt == 0 || !rt->plan_ready) return -1;
    for (i = 0; i < 4u; ++i) rt->current[i] = rt->pending[i];
    rt->plan_ready = 0u;
    rt->job_count = 0u;
    return 0;
}
