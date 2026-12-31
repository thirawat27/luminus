// Watches the files with settings, so that what is saved counts at once.
#ifndef LUMINUS_FILES_H
#define LUMINUS_FILES_H

struct server;

// Without this nothing is watched, and the others do nothing.
void files_start(struct server *server, void (*changed)(void));
void files_finish(struct server *server);

// Those that were watched until now do not count any more.
void files_reset(void);
// This one counts, also when it is not there yet. To be called before it is read, so that nothing is missed.
void files_watch(const char *path);

#endif
