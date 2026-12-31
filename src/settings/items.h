// The lines that a person adds to the menu, such as "menu Files = run thunar".
#ifndef LUMINUS_ITEMS_H
#define LUMINUS_ITEMS_H

struct text;

void items_add(const char *name, const char *value, char wrong[]);
void items_reset(void);
// For the program that shows the menu: the name, a tab, and what it does, each in a line.
void items_tell(struct text *text);

#endif
