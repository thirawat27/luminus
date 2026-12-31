// What happens when nobody is there, such as "away 5 minutes = lock".
#ifndef LUMINUS_ABSENCE_H
#define LUMINUS_ABSENCE_H

#include <stdbool.h>

struct server;

void absences_start(struct server *server);
void absences_finish(struct server *server);

// `text` is what stands behind "away". `wrong` says what is wrong with the line, if anything is.
void absences_add(const char *text, const char *value, char wrong[]);
void absences_reset(void);

// Somebody is there.
void absences_end(void);
// Nobody counts as away as long as a film is seen.
void absences_hold(bool held);

#endif
