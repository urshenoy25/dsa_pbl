/* ui.h - Terminal presentation: colour, boxes, spinners, progress bars.
 *
 * Everything here switches itself off when the output is not a terminal
 * (piped into a file, a test, or `less`), so `./retrosyn --demo > out.txt`
 * produces clean plain text with no escape codes and no animation delays.
 * Setting the NO_COLOR environment variable also turns it off.
 *
 * On Windows, ui_init turns on the console's escape-code support and
 * switches it to UTF-8, so the same box characters work there. */
#ifndef UI_H
#define UI_H

void ui_init(void);     /* call once at the start of main */
int  ui_fancy(void);    /* 1 when colour and animation are switched on */

/* Colour codes. These are empty strings when colour is off, so they are
 * always safe to print:  printf("%sdone%s\n", UI_GREEN, UI_RESET); */
extern const char *UI_RESET, *UI_BOLD, *UI_DIM;
extern const char *UI_RED, *UI_GREEN, *UI_YELLOW;
extern const char *UI_BLUE, *UI_CYAN, *UI_GREY;

void ui_clear(void);                                   /* clear the screen */
void ui_banner(const char *title, const char *subtitle);
void ui_rule(const char *caption);                     /* divider with a caption */
void ui_heading(const char *text);
void ui_badge(const char *text, const char *colour);   /* [ EXECUTABLE ] */
void ui_key_value(const char *key, const char *fmt, ...);
void ui_note(const char *fmt, ...);                    /* dim explanatory line */
void ui_error(const char *fmt, ...);
void ui_sleep_ms(int ms);                              /* no-op when not fancy */

/* A spinner for work that takes a moment. Call ui_spin to start, then
 * ui_spin_tick as often as you like, then ui_spin_end. */
void ui_spin(const char *label);
void ui_spin_tick(void);
void ui_spin_end(const char *result);   /* leaves a tick and the label */
void ui_spin_clear(void);               /* erases the line entirely */

/* A progress bar that overwrites itself. Call ui_progress_end when done. */
void ui_progress(const char *label, int done, int total);
void ui_progress_end(void);

/* Pause between the lines of a list so it appears step by step. */
void ui_reveal(void);

void ui_pause(void);                /* "press Enter to continue" */
int  ui_prompt(const char *prompt, char *buffer, int size);  /* 0 on EOF */

#endif
