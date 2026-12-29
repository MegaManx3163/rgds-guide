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
#define ROW 44                      /* height of an entry in a list */
#define KEY_TOP 190
#define KEY_H 56
#define BROWSER "/storage/rgds-browser/firefox/firefox"
#define HOLD_MS 600                 /* touch this long on a guide to delete it */

/* from libSDL2_image */
extern SDL_Texture *IMG_LoadTexture(SDL_Renderer *renderer, const char *file);
extern int IMG_SavePNG(SDL_Surface *surface, const char *file);

enum { GUIDE, MENU, LIST, RESULTS, KEYS, CONFIRM, FOUND };

static SDL_Renderer *ren;
static TTF_Font *font;              /* guide text, in the chosen size */
static TTF_Font *ui;                /* lists and buttons, always the same size */
static int W = 640, H = 480, line_height, char_width;
static int portuguese;
#define T(en, pt) (portuguese ? (pt) : (en))

static int screen = LIST, quit;
static float scroll_y, menu_y;      /* guide/list position, section menu position */

static char *data;                  /* text of the open guide */
static char **raw;                  /* its lines as written */
static int raw_count;
static char **lines;                /* what is on screen: wrapped text or list entries */
static int *origin;                 /* raw line each screen line came from */
static SDL_Texture **cache;
static int *top;                    /* y of each line; top[count] is the total height */
static int count, capacity, owned;  /* owned: the lines were allocated by wrap() */
static char dir[1024];              /* folder of the guide, for picture paths */
static char current[2048];          /* path of the open guide */

static char **found;                /* guide files, in list order */
static int found_count, doomed;     /* doomed: the one waiting to be deleted */
static int *section;                /* screen line of each section */
static int section_count;

#define RESULTS_MAX 24
static struct { char url[256], title[256], label[320]; } result[RESULTS_MAX];
static int result_count;
static char message[320];           /* last error from a search or download */
static char typed[96];              /* game name in the download search box */
static char term[96];               /* words to find inside the guide */
static int finding;                 /* the keyboard is searching the guide */
static char highlight[96];          /* words to mark in the text after a search */

#define MARKS_MAX 40
#define HITS_MAX 200
static int marks[MARKS_MAX];        /* bookmarked raw lines of the open guide */
static int mark_count;

static const int sizes[] = {12, 16, 19, 23};
static int size_index = 1;
static int fixed_width;             /* an 80-column text guide: keeps its own size */

static const char *size_file(void) {
    return fixed_width ? HOME_DIR "/text-size-fixed" : HOME_DIR "/text-size";
}

/* the saved size; text guides start small so their columns fit */
static void use_size(void) {
    FILE *fp;
    size_index = fixed_width ? 0 : 1;
    if ((fp = fopen(size_file(), "r"))) {
        if (fscanf(fp, "%d", &size_index) != 1 || size_index < 0 || size_index > 3) size_index = fixed_width ? 0 : 1;
        fclose(fp);
    }
    if (font) TTF_CloseFont(font);
    if (!(font = TTF_OpenFont(FONT, sizes[size_index]))) exit(1);
    line_height = TTF_FontLineSkip(font);
    TTF_SizeUTF8(font, "M", &char_width, NULL);
}

/* ---------- the lines on screen ---------- */

static void clear(void) {
    int i;
    for (i = 0; i < count; i++) {
        if (cache && cache[i]) SDL_DestroyTexture(cache[i]);
        if (owned) free(lines[i]);
    }
    free(cache); free(top); free(origin);
    cache = NULL; top = NULL; origin = NULL; count = 0; capacity = 0; owned = 0;
    free(lines); lines = NULL;
    section_count = 0;
}

static void add_line(char *line, int from) {
    if (count == capacity) {
        capacity = capacity ? capacity * 2 : 1024;
        lines = realloc(lines, capacity * sizeof *lines);
        origin = realloc(origin, capacity * sizeof *origin);
        if (!lines || !origin) exit(1);
    }
    lines[count] = line;
    origin[count++] = from;
}

static void finish(void) {
    cache = calloc(count ? count : 1, sizeof *cache);
    top = calloc(count + 1, sizeof *top);
    if (!cache || !top) exit(1);
}

static int marker(const char *line) { return !strncmp(line, "@sec ", 5); }

/* a picture is a line "@img WIDTH HEIGHT path"; returns the path, or NULL */
static const char *picture(const char *line, int *w, int *h) {
    int n = 0;
    if (sscanf(line, "@img %d %d %n", w, h, &n) < 2 || !n || *w < 1 || *h < 1 || *w > 4096 || *h > 4096)
        return NULL;
    return line + n;
}

/* pictures keep their size unless they are wider than the screen */
static void fit(int *w, int *h) {
    int room = W - 2 * MARGIN;
    if (*w > room) { *h = *h * room / *w; *w = room; }
}

/* break one raw line to the screen width; list items keep their indent */
static void wrap(const char *text, int from, int columns) {
    int indent = (int)strspn(text, " "), first = 1;
    if (!strncmp(text + indent, "- ", 2)) indent += 2;
    if (indent > columns / 2) indent = 0;
    if (marker(text) || !strncmp(text, "@img ", 5)) { add_line(strdup(text), from); return; }
    do {
        int pad = first ? 0 : indent, chars = 0, space = -1, n = 0;
        while (text[n] && chars < columns - pad) {
            if (text[n] == ' ' && n > 0) space = n;
            n++;
            while ((text[n] & 0xC0) == 0x80) n++;   /* rest of a UTF-8 character */
            chars++;
        }
        if (text[n] && text[n] != ' ' && space > 0) n = space;
        char *piece = malloc(pad + n + 1);
        if (!piece) exit(1);
        memset(piece, ' ', pad);
        memcpy(piece + pad, text, n);
        piece[pad + n] = 0;
        add_line(piece, from);
        text += n;
        text += strspn(text, " ");
        first = 0;
    } while (*text);
}

/* joined guides mark their sections; other text falls back to underlined headings */
static void find_sections(void) {
    int i, pass;
    section_count = 0;
    for (pass = 0; pass < 2 && section_count < 2; pass++) {
        section_count = 0;
        for (i = 0; i < count; i++) {
            int heading = pass == 0 ? marker(lines[i]) :
                i + 1 < count && *lines[i] && strlen(lines[i + 1]) > 2 &&
                strspn(lines[i + 1], "-=") == strlen(lines[i + 1]);
            if (!heading) continue;
            section = realloc(section, (section_count + 1) * sizeof *section);
            if (!section) exit(1);
            section[section_count++] = i;
        }
    }
}

static void layout(void) {
    int i, w, h;
    top[0] = BUTTON;
    for (i = 0; i < count; i++) {
        if (screen == LIST || screen == RESULTS || screen == FOUND) h = ROW;
        else if (marker(lines[i])) h = 0;
        else if (picture(lines[i], &w, &h)) { fit(&w, &h); h += 8; }
        else h = line_height;
        top[i + 1] = top[i] + h;
    }
}

/* first screen line that is visible at height y */
static int line_at(float y) {
    int lo = 0, hi = count;
    while (lo < hi) { int mid = (lo + hi) / 2; if (top[mid + 1] <= y) lo = mid + 1; else hi = mid; }
    return lo;
}

/* wrap the open guide for the current size and show raw line `at` */
static void reflow(int at) {
    int i, columns = (W - 2 * MARGIN - 8) / char_width;
    clear();
    owned = 1;
    for (i = 0; i < raw_count; i++) wrap(raw[i], i, columns);
    finish();
    layout();
    find_sections();
    for (i = 0; i < count && origin[i] < at; i++) ;
    scroll_y = (float)(top[i] - BUTTON);
}

static int reading_line(void) {
    int i = count ? line_at(scroll_y + BUTTON) : 0;
    return i < count ? origin[i] : 0;
}

/* ---------- guides ---------- */

static int ends(const char *name, const char *suffix) {
    size_t a = strlen(name), b = strlen(suffix);
    return a > b && !SDL_strcasecmp(name + a - b, suffix);
}

static int is_html(const char *name) { return ends(name, ".htm") || ends(name, ".html"); }

static const char *base(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static void save_place(void) {
    char path[2100];
    FILE *fp;
    if ((screen != GUIDE && screen != MENU) || !*current) return;
    snprintf(path, sizeof path, "%s.line", current);
    if ((fp = fopen(path, "w"))) { fprintf(fp, "%d\n", reading_line()); fclose(fp); }
}

static int saved_place(const char *guide) {
    char path[2100];
    int at = 0;
    FILE *fp;
    snprintf(path, sizeof path, "%s.line", guide);
    if ((fp = fopen(path, "r"))) { if (fscanf(fp, "%d", &at) != 1) at = 0; fclose(fp); }
    return at;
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

static void load_marks(void);

/* open a .txt or .htm guide; returns 0 and changes nothing if it cannot */
static int open_guide(const char *path) {
    char file[2048], *text, *p, *nl;
    const char *slash;
    size_t size;
    int cap = 0;
    if (is_html(path)) {
        if (!convert(path, file, sizeof file)) return 0;
    } else snprintf(file, sizeof file, "%s", path);
    if (!(text = SDL_LoadFile(file, &size))) { fprintf(stderr, "cannot read %s\n", file); return 0; }
    clear();                            /* before the old text goes away */
    SDL_free(data); free(raw);
    data = text; raw = NULL; raw_count = 0;
    for (p = data; p < data + size; p = nl + 1) {
        nl = strchr(p, '\n');
        if (!nl) nl = data + size;
        *nl = 0;
        if (nl > p && nl[-1] == '\r') nl[-1] = 0;
        if (raw_count == cap) {
            cap = cap ? cap * 2 : 1024;
            raw = realloc(raw, cap * sizeof *raw);
            if (!raw) exit(1);
        }
        raw[raw_count++] = p;
    }
    snprintf(current, sizeof current, "%s", file);
    slash = strrchr(current, '/');
    snprintf(dir, sizeof dir, "%.*s", slash ? (int)(slash - current + 1) : 0, current);
    screen = GUIDE;
    highlight[0] = 0;
    {
        int i, wide = 0, longer = 0;
        for (i = 0; i < raw_count; i++) {
            size_t n = strlen(raw[i]);
            if (n > 90) longer++; else if (n > 66) wide++;
        }
        fixed_width = wide > 20 && longer < wide / 10;
    }
    use_size();
    reflow(saved_place(current));
    load_marks();
    fprintf(stderr, "opened %s: %d lines, %d sections\n", current, count, section_count);
    return 1;
}

/* ---------- bookmarks and searching inside a guide ---------- */

static void load_marks(void) {
    char path[2100];
    FILE *fp;
    mark_count = 0;
    snprintf(path, sizeof path, "%s.marks", current);
    if (!(fp = fopen(path, "r"))) return;
    while (mark_count < MARKS_MAX && fscanf(fp, "%d", &marks[mark_count]) == 1)
        if (marks[mark_count] >= 0 && marks[mark_count] < raw_count) mark_count++;
    fclose(fp);
}

static void save_marks(void) {
    char path[2100];
    FILE *fp;
    int i;
    snprintf(path, sizeof path, "%s.marks", current);
    if (!mark_count) { unlink(path); return; }
    if (!(fp = fopen(path, "w"))) return;
    for (i = 0; i < mark_count; i++) fprintf(fp, "%d\n", marks[i]);
    fclose(fp);
}

static int readable(const char *line) {
    return strncmp(line, "@img ", 5) && strspn(line, " -=") != strlen(line);
}

/* mark the place being read; newest first, no duplicates */
static void add_mark(void) {
    int at = reading_line(), i;
    while (at + 1 < raw_count && !readable(raw[at])) at++;
    for (i = 0; i < mark_count; i++) if (marks[i] == at) return;
    if (mark_count == MARKS_MAX) mark_count--;
    memmove(marks + 1, marks, mark_count * sizeof *marks);
    marks[0] = at;
    mark_count++;
    save_marks();
}

static const char *mark_name(int i) {
    const char *line = raw[marks[i]];
    if (marker(line)) line += 5;
    return line + strspn(line, " ");
}

/* list every line of the guide that contains the words */
static void show_found(void) {
    int i, hits = 0;
    clear();
    owned = 1;
    screen = FOUND;
    scroll_y = 0;
    for (i = 0; i < raw_count && hits < HITS_MAX; i++) {
        const char *line = marker(raw[i]) ? raw[i] + 5 : raw[i], *hit, *from;
        if (!strncmp(line, "@img ", 5) || !(hit = SDL_strcasestr(line, term))) continue;
        /* a little of what comes before, starting on a whole word */
        from = hit - line > 18 ? hit - 18 : line;
        if (from != line) { const char *space = strchr(from, ' '); if (space && space < hit) from = space + 1; }
        while ((*from & 0xC0) == 0x80) from++;
        add_line(strdup(from), i);
        hits++;
    }
    if (!hits) add_line(strdup(T("Not found. Tap to try again.", "Não encontrado. Toque para tentar de novo.")), -1);
    finish();
    layout();
    fprintf(stderr, "found: %d lines with \"%s\"\n", hits, term);
}

/* go to a raw line, or to the wrapped line under it that has the words */
static void jump(int at, const char *words) {
    int i;
    screen = GUIDE;
    snprintf(highlight, sizeof highlight, "%s", words ? words : "");
    reflow(at);
    if (!words) return;
    for (i = 0; i < count; i++)
        if (origin[i] == at && SDL_strcasestr(lines[i], words)) { scroll_y = (float)(top[i] - BUTTON); break; }
}

/* ---------- the guide list ---------- */

/* guides/<system>/... and guides next to ROMs in roms/<system>/ */
static void system_of(const char *path, char *out, size_t size) {
    const char *rest = !strncmp(path, GUIDES "/", sizeof GUIDES) ? path + sizeof GUIDES :
                       !strncmp(path, "/storage/roms/", 14) ? path + 14 : "";
    const char *slash = strchr(rest, '/');
    snprintf(out, size, "%.*s", slash ? (int)(slash - rest) : 0, rest);
}

/* the system of the last game started, from its ROM folder */
static const char *game_system(void) {
    const char *game = SDL_getenv("RGDS_GAME_DIR");
    return game && !strncmp(game, "/storage/roms/", 14) ? game + 14 : "";
}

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
            if (deeper && !ends(e->d_name, "_files") && !ends(e->d_name, ".img")) scan(path, deeper - 1);
        } else if ((ends(path, ".txt") && strcmp(e->d_name, "sources.txt")) || is_html(path)) {
            found = realloc(found, (found_count + 1) * sizeof *found);
            if (!found) exit(1);
            found[found_count++] = strdup(path);
        }
    }
    closedir(d);
}

/* the current game's system first, then the others, unsorted guides last */
static int by_name(const void *a, const void *b) {
    const char *x = *(char *const *)a, *y = *(char *const *)b;
    char sx[64], sy[64];
    int rank_x, rank_y, by_system;
    system_of(x, sx, sizeof sx);
    system_of(y, sy, sizeof sy);
    rank_x = !*sx ? 2 : SDL_strcasecmp(sx, game_system()) ? 1 : 0;
    rank_y = !*sy ? 2 : SDL_strcasecmp(sy, game_system()) ? 1 : 0;
    if (rank_x != rank_y) return rank_x - rank_y;
    by_system = SDL_strcasecmp(sx, sy);
    return by_system ? by_system : SDL_strcasecmp(base(x), base(y));
}

static void show_list(void) {
    const char *game = SDL_getenv("RGDS_GAME_DIR");
    int i;
    for (i = 0; i < found_count; i++) free(found[i]);
    found_count = 0;
    scan(GUIDES, 2);
    if (game && *game && strcmp(game, GUIDES)) scan(game, 0);
    if (found_count) qsort(found, found_count, sizeof *found, by_name);
    clear();
    screen = LIST;
    scroll_y = 0;
    static char headings[64][64];
    char name[64], last[64] = "?";
    int used = 0;
    for (i = 0; i < found_count; i++) {
        system_of(found[i], name, sizeof name);
        if (SDL_strcasecmp(name, last) && used < 64) {      /* a new system: heading */
            snprintf(last, sizeof last, "%s", name);
            snprintf(headings[used], sizeof headings[0], "%s", *name ? name : T("other", "outros"));
            SDL_strupr(headings[used]);
            add_line(headings[used++], -1);
        }
        add_line((char *)base(found[i]), i);
    }
    if (!found_count) {
        add_line((char *)T("No guides yet.", "Nenhum guia ainda."), -1);
        add_line((char *)T("Tap the arrow to download one.", "Toque na seta para baixar um."), -1);
    }
    finish();
    layout();
    fprintf(stderr, "list: %d guides\n", found_count);
}

/* delete the files of one folder, then the folder; nothing deeper */
static void remove_folder(const char *folder) {
    DIR *d = opendir(folder);
    struct dirent *e;
    if (!d) return;
    while ((e = readdir(d))) {
        char path[2400];
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        snprintf(path, sizeof path, "%s/%s", folder, e->d_name);
        unlink(path);
    }
    closedir(d);
    rmdir(folder);
}

/* a guide, its saved place, its pictures and its converted copy */
static void delete_guide(const char *guide) {
    char path[2300], stem[2048];
    const char *dot = strrchr(guide, '.');
    snprintf(stem, sizeof stem, "%.*s", dot ? (int)(dot - guide) : (int)strlen(guide), guide);
    unlink(guide);
    snprintf(path, sizeof path, "%s.marks", guide); unlink(path);
    snprintf(path, sizeof path, "%s.line", guide); unlink(path);
    if (is_html(guide)) {
        snprintf(path, sizeof path, "%s_files", stem); remove_folder(path);
        snprintf(path, sizeof path, HOME_DIR "/cache/%s.txt", base(guide)); unlink(path);
        snprintf(path, sizeof path, HOME_DIR "/cache/%s.txt.line", base(guide)); unlink(path);
        snprintf(path, sizeof path, HOME_DIR "/cache/%s.txt.marks", base(guide)); unlink(path);
        snprintf(path, sizeof path, HOME_DIR "/cache/%s.img", base(guide)); remove_folder(path);
    } else {
        snprintf(path, sizeof path, "%s.img", stem); remove_folder(path);
    }
}

/* ---------- drawing ---------- */

static void fill(int x, int y, int w, int h, int red, int green, int blue) {
    SDL_Rect rect = {x, y, w, h};
    SDL_SetRenderDrawColor(ren, red, green, blue, 255);
    SDL_RenderFillRect(ren, &rect);
}

/* one line of text in the interface font; centre: x is the middle */
static void label(const char *text, int x, int y, int centre) {
    SDL_Color fg = {225, 225, 215, 255};
    SDL_Surface *s = *text ? TTF_RenderUTF8_Blended(ui, text, fg) : NULL;
    if (!s) return;
    SDL_Texture *t = SDL_CreateTextureFromSurface(ren, s);
    SDL_Rect d = {centre ? x - s->w / 2 : x, y, s->w, s->h};
    SDL_RenderCopy(ren, t, NULL, &d);
    SDL_DestroyTexture(t);
    SDL_FreeSurface(s);
}

static void buttons(void) {
    int k, x;
    /* close */
    x = W - BUTTON;
    fill(x, 0, BUTTON, BUTTON, 60, 30, 34);
    SDL_SetRenderDrawColor(ren, 235, 200, 200, 255);
    SDL_RenderDrawLine(ren, x + 18, 18, W - 18, BUTTON - 18);
    SDL_RenderDrawLine(ren, W - 18, 18, x + 18, BUTTON - 18);
    /* guide list: three stripes */
    x = W - 2 * BUTTON - 4;
    fill(x, 0, BUTTON, BUTTON, 34, 40, 60);
    for (k = 0; k < 3; k++) fill(x + 16, 18 + k * 9, BUTTON - 32, 3, 200, 210, 235);
    x = W - 3 * BUTTON - 8;
    if (screen == GUIDE || screen == MENU || screen == FOUND || (screen == KEYS && finding)) {  /* sections */
        fill(x, 0, BUTTON, BUTTON, screen == MENU ? 60 : 30, screen == MENU ? 90 : 52, screen == MENU ? 70 : 44);
        for (k = 0; k < 3; k++) {
            int in = k ? 8 : 0;
            fill(x + 14 + in, 18 + k * 9, 4, 3, 200, 235, 215);
            fill(x + 22 + in, 18 + k * 9, BUTTON - 36 - in, 3, 200, 235, 215);
        }
    } else if (screen == LIST) {                        /* download: arrow onto a tray */
        fill(x, 0, BUTTON, BUTTON, 30, 52, 44);
        fill(x + 26, 12, 4, 24, 200, 235, 215);
        for (k = 0; k < 9; k++) fill(x + 19 + k, 28 + k, 18 - 2 * k, 1, 200, 235, 215);
        fill(x + 14, 42, BUTTON - 28, 3, 200, 235, 215);
        if (!access(BROWSER, X_OK)) {                   /* only with the optional browser */
            fill(W - 5 * BUTTON - 20, 0, 2 * BUTTON + 8, BUTTON, 40, 48, 92);
            label("GameFAQs", W - 4 * BUTTON - 16, 18, 1);
        }
    }
}

/* a yellow block behind every match on a line drawn at x, y */
static void highlight_words(TTF_Font *f, const char *line, const char *words, int x, int y, int h) {
    size_t length = strlen(words);
    const char *hit = line;
    if (!length) return;
    while ((hit = SDL_strcasestr(hit, words))) {
        char part[512];
        int before = 0, width = 0;
        snprintf(part, sizeof part, "%.*s", (int)(hit - line), line);
        if (*part) TTF_SizeUTF8(f, part, &before, NULL);
        snprintf(part, sizeof part, "%.*s", (int)length, hit);
        TTF_SizeUTF8(f, part, &width, NULL);
        fill(x + before, y, width, h, 150, 115, 0);
        hit += length;
    }
}

/* the lines of a guide or a list */
static void draw_lines(void) {
    SDL_Color fg = {225, 225, 215, 255};
    int list = screen == LIST || screen == RESULTS || screen == FOUND;
    int first = line_at(scroll_y), i, k, total = top[count];
    for (i = first; i < count && top[i] < scroll_y + H; i++) {
        SDL_Rect d;
        int pw, ph, y = (int)(top[i] - scroll_y);
        const char *src = list ? NULL : picture(lines[i], &pw, &ph);
        if (!list && marker(lines[i])) continue;
        if (src) {
            if (!cache[i]) {
                char file[2048];
                snprintf(file, sizeof file, "%s%s", dir, src);
                cache[i] = IMG_LoadTexture(ren, file);
                if (!cache[i]) fprintf(stderr, "picture %s: %s\n", file, SDL_GetError());
            }
            if (!cache[i]) continue;
            fit(&pw, &ph);
            d.w = pw; d.h = ph; d.x = (W - pw) / 2; d.y = y + 4;
            SDL_RenderCopy(ren, cache[i], NULL, &d);
            continue;
        }
        if (screen == LIST && origin[i] < 0) fill(0, y, W, ROW, 34, 40, 60);
        if (list) fill(0, y + ROW - 1, W, 1, 50, 50, 62);
        if (!cache[i] && *lines[i]) {
            SDL_Surface *s = TTF_RenderUTF8_Blended(list ? ui : font, lines[i], fg);
            if (s) { cache[i] = SDL_CreateTextureFromSurface(ren, s); SDL_FreeSurface(s); }
        }
        if (!cache[i]) continue;
        SDL_QueryTexture(cache[i], NULL, NULL, &d.w, &d.h);
        d.x = MARGIN;
        d.y = y + (list ? (ROW - d.h) / 2 : 0);
        if (screen == FOUND && origin[i] >= 0) highlight_words(ui, lines[i], term, d.x, d.y, d.h);
        else if (!list) highlight_words(font, lines[i], highlight, d.x, d.y, d.h);
        SDL_RenderCopy(ren, cache[i], NULL, &d);
    }
    /* keep only the textures near the visible part */
    for (k = 0; k < count; k++)
        if (cache[k] && (k < first - 200 || k > i + 200)) { SDL_DestroyTexture(cache[k]); cache[k] = NULL; }
    if (total > H) fill(W - 8, (int)(scroll_y / (total - H) * (H - BUTTON - 40)) + BUTTON, 8, 40, 130, 130, 160);
}

static int section_here(void) {
    int i, at = 0;
    for (i = 0; i < section_count; i++) if (top[section[i]] <= scroll_y + BUTTON + 4) at = i;
    return at;
}

static void chip(int x, int w, const char *text) {
    fill(x, 0, w, BUTTON, 44, 44, 56);
    label(text, x + w / 2, 18, 1);
}

static void draw_menu(void) {
    int i, at = section_here() + mark_count;
    for (i = (int)(menu_y / ROW); i < mark_count + section_count; i++) {
        int row = BUTTON + i * ROW - (int)menu_y;
        if (row >= H) break;
        if (i < mark_count) {
            char name[256];
            fill(0, row, W, ROW, 56, 48, 24);
            snprintf(name, sizeof name, "* %s", mark_name(i));
            label(name, MARGIN, row + 12, 0);
        } else {
            const char *name = lines[section[i - mark_count]];
            if (i == at) fill(0, row, W, ROW, 38, 58, 48);
            label(marker(name) ? name + 5 : name, MARGIN, row + 12, 0);
        }
        fill(0, row + ROW - 1, W, 1, 50, 50, 62);
    }
    fill(0, 0, W, BUTTON, 16, 16, 20);
    chip(0, BUTTON, "A-");
    chip(60, BUTTON, "A+");
    chip(124, 120, T("Find", "Buscar"));
    chip(248, 120, T("+ Mark", "+ Marcar"));
}

static const char *key_rows[] = {"1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm:-&"};

static void draw_keys(void) {
    int r, c;
    const char *input = finding ? term : typed;
    label(finding ? T("Find in this guide", "Buscar neste guia") : T("Search for a guide", "Procurar um guia"), MARGIN, 18, 0);
    fill(MARGIN, 90, W - 2 * MARGIN, 52, 36, 36, 46);
    {
        size_t length = strlen(input);
        char shown[128];
        snprintf(shown, sizeof shown, "%s_", input + (length > 58 ? length - 58 : 0));
        label(shown, MARGIN + 8, 106, 0);
    }
    for (r = 0; r < 4; r++)
        for (c = 0; c < 10; c++) {
            char one[2] = {key_rows[r][c], 0};
            fill(c * 64 + 2, KEY_TOP + r * KEY_H + 2, 60, KEY_H - 4, 44, 44, 56);
            label(one, c * 64 + 32, KEY_TOP + r * KEY_H + 18, 1);
        }
    r = KEY_TOP + 4 * KEY_H;
    fill(2, r + 2, 252, KEY_H - 4, 44, 44, 56);
    label(T("space", "espaço"), 128, r + 18, 1);
    fill(258, r + 2, 188, KEY_H - 4, 70, 44, 44);
    label(T("delete", "apagar"), 352, r + 18, 1);
    fill(450, r + 2, 188, KEY_H - 4, 38, 78, 56);
    label(T("search", "buscar"), 544, r + 18, 1);
}

static void draw_confirm(void) {
    label(T("Delete this guide?", "Apagar este guia?"), W / 2, 110, 1);
    label(base(found[doomed]), W / 2, 160, 1);
    fill(60, 280, 240, 80, 90, 36, 40);
    label(T("Delete", "Apagar"), 180, 310, 1);
    fill(340, 280, 240, 80, 44, 44, 56);
    label(T("Cancel", "Cancelar"), 460, 310, 1);
}

static void paint(void) {
    SDL_SetRenderDrawColor(ren, 16, 16, 20, 255);
    SDL_RenderClear(ren);
    if (screen == MENU) draw_menu();
    else if (screen == KEYS) draw_keys();
    else if (screen == CONFIRM) draw_confirm();
    else draw_lines();
    buttons();
}

/* ---------- searching and downloading ---------- */

static void status(const char *text) {
    SDL_Color fg = {225, 225, 215, 255};
    SDL_SetRenderDrawColor(ren, 16, 16, 20, 255);
    SDL_RenderClear(ren);
    SDL_Surface *s = TTF_RenderUTF8_Blended_Wrapped(ui, text, fg, W - 2 * MARGIN);
    if (s) {
        SDL_Texture *t = SDL_CreateTextureFromSurface(ren, s);
        SDL_Rect d = {MARGIN, BUTTON + 40, s->w, s->h};
        SDL_RenderCopy(ren, t, NULL, &d);
        SDL_DestroyTexture(t);
        SDL_FreeSurface(s);
    }
    label(T("Tap the X to cancel.", "Toque no X para cancelar."), MARGIN, BUTTON + 170, 0);
    fill(W - BUTTON, 0, BUTTON, BUTTON, 60, 30, 34);
    SDL_SetRenderDrawColor(ren, 235, 200, 200, 255);
    SDL_RenderDrawLine(ren, W - BUTTON + 18, 18, W - 18, BUTTON - 18);
    SDL_RenderDrawLine(ren, W - 18, 18, W - BUTTON + 18, BUTTON - 18);
    SDL_RenderPresent(ren);
}

/* Run fetch.py and follow what it reports, staying responsive to touch.
 * Fills result[] on a search; out gets a name or the path of a downloaded guide.
 * Returns 0 if cancelled, 1 when the program finished, -1 to quit the viewer. */
static int fetch(const char *mode, const char *a, const char *b, char *out, size_t size) {
    int fd[2], used = 0, over = 0, answer = 1;
    char buffer[4096];
    pid_t pid;
    message[0] = 0;
    if (pipe(fd)) return 1;
    pid = fork();
    if (pid == 0) {
        dup2(fd[1], 1);
        close(fd[0]); close(fd[1]);
        execlp("python3", "python3", "-I", HOME_DIR "/fetch.py", mode, a, b, (char *)NULL);
        _exit(127);
    }
    close(fd[1]);
    if (strcmp(mode, "name")) status(T("Connecting...", "Conectando..."));
    while (!over && pid > 0) {
        struct pollfd p = {fd[0], POLLIN, 0};
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) answer = -1, over = 1;
            else if (e.type == SDL_FINGERUP && e.tfinger.x * W > W - BUTTON && e.tfinger.y * H < BUTTON)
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
                if (line[0] == 'P') status(text);
                else if (line[0] == 'E') snprintf(message, sizeof message, "%s", text);
                else if (line[0] == 'G' && out) snprintf(out, size, "%s", text);
                else if (line[0] == 'R' && result_count < RESULTS_MAX) {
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

static void show_results(void) {
    int i;
    clear();
    screen = RESULTS;
    scroll_y = 0;
    for (i = 0; i < result_count; i++) add_line(result[i].label, i);
    if (!result_count) {
        add_line((char *)(*message ? message : T("Nothing found.", "Nada encontrado.")), 0);
        add_line((char *)T("Tap here to try another name.", "Toque aqui para tentar outro nome."), 0);
    }
    finish();
    layout();
}

static void open_keys(void) {
    const char *game = SDL_getenv("RGDS_GAME");
    if (!*typed && game && *game && fetch("name", game, "", typed, sizeof typed) < 0) quit = 1;
    finding = 0;
    screen = KEYS;
}

/* ---------- touch ---------- */

static void set_size(int step) {
    int at = reading_line(), next = size_index + step;
    FILE *fp;
    if (next < 0 || next >= (int)(sizeof sizes / sizeof *sizes)) return;
    size_index = next;
    TTF_CloseFont(font);
    if (!(font = TTF_OpenFont(FONT, sizes[size_index]))) exit(1);
    line_height = TTF_FontLineSkip(font);
    TTF_SizeUTF8(font, "M", &char_width, NULL);
    reflow(at);
    if ((fp = fopen(size_file(), "w"))) { fprintf(fp, "%d\n", size_index); fclose(fp); }
}

static void open_menu(void) {
    screen = MENU;
    menu_y = (float)((mark_count + section_here() - 3) * ROW);
    if (menu_y > BUTTON + (mark_count + section_count) * ROW - H) menu_y = (float)(BUTTON + (mark_count + section_count) * ROW - H);
    if (menu_y < 0) menu_y = 0;
}

/* a touch that did not move; held is how long it lasted */
static void tap(int x, int y, Uint32 held) {
    int top_button = y < BUTTON ? (x > W - BUTTON ? 1 : x > W - 2 * BUTTON - 4 ? 2 :
                                   x > W - 3 * BUTTON - 8 ? 3 : 0) : 0;
    if (top_button == 1) { quit = 1; return; }
    if (top_button == 2) { save_place(); show_list(); return; }
    switch (screen) {
    case GUIDE:
        if (top_button == 3) open_menu();
        break;
    case MENU:
        if (top_button == 3) screen = GUIDE;
        else if (y < BUTTON) {
            if (x < 58) { set_size(-1); open_menu(); }
            else if (x < 120) { set_size(1); open_menu(); }
            else if (x < 246) { save_place(); finding = 1; screen = KEYS; }
            else if (x < 372) { add_mark(); open_menu(); menu_y = 0; }
        } else {
            int row = (int)((y - BUTTON + menu_y) / ROW);
            if (row >= 0 && row < mark_count) {
                if (held >= HOLD_MS) {                  /* hold a bookmark to remove it */
                    memmove(marks + row, marks + row + 1, (--mark_count - row) * sizeof *marks);
                    save_marks();
                } else jump(marks[row], NULL);
            } else if (row >= mark_count && row < mark_count + section_count) {
                scroll_y = (float)(top[section[row - mark_count]] - BUTTON); screen = GUIDE; highlight[0] = 0;
            }
        }
        break;
    case FOUND: {
        if (top_button == 3) { jump(saved_place(current), NULL); break; }
        int row = (int)((y + scroll_y - BUTTON) / ROW);
        if (y + scroll_y < BUTTON || row >= count) break;
        if (origin[row] < 0) { jump(saved_place(current), NULL); finding = 1; screen = KEYS; }
        else jump(origin[row], term);
        break;
    }
    case LIST: {
        if (top_button == 3) { typed[0] = 0; open_keys(); break; }
        if (y < BUTTON && x > W - 5 * BUTTON - 20 && x <= W - 3 * BUTTON - 12 && !access(BROWSER, X_OK)) {
            /* the browser takes over the bottom screen and starts us again when closed */
            if (fork() == 0) {
                setsid();
                execl("/bin/bash", "bash", "/storage/rgds-browser/browser.sh", (char *)NULL);
                _exit(127);
            }
            quit = 1;
            break;
        }
        int row = (int)((y + scroll_y - BUTTON) / ROW);
        if (y + scroll_y < BUTTON || row >= count || (row = origin[row]) < 0) break;
        if (held >= HOLD_MS) { doomed = row; screen = CONFIRM; }
        else if (!open_guide(found[row])) status(T("Could not open that guide.", "Não foi possível abrir o guia."));
        break;
    }
    case CONFIRM:
        if (y >= 280 && y < 360 && x >= 60 && x < 300) { delete_guide(found[doomed]); show_list(); }
        else if (y >= 280 && y < 360 && x >= 340 && x < 580) show_list();
        break;
    case RESULTS: {
        int row = (int)((y + scroll_y - BUTTON) / ROW), done;
        char path[2048] = "";
        if (!result_count) { open_keys(); break; }
        if (row < 0 || row >= result_count) break;
        done = fetch("get", result[row].url, result[row].title, path, sizeof path);
        if (done < 0) quit = 1;
        else if (done && !(*path && open_guide(path))) { result_count = 0; show_results(); }
        break;
    }
    case KEYS: {
        char *input = finding ? term : typed;
        size_t n = strlen(input);
        int r = (y - KEY_TOP) / KEY_H;
        if (finding && top_button == 3) { screen = GUIDE; break; }
        if (y < KEY_TOP) break;
        if (r < 4) {
            if (n + 1 < sizeof typed && x / 64 < 10) { input[n] = key_rows[r][x / 64]; input[n + 1] = 0; }
        } else if (r == 4 && x < 256) {
            if (n && n + 1 < sizeof typed) { input[n] = ' '; input[n + 1] = 0; }
        } else if (r == 4 && x < 448) {
            if (n) {                                    /* a whole UTF-8 character */
                do n--; while (n && (input[n] & 0xC0) == 0x80);
                input[n] = 0;
            }
        } else if (r == 4 && n) {
            if (finding) { show_found(); break; }
            result_count = 0;
            int done = fetch("search", typed, "", NULL, 0);
            if (done < 0) quit = 1;
            else if (done) show_results();
        }
        break;
    }
    }
}

/* For checking the screens without a finger: RGDS_TEST="x,y,ms;..." are taps,
 * and the screen is saved to RGDS_SHOT after them. */
static void self_test(const char *taps) {
    int x, y, ms, n;
    const char *shot = SDL_getenv("RGDS_SHOT");
    while (sscanf(taps, "%d,%d,%d%n", &x, &y, &ms, &n) == 3) {
        paint();
        tap(x, y, (Uint32)ms);
        taps += n;
        if (*taps == ';') taps++;
    }
    paint();
    if (shot) {
        SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
        if (s && !SDL_RenderReadPixels(ren, NULL, s->format->format, s->pixels, s->pitch)) IMG_SavePNG(s, shot);
        SDL_FreeSurface(s);
    }
}

int main(int argc, char **argv) {
    int display = -1, i, dirty = 1, dragging = 0;
    float vel = 0, moved = 0, max, *scroll;
    Uint32 down = 0, last_move = 0;
    const char *lang = SDL_getenv("RGDS_LANG"), *test = SDL_getenv("RGDS_TEST");

    portuguese = lang && !strncmp(lang, "pt", 2);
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
    ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : NULL;
    ui = TTF_OpenFont(FONT, 16);
    if (!ren || !ui) { fprintf(stderr, "%s\n", SDL_GetError()); return 1; }
    use_size();
    SDL_GetRendererOutputSize(ren, &W, &H);

    if (argc < 2 || !open_guide(argv[1])) show_list();
    if (test) { self_test(test); quit = 1; }

    while (!quit) {
        SDL_Event e;
        int got;
        scroll = screen == MENU ? &menu_y : &scroll_y;
        max = screen == MENU ? (float)(BUTTON + (mark_count + section_count) * ROW - H) :
              screen == KEYS || screen == CONFIRM ? *scroll : (float)(top[count] - H);
        if (max < 0) max = 0;
        if (*scroll < 0) { *scroll = 0; vel = 0; }
        if (*scroll > max) { *scroll = max; vel = 0; }
        if (dirty) { paint(); SDL_RenderPresent(ren); dirty = 0; }
        /* sleep until something happens, unless a flick is still coasting */
        got = vel != 0 ? SDL_WaitEventTimeout(&e, 16) : SDL_WaitEvent(&e);
        if (!got) {
            if (vel != 0) { *scroll += vel; vel *= 0.94f; if (SDL_fabsf(vel) < 0.5f) vel = 0; dirty = 1; }
            continue;
        }
        do {
            if (e.type == SDL_QUIT) quit = 1;
            else if (e.type == SDL_WINDOWEVENT) { SDL_GetRendererOutputSize(ren, &W, &H); dirty = 1; }
            else if (e.type == SDL_FINGERDOWN) {
                vel = 0; moved = 0; down = e.tfinger.timestamp;
                dragging = screen == GUIDE && e.tfinger.x * W > W - 40 && e.tfinger.y * H > BUTTON;
            } else if (e.type == SDL_FINGERMOTION && dragging) {
                float part = (e.tfinger.y * H - BUTTON - 20) / (H - BUTTON - 40);
                scroll_y = part * (top[count] - H); moved = 100; dirty = 1;
            } else if (e.type == SDL_FINGERMOTION && screen != KEYS && screen != CONFIRM) {
                float d = -e.tfinger.dy * H;
                *scroll += d; vel = d; moved += SDL_fabsf(d); last_move = e.tfinger.timestamp; dirty = 1;
            } else if (e.type == SDL_FINGERUP) {
                if (dragging) { dragging = 0; vel = 0; }
                else if (moved >= 10) { if (e.tfinger.timestamp - last_move > 60) vel = 0; }
                else {
                    vel = 0;
                    tap((int)(e.tfinger.x * W), (int)(e.tfinger.y * H), e.tfinger.timestamp - down);
                    dirty = 1;
                }
            }
        } while (!quit && SDL_PollEvent(&e));
    }
    if (!test) save_place();
    SDL_Quit();
    return 0;
}
