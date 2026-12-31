// A board with lines on the screen, one of which can be chosen: a menu, or the list of windows of Alt+Tab. What is chosen
// comes with server.events.asked. It looks as the titles do.
#ifndef LUMINUS_BOARD_H
#define LUMINUS_BOARD_H

#include <stdbool.h>
#include <xkbcommon/xkbcommon.h>

struct server;

// Each line has a name, a tab, and the actions that it stands for.
struct board_look {
	const char *lines;
	bool nested; // "Office > Letters" is the line "Letters" in the menu "Office"
	bool in_middle; // of the screen, and otherwise here:
	double x, y;
};

// Somebody can choose now, with the keys, the pointer or a finger. It takes the place of the last one.
void board_open(struct server *server, struct board_look look);
// Only shows them, with this one lit. The keys are for somebody else.
void board_show(struct server *server, const char *lines, int chosen);
void board_close(void);
// Whether the keys are for it, and whether there is one at all.
bool board_is_open(void);
bool board_is_seen(void);

// What a key does to it, with the letters that it types. False when it is not for the board, which may be gone then.
bool board_press(xkb_keysym_t sign, const char *typed, bool with_others);
// A button goes down. True when it was for the board, which is also so beside it as long as it is open.
bool board_click(double x, double y);
void board_point(double x, double y);
// So many lines down, when the pointer is on it.
void board_scroll(double x, double y, int lines);

void board_start(struct server *server);
void board_finish(struct server *server);

#endif
