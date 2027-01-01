// What the programs of the desktop show of windows, with luminus_desktop_v1: the menu of a window, and the windows that
// somebody chooses from while Alt is held.
#ifndef LUMINUS_DESKTOP_H
#define LUMINUS_DESKTOP_H

#include <stdbool.h>

#include "base/words.h"

struct server;
struct window;
struct wl_client;
struct wl_global;

void desktop_start(struct server *server);
void desktop_finish(struct server *server);
// Whether this program must not see that there is such a thing.
bool desktop_hides(const struct wl_client *client, const struct wl_global *global);

// Somebody wants something that the desktop does, such as "overview". False when no program of it is there.
bool desktop_ask(const char *action);
// Whether there is a program that hears of windows and of what somebody chooses.
bool desktop_is_there(void);
// Somebody wants the menu of this window at this point. False when nobody shows it.
bool desktop_ask_menu(struct window *window, double x, double y);

// What server->events.wished is about.
struct wish {
	const char *line; // such as "workspace next"
	char wrong[WORDS_MESSAGE]; // what is wrong with it, or nothing once it is done
};

#endif
