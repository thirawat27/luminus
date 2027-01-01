// What a desktop asks for and hears at once: what can be set and what can move, so that it needs no list of its own, and
// how long pictures take. docs/protocol.md has more.
#ifndef LUMINUS_ABLE_H
#define LUMINUS_ABLE_H

struct server;
struct wl_resource;

// To a luminus_desktop_v1 of version 3 or later.
void able_tell(struct wl_resource *resource);
// Of version 2 or later.
void able_tell_frames(struct wl_resource *resource, struct server *server);

#endif
