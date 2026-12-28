/* rgds-guide: touch-only guide viewer for the RG DS second screen.
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Written by Claude Sonnet 5.6 (Anthropic) with Claude Code, 2026. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <poll.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

#define FONT "/usr/share/fonts/liberation/LiberationMono-Regular.ttf"
#define GUIDES "/storage/roms/guides"
#define HOME_DIR "/storage/rgds-guide"
#define MARGIN 12
#define BUTTON 56
#define ROW 44                      /* height of an entry in the guide list */

/* from libSDL2_image */
extern SDL_Texture *IMG_LoadTexture(SDL_Renderer *renderer, const char *file);

static char **lines;                /* lines on screen: guide text or list entries */
static SDL_Texture **cache;
static int *top;                    /* y of each line; top[count] is the total height */
static int count, capacity;
static char *data;                  /* text of the open guide */
static char dir[1024];              /* its folder, for picture paths */
static char current[2048];          /* its path; empty while the list is shown */
static char **found;                /* guide files, in list order */
static int found_count;
static int *section;                /* line number of each section of the guide */
static int section_count;
static int menu;                    /* the section menu is showing */

#define RESULTS 24
static struct { char url[256], title[256], label[320]; } result[RESULTS];
static int result_count;
static int searching;               /* the list shows download results */

static int marker(const char *line) { return !strncmp(line, "@sec ", 5); }

static const char *section_name(int i) {
    const char *line = lines[section[i]];
    return marker(line) ? line + 5 : line;
}

static void add_section(int line) {
    section = realloc(section, (section_count + 1) * sizeof *section);
    if (!section) exit(1);
    section[section_count++] = line;
}

/* joined guides mark their sections; other text falls back to underlined headings */
static void find_sections(void) {
    int i;
    section_count = 0;
    for (i = 0; i < count; i++) if (marker(lines[i])) add_section(i);
    if (section_count > 1) return;
    section_count = 0;
    for (i = 0; i + 1 < count; i++)
        if (*lines[i] && strlen(lines[i + 1]) > 2 && strspn(lines[i + 1], "-=") == strlen(lines[i + 1]))
            add_section(i);
}

static void clear(void) {
    int i;
    for (i = 0; i < count; i++) if (cache && cache[i]) SDL_DestroyTexture(cache[i]);
    free(cache); free(top); SDL_free(data);
    cache = NULL; top = NULL; data = NULL; count = 0; dir[0] = 0;
}

static void add_line(char *line) {
    if (count == capacity) {
        capacity = capacity ? capacity * 2 : 1024;
        lines = realloc(lines, capacity * sizeof *lines);
        if (!lines) exit(1);
    }
    lines[count++] = line;
}

static void finish(void) {
    cache = calloc(count ? count : 1, sizeof *cache);
    top = calloc(count + 1, sizeof *top);
    if (!cache || !top) exit(1);
}

static int load(const char *path) {
    size_t size;
    char *text = SDL_LoadFile(path, &size), *p, *nl;
    const char *slash = strrchr(path, '/');
    if (!text) { fprintf(stderr, "cannot read %s\n", path); return 0; }
    clear();
    data = text;
    for (p = data; p < data + size; p = nl + 1) {
        nl = strchr(p, '\n');
        if (!nl) nl = data + size;
        *nl = 0;
        if (nl > p && nl[-1] == '\r') nl[-1] = 0;
        add_line(p);
    }
    finish();
    find_sections();
    fprintf(stderr, "sections: %d\n", section_count);
    if (slash) snprintf(dir, sizeof dir, "%.*s", (int)(slash - path + 1), path);
    return 1;
}

static int ends(const char *name, const char *suffix) {
    size_t a = strlen(name), b = strlen(suffix);
    return a > b && !SDL_strcasecmp(name + a - b, suffix);
}

static int is_html(const char *name) { return ends(name, ".htm") || ends(name, ".html"); }

static const char *base(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

/* collect the guides in a folder; deeper also looks one folder down */
static void scan(const char *folder, int deeper) {
    DIR *d = opendir(folder);
    struct dirent *e;
    if (!d) return;
    while ((e = readdir(d))) {
        char path[2048];
        struct stat st;
        if (e->d_name[0] == '.') continue;
        snprintf(path, sizeof path, "%s/%s", folder, e->d_name);
        if (stat(path, &st)) continue;
        if (S_ISDIR(st.st_mode)) {
            if (deeper && !ends(e->d_name, "_files") && !ends(e->d_name, ".img")) scan(path, 0);
        } else if ((ends(path, ".txt") && strcmp(e->d_name, "sources.txt")) || is_html(path)) {
            found = realloc(found, (found_count + 1) * sizeof *found);
            if (!found) exit(1);
            found[found_count++] = strdup(path);
        }
    }
    closedir(d);
}

static int by_name(const void *a, const void *b) {
    return SDL_strcasecmp(base(*(char *const *)a), base(*(char *const *)b));
}

/* fill the screen with the names of every guide we can find */
static void show_list(void) {
    const char *game = SDL_getenv("RGDS_GAME_DIR");
    int i;
    for (i = 0; i < found_count; i++) free(found[i]);
    found_count = 0;
    scan(GUIDES, 1);
    if (game && *game && strcmp(game, GUIDES)) scan(game, 0);
    if (found_count) qsort(found, found_count, sizeof *found, by_name);
    clear();
    current[0] = 0;
    section_count = 0;
    searching = 0;
    for (i = 0; i < found_count; i++) add_line((char *)base(found[i]));
    if (!found_count) {
        add_line("No guides found.");
        add_line("Put .txt or .htm files in");
        add_line(GUIDES);
    }
    finish();
    fprintf(stderr, "list: %d guides\n", found_count);
}

/* HTML pages are turned into text once, and again when the page changes */
static int convert(const char *page, char *out, size_t size) {
    struct stat a, b;
    int status = 1;
    pid_t pid;
    mkdir(HOME_DIR "/cache", 0755);
    snprintf(out, size, HOME_DIR "/cache/%s.txt", base(page));
    if (!stat(page, &a) && !stat(out, &b) && b.st_mtime >= a.st_mtime) return 1;
    pid = fork();
    if (pid == 0) {
        execlp("python3", "python3", "-I", HOME_DIR "/htm2txt.py", out, page, (char *)NULL);
        _exit(127);
    }
    if (pid > 0) waitpid(pid, &status, 0);
    return pid > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static float read_pos(const char *guide) {
    char pos[2100];
    float y = 0;
    FILE *fp;
    snprintf(pos, sizeof pos, "%s.pos", guide);
    if ((fp = fopen(pos, "r"))) { if (fscanf(fp, "%f", &y) != 1) y = 0; fclose(fp); }
    return y;
}

static void write_pos(float y) {
    char pos[2100];
    FILE *fp;
    if (!*current) return;
    snprintf(pos, sizeof pos, "%s.pos", current);
    if ((fp = fopen(pos, "w"))) { fprintf(fp, "%.0f\n", y); fclose(fp); }
}

/* open a .txt or .htm guide; returns 0 and changes nothing if it cannot */
static int open_guide(const char *path, float *y) {
    char text[2048];
    if (is_html(path)) {
        if (!convert(path, text, sizeof text)) return 0;
    } else snprintf(text, sizeof text, "%s", path);
    if (!load(text)) return 0;
    snprintf(current, sizeof current, "%s", text);
    *y = read_pos(current);
    return 1;
}

/* a picture is a line "@img WIDTH HEIGHT path"; returns the path, or NULL */
static const char *picture(const char *line, int *w, int *h) {
    int n = 0;
    if (!*current) return NULL;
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
        if (*current && marker(lines[i])) h = 0;
        else if (picture(lines[i], &w, &h)) { fit(screen, &w, &h); h += 8; }
        else h = *current ? lh : ROW;
        top[i + 1] = top[i] + h;
    }
}

static void fill(SDL_Renderer *r, int x, int y, int w, int h, int red, int green, int blue) {
    SDL_Rect rect = {x, y, w, h};
    SDL_SetRenderDrawColor(r, red, green, blue, 255);
    SDL_RenderFillRect(r, &rect);
}

static void buttons(SDL_Renderer *r, int w) {
    int k, x;
    /* close */
    fill(r, w - BUTTON, 0, BUTTON, BUTTON, 60, 30, 34);
    SDL_SetRenderDrawColor(r, 235, 200, 200, 255);
    SDL_RenderDrawLine(r, w - BUTTON + 18, 18, w - 18, BUTTON - 18);
    SDL_RenderDrawLine(r, w - 18, 18, w - BUTTON + 18, BUTTON - 18);
    /* guide list: three stripes */
    x = w - 2 * BUTTON - 4;
    fill(r, x, 0, BUTTON, BUTTON, 34, 40, 60);
    for (k = 0; k < 3; k++) fill(r, x + 16, 18 + k * 9, BUTTON - 32, 3, 200, 210, 235);
    /* sections: an indented outline */
    x = w - 3 * BUTTON - 8;
    if (!*current) {
        /* download: an arrow onto a tray */
        if (searching) return;
        fill(r, x, 0, BUTTON, BUTTON, 30, 52, 44);
        fill(r, x + 26, 12, 4, 24, 200, 235, 215);
        for (k = 0; k < 9; k++) fill(r, x + 19 + k, 28 + k, 18 - 2 * k, 1, 200, 235, 215);
        fill(r, x + 14, 42, BUTTON - 28, 3, 200, 235, 215);
        return;
    }
    fill(r, x, 0, BUTTON, BUTTON, menu ? 60 : 30, menu ? 90 : 52, menu ? 70 : 44);
    for (k = 0; k < 3; k++) {
        int in = k ? 8 : 0;
        fill(r, x + 14 + in, 18 + k * 9, 4, 3, 200, 235, 215);
        fill(r, x + 22 + in, 18 + k * 9, BUTTON - 36 - in, 3, 200, 235, 215);
    }
}

/* the section under the reading position */
static int here(float y) {
    int i, at = 0;
    for (i = 0; i < section_count; i++) if (top[section[i]] <= y + 4) at = i;
    return at;
}

static void draw_menu(SDL_Renderer *r, TTF_Font *f, int w, int h, float scroll, float y) {
    SDL_Color fg = {225, 225, 215, 255};
    int i, at = here(y);
    SDL_SetRenderDrawColor(r, 16, 16, 20, 255);
    SDL_RenderClear(r);
    for (i = (int)(scroll / ROW); i < section_count; i++) {
        int row = BUTTON + i * ROW - (int)scroll;
        SDL_Surface *s;
        if (row >= h) break;
        if (i == at) fill(r, 0, row, w, ROW, 38, 58, 48);
        fill(r, 0, row + ROW - 1, w, 1, 50, 50, 62);
        s = TTF_RenderUTF8_Blended(f, section_name(i), fg);
        if (s) {
            SDL_Texture *t = SDL_CreateTextureFromSurface(r, s);
            SDL_Rect d = {MARGIN, row + (ROW - s->h) / 2, s->w, s->h};
            SDL_RenderCopy(r, t, NULL, &d);
            SDL_DestroyTexture(t);
            SDL_FreeSurface(s);
        }
    }
    fill(r, 0, 0, w, BUTTON, 16, 16, 20);
    buttons(r, w);
    SDL_RenderPresent(r);
}

static void draw(SDL_Renderer *r, TTF_Font *f, int w, int h, float y) {
    SDL_Color fg = {225, 225, 215, 255};
    int lo = 0, hi = count, first, i, k, total = top[count];
    while (lo < hi) { int mid = (lo + hi) / 2; if (top[mid + 1] <= y) lo = mid + 1; else hi = mid; }
    first = lo;
    SDL_SetRenderDrawColor(r, 16, 16, 20, 255);
    SDL_RenderClear(r);
    for (i = first; i < count && top[i] < y + h; i++) {
        SDL_Rect d;
        int pw, ph;
        const char *src = picture(lines[i], &pw, &ph);
        if (*current && marker(lines[i])) continue;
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
        if (!*current) fill(r, 0, (int)(top[i] - y) + ROW - 1, w, 1, 50, 50, 62);
        if (!cache[i] && *lines[i]) {
            SDL_Surface *s = TTF_RenderUTF8_Blended(f, lines[i], fg);
            if (s) { cache[i] = SDL_CreateTextureFromSurface(r, s); SDL_FreeSurface(s); }
        }
        if (!cache[i]) continue;
        SDL_QueryTexture(cache[i], NULL, NULL, &d.w, &d.h);
        d.x = MARGIN;
        d.y = (int)(top[i] - y) + (*current ? 0 : (ROW - d.h) / 2);
        SDL_RenderCopy(r, cache[i], NULL, &d);
    }
    /* keep only the textures near the visible part */
    for (k = 0; k < count; k++)
        if (cache[k] && (k < first - 200 || k > i + 200)) { SDL_DestroyTexture(cache[k]); cache[k] = NULL; }
    /* a thumb big enough to see and drag */
    if (total > h) fill(r, w - 8, (int)(y / (total - h) * (h - BUTTON - 40)) + BUTTON, 8, 40, 130, 130, 160);
    buttons(r, w);
    SDL_RenderPresent(r);
}

static void text_at(SDL_Renderer *r, TTF_Font *f, const char *text, int y, int w) {
    SDL_Color fg = {225, 225, 215, 255};
    SDL_Surface *s = TTF_RenderUTF8_Blended_Wrapped(f, text, fg, w - 2 * MARGIN);
    if (s) {
        SDL_Texture *t = SDL_CreateTextureFromSurface(r, s);
        SDL_Rect d = {MARGIN, y, s->w, s->h};
        SDL_RenderCopy(r, t, NULL, &d);
        SDL_DestroyTexture(t);
        SDL_FreeSurface(s);
    }
}

static void status(SDL_Renderer *r, TTF_Font *f, int w, const char *text) {
    SDL_SetRenderDrawColor(r, 16, 16, 20, 255);
    SDL_RenderClear(r);
    text_at(r, f, text, BUTTON + 40, w);
    text_at(r, f, "Tap the X to cancel.", BUTTON + 160, w);
    fill(r, w - BUTTON, 0, BUTTON, BUTTON, 60, 30, 34);
    SDL_SetRenderDrawColor(r, 235, 200, 200, 255);
    SDL_RenderDrawLine(r, w - BUTTON + 18, 18, w - 18, BUTTON - 18);
    SDL_RenderDrawLine(r, w - 18, 18, w - BUTTON + 18, BUTTON - 18);
    SDL_RenderPresent(r);
}

/* Run fetch.py and follow what it reports, staying responsive to touch.
 * Fills result[] on a search, or out with the path of a downloaded guide.
 * Returns 0 if cancelled, 1 when the program finished, -1 to quit the viewer. */
static int fetch(SDL_Renderer *r, TTF_Font *f, int w, int h, const char *mode, const char *a,
                 const char *b, char *out, size_t size, char *error, size_t error_size) {
    int fd[2], used = 0, over = 0, answer = 1;
    char buffer[4096];
    pid_t pid;
    if (pipe(fd)) return 1;
    pid = fork();
    if (pid == 0) {
        dup2(fd[1], 1);
        close(fd[0]); close(fd[1]);
        execlp("python3", "python3", "-I", HOME_DIR "/fetch.py", mode, a, b, (char *)NULL);
        _exit(127);
    }
    close(fd[1]);
    status(r, f, w, "Connecting...");
    while (!over && pid > 0) {
        struct pollfd p = {fd[0], POLLIN, 0};
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) answer = -1, over = 1;
            else if (e.type == SDL_FINGERUP && e.tfinger.x * w > w - BUTTON && e.tfinger.y * h < BUTTON)
                answer = 0, over = 1;
        }
        if (over || poll(&p, 1, 100) <= 0) continue;
        int got = (int)read(fd[0], buffer + used, sizeof buffer - 1 - used);
        if (got <= 0) break;
        used += got;
        buffer[used] = 0;
        char *line = buffer, *end;
        while ((end = strchr(line, '\n'))) {
            *end = 0;
            if (line[0] && line[1] == '\t') {
                char *text = line + 2;
                if (line[0] == 'P') status(r, f, w, text);
                else if (line[0] == 'E') snprintf(error, error_size, "%s", text);
                else if (line[0] == 'G' && out) snprintf(out, size, "%s", text);
                else if (line[0] == 'R' && result_count < RESULTS) {
                    char *title = strchr(text, '\t'), *source = title ? strchr(title + 1, '\t') : NULL;
                    if (source) {
                        *title++ = 0; *source++ = 0;
                        snprintf(result[result_count].url, sizeof result[0].url, "%s", text);
                        snprintf(result[result_count].title, sizeof result[0].title, "%s", title);
                        snprintf(result[result_count].label, sizeof result[0].label, "%s: %s", source, title);
                        result_count++;
                    }
                }
            }
            line = end + 1;
        }
        used = (int)strlen(line);
        memmove(buffer, line, used + 1);
        if (used >= (int)sizeof buffer - 1) used = 0;
    }
    close(fd[0]);
    if (pid > 0) {
        if (answer != 1) kill(pid, SIGTERM);
        waitpid(pid, NULL, 0);
    }
    return answer;
}

/* show the search results, or why there are none */
static void show_results(const char *error) {
    int i;
    clear();
    current[0] = 0;
    section_count = 0;
    searching = 1;
    for (i = 0; i < result_count; i++) add_line(result[i].label);
    if (!result_count) add_line((char *)(*error ? error : "Nothing found."));
    finish();
}

int main(int argc, char **argv) {
    int display = -1, i, w, h, lh, run = 1, dirty = 1;
    float y = 0, vel = 0, moved = 0, max, menu_y = 0;
    float *scroll;                   /* whichever screen is being scrolled */
    int dragging = 0;                /* finger is on the scrollbar */
    static char error[320];
    Uint32 last_move = 0;

    /* ROCKNIX keeps this class on the bottom screen, without focus */
    SDL_setenv("SDL_VIDEO_WAYLAND_WMCLASS", "rocknix-bottom-app", 1);
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
    /* video only: the gamepad is never opened, so it stays with the game */
    if (SDL_Init(SDL_INIT_VIDEO) || TTF_Init()) { fprintf(stderr, "%s\n", SDL_GetError()); return 1; }

    /* DSI-1 is the bottom panel on the RG DS */
    const char *want = SDL_getenv("RGDS_GUIDE_OUTPUT");
    if (!want) want = "DSI-1";
    for (i = 0; i < SDL_GetNumVideoDisplays(); i++)
        if (display < 0 && strstr(SDL_GetDisplayName(i), want)) display = i;
    if (display < 0) display = 0;

    SDL_Window *win = SDL_CreateWindow("rgds-guide", SDL_WINDOWPOS_CENTERED_DISPLAY(display),
        SDL_WINDOWPOS_CENTERED_DISPLAY(display), 640, 480, SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_Renderer *r = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : NULL;
    TTF_Font *f = TTF_OpenFont(FONT, 16);
    if (!r || !f) { fprintf(stderr, "%s\n", SDL_GetError()); return 1; }
    lh = TTF_FontLineSkip(f);
    SDL_GetRendererOutputSize(r, &w, &h);

    if (argc < 2 || !open_guide(argv[1], &y)) show_list();
    layout(w, lh);

    while (run) {
        SDL_Event e;
        int got;
        scroll = menu ? &menu_y : &y;
        max = (float)(menu ? BUTTON + section_count * ROW - h : top[count] - h);
        if (max < 0) max = 0;
        if (*scroll < 0) { *scroll = 0; vel = 0; }
        if (*scroll > max) { *scroll = max; vel = 0; }
        if (dirty) {
            if (menu) draw_menu(r, f, w, h, menu_y, y);
            else draw(r, f, w, h, y);
            dirty = 0;
        }
        /* sleep until something happens, unless a flick is still coasting */
        got = vel != 0 ? SDL_WaitEventTimeout(&e, 16) : SDL_WaitEvent(&e);
        if (!got) {
            if (vel != 0) { *scroll += vel; vel *= 0.94f; if (SDL_fabsf(vel) < 0.5f) vel = 0; dirty = 1; }
            continue;
        }
        do {
            if (e.type == SDL_QUIT) run = 0;
            else if (e.type == SDL_WINDOWEVENT) { SDL_GetRendererOutputSize(r, &w, &h); layout(w, lh); dirty = 1; }
            else if (e.type == SDL_FINGERDOWN) {
                vel = 0; moved = 0;
                dragging = !menu && *current && e.tfinger.x * w > w - 40 && e.tfinger.y * h > BUTTON;
            }
            else if (e.type == SDL_FINGERMOTION && dragging) {
                float part = (e.tfinger.y * h - BUTTON - 20) / (h - BUTTON - 40);
                y = part * (top[count] - h); moved = 100; dirty = 1;
            }
            else if (e.type == SDL_FINGERMOTION) {
                float d = -e.tfinger.dy * h;
                *scroll += d; vel = d; moved += SDL_fabsf(d); last_move = e.tfinger.timestamp; dirty = 1;
            } else if (e.type == SDL_FINGERUP) {
                float tx = e.tfinger.x * w, ty = e.tfinger.y * h;
                if (dragging) { dragging = 0; vel = 0; continue; }
                if (moved >= 10) {
                    if (e.tfinger.timestamp - last_move > 60) vel = 0;
                    continue;
                }
                vel = 0;
                if (ty < BUTTON && tx > w - BUTTON) run = 0;
                else if (ty < BUTTON && tx > w - 2 * BUTTON - 4) {
                    write_pos(y);
                    menu = 0;
                    show_list(); layout(w, lh); y = 0; dirty = 1;
                } else if (ty < BUTTON && tx > w - 3 * BUTTON - 8 && *current) {
                    menu = !menu && section_count;
                    menu_y = (float)(here(y) * ROW - 3 * ROW);
                    dirty = 1;
                } else if (ty < BUTTON && tx > w - 3 * BUTTON - 8 && !*current && !searching) {
                    const char *game = SDL_getenv("RGDS_GAME");
                    int done = 1;
                    result_count = 0; error[0] = 0;
                    if (game && *game)
                        done = fetch(r, f, w, h, "search", game, NULL, NULL, 0, error, sizeof error);
                    else snprintf(error, sizeof error, "Start a game first.");
                    if (done < 0) run = 0;
                    else if (done) show_results(error);
                    layout(w, lh); y = 0; dirty = 1;
                } else if (searching) {
                    int row = (int)((ty + y) / ROW);
                    char path[2048] = "";
                    if (row < 0 || row >= result_count) continue;
                    error[0] = 0;
                    int done = fetch(r, f, w, h, "get", result[row].url, result[row].title,
                                     path, sizeof path, error, sizeof error);
                    if (done < 0) run = 0;
                    else if (done && *path && open_guide(path, &y)) searching = 0;
                    else if (done) { result_count = 0; show_results(error); y = 0; }
                    layout(w, lh); dirty = 1;
                } else if (menu) {
                    int row = (int)((ty - BUTTON + menu_y) / ROW);
                    if (ty >= BUTTON && row >= 0 && row < section_count) {
                        y = (float)top[section[row]]; menu = 0; dirty = 1;
                    }
                } else if (!*current) {
                    int row = (int)((ty + y) / ROW);
                    if (row >= 0 && row < found_count && open_guide(found[row], &y)) { layout(w, lh); dirty = 1; }
                }
            }
        } while (SDL_PollEvent(&e));
    }
    write_pos(y);
    SDL_Quit();
    return 0;
}
