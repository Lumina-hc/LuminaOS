#define SDL_MAIN_HANDLED 1
#include <SDL3/SDL.h>
#include "ui.h"
#include "app_libc.h"

#define SCR_W 960
#define SCR_H 540
#define PW 640
#define PH 420

#define SYSCALL_SCREEN_W 8
#define SYSCALL_SCREEN_H 9
#define SYSCALL_MOUSE_X 12
#define SYSCALL_MOUSE_Y 13
#define SYSCALL_MOUSE_L 14
#define SYSCALL_RTC 51
#define SYSCALL_SESSION 52
#define SYSCALL_AUTH 53
#define SYSCALL_CONF 54

typedef struct {
    int minutes;
    const char *en;
    const char *zh;
} tz_t;

static const tz_t tzs[] = {
    { -480, "Los Angeles", "洛杉矶" },
    { -300, "New York", "纽约" },
    {    0, "London", "伦敦" },
    {   60, "Berlin", "柏林" },
    {  180, "Moscow", "莫斯科" },
    {  330, "New Delhi", "新德里" },
    {  480, "Beijing", "北京" },
    {  540, "Tokyo", "东京" },
    {  600, "Sydney", "悉尼" },
    {  420, "Bangkok", "曼谷" }
};

#define TZ_COUNT ((int)(sizeof(tzs) / sizeof(tzs[0])))

static ui_t ui;
static int page;
static int lang;
static int tz_sel;
static char user[17];
static char pass[17];
static int user_len;
static int pass_len;
static int focus;
static int hover;
static const char *err;
static int created;

static void app_exit(void)
{
    __asm__ volatile ("int $0x80" : : "a"(0L), "D"(0L), "S"(0L), "d"(0L), "c"(0L));
    for (;;) { }
}

static Uint32 mix(Uint32 a, Uint32 b, int t)
{
    int ar = (a >> 16) & 0xFF, ag = (a >> 8) & 0xFF, ab = a & 0xFF;
    int br = (b >> 16) & 0xFF, bg = (b >> 8) & 0xFF, bb = b & 0xFF;
    int r = ar + (br - ar) * t / 100;
    int g = ag + (bg - ag) * t / 100;
    int bl = ab + (bb - ab) * t / 100;
    return (Uint32)((r << 16) | (g << 8) | bl);
}

static const char *tx(const char *en, const char *zh)
{
    (void)zh;
    return en;
}

static void backdrop(void)
{
    Uint32 top = 0x0014203C;
    Uint32 bot = 0x000C1526;
    for (int y = 0; y < SCR_H; y++)
        ui_fill(&ui, 0, y, SCR_W, 1, mix(top, bot, y * 100 / SCR_H));

    int cx = SCR_W - 170, cy = 128, r = 118;
    Uint32 rim = 0x001A2742;
    Uint32 core = 0x002C5480;
    for (int y = -r; y <= r; y += 2) {
        int span = r * r - y * y;
        if (span <= 0) continue;
        int half = 0;
        while ((half + 1) * (half + 1) <= span) half++;
        Uint32 c = mix(rim, core, half * 100 / r);
        ui_fill(&ui, cx - half, cy + y, half * 2, 2, c);
    }
}

static int panel_x(void) { return (SCR_W - PW) / 2; }
static int panel_y(void) { return (SCR_H - PH) / 2; }
static int nav_y(void) { return panel_y() + PH - 56; }
static int back_x(void) { return panel_x() + 36; }
static int next_x(void) { return panel_x() + PW - 36 - 140; }
static int skip_x(void) { return next_x() - 130; }

static const char *page_title(void)
{
    if (page == 0) return "Welcome";
    if (page == 1) return "Time zone";
    if (page == 2) return "Your account";
    return "Ready";
}

static const char *page_sub(void)
{
    if (page == 0) return tx("Let's set up LuminaOS for you.", "几步之后就能开始使用。");
    if (page == 1) return tx("Choose your local time zone.", "选择本地时区。");
    if (page == 2) return tx("Create the account you sign in with.", "创建登录账号，也可以先跳过。");
    return tx("Everything is set. Have fun.", "全部就绪，开始使用。");
}

static void clock_text(char *out, int minutes)
{
    unsigned long v = (unsigned long)syscall5((long)SYSCALL_RTC, 0L, 0L, 0L, 0L);
    int hh = (int)((v >> 16) & 0xFF);
    int mm = (int)((v >> 8) & 0xFF);
    int total = hh * 60 + mm + minutes;
    while (total < 0) total += 1440;
    total %= 1440;
    hh = total / 60;
    mm = total % 60;
    out[0] = (char)('0' + hh / 10);
    out[1] = (char)('0' + hh % 10);
    out[2] = ':';
    out[3] = (char)('0' + mm / 10);
    out[4] = (char)('0' + mm % 10);
    out[5] = '\0';
}

static void draw_header(void)
{
    int px = panel_x(), py = panel_y();
    ui_text(&ui, px + 36, py + 26, page_title(), UI_TEXT, 1);
    ui_text(&ui, px + 36, py + 52, page_sub(), UI_TEXT_DIM, 1);
    ui_fill(&ui, px + 36, py + 78, PW - 72, 1, 0x002A3547);

    char step[24];
    int n = 0;
    step[n++] = 'S'; step[n++] = 't'; step[n++] = 'e'; step[n++] = 'p';
    step[n++] = ' ';
    step[n++] = (char)('1' + page);
    step[n++] = ' '; step[n++] = 'o'; step[n++] = 'f'; step[n++] = ' ';
    step[n++] = '4';
    step[n] = '\0';
    ui_text_half(&ui, px + PW - 36 - ui_text_w_half(step), py + 32, step, UI_TEXT_DIM);
}

static void draw_page_welcome(void)
{
    int px = panel_x(), py = panel_y();
    int lg = 72;
    int lx = px + (PW - lg) / 2;
    ui_fill(&ui, lx, py + 108, lg, lg, UI_ACCENT);
    ui_fill(&ui, lx + 16, py + 132, 40, 3, 0x00FFFFFF);
    ui_fill(&ui, lx + 16, py + 142, 26, 3, 0x00FFFFFF);

    ui_text(&ui, px + (PW - ui_text_w("LuminaOS", 1)) / 2, py + 200, "LuminaOS", UI_TEXT, 1);
    ui_text(&ui, px + (PW - ui_text_w("version 0.7.6", 1)) / 2, py + 226,
            "version 0.7.6", UI_TEXT_DIM, 1);
    const char *tour = tx("A few quick steps, then you are in.",
                          "三步设置，几乎不用打字。");
    ui_text(&ui, px + (PW - ui_text_w(tour, 1)) / 2, py + 256, tour, UI_TEXT_DIM, 1);
}

static void draw_page_timezone(void)
{
    int px = panel_x(), py = panel_y();
    int cw = 282, ch = 44, gx = 14, gy = 8;
    int x0 = px + (PW - cw * 2 - gx) / 2;
    int y0 = py + 96;

    for (int i = 0; i < TZ_COUNT; i++) {
        int x = x0 + (i % 2) * (cw + gx);
        int y = y0 + (i / 2) * (ch + gy);
        int on = tz_sel == i;
        ui_fill(&ui, x, y, cw, ch, on ? 0x001E2B45 : 0x00161D2B);
        ui_border(&ui, x, y, cw, ch, on ? UI_ACCENT : 0x002A3547);

        ui_text(&ui, x + 12, y + 6, tx(tzs[i].en, tzs[i].zh), UI_TEXT, 1);
        char off[12];
        int minutes = tzs[i].minutes;
        int neg = minutes < 0;
        if (neg) minutes = -minutes;
        int oh = minutes / 60;
        int n = 0;
        off[n++] = 'U'; off[n++] = 'T'; off[n++] = 'C';
        off[n++] = neg ? '-' : '+';
        if (oh >= 10)
            off[n++] = (char)('0' + oh / 10);
        off[n++] = (char)('0' + oh % 10);
        off[n++] = ':';
        off[n++] = (char)('0' + (minutes % 60) / 10);
        off[n++] = (char)('0' + (minutes % 60) % 10);
        off[n] = '\0';
        ui_text_half(&ui, x + 12, y + 26, off, UI_TEXT_DIM);

        char clk[8];
        clock_text(clk, tzs[i].minutes);
        ui_text_half(&ui, x + cw - 12 - ui_text_w_half(clk), y + 16, clk, UI_TEXT_DIM);
    }
}

static void draw_page_account(void)
{
    int px = panel_x(), py = panel_y();
    int bw = 340;
    int bx = px + (PW - bw) / 2;

    ui_text(&ui, bx, py + 90, tx("User", "用户名"), UI_TEXT_DIM, 1);
    ui_text(&ui, bx, py + 150, tx("Password", "密码"), UI_TEXT_DIM, 1);
    ui_field(&ui, bx, py + 110, bw, 30, user, 0, focus == 0);
    ui_field(&ui, bx, py + 170, bw, 30, pass, 1, focus == 1);

    if (err)
        ui_text(&ui, bx, py + 206, err, 0x00FF6B6B, 1);
    else
        ui_text(&ui, bx, py + 206, "Letters, digits and _ only.", UI_TEXT_DIM, 1);
}

static void draw_page_ready(void)
{
    int px = panel_x(), py = panel_y();
    int lx = px + 100;
    int vx = px + 240;

    ui_text(&ui, lx, py + 110, tx("Time zone", "时区"), UI_TEXT_DIM, 1);
    ui_text(&ui, vx, py + 110, tx(tzs[tz_sel].en, tzs[tz_sel].zh), UI_TEXT, 1);

    ui_text(&ui, lx, py + 146, tx("Account", "账号"), UI_TEXT_DIM, 1);
    ui_text(&ui, vx, py + 146, created ? user : tx("guest", "访客"), UI_TEXT, 1);

    ui_fill(&ui, px + 100, py + 176, PW - 200, 1, 0x002A3547);
    ui_text_half(&ui, px + 100, py + 198,
                 tx("You can create accounts later in Settings.",
                    "之后也可以在设置里创建账号。"),
                 UI_TEXT_DIM);
}

static void paint(void)
{
    backdrop();

    int px = panel_x(), py = panel_y();
    ui_fill(&ui, px, py, PW, PH, 0x00101823);
    ui_border(&ui, px, py, PW, PH, 0x002A3547);
    ui_fill(&ui, px, py, PW, 3, UI_ACCENT);

    draw_header();

    if (page == 0) draw_page_welcome();
    else if (page == 1) draw_page_timezone();
    else if (page == 2) draw_page_account();
    else draw_page_ready();

    if (page > 0)
        ui_small_button(&ui, back_x(), nav_y(), 110, 34, tx("Back", "上一步"), 0, hover == 10);

    if (page == 3)
        ui_small_button(&ui, next_x(), nav_y(), 140, 34, tx("Start", "开始"), 1, hover == 11);
    else if (page == 2) {
        ui_small_button(&ui, skip_x(), nav_y(), 130, 34, tx("Skip", "跳过"), 0, hover == 12);
        ui_small_button(&ui, next_x(), nav_y(), 140, 34, tx("Create", "创建"), 1, hover == 11);
    } else
        ui_small_button(&ui, next_x(), nav_y(), 140, 34, tx("Next", "下一步"), 1, hover == 11);

    ui_present(&ui);
}

static void start_shell(void)
{
    syscall5((long)SYSCALL_CONF, 2L, (long)lang, 0L, 0L);
    syscall5((long)SYSCALL_CONF, 3L, (long)tzs[tz_sel].minutes, 0L, 0L);
    syscall5((long)SYSCALL_CONF, 4L, 0L, 0L, 0L);
    syscall5((long)SYSCALL_SESSION, 3L, 0L, 0L, 0L);
    app_exit();
}

static void step(int dir)
{
    err = 0;
    if (dir < 0) {
        if (page > 0) page--;
        return;
    }
    if (page == 2) {
        if (user_len && pass_len) {
            long r = syscall5((long)SYSCALL_AUTH, 2L, (long)user, (long)pass, 0L);
            if (r != 0) {
                if (r == -1) err = tx("Use letters, digits and _", "只允许字母、数字和下划线");
                else if (r == -2) err = tx("That user already exists", "用户名已存在");
                else if (r == -3) err = tx("User database is full", "用户表已满");
                else err = tx("Could not save the account", "保存账号失败");
                return;
            }
            created = 1;
        }
        page = 3;
        return;
    }
    if (page == 3) {
        start_shell();
        return;
    }
    page++;
}

void _start(void)
{
    if (!ui_open(&ui, "@bg", SCR_W, SCR_H))
        app_exit();

    lang = (int)syscall5((long)SYSCALL_CONF, 1L, 0L, 0L, 0L);
    if (lang != 1) lang = 0;
    tz_sel = 6;
    page = 0;

    int prev_click = 0;
    paint();

    for (;;) {
        int dirty = 0;
        int gw = (int)syscall5((long)SYSCALL_SCREEN_W, 0L, 0L, 0L, 0L);
        int gh = (int)syscall5((long)SYSCALL_SCREEN_H, 0L, 0L, 0L, 0L);
        int mx = (int)syscall5((long)SYSCALL_MOUSE_X, 0L, 0L, 0L, 0L);
        int my = (int)syscall5((long)SYSCALL_MOUSE_Y, 0L, 0L, 0L, 0L);
        if (gw > 0 && gh > 0) {
            mx = mx * SCR_W / gw;
            my = my * SCR_H / gh;
        }

        int h = -1;
        int px = panel_x(), py = panel_y();
        if (page > 0 && ui_hit(mx, my, back_x(), nav_y(), 110, 34)) h = 10;
        if (page == 3 && ui_hit(mx, my, next_x(), nav_y(), 140, 34)) h = 11;
        else if (page == 2 && ui_hit(mx, my, skip_x(), nav_y(), 130, 34)) h = 12;
        else if (page < 3 && ui_hit(mx, my, next_x(), nav_y(), 140, 34)) h = 11;

        if (page == 1) {
            int cw = 282, ch = 44, gx = 14, gy = 8;
            int x0 = px + (PW - cw * 2 - gx) / 2;
            int y0 = py + 96;
            for (int i = 0; i < TZ_COUNT; i++)
                if (ui_hit(mx, my, x0 + (i % 2) * (cw + gx), y0 + (i / 2) * (ch + gy), cw, ch))
                    h = 20 + i;
        }
        if (page == 2) {
            int bw = 340;
            int bx = px + (PW - bw) / 2;
            if (ui_hit(mx, my, bx, py + 110, bw, 30)) h = 15;
            if (ui_hit(mx, my, bx, py + 170, bw, 30)) h = 16;
        }
        if (h != hover) { hover = h; dirty = 1; }

        int click = (int)syscall5((long)SYSCALL_MOUSE_L, 0L, 0L, 0L, 0L);
        if (click && !prev_click) {
            if (hover == 10) { step(-1); dirty = 1; }
            else if (hover == 11) { step(1); dirty = 1; }
            else if (hover == 12) { page = 3; err = 0; dirty = 1; }
            else if (hover >= 20 && hover < 20 + TZ_COUNT) { tz_sel = hover - 20; dirty = 1; }
            else if (hover == 15) { focus = 0; dirty = 1; }
            else if (hover == 16) { focus = 1; dirty = 1; }
        }
        prev_click = click;

        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type != SDL_EVENT_KEY_DOWN)
                continue;
            int k = (int)e.key.key;
            dirty = 1;
            if (k == 27) { step(-1); continue; }
            if (k == 10 || k == 13) { step(1); continue; }
            if (page == 1) {
                if (k == 'w' || k == 'W') tz_sel = (tz_sel + TZ_COUNT - 2) % TZ_COUNT;
                if (k == 's' || k == 'S') tz_sel = (tz_sel + 2) % TZ_COUNT;
                if (k == 'a' || k == 'A') tz_sel = (tz_sel + TZ_COUNT - 1) % TZ_COUNT;
                if (k == 'd' || k == 'D') tz_sel = (tz_sel + 1) % TZ_COUNT;
                continue;
            }
            if (page == 2) {
                if (k == 9) { focus = focus ? 0 : 1; continue; }
                if (k == 8) {
                    if (focus == 0) { if (user_len) user[--user_len] = '\0'; }
                    else { if (pass_len) pass[--pass_len] = '\0'; }
                    err = 0;
                    continue;
                }
                if (k >= 32 && k < 127) {
                    if (focus == 0) {
                        if (user_len < 16) { user[user_len++] = (char)k; user[user_len] = '\0'; }
                    } else {
                        if (pass_len < 16) { pass[pass_len++] = (char)k; pass[pass_len] = '\0'; }
                    }
                    err = 0;
                }
            }
        }

        if (dirty)
            paint();
        SDL_Delay(20);
    }
}
