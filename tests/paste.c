// The middle button that pastes what was marked: paste <luminus>
#define _GNU_SOURCE
#include <string.h>
#include <unistd.h>

#include "ext-data-control-v1-client.h"
#include "program.h"

static char path[] = "/tmp/luminus-paste-XXXXXX";
static struct ext_data_control_manager_v1 *controls;
static struct wl_seat *seat;
static bool offers_paste, is_marked, is_cancelled;

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *kind, uint32_t version) {
	if (strcmp(kind, ext_data_control_manager_v1_interface.name) == 0) {
		controls = wl_registry_bind(registry, name, &ext_data_control_manager_v1_interface, 1);
	} else if (strcmp(kind, wl_seat_interface.name) == 0) {
		seat = wl_registry_bind(registry, name, &wl_seat_interface, 1);
	} else if (strcmp(kind, "zwp_primary_selection_device_manager_v1") == 0) {
		offers_paste = true;
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener listener = {.global = on_global, .global_remove = on_global_remove};

static void look(struct program *program) {
	offers_paste = false;
	wl_registry_add_listener(wl_display_get_registry(program->display), &listener, NULL);
	program_settle(program);
}

static void on_offer(void *data, struct ext_data_control_device_v1 *device, struct ext_data_control_offer_v1 *offer) {
}
static void on_selection(void *data, struct ext_data_control_device_v1 *device, struct ext_data_control_offer_v1 *offer) {
}
static void on_finished(void *data, struct ext_data_control_device_v1 *device) {
}
static void on_primary(void *data, struct ext_data_control_device_v1 *device, struct ext_data_control_offer_v1 *offer) {
	is_marked = offer != NULL;
}
static const struct ext_data_control_device_v1_listener device_listener = {
	.data_offer = on_offer,
	.selection = on_selection,
	.finished = on_finished,
	.primary_selection = on_primary,
};

static void on_send(void *data, struct ext_data_control_source_v1 *source, const char *type, int32_t file) {
	close(file);
}
static void on_cancelled(void *data, struct ext_data_control_source_v1 *source) {
	is_cancelled = true;
}
static const struct ext_data_control_source_v1_listener source_listener = {.send = on_send, .cancelled = on_cancelled};

static void mark(struct program *program, struct ext_data_control_device_v1 *device) {
	struct ext_data_control_source_v1 *source = ext_data_control_manager_v1_create_data_source(controls);
	ext_data_control_source_v1_add_listener(source, &source_listener, NULL);
	ext_data_control_source_v1_offer(source, "text/plain");
	is_cancelled = false;
	ext_data_control_device_v1_set_primary_selection(device, source);
	program_settle(program);
}

static void save(struct program *program, const char *text) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fputs(text, file) >= 0 && fclose(file) == 0);
	usleep(120000);
	if (program != NULL) {
		program_settle(program);
	}
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	const int file = mkstemp(path);
	CHECK(file >= 0 && close(file) == 0);
	save(NULL, "titles = no\n");
	struct program *program = program_start_with(words[1], path);
	look(program);
	CHECK(controls != NULL && seat != NULL && offers_paste);
	struct ext_data_control_device_v1 *device = ext_data_control_manager_v1_get_data_device(controls, seat);
	ext_data_control_device_v1_add_listener(device, &device_listener, NULL);
	mark(program, device);
	CHECK(is_marked && !is_cancelled);

	// What was marked before is forgotten, and nothing new comes.
	save(program, "titles = no\nmiddle paste = no\n");
	CHECK(!is_marked && is_cancelled);
	mark(program, device);
	CHECK(!is_marked && is_cancelled);
	look(program);
	CHECK(!offers_paste);

	save(program, "titles = no\n");
	look(program);
	mark(program, device);
	CHECK(is_marked && !is_cancelled && offers_paste);
	program_end(program);
	CHECK(unlink(path) == 0);
	return EXIT_SUCCESS;
}
