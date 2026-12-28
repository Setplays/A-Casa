#ifndef ZOMBIE_RENDER_H
#define ZOMBIE_RENDER_H
#include "zombies.h"
void highlight_survivors(const Zombie zombies[],float elapsed);
void draw_enemies(const Enemies *e,const Zombie zombies[]);
#endif
