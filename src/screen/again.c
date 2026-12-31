#include "screen/again.h"

#include <stdlib.h>
#include <wlr/types/wlr_ext_image_copy_capture_v1.h>
#include <wlr/types/wlr_output.h>

#include "base/hear.h"
#include "base/server.h"
#include "screen/screen.h"

enum {
	TIMES = 6,
	BETWEEN = 500, // milliseconds
};

struct looker {
	struct wl_listener gone;
};

static struct {
	struct server *server;
	struct wl_event_source *timer;
	struct wl_listener new_session;
	int lookers; // how many look now
	int left; // how often it still comes
} parts;

static int on_time(void *data) {
	if (parts.lookers == 0 || parts.left == 0) {
		return 0;
	}
	parts.left--;
	struct screen *screen;
	wl_list_for_each(screen, &parts.server->screens, link) {
		screen->pace.whole = true;
		wlr_output_schedule_frame(screen->output);
	}
	wl_signal_emit_mutable(&parts.server->events.again, NULL);
	wl_event_source_timer_update(parts.timer, BETWEEN);
	return 0;
}

static void on_gone(struct wl_listener *listener, void *data) {
	struct looker *looker = wl_container_of(listener, looker, gone);
	wl_list_remove(&looker->gone.link);
	free(looker);
	parts.lookers--;
}

static void on_new_session(struct wl_listener *listener, void *data) {
	struct wlr_ext_image_copy_capture_session_v1 *session = data;
	struct looker *looker = calloc(1, sizeof(*looker));
	if (looker == NULL) {
		return;
	}
	hear(&session->events.destroy, &looker->gone, on_gone);
	parts.lookers++;
	parts.left = TIMES;
	wl_event_source_timer_update(parts.timer, BETWEEN);
}

void again_start(struct server *server, struct wlr_ext_image_copy_capture_manager_v1 *pictures) {
	parts.server = server;
	parts.timer = wl_event_loop_add_timer(server->loop, on_time, NULL);
	hear(&pictures->events.new_session, &parts.new_session, on_new_session);
}

void again_finish(void) {
	wl_list_remove(&parts.new_session.link);
	wl_event_source_remove(parts.timer);
}
