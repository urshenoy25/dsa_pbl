/* isatty, fileno and nanosleep are POSIX, and strict C11 hides them. */
#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#endif

#include "ui.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#define is_terminal() _isatty(_fileno(stdout))
#else
#include <time.h>
#include <unistd.h>
#define is_terminal() isatty(fileno(stdout))
#endif

static int fancy = 0;

const char *UI_RESET = "", *UI_BOLD = "", *UI_DIM = "";
const char *UI_RED = "", *UI_GREEN = "", *UI_YELLOW = "";
const char *UI_BLUE = "", *UI_CYAN = "", *UI_GREY = "";

void ui_init(void) {
    fancy = is_terminal() && getenv("NO_COLOR") == NULL;

#ifdef _WIN32
    if (fancy) {
        /* Older consoles print escape codes literally unless this is on,
         * and show box characters as mojibake unless the code page is UTF-8. */
        HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD mode = 0;
        if (GetConsoleMode(out, &mode))
            SetConsoleMode(out, mode | 0x0004 /* VIRTUAL_TERMINAL_PROCESSING */);
        SetConsoleOutputCP(65001 /* UTF-8 */);
    }
#endif

    if (!fancy) return;
    UI_RESET  = "\033[0m";
    UI_BOLD   = "\033[1m";
    UI_DIM    = "\033[2m";
    UI_RED    = "\033[31m";
    UI_GREEN  = "\033[32m";
    UI_YELLOW = "\033[33m";
    UI_BLUE   = "\033[34m";
    UI_CYAN   = "\033[36m";
    UI_GREY   = "\033[90m";
}

int ui_fancy(void) {
    return fancy;
}

void ui_sleep_ms(int ms) {
    if (!fancy) return;
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec t;
    t.tv_sec = ms / 1000;
    t.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&t, NULL);
#endif
}

void ui_clear(void) {
    if (fancy) printf("\033[2J\033[H");
    else printf("\n");
}

/* Repeat a string n times. */
static void repeat(const char *s, int n) {
    for (int i = 0; i < n; i++) fputs(s, stdout);
}

#define BOX_W 62

void ui_banner(const char *title, const char *subtitle) {
    const char *tl = fancy ? "╭" : "+", *tr = fancy ? "╮" : "+";
    const char *bl = fancy ? "╰" : "+", *br = fancy ? "╯" : "+";
    const char *h  = fancy ? "─" : "-", *v = fancy ? "│" : "|";

    printf("%s%s", UI_CYAN, tl);
    repeat(h, BOX_W);
    printf("%s%s\n", tr, UI_RESET);

    printf("%s%s%s  %s%-*s%s%s%s\n", UI_CYAN, v, UI_RESET, UI_BOLD,
           BOX_W - 2, title, UI_RESET, UI_CYAN, v);
    if (subtitle && *subtitle)
        printf("%s%s%s  %s%-*s%s%s%s\n", UI_CYAN, v, UI_RESET, UI_GREY,
               BOX_W - 2, subtitle, UI_RESET, UI_CYAN, v);

    printf("%s%s", UI_CYAN, bl);
    repeat(h, BOX_W);
    printf("%s%s\n", br, UI_RESET);
}

void ui_rule(const char *caption) {
    const char *h = fancy ? "─" : "-";
    if (caption && *caption) {
        printf("\n%s%s", UI_GREY, h);
        repeat(h, 1);
        printf(" %s%s%s %s", UI_BOLD, caption, UI_RESET, UI_GREY);
        int used = (int)strlen(caption) + 5;
        repeat(h, used < BOX_W ? BOX_W - used : 2);
        printf("%s\n", UI_RESET);
    } else {
        printf("%s", UI_GREY);
        repeat(h, BOX_W);
        printf("%s\n", UI_RESET);
    }
}

void ui_heading(const char *text) {
    printf("\n%s%s%s\n", UI_BOLD, text, UI_RESET);
}

void ui_badge(const char *text, const char *colour) {
    printf("%s%s[ %s ]%s", colour, UI_BOLD, text, UI_RESET);
}

void ui_key_value(const char *key, const char *fmt, ...) {
    printf("  %s%-14s%s ", UI_GREY, key, UI_RESET);
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    printf("\n");
}

void ui_note(const char *fmt, ...) {
    printf("  %s", UI_GREY);
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    printf("%s\n", UI_RESET);
}

void ui_error(const char *fmt, ...) {
    printf("  %s%s", UI_RED, fancy ? "✗ " : "x ");
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    printf("%s\n", UI_RESET);
}

/* ---- spinner ----------------------------------------------------------- */

static const char *FRAMES_FANCY[] = {"⠋", "⠙", "⠹", "⠸",
                                     "⠼", "⠴", "⠦", "⠧",
                                     "⠇", "⠏"};
static const char *FRAMES_PLAIN[] = {"|", "/", "-", "\\"};
static int spin_frame = 0;
static char spin_label[80];

/* Progress indicators are transient feedback for a person watching, so
 * they print nothing at all when the output is going into a file. */
void ui_spin(const char *label) {
    if (!fancy) return;
    spin_frame = 0;
    snprintf(spin_label, sizeof(spin_label), "%s", label);
    printf("  %s%s%s %s", UI_CYAN, FRAMES_FANCY[0], UI_RESET, label);
    fflush(stdout);
}

void ui_spin_tick(void) {
    if (!fancy) return;
    spin_frame++;
    const char *frame = FRAMES_FANCY[spin_frame % 10];
    printf("\r  %s%s%s %s", UI_CYAN, frame, UI_RESET, spin_label);
    fflush(stdout);
    (void)FRAMES_PLAIN;
}

void ui_spin_clear(void) {
    if (!fancy) return;
    printf("\r\033[K");
    fflush(stdout);
}

void ui_spin_end(const char *result) {
    if (!fancy) return;
    printf("\r  %s%s%s %s", UI_GREEN, "✓", UI_RESET, spin_label);
    if (result && *result) printf("  %s%s%s", UI_GREY, result, UI_RESET);
    printf("\033[K\n");
    fflush(stdout);
}

/* ---- progress bar ------------------------------------------------------ */

void ui_progress(const char *label, int done, int total) {
    if (total <= 0) return;
    if (!fancy) return;          /* piped output gets the final table only */

    const int width = 28;
    int filled = (int)((double)done / total * width);
    printf("\r  %-22.22s %s", label, UI_CYAN);
    for (int i = 0; i < width; i++) fputs(i < filled ? "█" : " ", stdout);
    printf("%s %s%3d%%%s", UI_RESET, UI_GREY, done * 100 / total, UI_RESET);
    fflush(stdout);
}

void ui_progress_end(void) {
    if (!fancy) return;
    printf("\r\033[K");
    fflush(stdout);
}

void ui_reveal(void) {
    ui_sleep_ms(70);
}

void ui_pause(void) {
    if (!fancy) return;      /* scripted or piped: do not swallow a line */
    printf("\n  %spress Enter to continue%s", UI_GREY, UI_RESET);
    fflush(stdout);
    int c;
    while ((c = getchar()) != '\n' && c != EOF) { }
}

int ui_prompt(const char *prompt, char *buffer, int size) {
    printf("%s%s%s", UI_BOLD, prompt, UI_RESET);
    fflush(stdout);
    if (!fgets(buffer, size, stdin)) {
        buffer[0] = '\0';
        return 0;
    }
    buffer[strcspn(buffer, "\r\n")] = '\0';
    return 1;
}
