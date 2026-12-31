#include "settings/command.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "base/text.h"
#include "programs/talk.h"
#include "screen/label.h"
#include "settings/absence.h"
#include "settings/action.h"
#include "settings/config.h"
#include "settings/items.h"
#include "settings/gear.h"
#include "settings/shortcut.h"
#include "settings/start.h"
#include "settings/trigger.h"

static int wrongs;

static void say(const char *path, int line, const char *message) {
	char whole[PATH_MAX + 512];
	config_put(whole, sizeof(whole), path, line, message);
	printf("%s\n", whole);
	wrongs++;
}

static int check(const char *path) {
	char usual[PATH_MAX], base[PATH_MAX];
	const bool is_usual = path == NULL;
	if (path == NULL && config_usual_path(usual, sizeof(usual))) {
		path = usual;
	}
	if (path == NULL || !shortcuts_start()) {
		return 1;
	}
	if (is_usual && config_base_path(base, sizeof(base))) {
		printf("%s\n", base);
	}
	printf("%s\n", path);
	config_read(path, is_usual, say);
	if (wrongs == 0) {
		printf("Everything is right.\n");
	}
	absences_reset();
	items_reset();
	labels_reset();
	starts_reset();
	gears_reset();
	triggers_finish();
	shortcuts_finish();
	return wrongs > 0;
}

static int reach(void) {
	struct sockaddr_un place = {.sun_family = AF_UNIX};
	const int file = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (file >= 0 && talk_path(place.sun_path, sizeof(place.sun_path)) &&
			connect(file, (struct sockaddr *)&place, sizeof(place)) == 0) {
		return file;
	}
	fputs("There is no Luminus to ask here. This works from a program that runs in it\n", stderr);
	return -1;
}

// Asks the window manager that runs, and shows what it says until there is nothing more.
static int ask(int count, char *words[]) {
	struct text line = {0};
	for (int at = 1; at < count; at++) {
		text_add(&line, "%s%s", at > 1 ? " " : "", words[at]);
	}
	text_add(&line, "\n");
	const int file = line.failed ? -1 : reach();
	const bool asked = file >= 0 && send(file, line.bytes, line.length, MSG_NOSIGNAL) == (ssize_t)line.length;
	text_finish(&line);
	FILE *answer = asked ? fdopen(file, "r") : NULL;
	if (answer == NULL) {
		return 1;
	}
	char *said = NULL;
	size_t size = 0;
	int code = 1; // unless it says something
	for (bool first = true; getline(&said, &size, answer) > 0; first = false) {
		if (first && strncmp(said, "wrong ", 6) == 0) {
			fputs(said + 6, stderr);
			break;
		}
		code = 0;
		if (!(first && strcmp(said, "done\n") == 0) && (fputs(said, stdout) < 0 || fflush(stdout) != 0)) {
			break; // Nobody reads it any more.
		}
	}
	free(said);
	fclose(answer);
	return code;
}

bool command_do(int count, char *words[], int *code) {
	*code = 0;
	if (count < 2) {
		return false;
	}
	if (strcmp(words[1], "check") == 0 && count <= 3) {
		*code = check(count == 3 ? words[2] : NULL);
	} else if ((strcmp(words[1], "do") == 0 || strcmp(words[1], "get") == 0) && count > 2) {
		*code = ask(count, words);
	} else if (strcmp(words[1], "watch") == 0 && count == 2) {
		*code = ask(count, words);
	} else if (strcmp(words[1], "actions") == 0 && count == 2) {
		actions_print(stdout);
	} else if (strcmp(words[1], "example") == 0 && count == 2) {
		config_print_example(stdout);
	} else {
		return false;
	}
	return true;
}
