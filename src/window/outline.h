// While somebody chooses with Alt+Tab and no desktop shows a list, the chosen window comes to the front and has a line
// around it. Both end with the choice, so that Escape leaves all as it was.
#ifndef LUMINUS_OUTLINE_H
#define LUMINUS_OUTLINE_H

struct server;

void outline_start(struct server *server);
void outline_finish(struct server *server);

#endif
