// What can move and how, for people, for scripts and for the action "animation". All of it comes from the tables of
// motion/events.h, motion/motions.h and motion/course.h, so that whatever is new there is known here as well.
#ifndef LUMINUS_MOVING_H
#define LUMINUS_MOVING_H

#include <stdbool.h>

struct server;
struct text;

// As JSON: what counts now for each event, and everything that can stand there.
void moving_tell(struct text *text);

// "minimize": shows it on the window that is used, which stays as it is.
void moving_show(struct server *server, const char *event);
bool moving_can_show(const char *event);
void moving_complain(const char *event, char wrong[]);

#endif
