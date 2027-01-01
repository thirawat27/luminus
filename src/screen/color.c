#include "screen/color.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <wayland-protocols/color-management-v1-enum.h>
#include <wlr/render/color.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_color_management_v1.h>
#include <wlr/types/wlr_gamma_control_v1.h>
#include <wlr/types/wlr_output.h>
#include <wlr/util/log.h>

#include "base/hear.h"
#include "base/server.h"
#include "draw/effects.h"
#include "draw/scene.h"
#include "screen/pace.h"
#include "screen/screen.h"
#include "screen/wanted.h"
#include "settings/notice.h"

enum { LARGEST = 16 << 20 }; // bytes of a profile

static struct {
	struct server *server;
	struct wl_listener settings_change, screens_change;
} parts;

// Profiles

static bool read_whole(int file, char *data, size_t size) {
	while (size > 0) {
		const ssize_t part = read(file, data, size);
		if (part <= 0) {
			return false;
		}
		data += part;
		size -= (size_t)part;
	}
	return true;
}

static struct wlr_color_transform *load(const char *path) {
	struct wlr_color_transform *profile = NULL;
	struct stat about;
	// Not waiting, for somebody may name a pipe.
	const int file = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
	if (file >= 0 && fstat(file, &about) == 0 && S_ISREG(about.st_mode) && about.st_size > 0 &&
			about.st_size <= LARGEST) {
		const size_t size = (size_t)about.st_size;
		char *data = malloc(size);
		if (data != NULL && read_whole(file, data, size)) {
			profile = wlr_color_transform_init_linear_to_icc(data, size);
		}
		free(data);
	}
	if (file >= 0) {
		close(file);
	}
	return profile;
}

static void complain(const struct screen *screen, const char *what) {
	char text[PROFILE_PATH + 256];
	snprintf(text, sizeof(text), "The screen %s %s", screen->output->name, what);
	wlr_log(WLR_ERROR, "%s", text);
	notices_add(text);
	notices_show(1);
}

static void set_profile(struct screen *screen, const char *path) {
	char what[PROFILE_PATH + 64];
	wlr_color_transform_unref(screen->pace.profile);
	screen->pace.profile = NULL;
	snprintf(screen->profile_path, sizeof(screen->profile_path), "%s", path);
	if (path[0] == '\0') {
		return;
	}
	if (!effects_colors(parts.server->renderer)) {
		complain(screen, "gets no profile, for this way to draw cannot do that");
		return;
	}
	screen->pace.profile = load(path);
	if (screen->pace.profile == NULL) {
		snprintf(what, sizeof(what), "cannot use %s: this is no profile of a screen", path);
		complain(screen, what);
	}
}

// When the settings are saved again the files are read again as well, for they may have changed.
static void find_profiles(bool again) {
	struct screen *screen;
	wl_list_for_each(screen, &parts.server->screens, link) {
		const char *path = wanted_profile(screen->output, screen->name);
		if (strcmp(path, screen->profile_path) == 0 && (!again || path[0] == '\0')) {
			continue;
		}
		set_profile(screen, path);
		pace_again(screen->output);
	}
}

static void on_settings_change(struct wl_listener *listener, void *data) {
	find_profiles(true);
}

static void on_screens_change(struct wl_listener *listener, void *data) {
	find_profiles(false);
}

// Programs

static void offer(struct server *server) {
	const enum wp_color_manager_v1_render_intent intents[] = {WP_COLOR_MANAGER_V1_RENDER_INTENT_PERCEPTUAL};
	size_t ways_count, primaries_count;
	enum wp_color_manager_v1_transfer_function *ways =
		wlr_color_manager_v1_transfer_function_list_from_renderer(server->renderer, &ways_count);
	enum wp_color_manager_v1_primaries *primaries =
		wlr_color_manager_v1_primaries_list_from_renderer(server->renderer, &primaries_count);
	if (ways != NULL && primaries != NULL) {
		const struct wlr_color_manager_v1_options options = {
			.features = {.parametric = true, .set_mastering_display_primaries = true},
			.render_intents = intents,
			.render_intents_len = 1,
			.transfer_functions = ways,
			.transfer_functions_len = ways_count,
			.primaries = primaries,
			.primaries_len = primaries_count,
		};
		struct wlr_color_manager_v1 *manager = wlr_color_manager_v1_create(server->display, 2, &options);
		if (manager != NULL) {
			wlr_scene_set_color_manager_v1(server->scene, manager);
		}
	}
	free(ways);
	free(primaries);
}

void color_start(struct server *server) {
	parts.server = server;
	if (effects_colors(server->renderer)) {
		offer(server);
		// The light for the night is drawn where a card cannot make it, such as in a window of another desktop.
		server->scene->gamma_control_manager_v1->fallback_gamma_size = 256;
	}
	hear(&server->events.settings_change, &parts.settings_change, on_settings_change);
	hear(&server->events.screens_change, &parts.screens_change, on_screens_change);
}

void color_finish(struct server *server) {
	wl_list_remove(&parts.settings_change.link);
	wl_list_remove(&parts.screens_change.link);
}
