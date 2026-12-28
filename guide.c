/* rgds-guide: touch-only text viewer for the RG DS second screen. */
/* SPDX-License-Identifier: GPL-2.0-or-later
 * Written by Claude Sonnet 5.6 (Anthropic) with Claude Code, 2026. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

#define FONT "/usr/share/fonts/liberation/LiberationMono-Regular.ttf"
#define MARGIN 12
#define CLOSE 56

/* from libSDL2_image */
extern SDL_Texture *IMG_LoadTexture(SDL_Renderer *renderer, const char *file);

static char **lines;
static SDL_Texture **cache;
static int count;
static char dir[1024];             /* folder of the guide, for picture paths */
static int *top;                   /* y of each line; top[count] is the total height */

/* a picture is a line "@img WIDTH HEIGHT path"; returns the path, or NULL */
static const char *picture(const char *line, int *w, int *h) {
    int n = 0;
    if (sscanf(line, "@img %d %d %n", w, h, &n) < 2 || !n || *w < 1 || *h < 1 || *w > 4096 || *h > 4096)
        return NULL;
    return line + n;
}

/* pictures keep their size unless they are wider than the screen */
static void fit(int screen, int *w, int *h) {
    int room = screen - 2 * MARGIN;
    if (*w > room) { *h = *h * room / *w; *w = room; }
}

static void layout(int screen, int lh) {
    int i, w, h;
    top[0] = 0;
    for (i = 0; i < count; i++) {
        if (picture(lines[i], &w, &h)) { fit(screen, &w, &h); h += 8; }
        else h = lh;
        top[i + 1] = top[i] + h;
    }
}

static void load(const char *path) {
    size_t size;
    char *data = SDL_LoadFile(path, &size), *p, *nl;
    int cap = 0;
    if (!data) { fprintf(stderr, "cannot read %s\n", path); exit(1); }
    for (p = data; p < data + size; p = nl + 1) {
        nl = strchr(p, '\n');
        if (!nl) nl = data + size;
        *nl = 0;
        if (nl > p && nl[-1] == '\r') nl[-1] = 0;
        if (count == cap) {
            cap = cap ? cap * 2 : 1024;
            lines = realloc(lines, cap * sizeof *lines);
            if (!lines) exit(1);
        }
        lines[count++] = p;
    }
    cache = calloc(count ? count : 1, sizeof *cache);
    top = calloc(count + 1, sizeof *top);
    if (!cache || !top) exit(1);
    const char *slash = strrchr(path, '/');
    if (slash) snprintf(dir, sizeof dir, "%.*s", (int)(slash - path + 1), path);
}

static void draw(SDL_Renderer *r, TTF_Font *f, int w, int h, float y) {
    SDL_Color fg = {225, 225, 215, 255};
    int lo = 0, hi = count, first, last, i, total = top[count];
    while (lo < hi) { int mid = (lo + hi) / 2; if (top[mid + 1] <= y) lo = mid + 1; else hi = mid; }
    first = lo;
    SDL_SetRenderDrawColor(r, 16, 16, 20, 255);
    SDL_RenderClear(r);
    for (i = first; i < count && top[i] < y + h; i++) {
        SDL_Rect d;
        int pw, ph;
        const char *src = picture(lines[i], &pw, &ph);
        if (src) {
            if (!cache[i]) {
                char file[2048];
                snprintf(file, sizeof file, "%s%s", dir, src);
                cache[i] = IMG_LoadTexture(r, file);
                if (!cache[i]) fprintf(stderr, "picture %s: %s\n", file, SDL_GetError());
            }
            if (!cache[i]) continue;
            fit(w, &pw, &ph);
            d.w = pw; d.h = ph; d.x = (w - pw) / 2; d.y = (int)(top[i] - y) + 4;
            SDL_RenderCopy(r, cache[i], NULL, &d);
            continue;
        }
        if (!cache[i] && *lines[i]) {
            SDL_Surface *s = TTF_RenderUTF8_Blended(f, lines[i], fg);
            if (s) { cache[i] = SDL_CreateTextureFromSurface(r, s); SDL_FreeSurface(s); }
        }
        if (!cache[i]) continue;
        SDL_QueryTexture(cache[i], NULL, NULL, &d.w, &d.h);
        d.x = MARGIN; d.y = (int)(top[i] - y);
        SDL_RenderCopy(r, cache[i], NULL, &d);
    }
    last = i;
    /* keep only the textures near the visible part */
    for (i = 0; i < count; i++)
        if (cache[i] && (i < first - 200 || i > last + 200)) { SDL_DestroyTexture(cache[i]); cache[i] = NULL; }
    if (total > h) {
        SDL_Rect bar = {w - 4, (int)(y / total * h), 4, h * h / total + 8};
        SDL_SetRenderDrawColor(r, 110, 110, 130, 255);
        SDL_RenderFillRect(r, &bar);
    }
    SDL_Rect box = {w - CLOSE, 0, CLOSE, CLOSE};
    SDL_SetRenderDrawColor(r, 60, 30, 34, 255);
    SDL_RenderFillRect(r, &box);
    SDL_SetRenderDrawColor(r, 235, 200, 200, 255);
    SDL_RenderDrawLine(r, w - CLOSE + 18, 18, w - 18, CLOSE - 18);
    SDL_RenderDrawLine(r, w - 18, 18, w - CLOSE + 18, CLOSE - 18);
    SDL_RenderPresent(r);
}

int main(int argc, char **argv) {
    char pos[1024];
    int display = -1, i, w, h, lh, run = 1, dirty = 1;
    float y = 0, vel = 0, moved = 0, max;
    Uint32 last_move = 0;
    FILE *fp;

    if (argc < 2) { fprintf(stderr, "usage: rgds-guide FILE.txt\n"); return 2; }
    load(argv[1]);
    /* ROCKNIX keeps this class on the bottom screen, without focus */
    SDL_setenv("SDL_VIDEO_WAYLAND_WMCLASS", "rocknix-bottom-app", 1);
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
    /* video only: the gamepad is never opened, so it stays with the game */
    if (SDL_Init(SDL_INIT_VIDEO) || TTF_Init()) { fprintf(stderr, "%s\n", SDL_GetError()); return 1; }

    /* DSI-1 is the bottom panel on the RG DS */
    const char *want = SDL_getenv("RGDS_GUIDE_OUTPUT");
    if (!want) want = "DSI-1";
    for (i = 0; i < SDL_GetNumVideoDisplays(); i++) {
        SDL_Rect b;
        SDL_GetDisplayBounds(i, &b);
        fprintf(stderr, "display %d %s at %d,%d %dx%d\n", i, SDL_GetDisplayName(i), b.x, b.y, b.w, b.h);
        if (display < 0 && strstr(SDL_GetDisplayName(i), want)) display = i;
    }
    if (display < 0) display = 0;

    SDL_Window *win = SDL_CreateWindow("rgds-guide", SDL_WINDOWPOS_CENTERED_DISPLAY(display),
        SDL_WINDOWPOS_CENTERED_DISPLAY(display), 640, 480, SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_Renderer *r = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : NULL;
    TTF_Font *f = TTF_OpenFont(FONT, 16);
    if (!r || !f) { fprintf(stderr, "%s\n", SDL_GetError()); return 1; }
    lh = TTF_FontLineSkip(f);
    SDL_GetRendererOutputSize(r, &w, &h);
    layout(w, lh);

    snprintf(pos, sizeof pos, "%s.pos", argv[1]);
    if ((fp = fopen(pos, "r"))) { if (fscanf(fp, "%f", &y) != 1) y = 0; fclose(fp); }

    while (run) {
        SDL_Event e;
        int got;
        max = (float)(top[count] - h);
        if (max < 0) max = 0;
        if (y < 0) { y = 0; vel = 0; }
        if (y > max) { y = max; vel = 0; }
        if (dirty) { draw(r, f, w, h, y); dirty = 0; }
        /* sleep until something happens, unless a flick is still coasting */
        got = vel != 0 ? SDL_WaitEventTimeout(&e, 16) : SDL_WaitEvent(&e);
        if (!got) {
            if (vel != 0) { y += vel; vel *= 0.94f; if (SDL_fabsf(vel) < 0.5f) vel = 0; dirty = 1; }
            continue;
        }
        do {
            if (e.type == SDL_QUIT) run = 0;
            else if (e.type == SDL_WINDOWEVENT) { SDL_GetRendererOutputSize(r, &w, &h); layout(w, lh); dirty = 1; }
            else if (e.type == SDL_FINGERDOWN) { vel = 0; moved = 0; }
            else if (e.type == SDL_FINGERMOTION) {
                float d = -e.tfinger.dy * h;
                y += d; vel = d; moved += SDL_fabsf(d); last_move = e.tfinger.timestamp; dirty = 1;
            } else if (e.type == SDL_FINGERUP) {
                if (moved < 10) {
                    vel = 0;
                    if (e.tfinger.x * w > w - CLOSE && e.tfinger.y * h < CLOSE) run = 0;
                } else if (e.tfinger.timestamp - last_move > 60) vel = 0;
            }
        } while (SDL_PollEvent(&e));
    }
    if ((fp = fopen(pos, "w"))) { fprintf(fp, "%.0f\n", y); fclose(fp); }
    SDL_Quit();
    return 0;
}
