// Where the windows of each program were last, so that they open there again. It is kept in a file of the person.
#ifndef LUMINUS_MEMORY_H
#define LUMINUS_MEMORY_H

struct server;

void memory_start(struct server *server);
void memory_finish(struct server *server);

#endif
