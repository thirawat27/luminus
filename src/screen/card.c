#include "screen/card.h"

#include <wlr/backend.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_drm_lease_v1.h>
#include <wlr/types/wlr_export_dmabuf_v1.h>
#include <wlr/types/wlr_linux_drm_syncobj_v1.h>
#include <wlr/types/wlr_output.h>
#include <wlr/util/log.h>

#include "base/server.h"

static struct {
	struct wlr_drm_lease_v1_manager *leases; // NULL without a card that has screens
	struct wl_listener request;
} parts;

// The program has the glasses for itself until it ends. Meanwhile they are gone here, and then they come again.
static void on_request(struct wl_listener *listener, void *data) {
	struct wlr_drm_lease_request_v1 *request = data;
	if (wlr_drm_lease_request_v1_grant(request) == NULL) {
		wlr_log(WLR_ERROR, "Cannot leave a screen to a program");
		wlr_drm_lease_request_v1_reject(request);
	}
}

bool cards_offer(struct wlr_output *output) {
	if (!output->non_desktop) {
		return false;
	}
	if (parts.leases != NULL) {
		wlr_drm_lease_v1_manager_offer_output(parts.leases, output);
	}
	return true;
}

void cards_start(struct server *server) {
	const int card = wlr_renderer_get_drm_fd(server->renderer);
	if (card >= 0 && server->renderer->features.timeline && server->backend->features.timeline) {
		// Programs say when a picture is ready, and hear when it is no longer used. The scene waits for that.
		wlr_linux_drm_syncobj_manager_v1_create(server->display, 1, card);
	}
	if (card >= 0) {
		wlr_export_dmabuf_manager_v1_create(server->display);
	}
	parts.leases = wlr_drm_lease_v1_manager_create(server->display, server->backend);
	if (parts.leases != NULL) {
		parts.request.notify = on_request;
		wl_signal_add(&parts.leases->events.request, &parts.request);
	}
}

void cards_finish(struct server *server) {
	if (parts.leases != NULL) {
		wl_list_remove(&parts.request.link);
		parts.leases = NULL;
	}
}
