#define SDL_MAIN_HANDLED 1
#include <SDL3/SDL.h>
#include "ui.h"
#include "app_libc.h"

#define MAX_LINES 32
#define LINE_W 100
#define TERM_W 620
#define TERM_H 400

static char lines[MAX_LINES][LINE_W];
static int line_count;
static char input[LINE_W];
static int input_len;

static void app_exit(void)
{
    __asm__ volatile ("int $0x80" : : "a"(0L), "D"(0L), "S"(0L), "d"(0L), "c"(0L));
    for (;;) { }
}

static void push(const char *s)
{
    if (line_count == MAX_LINES) {
        for (int i = 1; i < MAX_LINES; i++) {
            for (int k = 0; k < LINE_W; k++) lines[i - 1][k] = lines[i][k];
        }
        line_count--;
    }
    int i = 0;
    while (s[i] && i < LINE_W - 1) { lines[line_count][i] = s[i]; i++; }
    lines[line_count][i] = '\0';
    if (line_count < MAX_LINES) line_count++;
}

static void push_num(const char *label, unsigned long v)
{
    char t[LINE_W];
    char d[20];
    int n = 0;
    if (v == 0) d[n++] = '0';
    while (v && n < 19) { d[n++] = (char)('0' + (v % 10)); v /= 10; }
    int p = 0;
    while (label[p] && p < 40) { t[p] = label[p]; p++; }
    while (n > 0) t[p++] = d[--n];
    t[p] = '\0';
    push(t);
}

static dir_entry_t ents[64];

static void cmd_ls(void)
{
    int n = file_list(ents, 64);
    if (n <= 0) { push("(empty)"); return; }
    for (int i = 0; i < n && i < 24; i++) {
        char t[LINE_W];
        int p = 0;
        for (int k = 0; ents[i].name[k] && k < 12; k++) t[p++] = ents[i].name[k];
        while (p < 22) t[p++] = ' ';
        unsigned long sz = ents[i].size;
        char d[20];
        int q = 0;
        if (sz == 0) d[q++] = '0';
        while (sz && q < 19) { d[q++] = (char)('0' + (sz % 10)); sz /= 10; }
        t[p++] = ' ';
        while (q > 0) t[p++] = d[--q];
        t[p] = '\0';
        push(t);
    }
}

static void cmd_cat(const char *name)
{
    static char buf[2048];
    int n = file_read(name, buf, sizeof(buf) - 1);
    if (n < 0) { push("no such file"); return; }
    buf[n] = '\0';
    int start = 0;
    for (int i = 0; i <= n; i++) {
        if (buf[i] == '\n' || buf[i] == '\0' || i - start >= LINE_W - 1) {
            char t[LINE_W];
            int k = 0;
            for (int j = start; j < i && k < LINE_W - 1; j++) t[k++] = buf[j];
            t[k] = '\0';
            push(t);
            start = i + 1;
        }
    }
}

static void run_cmd(const char *cmd)
{
    char head[16];
    int i = 0;
    while (cmd[i] && cmd[i] != ' ' && i < 15) { head[i] = cmd[i]; i++; }
    head[i] = '\0';
    const char *rest = cmd[i] == ' ' ? cmd + i + 1 : "";

    if (head[0] == '\0') return;
    if (!SDL_strcmp(head, "help")) {
        push("commands: help ls cat mem ver clear echo exit");
    } else if (!SDL_strcmp(head, "ls")) {
        cmd_ls();
    } else if (!SDL_strcmp(head, "cat")) {
        cmd_cat(rest);
    } else if (!SDL_strcmp(head, "mem")) {
        sysinfo_t si;
        sys_sysinfo(&si);
        push_num("total kb ", si.mem_total_kb);
        push_num("free  kb ", si.mem_free_kb);
        push_num("used  kb ", si.mem_used_kb);
        push_num("heap  kb ", si.heap_free_kb);
    } else if (!SDL_strcmp(head, "ver")) {
        push("LuminaOS 0.7.7 x86_64 hybrid kernel");
    } else if (!SDL_strcmp(head, "clear")) {
        line_count = 0;
    } else if (!SDL_strcmp(head, "echo")) {
        push(rest);
    } else if (!SDL_strcmp(head, "exit")) {
        app_exit();
    } else {
        push("unknown command");
    }
}

static void render(ui_t *u)
{
    ui_fill(u, 0, 0, u->w, u->h, UI_BG);
    ui_fill(u, 0, 0, u->w, 34, UI_PANEL_HI);
    ui_border(u, 0, 0, u->w, u->h, UI_BORDER);
    ui_text(u, 12, 9, "Lumina Terminal", UI_TEXT, 1);
    ui_text(u, u->w - 96, 9, "SDL3 edition", UI_ACCENT, 1);

    int y = 48;
    for (int i = 0; i < line_count; i++) {
        ui_text(u, 14, y, lines[i], UI_TEXT_DIM, 1);
        y += 16;
    }

    ui_text(u, 14, u->h - 28, "lumina>", UI_ACCENT, 1);
    ui_text(u, 14 + 7 * 8 + 6, u->h - 28, input, UI_TEXT, 1);
    ui_fill(u, 14 + 7 * 8 + 10 + input_len * 8, u->h - 26, 7, 12, UI_ACCENT);
}

void _start(void)
{
    ui_t ui;
    if (!ui_open(&ui, "Terminal", TERM_W, TERM_H))
        app_exit();

    push("Lumina Terminal - SDL3");
    push("type help for commands");

    render(&ui);
    ui_present(&ui);

    for (;;) {
        int dirty = 0;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT)
                app_exit();
            if (e.type == SDL_EVENT_KEY_DOWN) {
                SDL_Keycode k = e.key.key;
                if (k == SDLK_ESCAPE) {
                    app_exit();
                } else if (k == SDLK_BACKSPACE) {
                    if (input_len > 0) input[--input_len] = '\0';
                    dirty = 1;
                } else if (k == SDLK_RETURN) {
                    char t[LINE_W + 10];
                    int p = 0;
                    const char *pr = "lumina> ";
                    while (pr[p]) { t[p] = pr[p]; p++; }
                    for (int j = 0; j < input_len; j++) t[p++] = input[j];
                    t[p] = '\0';
                    push(t);
                    run_cmd(input);
                    input_len = 0;
                    input[0] = '\0';
                    dirty = 1;
                } else if (k >= 32 && k < 127) {
                    if (input_len < LINE_W - 2) { input[input_len++] = (char)k; input[input_len] = '\0'; }
                    dirty = 1;
                }
            }
        }
        if (dirty) {
            render(&ui);
            ui_present(&ui);
        }
        SDL_Delay(20);
    }
}
