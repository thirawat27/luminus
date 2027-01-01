// A copy of something on the screen, such as a window with its title, which can be seen smaller, clearer or somewhere else
// while the real one is hidden and still gets every click. Nobody can click on a copy.
#ifndef LUMINUS_COPY_H
#define LUMINUS_COPY_H

#include <stdbool.h>
#include <wlr/util/box.h>

#include "base/server.h"

struct copy;
struct pose;
struct wlr_scene_node;

// What the copy is of. It calls `add` for each node, from the back to the front.
typedef void (*copy_each)(void *data, void (*add)(struct copy *copy, struct wlr_scene_node *node), struct copy *copy);

// In front of everything else at this depth. NULL when there is no memory for it.
struct copy *copy_create(struct server *server, enum depth depth);
// The real ones come back.
void copy_destroy(struct copy *copy);

// Looks at the real ones again and hides them. The box is where they are.
void copy_look(struct copy *copy, copy_each each, void *data, struct wlr_box box);
// It stays as it is from now on, and the real ones are left alone.
void copy_keep(struct copy *copy);
// Whether there is anything in it.
bool copy_is_empty(const struct copy *copy);
void copy_show(struct copy *copy, const struct pose *pose);

#endif
