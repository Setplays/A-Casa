#ifndef GAME_H
#define GAME_H
/* Logica e mapa independentes do OpenGL: reutilizaveis pela IA e pelo QTE. */
#define MAX_BOXES 4096
#define RUBBLE 192
#define BREAK_EVENTS 24
typedef struct { float x,y,z,vx,vy,vz,size,angle,spin,life,r,g,b,aspect,depth; int axis,material; } Fragment;
typedef struct { int id; float dx,dy,dz; } BreakEvent;
#define MAX_HOUSES 4
#define MAX_SUPPLIES 32
#define MAX_BUILDINGS 16
#define TRAP_COUNT 3
#define MAP_EDGE 37.0f
#define PLAYER_RADIUS 0.30f
#define EYE_HEIGHT 1.7f
#define MAGAZINE_SIZE 12
#define RELOAD_SECONDS 1.6f
#define KICK_SECONDS .82f
#define KICK_IMPACT .16f
#define KICK_REACH 3.20f
#define PI 3.14159265358979323846f
typedef enum { MAP_HOME, MAP_CITY, MAP_FOREST, MAP_MANSION, MAP_BASE, MAP_YARD, MAP_COUNT } MapId;
enum { BOX_GROUND=1, BOX_UPPER, BOX_PLATFORM, BOX_STEP };
typedef enum { TEX_NONE, TEX_BRICK, TEX_GRASS, TEX_WOOD, TEX_DIRT, TEX_ROOF } Material;
typedef struct { float x,z; int water; } Supply;
typedef enum { CLOTHING, BAKERY, CONVENIENCE, OFFICE } ShopKind;
typedef struct { float x,z,height; ShopKind kind; } Building;
typedef struct { float x,y,z,sx,sy,sz,r,g,b; int solid; Material material; } Box;
typedef struct { float x,z,w,d,h; int main_house,open; float door; } House;
typedef struct { float x,z,scale; } Tree;
typedef struct {
    MapId map;
    float clock;
    unsigned broken[MAX_BOXES/32], damage_id, doors, roofs;
    unsigned char cracks[MAX_BOXES+2*MAX_HOUSES];
    BreakEvent events[BREAK_EVENTS];
    Fragment fragments[RUBBLE];
    unsigned fragment;
    Building buildings[MAX_BUILDINGS]; int building_count;
    Supply supplies[MAX_SUPPLIES]; int supply_count;
    Box boxes[MAX_BOXES]; int box_count;
    House houses[MAX_HOUSES]; int house_count;
    Tree trees[200]; int tree_count;
} World;
enum { HUMAN, H_VIRAL, H_MUSCLE, H_SLIME };
typedef enum { PISTOL, SHOTGUN, RIFLE, SNIPER, WEAPONS } Weapon;
typedef struct { const char *name; int price,ammo_price,pack,capacity; float cadence,reload; } WeaponSpec;
extern const WeaponSpec weapons[WEAPONS];
typedef struct {
    float x,y,z,yaw,pitch,vy,bob,motion;
    int grounded,magazine,reserve,reloading;
    float reload_left,shot_left,flash_left,chimney,kick_left;
    float kick_forward,kick_side,kick_height;
    int kick_pending, sprint, running_jump, flying_kick;
    int fallen, slot;
    float run_pose;
    int duck, duck_prev;
    float crouch, slide, slide_x, slide_z, slide_delay;
    int fists, hybrid, combo, strike, special, hooked, alternate;
    float punch, chain, ability, cooldown, pulse;
    float rope[10][3], prior[10][3];
    int ammo_taken[4];
    int belt[WEAPONS]; /* zero = livre, demais = arma + 1 */
    int weapon, owned, wallet, clips[WEAPONS], stock[WEAPONS];
    int infected, episodes, frenzy, taps, torn;
    float infection_clock, frenzy_age;

} Game;
#define SLIDE_TIME .74f
#define DAY_TIME 480.f
static inline float game_eye(const Game *g) { return g->y-.66f*g->crouch; }
int stance_blocked(const World *w,float x,float y,float z,float radius,float crouch);
int game_slot(const Game *g,int weapon);
int game_next(const Game *g,const World *w,int from);
void game_select(Game *g,const World *w,int slot);
void game_arrange(Game *g,const World *w,unsigned command);
void game_melee(Game *g,const World *w);
int game_equip(Game *g,int weapon);
int game_buy(Game *g,int item);
float world_surface(const World *w,float x,float z,float max_height);
float world_surface_boxes(const World *w,float x,float z,float max_height,const unsigned short indexes[],int count);
int world_weapon_allowed(const World *w,int weapon);
int world_player_blocked(const World *w,float x,float y,float z,float radius);
void world_load(World *w,MapId map);
void world_hit(World *w,float x,float y,float z,float dx,float dy,float dz,float radius,float power);
void world_debris(World *w,float dt);
void world_shatter(World *w,int id,float dx,float dy,float dz);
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
