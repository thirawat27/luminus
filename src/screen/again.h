// Whoever begins to look at a screen or a window gets its picture some more times, also when nothing changes in it. A
// program that shares it may lose the first one while it is still busy to begin, as Firefox does. The others would then
// see nothing until something moves.
#ifndef LUMINUS_AGAIN_H
#define LUMINUS_AGAIN_H

struct server;
struct wlr_ext_image_copy_capture_manager_v1;

void again_start(struct server *server, struct wlr_ext_image_copy_capture_manager_v1 *pictures);
void again_finish(void);

#endif
