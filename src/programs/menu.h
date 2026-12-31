// Menus. A desktop shows them where there is one. Otherwise Luminus does it itself, or, when the settings say so, a program
// such as fuzzel shows them as a list: see data/menu.sh. Both have the same lines.
#ifndef LUMINUS_MENU_H
#define LUMINUS_MENU_H

#include <stdint.h>

struct server;
struct window;

// The menu of a window, at this point.
void menu_window(struct window *window, double x, double y);
// The same when its program asks for it.
void menu_for_program(struct window *window, double x, double y);

// The same for the window that is used, or that for all else when there is none.
void menu_do_window(struct server *server, uint32_t value);
// Programs, settings, and how to leave.
void menu_do_desktop(struct server *server, uint32_t value);
// Whether to end everything, which is asked before it happens.
void menu_do_end(struct server *server, uint32_t value);
// All windows, to choose one.
void menu_do_windows(struct server *server, uint32_t value);

#endif
