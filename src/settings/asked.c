#include "settings/asked.h"

#include <wlr/util/log.h>

#include "base/hear.h"
#include "base/server.h"
#include "base/words.h"
#include "programs/desktop.h"
#include "settings/action.h"
#include "window/choice.h"

static struct {
	struct server *server;
	struct wl_listener asked;
	struct wl_listener wished;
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

// What is inside of an "if" is read again while it is done, so that the desktop has to ask for that as well.
static void on_wished(struct wl_listener *listener, void *data) {
	struct wish *wish = data;
	orders_from(ASKER_DESKTOP);
	struct orders *orders = orders_read(wish->line, wish->wrong);
	if (orders != NULL) {
		orders_do(parts.server, orders);
		orders_free(orders);
	}
	orders_from(ASKER_PERSON);
}

void asked_start(struct server *server) {
	parts.server = server;
	hear(&server->events.asked, &parts.asked, on_asked);
	hear(&server->events.wished, &parts.wished, on_wished);
}

void asked_finish(struct server *server) {
	wl_list_remove(&parts.asked.link);
	wl_list_remove(&parts.wished.link);
}
