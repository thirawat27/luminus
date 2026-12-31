// The list of everything that somebody can ask for. action.h reads and does what is on it.
#ifndef LUMINUS_TABLE_H
#define LUMINUS_TABLE_H

#include <stdbool.h>
#include <stdint.h>

struct server;
struct window;

// What has more of the list behind its name.
enum within {
	WITHIN_NOTHING,
	WITHIN_USE,
	WITHIN_IF,
	WITHIN_EACH,
};

struct action {
	const char *name; // a # stands for a number from 1 on
	void (*does)(struct server *server, uint32_t value);
	void (*turns)(struct server *server, uint32_t change); // or this, with "on", "off" or nothing behind its name
	void (*says)(struct server *server, const char *text); // or this, with what is behind its name
	bool (*can_say)(const char *text); // whether that makes sense, or NULL when everything does
	void (*complains)(const char *text, char wrong[]); // what to say when it makes none, or NULL
	const char *line; // or this, for the shell, when no desktop knows the action
	bool trusted; // it lets a program see the screen, so that no script may ask for it: see trust.h
	enum within within; // or one of these
	void (*holds)(struct window *window); // what a button does instead, as long as it is held on a window
	uint32_t value;
	const char *help;
};

// The first one that fits is the one, and after the last one comes one without a name.
extern const struct action table[];

#endif
