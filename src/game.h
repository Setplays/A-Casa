#ifndef GAME_H
#define GAME_H
/* Logica e mapa independentes do OpenGL: reutilizaveis pela IA e pelo QTE. */
#define MAX_BOXES 2048
#define MAX_HOUSES 4
#define MAX_SUPPLIES 32
#define MAX_BUILDINGS 16
#define TRAP_COUNT 3
#define MAP_EDGE 37.0f
#define PLAYER_RADIUS 0.30f
#define EYE_HEIGHT 1.7f
#define MAGAZINE_SIZE 12
#define RELOAD_SECONDS 1.6f
#define PI 3.14159265358979323846f
typedef enum { MAP_HOME, MAP_CITY, MAP_FOREST, MAP_MANSION, MAP_BASE, MAP_COUNT } MapId;
enum { BOX_GROUND=1, BOX_UPPER, BOX_PLATFORM };
typedef struct { float x,z; int water; } Supply;
typedef enum { CLOTHING, BAKERY, CONVENIENCE, OFFICE } ShopKind;
typedef struct { float x,z,height; ShopKind kind; } Building;
typedef struct { float x,y,z,sx,sy,sz,r,g,b; int solid; } Box;
typedef struct { float x,z,w,d,h; int main_house,open; float door; } House;
typedef struct { float x,z,scale; } Tree;
typedef struct {
    MapId map;
    Building buildings[MAX_BUILDINGS]; int building_count;
    Supply supplies[MAX_SUPPLIES]; int supply_count;
    Box boxes[MAX_BOXES]; int box_count;
    House houses[MAX_HOUSES]; int house_count;
    Tree trees[200]; int tree_count;
} World;
typedef enum { PISTOL, SHOTGUN, RIFLE, SNIPER, WEAPONS } Weapon;
typedef struct { const char *name; int price,ammo_price,pack,capacity; float cadence,reload; } WeaponSpec;
extern const WeaponSpec weapons[WEAPONS];
typedef struct {
    float x,y,z,yaw,pitch,vy,bob,motion;
    int grounded,magazine,reserve,reloading;
    float reload_left,shot_left,flash_left,chimney;
    int ammo_taken[4];
    int weapon, owned, wallet, clips[WEAPONS], stock[WEAPONS];
    int infected, episodes, frenzy, taps, torn;
    float infection_clock, frenzy_age;

} Game;
int game_equip(Game *g,int weapon);
int game_buy(Game *g,int item);
float world_surface(const World *w,float x,float z,float max_height);
int world_weapon_allowed(const World *w,int weapon);
int world_player_blocked(const World *w,float x,float y,float z,float radius);
void world_load(World *w,MapId map);
void world_init(World *w);
void game_init(Game *g);
int world_blocked(const World *w,float x,float z,float radius);
int door_blocked(const House *h,float progress,float x,float z,float radius);
int game_shoot(Game *g);
int game_reload(Game *g);
int game_near_door(const Game *g,const World *w);
void game_interact(Game *g,World *w);
void game_move(Game *g,const World *w,float dt,float forward,float side,int jump);
void game_update(Game *g,World *w,float dt,float forward,float side,int jump);
#endif
