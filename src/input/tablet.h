// Drawing tablets as programs know them, and the buttons, rings and strips on them. pen.h has what lies on them.
#ifndef LUMINUS_TABLET_H
#define LUMINUS_TABLET_H

struct server;
struct wlr_input_device;
struct wlr_tablet_manager_v2;
struct wlr_tablet_v2_tablet;

void tablets_start(struct server *server);
void tablets_finish(struct server *server);
void tablets_add(struct wlr_input_device *device);
// The buttons are a device of their own, also when they are on the same tablet.
void tablets_add_pad(struct wlr_input_device *device);
struct wlr_tablet_manager_v2 *tablets_manager(void);
// This tablet as programs know it, or NULL.
struct wlr_tablet_v2_tablet *tablets_known(const struct wlr_input_device *device);

#endif
