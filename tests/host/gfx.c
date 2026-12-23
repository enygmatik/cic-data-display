/* Fake overlay. Logs calls and keeps the visible frame in files next to FAKE_GFX. */
#include <cicfw/gfx.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static unsigned char screen[1280 * 480 * 4];

static void note(const char *text) {
    FILE *f = fopen(getenv("FAKE_GFX"), "a");
    if (!f) abort();
    fprintf(f, "%s\n", text);
    fclose(f);
}
static void save(void) {
    char path[300], tmp[330];
    snprintf(path, sizeof path, "%s.bgra", getenv("FAKE_GFX"));
    snprintf(tmp, sizeof tmp, "%s.%ld", path, (long)getpid());
    FILE *f = fopen(tmp, "wb");
    if (!f || fwrite(screen, 1, sizeof screen, f) != sizeof screen || fclose(f) || rename(tmp, path)) abort();
}
static int open_overlay(void **ctx, int *w, int *h) {
    *ctx = screen; *w = 1280; *h = 480;
    note("open");
    return 0;
}
static int rect(void *ctx, const unsigned char *p, unsigned stride, int x, int y, int w, int h) {
    if (ctx != screen || stride != 5120 || x < 0 || w < 1 || x + w > 1280 || y < 0 || h < 1 || y + h > 480) abort();
    for (int i = 0; i < h; ++i) memcpy(screen + (y + i) * 5120 + x * 4, p + (size_t)i * stride, (size_t)w * 4);
    save();
    note(w == 1280 && h == 480 ? "full" : "part");
    return 0;
}
static int present(void *ctx, const unsigned char *p, unsigned stride) { return rect(ctx, p, stride, 0, 0, 1280, 480); }
static int close_overlay(void *ctx) { if (ctx != screen) abort(); note("close"); return 0; }
static int restore(void) { note("restore"); return 0; }

const CicFwGfxV1 *cicfw_gfx_query(void);
const CicFwGfxV1 *cicfw_gfx_query(void) {
    static const CicFwGfxV1 gfx = {CICFW_GFX_ABI_MAJOR, sizeof gfx, open_overlay, present, close_overlay, restore, rect};
    return &gfx;
}
