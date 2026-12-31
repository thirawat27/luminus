#define _XOPEN_SOURCE 700 // for realpath
#include "settings/lines.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "base/words.h"
#include "settings/files.h"

enum {
	DEEPEST = 8, // so many files inside of each other
	MOST = 64, // and so many in all
};

static bool read_all(struct lines *lines, const char *path, int depth, lines_say say);

// What stands behind "include", or NULL when the line is another one. The text is cut.
static char *included(char *text) {
	words_cut_remark(text);
	char *equal = strchr(text, '=');
	const char *rest;
	if (equal == NULL) {
		return NULL;
	}
	*equal = '\0';
	return words_begin(words_tidy(text), "include", &rest) && rest[0] == '\0' ? words_trim(equal + 1) : NULL;
}

static bool put_beside(char full[PATH_MAX], const char *file, const char *name) {
	const char *slash = strrchr(file, '/');
	return snprintf(full, PATH_MAX, "%.*s%s", slash != NULL ? (int)(slash + 1 - file) : 0, file, name) < PATH_MAX;
}

// A name alone lies beside the file that names it, or beside the one that this is a link to.
static bool find(char full[PATH_MAX], const char *file, const char *name) {
	const char *home = getenv("HOME");
	char real[PATH_MAX], other[PATH_MAX];
	if (name[0] == '/') {
		return snprintf(full, PATH_MAX, "%s", name) < PATH_MAX;
	}
	if (strncmp(name, "~/", 2) == 0 && home != NULL) {
		return snprintf(full, PATH_MAX, "%s%s", home, name + 1) < PATH_MAX;
	}
	if (!put_beside(full, file, name)) {
		return false;
	}
	if (access(full, F_OK) != 0 && realpath(file, real) != NULL && put_beside(other, real, name) &&
			access(other, F_OK) == 0) {
		memcpy(full, other, PATH_MAX);
	}
	return true;
}

static void include(struct lines *lines, const char *path, int number, const char *name, int depth, lines_say say) {
	char full[PATH_MAX], wrong[WORDS_MESSAGE] = "";
	struct stat about;
	if (name[0] == '\0') {
		snprintf(wrong, sizeof(wrong), "\"include\" does not say which file");
	} else if (depth == DEEPEST) {
		snprintf(wrong, sizeof(wrong), "This file is inside of itself, or more than %d are inside of each other", DEEPEST);
	} else if (lines->files == MOST) {
		snprintf(wrong, sizeof(wrong), "These are more than %d files", MOST);
	} else if (!find(full, path, name)) {
		snprintf(wrong, sizeof(wrong), "The name of this file is too long");
	} else {
		files_watch(full); // Also one that comes later.
		if (stat(full, &about) != 0) {
			snprintf(wrong, sizeof(wrong), "\"%.120s\" cannot be read: %s", name, strerror(errno));
		} else if (!S_ISREG(about.st_mode)) {
			snprintf(wrong, sizeof(wrong), "\"%.120s\" is not a file", name);
		} else if (!read_all(lines, full, depth + 1, say)) {
			snprintf(wrong, sizeof(wrong), "\"%.120s\" cannot be read: %s", name, strerror(errno));
		}
	}
	if (wrong[0] != '\0') {
		say(path, number, wrong);
	}
}

static bool add(struct lines *lines, char *path, int number, const char *text) {
	if (lines->count == lines->room) {
		const int room = lines->room * 2 + 64;
		struct line *more = realloc(lines->all, (size_t)room * sizeof(*more));
		if (more == NULL) {
			return false;
		}
		lines->all = more;
		lines->room = room;
	}
	char *copy = strdup(text);
	if (copy != NULL) {
		lines->all[lines->count++] = (struct line){path, number, copy};
	}
	return copy != NULL;
}

static bool read_all(struct lines *lines, const char *path, int depth, lines_say say) {
	files_watch(path);
	FILE *file = fopen(path, "re");
	if (file == NULL) {
		if (depth == 0) {
			say(path, 0, strerror(errno));
		}
		return false;
	}
	char **paths = realloc(lines->paths, ((size_t)lines->files + 1) * sizeof(*paths));
	char *own = strdup(path), *text = NULL;
	if (paths == NULL || own == NULL) {
		lines->paths = paths != NULL ? paths : lines->paths;
		free(own);
		fclose(file);
		return false;
	}
	paths[lines->files++] = own;
	lines->paths = paths;
	size_t size = 0;
	bool good = true;
	for (int number = 1; good && getline(&text, &size, file) >= 0; number++) {
		static const char mark[] = "\xef\xbb\xbf"; // Some editors of Windows begin a file with this.
		const char *begin = number == 1 && strncmp(text, mark, 3) == 0 ? text + 3 : text;
		char *copy = strdup(begin);
		const char *name = copy != NULL ? included(copy) : NULL;
		if (name != NULL) {
			include(lines, path, number, name, depth, say);
		} else {
			good = add(lines, own, number, begin);
		}
		free(copy);
	}
	if (!good || ferror(file) != 0) {
		say(path, 0, "It cannot be read to its end");
		good = false;
	}
	free(text);
	fclose(file);
	return good;
}

bool lines_read(struct lines *lines, const char *path, lines_say say) {
	return read_all(lines, path, 0, say);
}

void lines_free(struct lines *lines) {
	for (int at = 0; at < lines->count; at++) {
		free(lines->all[at].text);
	}
	for (int at = 0; at < lines->files; at++) {
		free(lines->paths[at]);
	}
	free(lines->all);
	free(lines->paths);
	*lines = (struct lines){0};
}
