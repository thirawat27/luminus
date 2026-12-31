// Small things that programs say about their windows: a dialog has to be answered first, a window rings, and which of the
// windows of a program one is.
#ifndef LUMINUS_HINTS_H
#define LUMINUS_HINTS_H

struct server;

void hints_start(struct server *server);
void hints_finish(struct server *server);

#endif
