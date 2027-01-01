// For what a setting can have a value of its own. What is said for less counts more: first a window, then a workspace, a
// screen, and everything.
#ifndef LUMINUS_LEVEL_H
#define LUMINUS_LEVEL_H

enum level {
	LEVEL_SCREEN = 1,
	LEVEL_SPACE = 2,
	LEVEL_WINDOW = 4,
	LEVELS_ALL = LEVEL_SCREEN | LEVEL_SPACE | LEVEL_WINDOW,
};

#endif
