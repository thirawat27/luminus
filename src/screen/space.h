// The workspaces of the screens: which one a key means, and the bar that shows them with ext-workspace-v1.
#ifndef LUMINUS_SPACE_H
#define LUMINUS_SPACE_H

#include <stdbool.h>
#include <stdint.h>

struct screen;
struct server;
struct space;

void spaces_start(struct server *server);
void spaces_finish(struct server *server);

enum {
	// What a workspace can be called instead of its number.
	SPACE_PREVIOUS = 1000,
	SPACE_NEXT,
	SPACE_PREVIOUS_USED, // that has windows
	SPACE_NEXT_USED,
	SPACE_LAST, // that was shown before this one
};

// The workspace with this number, from 1 on. Those that are missing up to it are made.
struct space *spaces_reach(struct screen *screen, unsigned number);

// All of these are about the screen that was used last. `where` is a number, from 1 on, or one of the names above.
void space_go(struct server *server, uint32_t where);
// With the window that is used.
void space_take(struct server *server, uint32_t where);

// The window goes, and the person stays here.
void space_send(struct server *server, uint32_t where);

// The same with the name of a workspace: see label.h.
bool space_is_named(const char *name);
void space_go_to(struct server *server, const char *name);
void space_take_to(struct server *server, const char *name);
void space_send_to(struct server *server, const char *name);

// A new one at the end, which is shown at once.
void space_add(struct server *server, uint32_t value);
// The one that is shown goes, and its windows come to the one before it. The last one stays.
void space_remove(struct server *server, uint32_t value);

#endif
