// What happens to windows as they come, by their program and their title: "window firefox = workspace 2, maximize".
#ifndef LUMINUS_RULE_H
#define LUMINUS_RULE_H

struct server;
struct settings;
struct window;

void rules_start(struct server *server);
void rules_finish(struct server *server);

void rules_reset(void);
// `which` is a program, "title" and a title, or both, each with * for any letters. All rules that fit a window count, one
// after the other. What is wrong is in `wrong`, or it is empty.
void rule_add(const char *which, const char *orders, char wrong[]);
// Changes the settings that the lines for this window name.
void rules_own(const struct window *window, struct settings *settings);

#endif
