/*
 * getdict.c -- see getdict.h. 0038.
 *
 * Four screens, each a loop over wait_tap() as the rest of the reader's
 * are:
 *
 *   NETWORK  no network yet: the radio coming up and joining a saved
 *            one, or Add a network -- feckless_netform over the whole
 *            screen, typed on the keyboard (feckless-libs 9035).
 *   LIST     one category of Kiwix's library, Wiktionary or Wikipedia:
 *            two lines an entry, the keyboard to filter by words in the
 *            title, the name, the flavour or the language. Filtered at
 *            first by the screen's language ("eng" for English).
 *   DETAIL   one entry: its file, its size, the room on the volume, and
 *            Download -- refused when it will not fit, or is past 4 GB
 *            on a FAT32 card (storage_space(), feckless-libs 9036).
 *   PROGRESS the download: feckless_fetch, three connections where the
 *            launcher allows them, the part file kept on a pause, a
 *            failure or a reboot and taken up again by Resume. Done, it
 *            offers to open the file.
 *
 * The library's feed is fetched the same way, to dict/.kiwix/<category>.xml
 * on the volume, and read from there in pieces (kiwix.c): kept between
 * visits, fetched again by Refresh. A file being downloaded is
 * dict/.kiwix/<file>.part, so the reader's scan (which skips dot names)
 * never lists half a ZIM; finished, it is dict/<file>.
 *
 * The radio is on only while these screens are open: getdict_net_init()'s
 * wifi_enabled hook answers s_want, and leaving turns it off again.
 *
 * SPDX-License-Identifier: MIT
 */
#include "getdict.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "ethernet.h"           /* net_online() */
#include "feckless_fetch.h"
#include "feckless_net.h"
#include "netform.h"
#include "storage.h"
#include "storage_io.h"
#include "wifi.h"
#include "wifistore.h"

#include "i18n.h"
#include "ime.h"                  /* 0044 */
#include "kiwix.h"
#include "ui.h"

static const char *TAG = "getdict";

#define PATH_MAX_   300
#define LIST_Y      (HEAD_H + ROW_H)                /* under the category row */
#define LROW        (2 * DLINE + 20)                /* an entry: two lines */
#define LROWS       ((KB_Y - LIST_Y) / LROW)
#define RADIO_WAIT_US   (10 * 1000 * 1000)          /* for the radio to come up */
#define JOIN_WAIT_US    (40 * 1000 * 1000)          /* for a saved network to join */
#define ROOM_SPARE  (1024 * 1024)                   /* never the card's last megabyte */
#define ZIM_MAGIC   72173914u                       /* a ZIM's first four bytes, little-endian */

/* ---- the network's policy --------------------------------------------- */

static volatile bool s_want;

static bool want_wifi(void) { return s_want; }

void getdict_net_init(void)
{
    /* NTP: none asked for -- nothing here needs the time. The USB hook is
     * the launcher's (NULL keeps it). */
    static const feckless_net_hooks_t hooks = { .wifi_enabled = want_wifi };
    feckless_net_set_hooks(&hooks);
    /* (feckless_net_started() is not a box's to ask: a box does not answer it.) */
}

static void radio(bool on)
{
    s_want = on;
    wifi_request_apply();
}

/* ---- where things go --------------------------------------------------- */

static const char *const k_cats[2] = { "wiktionary", "wikipedia" };
static const char *const k_cat_names[2] = { N_("Wiktionary"), N_("Wikipedia") };

/* The card if there is one, else the drive. */
static storage_id_t vol(void)
{
    if (storage_present(STORAGE_SD)) return STORAGE_SD;
    if (storage_present(STORAGE_USB)) return STORAGE_USB;
    return STORAGE_COUNT;
}

/* <vol>/dict, and <vol>/dict/.kiwix/<name> when name is given. */
static bool dict_path(storage_id_t v, const char *name, char *out, size_t cap)
{
    char dir[PATH_MAX_];
    if (v >= STORAGE_COUNT || !storage_join_path(dir, sizeof dir, storage_mount_path(v), "dict")) return false;
    if (!name) {
        snprintf(out, cap, "%s", dir);
        return strlen(dir) < cap;
    }
    char k[PATH_MAX_];
    return storage_join_path(k, sizeof k, dir, ".kiwix") && storage_join_path(out, cap, k, name);
}

static bool file_size(const char *path, int64_t *size)
{
    struct stat st;
    if (stat(path, &st) != 0) return false;
    if (size) *size = (int64_t)st.st_size;
    return true;
}

/* ---- the catalog -------------------------------------------------------- */

static kiwix_entry_t *s_ent;
static int s_n, s_cap;
static int s_loaded = -1;               /* the category s_ent holds, or -1 */
static int *s_idx;                      /* s_ent's that match the filter */
static int s_nidx;

static void catalog_free(void)
{
    free(s_ent);
    free(s_idx);
    s_ent = NULL;
    s_idx = NULL;
    s_n = s_cap = s_nidx = 0;
    s_loaded = -1;
}

/* Read the feed file into s_ent, a window at a time. */
static bool catalog_read(const char *path, int cat)
{
    catalog_free();
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    enum { WIN = 32 * 1024 };
    char *buf = malloc(WIN);
    s_cap = 256;
    s_ent = malloc((size_t)s_cap * sizeof *s_ent);
    if (!buf || !s_ent) {
        fclose(f);
        free(buf);
        catalog_free();
        return false;
    }
    size_t have = 0;
    bool eof = false;
    for (;;) {
        if (!eof && have < WIN) {
            storage_io_acquire(STORAGE_IO_BACKGROUND);
            const size_t got = fread(buf + have, 1, WIN - have, f);
            storage_io_release();
            if (got == 0) eof = true;
            have += got;
        }
        /* room for every entry the window could hold */
        if (s_n + 64 > s_cap) {
            kiwix_entry_t *more = realloc(s_ent, (size_t)s_cap * 2 * sizeof *s_ent);
            if (!more) break;
            s_ent = more;
            s_cap *= 2;
        }
        size_t used = kiwix_parse(buf, have, s_ent, s_cap, &s_n);
        if (used == 0 && have == WIN) {
            /* an entry longer than the window: skip to the next */
            const char *nx = NULL;
            for (size_t i = 1; i + 7 <= have && !nx; i++)
                if (!memcmp(buf + i, "<entry>", 7)) nx = buf + i;
            used = nx ? (size_t)(nx - buf) : have - 7;
        }
        memmove(buf, buf + used, have - used);
        have -= used;
        if (eof && used == 0) break;
    }
    fclose(f);
    free(buf);
    s_idx = malloc((size_t)(s_n ? s_n : 1) * sizeof *s_idx);
    if (!s_idx) {
        catalog_free();
        return false;
    }
    s_loaded = cat;
    ESP_LOGI(TAG, "%s: %d files in the library's feed", k_cats[cat], s_n);
    return true;
}

static void catalog_filter(const char *q)
{
    s_nidx = 0;
    for (int i = 0; i < s_n; i++)
        if (kiwix_match(&s_ent[i], q)) s_idx[s_nidx++] = i;
}

/* ---- touch, for screens that also watch something ---------------------- */

/* A tap within ms, or false. */
static bool tap(int *x, int *y, int ms) { return wait_tap(x, y, ms); }

/* Two keys across the foot, or one when b is NULL; the second lit. */
static void foot2(const char *a, const char *b, uint16_t bc)
{
    const int fy = H - FOOT_H;
    if (!b) {
        key(0, fy, W, FOOT_H, a, C_KEY);
        return;
    }
    key(0, fy, W / 2, FOOT_H, a, C_KEY);
    key(W / 2, fy, W - W / 2, FOOT_H, b, bc);
}

/* ---- the network screen ------------------------------------------------- */

/* netform over the whole screen until it closes. */
static void add_network(void)
{
    /* The radio first: a scan of a radio that is off finds nothing. */
    const int64_t t0 = esp_timer_get_time();
    while (!wifi_up() && esp_timer_get_time() - t0 < RADIO_WAIT_US) {
        message(_("Wi-Fi"), _("Starting Wi-Fi…"), C_DIM);
        vTaskDelay(pdMS_TO_TICKS(250));
    }
    netform_set_language(ui_lang_code());
    static netform_t nf;                        /* about 3 KB: not this stack */
    static const uint16_t colours[10] = { C_BG, C_HEAD, C_KEY, C_KEY, C_TEXT,
                                          C_DIM, C_RULE, C_GO, C_BAD, C_HIT_KEY };
    netform_open(&nf, 0, 0, W, H, colours);
    bool dirty = true;
    for (;;) {
        if (netform_poll(&nf)) dirty = true;
        if (dirty) {
            gfx_fill_rect(0, 0, W, H, C_BG);
            netform_draw(&nf);
            show();
            dirty = false;
        }
        int x, y;
        if (!tap(&x, &y, 150)) continue;
        const netform_result_t r = netform_touch(&nf, x, y);
        if (r == NETFORM_CLOSE) return;
        if (r != NETFORM_NONE) dirty = true;
    }
}

/* Until there is a network, or Back. */
static bool network(void)
{
    const int64_t t0 = esp_timer_get_time();
    for (;;) {
        if (net_online()) return true;
        const bool saved = wifistore_count() > 0;
        const int64_t waited = esp_timer_get_time() - t0;
        const char *body;
        if (!saved)
            body = _("No Wi-Fi network is saved. Add one to download dictionaries from Kiwix's "
                     "library.");
        else if (!wifi_up() && waited < RADIO_WAIT_US)
            body = _("Starting Wi-Fi…");
        else if (waited < JOIN_WAIT_US)
            body = _("Joining a saved Wi-Fi network…");
        else
            body = _("None of the saved Wi-Fi networks answered. Add one, or move closer to "
                     "one.");
        gfx_fill_rect(0, 0, W, H, C_BG);
        header(_("Download dictionaries"), _("Wi-Fi"));
        gfx_draw_para(PAD, HEAD_H + 40, body, DSCALE, W - 2 * PAD, DLINE, 12, C_TEXT);
        foot2(_("Back"), _("Add a network"), C_GO);
        show();
        int x, y;
        if (!tap(&x, &y, 500)) continue;
        if (y < H - FOOT_H) continue;
        if (x < W / 2) return false;
        add_network();
    }
}

/* ---- fetching, with a screen -------------------------------------------- */

/* A ZIM's first four bytes, before the part file is renamed into dict/. */
static bool verify_zim(feckless_fetch_ev_t *ev)
{
    if (ev->kind != FECKLESS_FETCH_EV_VERIFY) return true;
    storage_io_acquire(STORAGE_IO_BACKGROUND);
    FILE *f = fopen(ev->part, "rb");
    unsigned char m[4] = { 0 };
    const bool got = f && fread(m, 1, 4, f) == 4;
    if (f) fclose(f);
    storage_io_release();
    const uint32_t v = (uint32_t)m[0] | (uint32_t)m[1] << 8 | (uint32_t)m[2] << 16 | (uint32_t)m[3] << 24;
    if (!got || v != ZIM_MAGIC) ESP_LOGW(TAG, "%s is not a ZIM file", ev->part);
    return got && v == ZIM_MAGIC;
}

static void mb(int64_t b, char *out, size_t cap)
{
    kiwix_size(b > 0 ? (uint64_t)b : 0, out, cap);
}

typedef enum { RUN_DONE, RUN_BACK, RUN_CANCELLED, RUN_RESUME } run_t;

/*
 * The fetch that is running, on a screen, until it is done, or Back on a
 * pause or a failure (the part file kept), or Cancel twice (removed).
 * `what` is the header's big line.
 */
static run_t progress(const char *what, bool is_catalog)
{
    int64_t t_last = esp_timer_get_time(), b_last = -1;
    double rate = 0;                    /* bytes a second, smoothed */
    uint32_t drawn_gen = 0;
    int64_t drawn_at = 0;
    int64_t armed = 0;                  /* Cancel tapped once, at this time */
    bool first = true;
    for (;;) {
        int64_t got = 0, total = -1;
        uint32_t gen = 0;
        const feckless_fetch_state_t st = feckless_fetch_state(NULL, &got, &total, NULL, 0, &gen);
        const int64_t now = esp_timer_get_time();
        if (st == FECKLESS_FETCH_RUNNING && now - t_last >= 1000000) {
            if (b_last >= 0 && got >= b_last) {
                const double r = (double)(got - b_last) * 1e6 / (double)(now - t_last);
                rate = rate > 0 ? rate * 0.7 + r * 0.3 : r;
            }
            b_last = got;
            t_last = now;
        }
        if (armed && now - armed > 3000000) {
            armed = 0;
            first = true;
        }
        if (is_catalog && st == FECKLESS_FETCH_DONE) return RUN_DONE;
        if (first || gen != drawn_gen || now - drawn_at >= 1000000) {
            first = false;
            drawn_gen = gen;
            drawn_at = now;
            gfx_fill_rect(0, 0, W, H, C_BG);
            header(st == FECKLESS_FETCH_DONE ? _("Downloaded") : _("Downloading"), what);
            int y = HEAD_H + 40;
            char a[24], b[24], line[160];
            mb(got, a, sizeof a);
            if (total > 0) {
                mb(total, b, sizeof b);
                snprintf(line, sizeof line, _("%s of %s"), a, b);
                const int bw = W - 2 * PAD;
                gfx_fill_rect(PAD, y + DLINE + 10, bw, 30, C_KEY);
                gfx_fill_rect(PAD, y + DLINE + 10, (int)((int64_t)bw * got / total), 30, C_HIT);
            } else {
                snprintf(line, sizeof line, "%s", a);
            }
            gfx_draw_text(PAD, y, line, DSCALE, W - 2 * PAD, C_TEXT);
            y += 2 * DLINE + 40;
            if (st == FECKLESS_FETCH_RUNNING && rate > 1000) {
                const double mbit = rate * 8 / 1e6;
                char sp[96];
                if (total > got) {
                    const int mins = (int)((double)(total - got) / rate / 60.0 + 0.5);
                    snprintf(sp, sizeof sp, _("%d.%d Mbit/s, about %d min left"), (int)mbit,
                             (int)(mbit * 10) % 10, mins);
                } else {
                    snprintf(sp, sizeof sp, _("%d.%d Mbit/s"), (int)mbit, (int)(mbit * 10) % 10);
                }
                gfx_draw_text(PAD, y, sp, DSCALE, W - 2 * PAD, C_DIM);
            } else if (st == FECKLESS_FETCH_FAILED) {
                char why[64];
                feckless_fetch_why(why, sizeof why);
                snprintf(line, sizeof line, _("Stopped: %s. What is on the card is kept; Resume "
                                              "carries on from it."), why);
                gfx_draw_para(PAD, y, line, DSCALE, W - 2 * PAD, DLINE, 4, C_BAD);
            } else if (st == FECKLESS_FETCH_PAUSED) {
                gfx_draw_para(PAD, y, _("Paused. What is on the card is kept; Resume carries on "
                                        "from it, now or another day."),
                              DSCALE, W - 2 * PAD, DLINE, 4, C_DIM);
            } else if (st == FECKLESS_FETCH_DONE) {
                gfx_draw_para(PAD, y, _("It is in the dict folder, with the other dictionaries."),
                              DSCALE, W - 2 * PAD, DLINE, 4, C_TEXT);
            }
            /* the keys: three across while it runs or rests, two when done */
            const int fy = H - FOOT_H, kw = W / 3;
            const char *cancel = armed ? _("Tap again to delete it") : _("Cancel");
            if (st == FECKLESS_FETCH_RUNNING) {
                key(0, fy, kw, FOOT_H, _("Pause"), C_KEY);
                key(kw, fy, W - kw, FOOT_H, cancel, armed ? C_BAD : C_KEY);
            } else if (st == FECKLESS_FETCH_DONE) {
                foot2(_("Back"), _("Open it"), C_GO);
            } else {
                key(0, fy, kw, FOOT_H, _("Back"), C_KEY);
                key(kw, fy, kw, FOOT_H, cancel, armed ? C_BAD : C_KEY);
                key(2 * kw, fy, W - 2 * kw, FOOT_H, _("Resume"), C_GO);
            }
            show();
        }
        int x, y;
        if (!tap(&x, &y, 250) || y < H - FOOT_H) continue;
        const int col = x * 3 / W;
        first = true;
        if (st == FECKLESS_FETCH_DONE) return x < W / 2 ? RUN_BACK : RUN_DONE;
        if (st == FECKLESS_FETCH_RUNNING) {
            if (col == 0) {
                feckless_fetch_pause();
                ESP_LOGI(TAG, "paused");
                continue;
            }
        } else {
            if (col == 0) return RUN_BACK;
            if (col == 2) return RUN_RESUME;        /* fetch() starts it again */
        }
        /* Cancel, twice */
        if (!armed) {
            armed = esp_timer_get_time();
            continue;
        }
        feckless_fetch_cancel();
        ESP_LOGI(TAG, "cancelled");
        return RUN_CANCELLED;
    }
}

static char s_ua[96];                   /* 41 bytes and a 32-byte version */

static const char *user_agent(void)
{
    if (!s_ua[0])
        snprintf(s_ua, sizeof s_ua, "SpuriousDictionaryReader/%s (M5Stack Tab5)", esp_app_get_description()->version);
    return s_ua;
}

/* Start, then show it, starting again on Resume. */
/* 0044: cb checks the file before it is renamed into place (NULL: none);
 * quick returns as soon as it is done, without the Done screen. */
static run_t fetch(const char *url, const char *path, const char *part, int conns,
                   bool (*cb)(feckless_fetch_ev_t *), bool quick, const char *what)
{
    for (;;) {
        const feckless_fetch_opts_t o = {
            .url = url, .path = path, .part = part, .conns = conns,
            .user_agent = user_agent(), .cb = cb,
        };
        if (!feckless_fetch_start(&o)) {
            char why[64], line[160];
            feckless_fetch_why(why, sizeof why);
            snprintf(line, sizeof line, _("It could not start: %s."), why);
            message(what, line, C_BAD);
            ESP_LOGW(TAG, "%s: %s", url, why);
            int x, y;
            (void)tap(&x, &y, 4000);
            return RUN_BACK;
        }
        ESP_LOGI(TAG, "fetching %s", url);
        const run_t r = progress(what, quick);
        if (r != RUN_RESUME) return r;
    }
}

/* The category's feed: the file kept from last time, else (or when
 * fresh) the library's. */
static bool catalog_load(int cat, bool fresh)
{
    const storage_id_t v = vol();
    char path[PATH_MAX_], name[32];
    snprintf(name, sizeof name, "%s.xml", k_cats[cat]);
    if (!dict_path(v, name, path, sizeof path)) return false;
    if (!fresh && s_loaded == cat) return true;
    if (fresh || !file_size(path, NULL)) {
        if (!network()) return false;
        char url[160];
        if (!kiwix_catalog_url(url, sizeof url, k_cats[cat])) return false;
        if (fetch(url, path, NULL, 1, NULL, true, _(k_cat_names[cat])) != RUN_DONE) return false;
    }
    message(_(k_cat_names[cat]), _("Reading the library's list…"), C_DIM);
    if (!catalog_read(path, cat)) {
        message(_(k_cat_names[cat]), _("The library's list could not be read."), C_BAD);
        int x, y;
        (void)tap(&x, &y, 3000);
        return false;
    }
    return true;
}

/* ---- one entry ---------------------------------------------------------- */

/* The entry's page: true with `path` when it was downloaded and the
 * person asked to open it. */
static bool detail(const kiwix_entry_t *e, char *path, size_t path_size)
{
    const storage_id_t v = vol();
    char file[128], dest[PATH_MAX_], part[PATH_MAX_], pname[140];
    if (!kiwix_file(e, file, sizeof file)) return false;
    snprintf(pname, sizeof pname, "%s.part", file);
    char dir[PATH_MAX_];
    if (!dict_path(v, NULL, dir, sizeof dir) || !storage_join_path(dest, sizeof dest, dir, file) ||
        !dict_path(v, pname, part, sizeof part))
        return false;

    for (;;) {
        const bool have = file_size(dest, NULL);
        int64_t part_n = 0;
        const bool resume = !have && file_size(part, &part_n);
        storage_space_t sp;
        const bool known = storage_space(v, &sp);
        /* what more it will take: the rest, and a megabyte spare */
        const uint64_t need = e->size > (uint64_t)part_n ? e->size - (uint64_t)part_n + ROOM_SPARE : ROOM_SPARE;
        const char *bad = NULL;
        char badbuf[200];
        if (have) {
            bad = _("It is on the card already.");
        } else if (known && e->size && e->size > sp.file_max) {
            bad = _("It is larger than 4 GB, which a FAT32 card cannot hold in one file. A card "
                    "or USB drive formatted exFAT can.");
        } else if (known && e->size && need > sp.free_bytes) {
            char f[24], n[24];
            kiwix_size(sp.free_bytes, f, sizeof f);
            kiwix_size(need, n, sizeof n);
            snprintf(badbuf, sizeof badbuf, _("There is not room for it: %s free, %s needed."), f, n);
            bad = badbuf;
        }

        gfx_fill_rect(0, 0, W, H, C_BG);
        header(_("Download dictionaries"), e->title);
        int y = HEAD_H + 30;
        gfx_draw_text(PAD, y, file, DSCALE, W - 2 * PAD, C_TEXT);
        y += DLINE + 20;
        char s[24], line[160];
        if (e->size) {
            kiwix_size(e->size, s, sizeof s);
            snprintf(line, sizeof line, _("Size: %s"), s);
            gfx_draw_text(PAD, y, line, DSCALE, W - 2 * PAD, C_TEXT);
            y += DLINE;
        }
        snprintf(line, sizeof line, _("Language: %s"), e->lang);
        gfx_draw_text(PAD, y, line, DSCALE, W - 2 * PAD, C_TEXT);
        y += DLINE;
        snprintf(line, sizeof line, _("Made: %s"), e->date);
        gfx_draw_text(PAD, y, line, DSCALE, W - 2 * PAD, C_TEXT);
        y += DLINE;
        if (known) {
            kiwix_size(sp.free_bytes, s, sizeof s);
            snprintf(line, sizeof line, _("To: %s, %s free"), dir, s);
            gfx_draw_text(PAD, y, line, DSCALE, W - 2 * PAD, C_TEXT);
            y += DLINE;
        }
        y += 20;
        if (bad) {
            gfx_draw_para(PAD, y, bad, DSCALE, W - 2 * PAD, DLINE, 5, have ? C_TEXT : C_BAD);
        } else if (resume) {
            kiwix_size((uint64_t)part_n, s, sizeof s);
            snprintf(line, sizeof line, _("%s of it is on the card from before; Resume carries on "
                                          "from there."), s);
            gfx_draw_para(PAD, y, line, DSCALE, W - 2 * PAD, DLINE, 4, C_DIM);
        } else {
            gfx_draw_para(PAD, y, _("A large file takes a long time: about an hour for a "
                                    "gigabyte. It can be paused, and carries on after a "
                                    "restart."),
                          DSCALE, W - 2 * PAD, DLINE, 4, C_DIM);
        }
        if (have) foot2(_("Back"), _("Open it"), C_GO);
        else if (bad) foot2(_("Back"), NULL, 0);
        else foot2(_("Back"), resume ? _("Resume") : _("Download"), C_GO);
        show();

        int x, ty;
        if (!tap(&x, &ty, 1000) || ty < H - FOOT_H) continue;
        if (x < W / 2 || (bad && !have)) return false;
        if (have) {
            snprintf(path, path_size, "%s", dest);
            return true;
        }
        if (!network()) continue;
        ESP_LOGI(TAG, "downloading %s (%llu bytes) to %s", e->url, (unsigned long long)e->size, dest);
        const run_t r = fetch(e->url, dest, part, FECKLESS_FETCH_CONNS_MAX, verify_zim, false, e->title);
        if (r == RUN_DONE) {
            snprintf(path, path_size, "%s", dest);
            return true;
        }
    }
}

/* ---- the list ----------------------------------------------------------- */

static kbd_t s_kb = { .x = 0, .y = KB_Y, .w = W, .key_h = KEY_H, .scale = SCALE,
                      .key = C_KEY, .text = C_TEXT, .on = C_HIT_KEY };

static int kx(int n) { return n * W / KBD_UNITS; }

/* The screen language's ISO 639-3 code, the filter the list starts with. */
static const char *lang3(void)
{
    static const char *const k[I18N_LANG_COUNT] = { "eng", "zho", "jpn", "spa", "por", "fra", "ita" };
    const i18n_lang_t l = i18n_lang();
    return l < I18N_LANG_COUNT ? k[l] : "eng";
}

static void draw_entry(const kiwix_entry_t *e, int y, const char *dir)
{
    char s[24], file[128], p[PATH_MAX_];
    uint16_t sc = C_DIM;
    if (kiwix_file(e, file, sizeof file) && storage_join_path(p, sizeof p, dir, file) && file_size(p, NULL)) {
        snprintf(s, sizeof s, "%s", _("on the card"));
        sc = C_HIT;
    } else if (e->size) {
        kiwix_size(e->size, s, sizeof s);
    } else {
        s[0] = 0;
    }
    const int sw = gfx_text_w(s, DSCALE);
    gfx_draw_text(PAD, y + 10, e->title, DSCALE, W - 3 * PAD - sw, C_TEXT);
    gfx_draw_text(W - PAD - sw, y + 10, s, DSCALE, sw + 1, sc);
    char sub[128];
    snprintf(sub, sizeof sub, "%s  %s  %s", e->name, e->flavour, e->date);
    gfx_draw_text(PAD, y + 10 + DLINE, sub, DSCALE, W - 2 * PAD, C_DIM);
    gfx_fill_rect(0, y + LROW - 2, W, 2, C_RULE);
}

bool getdict_run(char *path, size_t path_size)
{
    bool opened = false;
    radio(true);
    int cat = s_loaded >= 0 ? s_loaded : 0;
    char q[48];
    snprintf(q, sizeof q, "%s", lang3());
    int top = 0;
    bool stale = true;
    /* 0043: the screen language's layout; Japanese starts on its ABC
     * page, since the library's names and codes are Latin ("jpn") */
    s_kb.layout = kbd_layout_for(ui_lang_code());
    s_kb.symbols = false;
    s_kb.alt = s_kb.layout == KBD_LAYOUT_JA;

    if (vol() == STORAGE_COUNT) {
        message(_("Download dictionaries"), _("There is no microSD card or USB drive to put it on."),
                C_BAD);
        int x, y;
        (void)tap(&x, &y, 4000);
        goto out;
    }
    if (!catalog_load(cat, false)) goto out;

    for (;;) {
        if (stale) {
            catalog_filter(q);
            stale = false;
        }
        if (top > s_nidx - LROWS) top = s_nidx - LROWS;
        if (top < 0) top = 0;
        char dir[PATH_MAX_];
        if (!dict_path(vol(), NULL, dir, sizeof dir)) goto out;

        gfx_fill_rect(0, 0, W, H, C_BG);
        char big[64];
        snprintf(big, sizeof big, "%s_", q);
        header(_("Download dictionaries"), big);
        /* the categories and Refresh */
        const int cw = W / 3;
        for (int i = 0; i < 2; i++) key(i * cw, HEAD_H, cw, ROW_H, _(k_cat_names[i]), i == cat ? C_HIT_KEY : C_KEY);
        key(2 * cw, HEAD_H, W - 2 * cw, ROW_H, _("Refresh"), C_KEY);
        for (int r = 0; r < LROWS && top + r < s_nidx; r++)
            draw_entry(&s_ent[s_idx[top + r]], LIST_Y + r * LROW, dir);
        if (!s_nidx) {
            char line[96];
            snprintf(line, sizeof line, _("None of the %d files matches."), s_n);
            gfx_draw_text(PAD, LIST_Y + 30, line, DSCALE, W - 2 * PAD, C_DIM);
        } else {
            char line[48];
            snprintf(line, sizeof line, "%d-%d / %d", top + 1,
                     top + LROWS < s_nidx ? top + LROWS : s_nidx, s_nidx);
            const int lw = gfx_text_w(line, DSCALE);
            gfx_draw_text(W - PAD - lw, 20, line, DSCALE, lw + 1, C_DIM);
        }
        kbd_draw(&s_kb);
        const int by = KB_Y + kbd_h(&s_kb);
        key(kx(0), by, kx(2) - kx(0), KEY_H, _("Back"), C_KEY);
        key(kx(2), by, kx(4) - kx(2), KEY_H, _("Up"), C_KEY);
        key(kx(4), by, kx(6) - kx(4), KEY_H, _("Down"), C_KEY);
        key(kx(6), by, kx(9) - kx(6), KEY_H, _("space"), C_KEY);
        key(kx(9), by, kx(11) - kx(9), KEY_H, _("clear"), C_KEY);
        show();

        int x, y;
        while (!tap(&x, &y, 500))
            if (vol() == STORAGE_COUNT) goto out;
        if (y >= HEAD_H && y < LIST_Y) {
            const int c = x / cw;
            if (c < 2 && c != cat) {
                if (catalog_load(c, false)) cat = c;
                else if (!catalog_load(cat, false)) goto out;
                top = 0;
                stale = true;
            } else if (c >= 2) {
                if (!catalog_load(cat, true) && !catalog_load(cat, false)) goto out;
                stale = true;
            }
        } else if (y >= LIST_Y && y < KB_Y) {
            const int r = (y - LIST_Y) / LROW;
            if (r < LROWS && top + r < s_nidx && detail(&s_ent[s_idx[top + r]], path, path_size)) {
                opened = true;
                goto out;
            }
        } else if (y >= KB_Y && y < by) {
            const int k = kbd_hit(&s_kb, x, y);
            if (k == KBD_STATE || k == KBD_NONE) continue;
            kbd_type(&s_kb, q, sizeof q, k);    /* 0043: the layout's accents */
            top = 0;
            stale = true;
        } else if (y >= by) {
            const size_t l = strlen(q);
            if (x < kx(2)) goto out;
            else if (x < kx(4)) top -= LROWS;
            else if (x < kx(6)) top += LROWS;
            else if (x < kx(9)) {
                if (l && l + 1 < sizeof q && q[l - 1] != ' ') { q[l] = ' '; q[l + 1] = 0; }
            } else {
                q[0] = 0;
                top = 0;
                stale = true;
            }
        }
    }
out:
    radio(false);
    /* the list stays for next time; its memory is the box's */
    return opened;
}

/* ---- 0044: the keyboard's conversion tables ---------------------------- */

static const kbd_ime_file_t *s_ime_want;

/* The table's size and sha256, before it is renamed into place. */
static bool verify_ime(feckless_fetch_ev_t *ev)
{
    if (ev->kind != FECKLESS_FETCH_EV_VERIFY) return true;
    return s_ime_want && ime_file_ok(ev->part, s_ime_want);
}

bool getdict_ime(const kbd_ime_file_t *f)
{
    char path[PATH_MAX_], url[200], line[320], s[24];
    if (!f || !ime_path(f, path, sizeof path)) {
        message(_("Download dictionaries"), _("There is no microSD card or USB drive to put it on."), C_BAD);
        int x, y;
        (void)tap(&x, &y, 4000);
        return false;
    }
    snprintf(url, sizeof url, KBD_IME_URL_BASE KBD_IME_TAG "/%s", f->name);
    const char *title = f == &kbd_ime_files[0] ? _("Kanji for the keyboard") : _("Hanzi for the keyboard");
    kiwix_size(f->size, s, sizeof s);
    snprintf(line, sizeof line,
             _("To type kanji or hanzi, the keyboard needs a table of readings: %s, downloaded once "
               "to the card's .feckless folder, beside the fonts, for every feckless app. %s's "
               "licence goes with it."),
             s, f->licence);
    for (;;) {
        gfx_fill_rect(0, 0, W, H, C_BG);
        header(_("Download dictionaries"), title);
        gfx_draw_para(PAD, HEAD_H + 40, line, DSCALE, W - 2 * PAD, DLINE, 12, C_TEXT);
        foot2(_("Back"), _("Download"), C_GO);
        show();
        int x, y;
        if (!tap(&x, &y, 1000) || y < H - FOOT_H) continue;
        if (x < W / 2) return false;
        break;
    }
    radio(true);
    bool ok = false;
    if (network()) {
        s_ime_want = f;
        ESP_LOGI(TAG, "downloading %s to %s", url, path);
        ok = fetch(url, path, NULL, 1, verify_ime, true, title) == RUN_DONE;
        s_ime_want = NULL;
        /* the licence beside it, as the fonts' go: best effort */
        if (ok) {
            char lp[PATH_MAX_], lu[200];
            const char *slash = strrchr(path, '/');
            snprintf(lp, sizeof lp, "%.*s/%s", (int)(slash ? slash - path : 0), path, f->licence);
            snprintf(lu, sizeof lu, KBD_IME_URL_BASE KBD_IME_TAG "/%s", f->licence);
            if (!file_size(lp, NULL)) (void)fetch(lu, lp, NULL, 1, NULL, true, title);
        }
    }
    radio(false);
    return ok && ime_ready(f);
}
