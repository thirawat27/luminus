// The programs that begin and end together with Luminus: the lines "start" and "end".
#ifndef LUMINUS_START_H
#define LUMINUS_START_H

#include <stdbool.h>

struct near;
struct server;

void starts_reset(void);
// Of a line "start trusted = fcitx5", `what` is "start trusted". False when it is no such line. Otherwise `wrong` says what
// is wrong with it, or is empty. "none" forgets those before it.
bool starts_add(const char *what, const char *line, char wrong[]);
void starts_suggest(struct near *near);

// Programs may come now.
void starts_begin(void);
// Xwayland has started, and may do so again.
void starts_with_x11(void);

// Luminus ends once the commands of the lines "end" are done, or after a few seconds. Asked again, it ends at once.
void starts_end(struct server *server);
// The same when it ends in another way. This waits for them.
void starts_finish(struct server *server);

#endif
