// Which programs may do what could harm the person at the screen, or disturb the desktop: see the screen, type and click for
// that person, and hear every key. With a desktop those are the ones that its session has started. Without one it is those
// that stand behind "trusted" in the settings, with all that they start themselves.
#ifndef LUMINUS_TRUST_H
#define LUMINUS_TRUST_H

#include <stdbool.h>

struct server;
struct wl_client;
struct wl_global;

// Through this socket come the connections of these programs, each as an open file. Nobody else can reach it.
bool trust_start(struct server *server, int socket);
void trust_finish(struct server *server);

// Whether it is one of the desktop.
bool trust_has(const struct wl_client *client);
// Whether it is not offered this one.
bool trust_hides(const struct wl_client *client, const struct wl_global *global);
// Whether it is in a sandbox such as that of Flatpak. The names are those of the program and of the sandbox, or NULL.
bool trust_sandbox(const struct wl_client *client, const char **program, const char **engine);
// Starts a program that may do all of this.
void trust_run(const char *line);

#endif
