#include "settings/asked.h"

#include <wlr/util/log.h>

#include "base/hear.h"
#include "base/server.h"
#include "base/words.h"
#include "settings/action.h"
#include "window/choice.h"

static struct {
	struct server *server;
	struct wl_listener asked;
} parts;

static void on_asked(struct wl_listener *listener, void *data) {
	char wrong[WORDS_MESSAGE] = "";
	struct orders *orders = orders_read(data, wrong);
	if (orders == NULL) {
		wlr_log(WLR_ERROR, "A line of a menu cannot be done: %s", wrong);
		return;
	}
	choice_cancel();
	orders_do(parts.server, orders);
	orders_free(orders);
}

void asked_start(struct server *server) {
	parts.server = server;
	hear(&server->events.asked, &parts.asked, on_asked);
}

void asked_finish(struct server *server) {
	wl_list_remove(&parts.asked.link);
}
