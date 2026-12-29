// SPDX-License-Identifier: MIT
// Adapted from ayyy7128/jinghu-linux, 72c23bae24ca, tools/jinghu-touchd.
// O80 only. Keep decoding independent of device access, input delivery and logs.
/*
MIT License

Copyright (c) 2026 ayyy

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/
#ifndef JINGHU_THP_DECODE_H
#define JINGHU_THP_DECODE_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Harmony's 7U landscape display is 3200x2136 with scan_type=0 (DIRECTION0 in
 * MMI when at default landscape orientation). Match jinghu-touchd.conf's verified
 * 7U GT7997F matrix mapping: rows=51, cols=76, swap_xy=0, invert_x=0, invert_y=1. */
enum { MAX_SLOTS = 10, INPUT_W = 3200, INPUT_H = 2136, CALIB_FRAMES = 15,
       THP_ROWS = 51, THP_COLS = 76, THP_CELLS = THP_ROWS * THP_COLS,
       THP_HEADER = 24, THP_MATRIX = 186, THP_PAYLOAD = 9100, THP_STRIDE = 3 * 4096 };
_Static_assert(THP_HEADER + THP_PAYLOAD <= THP_STRIDE &&
               THP_MATRIX + 2 * THP_CELLS <= THP_PAYLOAD, "O80 frame geometry");

/* Goodix validates the header on IRQ. Only use complete matrix frames.
 * Copy from the ring before doing any filtering. Never persist the data. */
static int thp_unpack(const unsigned char *slot, int16_t *raw) {
    const unsigned char *p = slot + THP_HEADER;
    unsigned int size = p[3] | ((unsigned)p[4] << 8);
    if (!(p[0] & 0x80) || size < THP_MATRIX + 2 * THP_CELLS || size > THP_PAYLOAD)
        return -1;
    memcpy(raw, p + THP_MATRIX, 2 * THP_CELLS);
    return 0;
}

struct candidate {
    float col;
    float row;
    float peak;
    float mass;
};

struct slot_state {
    int active;
    int confirmed;
    int seen_frames;
    int tracking_id;
    float col;
    float row;
    float filt_x;
    float filt_y;
    int out_x;
    int out_y;
    int pressure;
    int missing_frames;
};

struct thp_decoder {
    float baseline[THP_CELLS];
    struct slot_state slots[MAX_SLOTS];
    int calib_cnt, neg_frames, next_tid;
    int last_max_pos, last_max_neg, active_slots;
};

static void thp_reset(struct thp_decoder *d) {
    memset(d, 0, sizeof(*d));
    d->next_tid = 1;
}

static int cmp_cand(const void *a, const void *b) {
    const struct candidate *ca = (const struct candidate *)a;
    const struct candidate *cb = (const struct candidate *)b;
    return (cb->peak > ca->peak) - (cb->peak < ca->peak);
}

static int cmp_float(const void *a, const void *b) {
    float fa = *(const float *)a;
    float fb = *(const float *)b;
    return (fa > fb) - (fa < fb);
}


/* Match jinghu-touchd.conf (rows=51, cols=76, swap_xy=0, invert_x=0, invert_y=1)
 * for the 7U landscape 3200x2136 display (scan_type=0, MMI DIRECTION0). */
static void thp_to_screen(float col, float row, float *sx, float *sy) {
    float nx = col / (float)(THP_COLS - 1);
    float ny = 1.0f - (row / (float)(THP_ROWS - 1));
    if (nx < 0.0f) nx = 0.0f;
    if (nx > 1.0f) nx = 1.0f;
    if (ny < 0.0f) ny = 0.0f;
    if (ny > 1.0f) ny = 1.0f;
    *sx = nx * (float)(INPUT_W - 1);
    *sy = ny * (float)(INPUT_H - 1);
}

static void thp_decode(struct thp_decoder *d, const int16_t *raw) {
    enum { rows = THP_ROWS, cols = THP_COLS, ncells = THP_CELLS };
    const float down_thresh = 180, cont_thresh = 100, cluster_thresh = 50;
    float *baseline = d->baseline;
    float diff[THP_CELLS];
    struct slot_state *slots = d->slots;
    if (d->calib_cnt < CALIB_FRAMES) {
        for (int i = 0; i < ncells; i++) baseline[i] += raw[i];
        if (++d->calib_cnt == CALIB_FRAMES)
            for (int i = 0; i < ncells; i++) baseline[i] /= CALIB_FRAMES;
        return;
    }

    float max_pos = 0.0f, max_neg = 0.0f;
    for (int i = 0; i < ncells; i++) {
        float d = baseline[i] - (float)raw[i];
        diff[i] = d;
    }

    /* Row-median common-mode noise rejection (removes charger/OLED row banding) */
    float row_buf[128];
    for (int r = 0; r < rows; r++) {
        float *rp = &diff[r * cols];
        memcpy(row_buf, rp, (size_t)cols * sizeof(float));
        qsort(row_buf, (size_t)cols, sizeof(float), cmp_float);
        float med = row_buf[cols / 2];
        for (int c = 0; c < cols; c++) {
            float v = rp[c] - med;
            rp[c] = v;
            if (v > max_pos) max_pos = v;
            if (-v > max_neg) max_neg = -v;
        }
    }
    d->last_max_pos = (int)(max_pos + 0.5f);
    d->last_max_neg = (int)(max_neg + 0.5f);

    /* Baseline tracking when idle or recovering from negative drift */
    if (max_pos < cont_thresh * 0.7f) {
        float alpha = (max_neg > down_thresh) ? 0.15f : 0.02f;
        if (max_neg > down_thresh) { if (d->neg_frames < 31) d->neg_frames++; }
        else d->neg_frames = 0;
        if (d->neg_frames > 30) alpha = 0.35f;
        for (int i = 0; i < ncells; i++) {
            baseline[i] += alpha * ((float)raw[i] - baseline[i]);
        }
    } else {
        d->neg_frames = 0;
    }

    /* Find local maxima */
    struct candidate cands[32];
    int ncands = 0;
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            float v = diff[r * cols + c];
            if (v < cont_thresh) continue;

            /* Check 8-neighborhood peak */
            int is_peak = 1;
            for (int dr = -1; dr <= 1 && is_peak; dr++) {
                int nr = r + dr;
                if (nr < 0 || nr >= rows) continue;
                for (int dc = -1; dc <= 1; dc++) {
                    int nc = c + dc;
                    if ((dr == 0 && dc == 0) || nc < 0 || nc >= cols) continue;
                    float nv = diff[nr * cols + nc];
                    if (nv > v || (nv == v && (nr < r || (nr == r && nc < c)))) {
                        is_peak = 0;
                        break;
                    }
                }
            }
            if (!is_peak) continue;

            /* Hysteresis: require down_thresh unless near an active slot */
            int near_active = 0;
            if (v < down_thresh) {
                for (int s = 0; s < MAX_SLOTS; s++) {
                    if (!slots[s].active) continue;
                    float ddr = slots[s].row - (float)r;
                    float ddc = slots[s].col - (float)c;
                    if (ddr * ddr + ddc * ddc < 16.0f) {
                        near_active = 1;
                        break;
                    }
                }
                if (!near_active) continue;
            }

            /* Weighted 5x5 centroid around peak */
            float wsum = 0.0f, rsum = 0.0f, csum = 0.0f;
            for (int dr = -2; dr <= 2; dr++) {
                int nr = r + dr;
                if (nr < 0 || nr >= rows) continue;
                for (int dc = -2; dc <= 2; dc++) {
                    int nc = c + dc;
                    if (nc < 0 || nc >= cols) continue;
                    float nv = diff[nr * cols + nc];
                    if (nv > cluster_thresh) {
                        wsum += nv;
                        rsum += nv * (float)nr;
                        csum += nv * (float)nc;
                    }
                }
            }
            if (wsum > 0.0f && ncands < 32) {
                cands[ncands].row = rsum / wsum;
                cands[ncands].col = csum / wsum;
                cands[ncands].peak = v;
                cands[ncands].mass = wsum;
                ncands++;
            }
        }
    }

    /* Sort by peak descending and merge peaks closer than 2.2 cells */
    qsort(cands, ncands, sizeof(cands[0]), cmp_cand);
    struct candidate pts[MAX_SLOTS];
    int npts = 0;
    for (int i = 0; i < ncands && npts < MAX_SLOTS; i++) {
        int dup = 0;
        for (int j = 0; j < npts; j++) {
            float dr = cands[i].row - pts[j].row;
            float dc = cands[i].col - pts[j].col;
            if (dr * dr + dc * dc < 5.0f) { dup = 1; break; }
        }
        if (!dup) pts[npts++] = cands[i];
    }

    /* Match candidates to active slots (greedy nearest neighbor) */
    int pt_used[MAX_SLOTS] = {0};
    int slot_matched[MAX_SLOTS] = {0};
    for (int iter = 0; iter < MAX_SLOTS; iter++) {
        int best_s = -1, best_p = -1;
        float best_d2 = 64.0f; /* max 8 cells jump per 8ms frame */
        for (int s = 0; s < MAX_SLOTS; s++) {
            if (!slots[s].active || slot_matched[s]) continue;
            for (int p = 0; p < npts; p++) {
                if (pt_used[p]) continue;
                float dr = slots[s].row - pts[p].row;
                float dc = slots[s].col - pts[p].col;
                float d2 = dr * dr + dc * dc;
                if (d2 < best_d2) {
                    best_d2 = d2;
                    best_s = s;
                    best_p = p;
                }
            }
        }
        if (best_s < 0) break;
        slot_matched[best_s] = 1;
        pt_used[best_p] = 1;
        slots[best_s].row = pts[best_p].row;
        slots[best_s].col = pts[best_p].col;
        slots[best_s].missing_frames = 0;
        if (!slots[best_s].confirmed) slots[best_s].seen_frames++;
        if (!slots[best_s].confirmed && slots[best_s].seen_frames >= 2)
            slots[best_s].confirmed = 1;
        float sx, sy;
        thp_to_screen(pts[best_p].col, pts[best_p].row, &sx, &sy);
        float dx = sx - slots[best_s].filt_x, dy = sy - slots[best_s].filt_y;
        float dist2 = dx * dx + dy * dy;
        /* Adaptive smoothing: tight when stationary, instant when moving */
        float alpha = (dist2 > 576.0f) ? 0.85f : (dist2 > 36.0f ? 0.50f : 0.25f);
        slots[best_s].filt_x += alpha * (sx - slots[best_s].filt_x);
        slots[best_s].filt_y += alpha * (sy - slots[best_s].filt_y);
        slots[best_s].out_x = (int)(slots[best_s].filt_x + 0.5f);
        slots[best_s].out_y = (int)(slots[best_s].filt_y + 0.5f);
        int pr_val = (int)(pts[best_p].peak / 4.0f);
        if (pr_val > 255) pr_val = 255;
        if (pr_val < 10) pr_val = 10;
        slots[best_s].pressure = pr_val;
    }

    /* Release unmatched slots (1-frame debounce) */
    for (int s = 0; s < MAX_SLOTS; s++) {
        if (slots[s].active && !slot_matched[s]) {
            slots[s].missing_frames++;
            if (!slots[s].confirmed || slots[s].missing_frames >= 2) {
                slots[s].active = 0;
                slots[s].confirmed = 0;
                slots[s].seen_frames = 0;
            }
        }
    }

    /* Allocate new slots for unmatched points */
    for (int p = 0; p < npts; p++) {
        if (pt_used[p]) continue;
        for (int s = 0; s < MAX_SLOTS; s++) {
            if (!slots[s].active) {
                slots[s].active = 1;
                slots[s].confirmed = 0;
                slots[s].seen_frames = 1;
                slots[s].tracking_id = d->next_tid++;
                if (d->next_tid > 65000) d->next_tid = 1;
                slots[s].row = pts[p].row;
                slots[s].col = pts[p].col;
                slots[s].missing_frames = 0;
                float sx, sy;
                thp_to_screen(pts[p].col, pts[p].row, &sx, &sy);
                slots[s].filt_x = sx;
                slots[s].filt_y = sy;
                slots[s].out_x = (int)(sx + 0.5f);
                slots[s].out_y = (int)(sy + 0.5f);
                int pr_val = (int)(pts[p].peak / 4.0f);
                if (pr_val > 255) pr_val = 255;
                if (pr_val < 10) pr_val = 10;
                slots[s].pressure = pr_val;
                slot_matched[s] = 1;
                break;
            }
        }
    }

    int confirmed_slots = 0;
    for (int s = 0; s < MAX_SLOTS; s++) {
        if (slots[s].confirmed) confirmed_slots++;
    }
    d->active_slots = confirmed_slots;
}
#endif
