// The file with everything that a person has chosen: one line for each thing, such as "gap = 8". What is saved there is
// used at once, and a line that is wrong changes nothing about the others.
#ifndef LUMINUS_CONFIG_H
#define LUMINUS_CONFIG_H

#include <stdbool.h>
#include <stdio.h>

struct server;

// Hears what is wrong with a line of a file. Those that are about the whole file have the number 0.
typedef void (*config_say)(const char *path, int line, const char *message);
// The same in words. Only meanwhile it is known which file is the main one, which needs no name.
void config_put(char text[], size_t size, const char *path, int line, const char *message);

// ~/.config/luminus/luminus.conf
bool config_usual_path(char path[], size_t size);
// /etc/xdg/luminus/luminus.conf, or in another folder of $XDG_CONFIG_DIRS. False when there is none.
bool config_base_path(char path[], size_t size);
// Everything takes the value that the file says, or its usual one. When it is that of the usual place, what the computer
// has for everybody comes before it. False when the file cannot be read.
bool config_read(const char *path, bool usual, config_say say);

// Without a path there is no file, and everything is as usual.
bool config_start(struct server *server, const char *path);
void config_finish(struct server *server);

// A file that has every setting and every key as a remark. Without one, this is written to the usual place.
void config_print_example(FILE *file);

#endif
