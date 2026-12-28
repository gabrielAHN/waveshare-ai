#pragma once
/* Which bots the Ask page shows (Settings > Bots). Pure C, host-tested (tests/host/bots_shown_test.c).
 *
 * The board remembers the HIDDEN bots by id, never by position: the bridge's list can change order or length, and a bot
 * that is new there shows by itself. At least one bot always stays: when everything the bridge offers is hidden (its
 * list changed), the choice is ignored and all of them show. Before the first list from the bridge nothing is hidden.
 *
 * Saved as one NVS blob (BOTS_HIDDEN_KEY): 'BHD1', BOTS_MAX x id[BOTS_TEXT] (zero-filled), u32 crc32 (little-endian). */
#include "bots_view.h"
#define BOTS_HIDDEN_KEY "bots_hidden"
#define BOTS_HIDDEN_SIZE (4 + BOTS_MAX * BOTS_TEXT + 4)
typedef struct { char id[BOTS_MAX][BOTS_TEXT]; } bots_hidden;  /* "" = a free slot */

static inline int bots_hidden_find(const bots_hidden *h, const char *id) {
  for (int k = 0; k < BOTS_MAX; k++) if (h->id[k][0] && !strcmp(h->id[k], id)) return k;
  return -1;
}
static inline bool bots_listed(const bots_view *v) { return v->data.valid && v->data.count; }
/* Bit i = bot i of the bridge's list shows; 0 = no list yet (every bot shows). */
static inline unsigned bots_shown_mask(const bots_hidden *h, const bots_view *v) {
  if (!bots_listed(v)) return 0;
  unsigned all = (1u << v->data.count) - 1u, m = 0;
  for (int i = 0; i < v->data.count; i++) if (bots_hidden_find(h, v->data.b[i].id) < 0) m |= 1u << i;
  return m ? m : all;
}
static inline int bots_shown_count(unsigned mask) { int n = 0; for (; mask; mask &= mask - 1u) n++; return n; }
/* The only bot that shows: it cannot be switched off. */
static inline bool bots_shown_last(const bots_hidden *h, const bots_view *v, int i) { return bots_shown_mask(h, v) == 1u << i; }
/* Show or hide bot i of the list. false = nothing changed (no list, no such bot, the last one shown). */
static inline bool bots_show(bots_hidden *h, const bots_view *v, int i, bool show) {
  if (!bots_listed(v) || i < 0 || i >= v->data.count) return false;
  unsigned mask = bots_shown_mask(h, v);
  if (((mask >> i) & 1u) == (unsigned)show || (!show && mask == 1u << i)) return false;
  const char *id = v->data.b[i].id;
  if (show) { memset(h->id[bots_hidden_find(h, id)], 0, BOTS_TEXT); return true; }
  /* Every listed bot was hidden, so all of them show: start from that, or hiding one would change nothing. */
  int hidden = 0, slot = -1;
  for (int k = 0; k < v->data.count; k++) hidden += bots_hidden_find(h, v->data.b[k].id) >= 0;
  if (hidden == v->data.count) memset(h, 0, sizeof *h);
  for (int k = 0; k < BOTS_MAX && slot < 0; k++) if (!h->id[k][0]) slot = k;
  for (int k = 0; k < BOTS_MAX && slot < 0; k++) {   /* full: a bot the bridge no longer has gives up its place */
    bool listed = false;
    for (int j = 0; j < v->data.count; j++) listed = listed || !strcmp(h->id[k], v->data.b[j].id);
    if (!listed) slot = k;
  }
  if (slot < 0) return false;
  memset(h->id[slot], 0, BOTS_TEXT);
  /* No snprintf: h and v are parts of one home_ui, and the ESP compiler cannot see that they never overlap. */
  for (int k = 0; k < BOTS_TEXT - 1 && id[k]; k++) h->id[slot][k] = id[k];
  return true;
}
static inline void bots_hidden_encode(const bots_hidden *h, unsigned char out[BOTS_HIDDEN_SIZE]) {
  memset(out, 0, BOTS_HIDDEN_SIZE);
  memcpy(out, "BHD1", 4);
  for (int k = 0; k < BOTS_MAX; k++) snprintf((char *)out + 4 + k * BOTS_TEXT, BOTS_TEXT, "%s", h->id[k]);
  uint32_t crc = provision_crc(out, BOTS_HIDDEN_SIZE - 4);
  for (int k = 0; k < 4; k++) out[BOTS_HIDDEN_SIZE - 4 + k] = (unsigned char)(crc >> (8 * k));
}
/* Absent or damaged: nothing is hidden. */
static inline bool bots_hidden_decode(bots_hidden *h, const unsigned char *in, size_t n) {
  memset(h, 0, sizeof *h);
  if (!in || n != BOTS_HIDDEN_SIZE || memcmp(in, "BHD1", 4) || wire_u32(in + n - 4) != provision_crc(in, n - 4)) return false;
  bots_hidden d;
  memset(&d, 0, sizeof d);
  for (int k = 0; k < BOTS_MAX; k++) {
    const unsigned char *p = in + 4 + k * BOTS_TEXT;
    if (!p[0]) continue;
    if (!wire_text(d.id[k], p, BOTS_TEXT) || !bots_id_ok(d.id[k])) return false;
  }
  *h = d;
  return true;
}
