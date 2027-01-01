// The names of workspaces: what the settings say for a number, or what the program said that made one.
#ifndef LUMINUS_LABEL_H
#define LUMINUS_LABEL_H

#include <stdbool.h>

struct server;
struct settings;
struct space;
struct where;

void labels_reset(void);
// "2" and "Mail", or "2" and "animation open off" for a setting that is different there.
void labels_add(const char *number, const char *name, char wrong[]);
// NULL when it has only a number.
const char *labels_of(const struct space *space);
// The number of the workspace of the used screen with this name, or 0. Without a server only the settings are asked.
unsigned labels_find(struct server *server, const char *name);
// Changes the settings that the lines for this workspace name.
void labels_own(const struct where *where, struct settings *settings);
// Says that nothing has this name, and which one is near.
void labels_complain(const char *name, char wrong[]);

#endif
