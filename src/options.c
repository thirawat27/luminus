#include "options.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wlr/version.h>

static const char help[] =
	"luminus                          is a window manager, from a console or in a window of another one\n"
	"luminus check [file]             says what is wrong with the settings\n"
	"luminus actions                  lists everything that a key can do\n"
	"luminus example                  shows a file with all settings\n"
	"luminus do <what>                does one of the actions now, such as: luminus do workspace next, maximize\n"
	"luminus get windows              tells what there is, as JSON. Also with screens, frames, devices\n"
	"                                 or animations\n"
	"luminus get list|menu            the windows, or what the settings add to the menu, in lines with tabs\n"
	"luminus watch                    goes on to tell what changes, a line of JSON for each thing\n"
	"luminus --version                says which one this is, and with which wlroots\n"
	"\n"
	"The settings are in ~/.config/luminus/luminus.conf. As a window manager it also takes:\n"
	"\n"
	"  --config <file>     has other settings. \"none\" is no file\n"
	"  --ready <number>    writes what programs need in WAYLAND_DISPLAY and in DISPLAY to this open file, each\n"
	"                      in a line, once they may come. The second line is empty when there is no Xwayland\n"
	"  --trusted <number>  the socket through which the programs of a desktop come, each as an open file. Such a\n"
	"                      desktop has settings of its own, so there is no file unless --config names one\n"
	"  --socket <name>     is found by programs under this name, and not under the first one that is free\n"
	"  --title <text>      is the title of the window in which it runs on another desktop\n"
	"  --trust-all         lets every program type, click and look at the screen: only for tests\n";

static bool read_number(const char *word, int *number) {
	char *end;
	errno = 0;
	long value = strtol(word, &end, 10);
	if (errno != 0 || end == word || *end != '\0' || value < 0 || value > 1 << 20) {
		return false;
	}
	*number = (int)value;
	return true;
}

// A name of a file in XDG_RUNTIME_DIR.
static bool is_name(const char *word) {
	return word[0] != '\0' && word[0] != '.' && strchr(word, '/') == NULL;
}

// Takes the word behind it as well, and goes on to that one.
static bool read(char *words[], int *at, struct options *options) {
	const char *word = words[*at], *next = words[*at + 1]; // NULL after the last one
	if (strcmp(word, "--trust-all") == 0) {
		options->trusts_all = true;
		return true;
	}
	if (next == NULL) {
		return false;
	}
	(*at)++;
	if (strcmp(word, "--config") == 0) {
		options->config = next;
	} else if (strcmp(word, "--socket") == 0 && is_name(next)) {
		options->socket = next;
	} else if (strcmp(word, "--title") == 0) {
		options->title = next;
	} else {
		return (strcmp(word, "--ready") == 0 && read_number(next, &options->ready)) ||
			(strcmp(word, "--trusted") == 0 && read_number(next, &options->trusted));
	}
	return true;
}

bool options_read(int count, char *words[], struct options *options, int *code) {
	*options = (struct options){.ready = -1, .trusted = -1};
	*code = EXIT_SUCCESS;
	if (count == 2 && strcmp(words[1], "--help") == 0) {
		fputs(help, stdout);
		return false;
	}
	if (count == 2 && strcmp(words[1], "--version") == 0) {
		printf("%s %s, with wlroots %d.%d.%d\n", LUMINUS_EFFECTS ? "luminus" : "luminus-plain", LUMINUS_VERSION,
			wlr_version_get_major(), wlr_version_get_minor(), wlr_version_get_micro());
		return false;
	}
	for (int at = 1; at < count; at++) {
		if (!read(words, &at, options)) {
			fputs(help, stderr);
			*code = 2;
			return false;
		}
	}
	return true;
}
