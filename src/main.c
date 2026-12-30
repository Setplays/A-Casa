/* A Casa: demonstracao academica em C11 / OpenGL classico / FreeGLUT. */
#include <GL/freeglut.h>
#include <GL/glu.h>
#include <GL/glext.h>
static int casting;
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "zombies.h"
#include "zombie_render.h"
#include "grapple.h"
#include "grapple_render.h"
#include "lan.h"
#include <time.h>
static World world;
static Game game;
static Enemies enemies;
static Lan lan;
static LanInput local_input;
static int enemy_render_test=0;
static const char *qte_preview=NULL;
static void capture(int enabled);
typedef enum { PLAY, HOME, SETTINGS, OPTIONS, CONTROLS, MULTIPLAYER, PAUSE, SESSION, SHOP, INVENTORY, TEAMS, ROUTE } Screen;
static Screen settings_back=HOME;
static Screen screen;
static int fire_held;
/* Resposta visual local. A municao, os acertos e o dano continuam no host. */
static float local_flash,local_cadence;
static int flash_weapon;
static void predict_shot(void) {
    if(lan.role!=LAN_GUEST || !lan.ready || enemies.health<=0 || game.fallen ||
       grapple_busy(&enemies) || game.frenzy || infection_warning(&game) ||
       (lan.versus && (lan.winner || !versus_live(&lan) || !playing_slot(&lan,lan.slot)))) return;
    Game copy=game;
    copy.shot_left=local_cadence;
    if(game_shoot(&copy)) {
        flash_weapon=game.weapon; local_cadence=copy.shot_left; local_flash=copy.flash_left;
    }
}
enum { RUN=128, SHOOT, MIDDLE, RIGHT, LEFT_ARROW, UP_ARROW, RIGHT_ARROW, DOWN_ARROW, CTRL_KEY };
typedef struct { int action,button; const char *name; } Binding;
static Binding bindings[]={
    {'w','w',"Frente"},{'s','s',"Tras"},{'a','a',"Esquerda"},{'d','d',"Direita"},
    {' ',' ',"Pular"},{RUN,RUN,"Correr"},{'e','e',"Chute / Usar / QTE"},
    {SHOOT,SHOOT,"Atirar"},{'r','r',"Recarregar"},{'g','g',"Arrastar"},
    {'1','1',"Atalho 1"},{'2','2',"Atalho 2"},{'3','3',"Atalho 3"},{'4','4',"Atalho 4"},
    {'b','b',"Loja"},{'v','v',"Pular intervalo"},{'h','h',"Ajuda"},{'z','z',"Spawn"},
    {'t','t',"Reiniciar"},{'j','j',"Chamine"},{'5','5',"Fumaca"},
    {'f','f',"Punhos"},{RIGHT,RIGHT,"Mira / Poder hibrido"},
    {'c','c',"Agachar / Deslizar"},{CTRL_KEY,CTRL_KEY,"Agachar (alternativo)"},{'i','i',"Inventario"}
};
#define BIND_COUNT ((int)(sizeof bindings/sizeof bindings[0]))
static int listening=-1,shifts,controls;
static void save_sensitivity(void);
static int action_for(int button) {
    for(int i=0;i<BIND_COUNT;i++) if(bindings[i].button==button) return bindings[i].action;
    return 0;
}
static int bindable(int b) {
    return (b>='a' && b<='z') || (b>='0' && b<='9') || b==' ' || (b>=RUN && b<=CTRL_KEY);
}
static void rebind(int b) {
    if(b==27) { listening=-1; return; }
    if(!bindable(b)) return;
    for(int i=0;i<BIND_COUNT;i++) if(bindings[i].button==b)
        bindings[i].button=bindings[listening].button;
    bindings[listening].button=b; listening=-1; save_sensitivity();
}
static const char *button_name(int action) {
    static char names[256][2];
    static const char *special[]={"Shift","Mouse 1","Mouse 3","Mouse 2","Seta Esq","Seta Cima","Seta Dir","Seta Baixo","Ctrl"};
    for(int i=0;i<BIND_COUNT;i++) if(bindings[i].action==action) {
        int b=bindings[i].button;
        if(b>=RUN) return special[b-RUN];
        if(b==' ') return "Espaco";
        names[b][0]=(char)toupper(b);
        return names[b];
    }
    return "?";
}
static int sensitivity=100, field=0, pointer_x, pointer_y;
static char address[16]="", port_text[6]="27840", menu_status[96]="";
static char host_addresses[10][16];
static size_t host_address_count;
static unsigned short session_port=LAN_PORT;
static void menu_draw(void);
static void menu_click(int x,int y);
static void menu_key(unsigned char key);
static int width=1100,height=720,locked=1,keys[256],last_ms,help=1;
static int smoke_test=0,frame_count=0;
static float accumulator=0,smoke_clock=0;
typedef struct { float x,y,z,life,size; } Smoke;
static Smoke smoke[48];
enum { SHADING, TEXTURES, PARTICLES, RAIN, DEBRIS, DETAILS, RUN_TOGGLE, DUCK_TOGGLE, OPTION_COUNT };
static int option[OPTION_COUNT]={1,1,1,1,1,1,0,0};
static int run_latch,duck_latch,roster;
static int moving(void) { return keys['w'] || keys['a'] || keys['s'] || keys['d']; }
static int sprinting(void) { return option[RUN_TOGGLE]?run_latch:keys[RUN]; }
static int ducking(void) { return option[DUCK_TOGGLE]?duck_latch:(keys['c'] || keys[CTRL_KEY]); }
static float clampf(float v,float a,float b) { return fmaxf(a,fminf(v,b)); }
static void cube(float x,float y,float z,float sx,float sy,float sz,float r,float g,float b) {
    glColor3f(r,g,b); glPushMatrix(); glTranslatef(x,y,z); glScalef(sx,sy,sz);
    glutSolidCube(1); glPopMatrix();
}
enum { TEX_BLOOD=TEX_ROOF+1 };
static GLuint world_texture(int material) {
    static GLuint textures[TEX_BLOOD+1];
    if(textures[material]) return textures[material];
    enum { SIZE=64 };
    GLubyte pixels[SIZE][SIZE][4];
    unsigned seed=8191u+material*2713u;
    for(int y=0;y<SIZE;y++) for(int x=0;x<SIZE;x++) {
        seed=1664525u*seed+1013904223u;
        float noise=(float)((seed>>24)&255)/255;
        GLubyte *pixel=pixels[y][x];
        if(material==TEX_BLOOD) {
            float dx=(2*x+1.f)/SIZE-1,dz=(2*y+1.f)/SIZE-1;
            float angle=atan2f(dz,dx),dist=hypotf(dx,dz);
            float edge=.64f+.14f*sinf(5*angle)+.09f*cosf(11*angle);
            float opacity=clampf((edge-dist)*18+noise*.32f,0,1);
            pixel[0]=(GLubyte)(136+noise*48); pixel[1]=17; pixel[2]=16;
            pixel[3]=(GLubyte)(opacity*242);
            continue;
        }
        float value;
        switch(material) {
        case TEX_WOOD: {
            float grain=sinf((y*.125f+.22f*sinf(x*PI/16))*2*PI);
            value=y%16<1?104+22*noise:193+23*grain+35*noise;
            break;
        }
        case TEX_GRASS: {
            float patches=sinf((x+y)*PI/32)*cosf(y*PI/16);
            value=162+40*patches+54*noise+20*((x+3*y)%9==0);
            break;
        }
        case TEX_DIRT:
            value=155+70*noise+20*sinf((x-y)*PI/16);
            break;
        case TEX_ROOF: {
            int tile=(x+(y/16%2)*8)%16;
            value=y%16<2?112+25*noise:154+60*sinf(tile*PI/16)+36*noise;
            break;
        }
        default: {
            int seam=y%16<2 || (x+((y/16)%2)*16)%32<2;
            value=seam?116+noise*21:185+noise*60;
            break;
        }
        }
        pixel[0]=pixel[1]=pixel[2]=(GLubyte)clampf(value,0,255);
        pixel[3]=255;
    }
    glGenTextures(1,&textures[material]); glBindTexture(GL_TEXTURE_2D,textures[material]);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,material==TEX_BLOOD?GL_CLAMP:GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,material==TEX_BLOOD?GL_CLAMP:GL_REPEAT);
    gluBuild2DMipmaps(GL_TEXTURE_2D,GL_RGBA,SIZE,SIZE,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    return textures[material];
}

static void textured_box(const Box *b,Material material) {
    if(!option[TEXTURES] || casting) {
        cube(b->x,b->y,b->z,b->sx,b->sy,b->sz,b->r,b->g,b->b); return;
    }
    static const int faces[6][4]={{0,1,3,2},{4,6,7,5},{0,2,6,4},{1,5,7,3},{0,4,5,1},{2,3,7,6}};
    float lo[]={b->x-b->sx/2,b->y-b->sy/2,b->z-b->sz/2};
    float hi[]={b->x+b->sx/2,b->y+b->sy/2,b->z+b->sz/2};
    float uv_scale=material==TEX_GRASS?.58f:.8f;
    glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D,world_texture(material));
    glBegin(GL_QUADS);
    for(int face=0;face<6;face++) {
        float light=face==5?1.f:face<2?.84f:.73f;
        glColor3f(b->r*light,b->g*light,b->b*light);
        for(int corner=0;corner<4;corner++) {
            int index=faces[face][corner];
            float x=index&1?hi[0]:lo[0], y=index&2?hi[1]:lo[1], z=index&4?hi[2]:lo[2];
            glTexCoord2f((face==2 || face==3?z:x)*uv_scale,(face>=4?z:y)*uv_scale);
            glVertex3f(x,y,z);
        }
    }
    glEnd(); glDisable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D,0);
}

static void blood_quad(float x,float y,float z,float size,float sx,float sz,int horizontal) {
    float dy=horizontal?0:size,dz=horizontal?size:0;
    glBegin(GL_QUADS);
    glTexCoord2f(0,0); glVertex3f(x-sx,y-dy,z-sz-dz);
    glTexCoord2f(1,0); glVertex3f(x+sx,y-dy,z+sz-dz);
    glTexCoord2f(1,1); glVertex3f(x+sx,y+dy,z+sz+dz);
    glTexCoord2f(0,1); glVertex3f(x-sx,y+dy,z-sz+dz);
    glEnd();
}

static void draw_bullet_blood(const PlayerView *view) {
    unsigned count=enemies.impact_cursor<MAX_BLOOD?enemies.impact_cursor:MAX_BLOOD;
    if(!count) return;
    float angle=view->yaw*PI/180;
    glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D,world_texture(TEX_BLOOD));
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    for(unsigned i=0;i<count;i++) {
        const BloodImpact *p=&enemies.impacts[i];
        float t=p->age;
        if(t>=1.65f) continue;
        float floor=world_surface(&world,p->x,p->z,p->y+.04f)+.023f;
        if(t>.15f && p->y-floor<2.3f) {
            glColor4f(.64f,.64f,.64f,.71f*clampf((1.65f-t)/.60f,0,1));
            blood_quad(p->x,floor,p->z,.24f+t*.20f,.28f+t*.20f,0,1);
        }
        float flight=.56f+p->strength*.08f;
        if(t>flight) continue;
        unsigned particles=18+8*p->strength;
        for(unsigned j=0;j<particles;j++) {
            float spread=j*2.39996f+(p->id%127)*.71f;
            float speed=.65f+(j%7)*.49f+p->strength*.21f;
            float x=p->x+cosf(spread)*t*speed, z=p->z+sinf(spread)*t*speed;
            float y=p->y+t*(.40f+(j%6)*.46f)-5.2f*t*t;
            if(y<=floor) continue;
            float size=.024f+(j%5)*.010f+t*.031f;
            glColor4f(1,.72f,.69f,clampf(1-t/flight,0,1));
            blood_quad(x,y,z,size,sinf(angle)*size,-cosf(angle)*size,0);
        }
    }
    glDepthMask(GL_TRUE); glDisable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D,0);
}

static void roof(const House *h) {
    float x=h->w/2+.3f,z=h->d/2+.3f;
    glPushMatrix(); glTranslatef(h->x,h->h,h->z);
    if(option[TEXTURES] && !casting) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D,world_texture(h->main_house?TEX_BRICK:TEX_WOOD)); }
    glColor3f(.58f,.27f,.13f);
    glBegin(GL_TRIANGLES);
    for(int side=-1;side<=1;side+=2) {
        glTexCoord2f(0,0); glVertex3f(-x,0,side*z);
        glTexCoord2f(2*x,0); glVertex3f(x,0,side*z);
        glTexCoord2f(x,1.4f); glVertex3f(0,1.4f,side*z);
    }
    glEnd();
    if(option[TEXTURES] && !casting) glBindTexture(GL_TEXTURE_2D,world_texture(TEX_ROOF));
    glBegin(GL_QUADS);
    for(int side=-1;side<=1;side+=2) {
        glColor3f(side<0?.67f:.52f,side<0?.29f:.20f,.14f);
        glTexCoord2f(0,0); glVertex3f(side*x,0,-z);
        glTexCoord2f(z*2,0); glVertex3f(side*x,0,z);
        glTexCoord2f(z*2,x); glVertex3f(0,1.4f,z);
        glTexCoord2f(0,x); glVertex3f(0,1.4f,-z);
    }
    glEnd(); glDisable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D,0); glPopMatrix();
}
/* Nervuras e faixas pertencem a cada painel, inclusive quando ele quebra. */
static void cargo_detail(const Box *b) {
    int along=b->sx>1.8f && fabsf(b->z)<16;
    float span=along?b->sx:b->sz, depth=along?b->sz:b->sx;
    glPushMatrix(); glTranslatef(b->x,b->y,b->z);
    if(!along) glRotatef(90,0,1,0);
    for(int s=-1;s<=1;s+=2) {
        float face=s*(depth*.5f+.012f);
        for(int j=0;j<5;j++)
            cube(span*(j-2)*.19f,0,face,.07f,b->sy-.16f,.05f,b->r*.72f,b->g*.72f,b->b*.72f);
        cube(0,b->sy*.5f-.06f,face,span,.12f,.065f,.21f,.24f,.26f);
        cube(0,.78f,face+s*.04f,.45f,.21f,.04f,.98f,.8f,.29f);
    }
    glPopMatrix();
}
static void draw_world(void) {
    if(world.map==MAP_HOME || world.map==MAP_MANSION)
        textured_box(&(Box){.y=-.12f,.sx=78,.sy=.24f,.sz=78,.r=.24f,.g=.43f,.b=.18f},TEX_GRASS);
    else cube(0,-.12f,0,78,.24f,78,.19f,.34f,.14f);
    for(int i=0;i<world.box_count;i++) {
        const Box *b=&world.boxes[i];
        if(world.broken[i/32]&(1u<<(i%32))) continue;
        if(option[DETAILS] && world.map==MAP_YARD && b->solid && b->sy>=2.7f && b->sx>1 && b->sz>1)
            cargo_detail(b);
        Material material=b->material;
        if(world.map==MAP_CITY && (b->sx>=7 || b->sz>=7 || (b->sy>2 && b->solid))) material=TEX_BRICK;
        if(material) textured_box(b,material);
        else cube(b->x,b->y,b->z,b->sx,b->sy,b->sz,b->r,b->g,b->b);
    }
    for(int i=0;option[DEBRIS] && i<RUBBLE;i++) {
        const Fragment *p=&world.fragments[i];
        if(p->life<=0) continue;
        float s=p->size*fminf(1,p->life*5);
        glPushMatrix(); glTranslatef(p->x,p->y,p->z); glRotatef(p->angle,!p->axis,0,p->axis);
        if(p->material) textured_box(&(Box){.sx=s,.sy=s*p->aspect,.sz=s*p->depth,
            .r=p->r,.g=p->g,.b=p->b},p->material);
        else cube(0,0,0,s,s*p->aspect,s*p->depth,p->r,p->g,p->b);
        glPopMatrix();
    }
    static const char *const storefronts[]={"ROUPAS","PADARIA","CONVENIENCIA","ESCRITORIOS"};
    for(int i=0;!casting && option[DETAILS] && i<world.building_count;i++) {
        const Building *b=&world.buildings[i];
        if(hypotf(b->x-game.x,b->z-game.z)>19) continue;
        if(world.damage_id && world_ray(&world,(float[]){b->x,2.65f,b->z+4.3f},(float[]){0,0,-1},.5f)>.48f) continue;
        glColor3f(.94f,.87f,.66f);
        glRasterPos3f(b->x-1.12f,2.65f,b->z+4.18f);
        for(const char *p=storefronts[b->kind];*p;p++)
            glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12,(unsigned char)*p);
    }
    for(int i=0;i<world.tree_count;i++) {
        Tree *t=&world.trees[i];
        if(world.damage_id) {
            int cut=0;
            for(int j=0;j<world.box_count;j++) if((world.broken[j/32]&(1u<<(j%32))) &&
                world.boxes[j].x==t->x && world.boxes[j].z==t->z) { cut=1; break; }
            if(cut) continue;
        }
        glPushMatrix(); glTranslatef(t->x,2*t->scale,t->z);
        glRotatef(-90,1,0,0); glColor3f(.08f,.23f,.10f);
        glutSolidCone(1.5*t->scale,3.5*t->scale,8,1);
        glTranslatef(0,0,1.1f*t->scale); glColor3f(.12f,.31f,.13f);
        glutSolidCone(1.25*t->scale,3*t->scale,8,1); glPopMatrix();
    }
    for(int i=0;i<world.house_count;i++) {
        House *h=&world.houses[i];
        if(world.map!=MAP_MANSION && !(world.roofs&(1u<<i))) roof(h);
        if(h->open!=2) {
        glPushMatrix(); glTranslatef(h->x-.7f,0,h->z+h->d/2+.11f);
        glRotatef(h->door*90,0,1,0);
        Box door={.x=.7f,.y=1.2f,.sx=1.4f,.sy=2.4f,.sz=.12f,
                  .r=h->main_house?.23f:.48f,.g=.28f,.b=.20f};
        textured_box(&door,TEX_WOOD);
        cube(1.22f,1.15f,.09f,.1f,.1f,.1f,.82f,.65f,.24f); glPopMatrix();
        }
        float origin[]={h->x+h->w*.32f,1.7f,h->z+h->d/2+.4f},toward[]={0,0,-1};
        if(world.map==MAP_HOME && world_ray(&world,origin,toward,.65f)<.64f) {
        /* Janelas decorativas na fachada: nao atravessaveis. */
        cube(h->x+h->w*.32f,1.7f,h->z+h->d/2+.12f,.9f,.95f,.04f,.16f,.39f,.43f);
        cube(h->x+h->w*.32f,1.7f,h->z+h->d/2+.15f,.06f,1,.05f,.2f,.13f,.08f);
        cube(h->x+h->w*.32f,1.7f,h->z+h->d/2+.15f,.95f,.06f,.05f,.2f,.13f,.08f);
        }
        if(!game.ammo_taken[i]) {
            cube(h->x,.22f,h->z-1.1f,.5f,.44f,.4f,.2f,.35f,.12f);
            cube(h->x,.23f,h->z-.89f,.34f,.10f,.01f,.9f,.76f,.21f);
        }
    }
    if(world.map==MAP_HOME && !(world.roofs&1u)) {
    cube(1.8f,3.8f,0,.8f,1.6f,.9f,.4f,.4f,.4f);
    cube(1.8f-2.5f*(1-game.chimney),4.9f-4.5f*(1-game.chimney),0,
         1.3f,.5f,1.3f,.28f,.28f,.3f);
    }
    /* Limite fisico do mapa assinalado por cerca. */
    for(int i=-36;i<=36;i+=4) {
        cube((float)i,.8f,37,.16f,1.6f,.16f,.26f,.21f,.13f);
        cube((float)i,.8f,-37,.16f,1.6f,.16f,.26f,.21f,.13f);
        cube(37,.8f,(float)i,.16f,1.6f,.16f,.26f,.21f,.13f);
        cube(-37,.8f,(float)i,.16f,1.6f,.16f,.26f,.21f,.13f);
    }
    for(int i=0;i<2;i++) {
        float y=.5f+i*.65f;
        cube(0,y,37,74,.09f,.09f,.34f,.28f,.17f); cube(0,y,-37,74,.09f,.09f,.34f,.28f,.17f);
        cube(37,y,0,.09f,.09f,74,.34f,.28f,.17f); cube(-37,y,0,.09f,.09f,74,.34f,.28f,.17f);
    }
}
static void draw_objectives(void) {
    const Campaign *c=&enemies.campaign;
    if(world.map==MAP_CITY) {
        for(int i=0;i<world.supply_count;i++) if(!(c->collected&(1u<<i))) {
            const Supply *item=&world.supplies[i];
            float x=item->x,z=item->z;
            if(item->water) {
                cube(x,.31f,z,.32f,.62f,.36f,.26f,.66f,.87f);
                cube(x,.66f,z,.16f,.09f,.16f,.84f,.92f,.93f);
            } else {
                cube(x,.22f,z,.49f,.44f,.51f,.52f,.32f,.13f);
                cube(x,.25f,z+.258f,.36f,.19f,.02f,.92f,.73f,.31f);
            }
        }
    } else if(world.map==MAP_FOREST && c->deer_alive) {
        glPushMatrix(); glTranslatef(c->deer_x,0,c->deer_z); glRotatef(90-c->deer_yaw,0,1,0);
        cube(0,.82f,0,.51f,.49f,1.10f,.55f,.33f,.18f);
        cube(0,1.02f,.45f,.24f,.55f,.27f,.63f,.40f,.24f);
        cube(0,1.33f,.60f,.31f,.24f,.36f,.62f,.45f,.30f);
        for(int side=-1;side<=1;side+=2) {
            cube(side*.17f,.35f,-.36f,.105f,.70f,.11f,.47f,.31f,.22f);
            cube(side*.17f,.35f,.36f,.105f,.70f,.11f,.47f,.31f,.22f);
            cube(side*.16f,1.48f,.50f,.10f,.15f,.13f,.62f,.44f,.27f);
            cube(side*.12f,1.55f,.55f,.035f,.26f,.045f,.74f,.58f,.41f);
        }
        glPopMatrix();
    } else if(world.map==MAP_MANSION) {
        for(int i=0;i<TRAP_COUNT;i++) {
            float x=trap_sites[i][0],z=trap_sites[i][1], state=c->traps[i];
            cube(x,.025f,z,.95f,.05f,.90f,state>1?.50f:.32f,state==1?.68f:.36f,.14f);
            if(state<=0) continue;
            if(i==0) {
                cube(x,.45f,z,.18f,.68f,.16f,.34f,.25f,.16f);
                cube(x,.76f,z,.15f,.12f,.68f,.23f,.24f,.25f);
            } else if(i==1) {
                cube(x,.14f,z,.66f,.13f,.48f,.39f,.40f,.42f);
                cube(x-.24f,.20f,z,.14f,.13f,.49f,.59f,.60f,.61f);
                cube(x+.24f,.20f,z,.14f,.13f,.49f,.59f,.60f,.61f);
            } else {
                float y=state>8?1.25f:2.42f;
                cube(x,y,z,.10f,.45f,.09f,.51f,.36f,.21f);
                cube(x,y-.18f,z,.39f,.25f,.14f,.56f,.58f,.58f);
            }
        }
    }
}
static void puff(void) {
    for(int i=0;i<48;i++) if(smoke[i].life<=0) {
        smoke[i]=(Smoke){1.8f,5.2f,0,1,.28f}; break;
    }
}
static void draw_smoke(void) {
    /* Ordenacao de tras para frente pela distancia da camera. */
    int order[48],n=0;
    for(int i=0;i<48;i++) if(smoke[i].life>0) order[n++]=i;
    for(int i=0;i<n;i++) for(int j=i+1;j<n;j++) {
        Smoke *a=&smoke[order[i]],*b=&smoke[order[j]];
        float da=(a->x-game.x)*(a->x-game.x)+(a->y-game.y)*(a->y-game.y)+(a->z-game.z)*(a->z-game.z);
        float db=(b->x-game.x)*(b->x-game.x)+(b->y-game.y)*(b->y-game.y)+(b->z-game.z)*(b->z-game.z);
        if(db>da) { int k=order[i]; order[i]=order[j]; order[j]=k; }
    }
    glDepthMask(GL_FALSE);
    for(int j=0;j<n;j++) {
        Smoke *p=&smoke[order[j]]; glColor4f(.75f,.77f,.75f,p->life*.45f);
        glPushMatrix(); glTranslatef(p->x,p->y,p->z); glutSolidCube(p->size); glPopMatrix();
    }
    glDepthMask(GL_TRUE);
}
static void rect(float x,float y,float w,float h,float r,float g,float b) {
    glColor3f(r,g,b); glBegin(GL_QUADS);
    glVertex2f(x,y); glVertex2f(x+w,y); glVertex2f(x+w,y+h); glVertex2f(x,y+h); glEnd();
}
static void text(float x,float y,const char *s) {
    glRasterPos2f(x,y);
    while(*s) {
        if(s[0]=='[' && s[1] && s[2]==']' && strchr("EBVZGRT",s[1])) {
            glutBitmapCharacter(GLUT_BITMAP_8_BY_13,'[');
            const char *b=button_name(tolower(s[1]));
            while(*b) glutBitmapCharacter(GLUT_BITMAP_8_BY_13,*b++);
            s+=2;
        }
        glutBitmapCharacter(GLUT_BITMAP_8_BY_13,*s++);
    }
}
#include "spectator.inc"
#include "loadout.inc"
static void draw_roster(void) {
    char line[80];
    int count=0;
    for(int i=0;i<LAN_PLAYERS;i++) count+=lan.members[i].active;
    int step=(int)clampf((height-86.f)/fmaxf(1,count),15,24);
    int x=width/2-209,top=(height+count*step+68)/2;
    rect(x,top-count*step-68,418,count*step+68,.035f,.055f,.052f);
    rect(x,top-3,418,3,.84f,.65f,.28f);
    snprintf(line,sizeof line,"%s   /   %d DE %d",lan.versus?"VERSUS":"HORDA",count,LAN_PLAYERS);
    glColor3f(.97f,.84f,.60f); text(x+14,top-23,line);
    glColor3f(.61f,.73f,.69f); text(x+14,top-45,"JOGADOR"); text(x+176,top-45,"SITUACAO"); text(x+337,top-45,"PING");
    int y=top-54;
    for(int i=0;i<LAN_PLAYERS;i++) {
        const LanMember *m=&lan.members[i];
        if(!m->active) continue;
        y-=step;
        int me=lan.slot==i;
        rect(x+8,y,402,step-1,me?.18f:.075f,me?.24f:.105f,me?.16f:.095f);
        glColor3f(.91f,.92f,.83f);
        snprintf(line,sizeof line,"J%d%s%s",i+1,i?"":" HOST",me?" (voce)":"");
        text(x+14,y+(step-12)/2+2,line);
        if(lan.versus && m->side==SIDE_BLUE) glColor3f(.41f,.75f,1);
        if(lan.versus && m->side==SIDE_RED) glColor3f(1,.48f,.39f);
        const char *role[]={"Escolhendo","Azul","Vermelho","Espectador"};
        text(x+176,y+(step-12)/2+2,lan.versus?role[m->side]:m->player.health>0?"Em jogo":"Caido");
        unsigned ms=lan.ping[i];
        glColor3f(ms>90?1:.54f,ms>160?.42f:.86f,.52f);
        if(i && !ms) strcpy(line,"...");
        else snprintf(line,sizeof line,"%u ms",ms);
        text(x+337,y+(step-12)/2+2,line);
    }
}
static void hud(void) {
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); gluOrtho2D(0,width,0,height);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG);
    if(watching()) {
        watch_hud(); if(roster) draw_roster(); glEnable(GL_FOG); glEnable(GL_DEPTH_TEST);
        glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
        return;
    }
    int unarmed=game.frenzy || infection_warning(&game);
    if(scoped()) optic();
    else if(enemies.health<=0 || (lan.versus && (lan.winner || !versus_live(&lan)))) {
        /* O painel central substitui a mira. */
    } else if(game.fallen) {
        glColor3f(1,.86f,.61f);
        text(width/2-114,96,game.fallen==2?"Levantando...":"Mouse para girar a camera");
    } else if(!grapple_busy(&enemies) && !unarmed) {
    rect(width/2-9,height/2-1,6,2,.9f,.9f,.75f); rect(width/2+3,height/2-1,6,2,.9f,.9f,.75f);
    rect(width/2-1,height/2+3,2,6,.9f,.9f,.75f); rect(width/2-1,height/2-9,2,6,.9f,.9f,.75f);
    }
    rect(0,0,width,76,.055f,.038f,.039f);
    rect(0,73,width,3,.46f,.105f,.105f);
    for(int i=0;i<width/23+1;i++)
        rect(i*23.f,73,5+(i%5)*2,3,.68f,.25f,.18f);
    char line[160]; snprintf(line,sizeof line,"%s  |  MUNICAO %02d/%02d    RESERVA %03d    %s",
        weapons[game.weapon].name,game.magazine,weapons[game.weapon].capacity,game.reserve,
        game.reloading?"RECARREGANDO...":game.magazine==0?"[R] RECARREGAR":"");
    if(game.fists && game_next(&game,&world,-1)<0)
        snprintf(line,sizeof line,"PUNHOS   |   [%s] Escolha um atalho no inventario",button_name('i'));
    else if(game.fists) snprintf(line,sizeof line,"PUNHOS   |   %s   |   %s para voltar",!game.chain?"GUARDA":game.combo==3?"UPPERCUT":game.combo==2?"CRUZADO DIR":"CRUZADO ESQ",button_name('f'));
    if(game.hybrid) {
        const char *names[]={"","VIRAL","MUSCULOSO","GOSMENTO"};
        char ability[120];
        if(game.hybrid==H_MUSCLE) snprintf(ability,sizeof ability,"MUSCULOSO  |  [%s] Punhos devastadores",button_name('f'));
        else snprintf(ability,sizeof ability,"%s  |  [%s] Punhos  |  %s %s",names[game.hybrid],button_name('f'),
            button_name(RIGHT),game.cooldown>0?"Recarregando":game.hybrid==H_VIRAL?"Saltar e dilacerar":"Segurar tentaculo");
        glColor3f(.75f,1,.34f); text(18,89,ability);
    }
    glColor3f(.94f,.78f,.62f); text(18,15,unarmed?"MAOS VAZIAS":line);
    if(enemies.health>0 && !unarmed) weapon_hud();
    snprintf(line,sizeof line,"A Casa   |   [%s] Inventario",button_name('i'));
    glColor3f(.9f,.9f,.8f); text(18,height-24,line);
    if(lan.role) text(18,height-105,lan.status);
    if(lan.role==LAN_GUEST && lan.ready && lan.snapshot_age>.16f) {
        glColor3f(1,.70f,.27f);
        text(width-155,height-105,"REDE INSTAVEL");
    }
    if(!unarmed && !grapple_busy(&enemies) && game_near_door(&game,&world)>=0) text(width/2-110,height/2+30,"[E] Abrir / fechar porta");
    if(!unarmed && game.reloading && !grapple_busy(&enemies)) {
        rect(width/2-80,height/2-36,160,6,.16f,.16f,.16f);
        rect(width/2-80,height/2-36,160*(1-game.reload_left/weapons[game.weapon].reload),6,.88f,.65f,.23f);
    }
    if(!enemies.wave.enabled && !lan.versus) {
    int button_x=width-245,button_y=height-44;
    rect((float)button_x,(float)button_y,227,32,enemies.spawning?.26f:.12f,.19f,.10f);
    glColor3f(.96f,.85f,.54f);
    text((float)button_x+12,(float)button_y+12,enemies.spawning?"[Z] SPAWN: LIGADO":"[Z] SPAWN: DESLIGADO");
    }
    snprintf(line,sizeof line,"VIDA %03d   ZUMBIS %02d   ABATES %03d",enemies.health,enemies_alive(&enemies),enemies.kills);
    if(lan.versus) {
        const LanMember *me=&lan.members[lan.slot];
        int mid=width/2;
        rect(mid-172,height-43,344,33,.045f,.055f,.07f);
        rect(mid-172,height-43,172,3,.12f,.52f,.99f);
        rect(mid,height-43,172,3,.97f,.2f,.16f);
        glColor3f(.94f,.95f,1);
        snprintf(line,sizeof line,"AZUL  %02d     META %02d     %02d  VERMELHO",lan.score[0],VERSUS_LIMIT,lan.score[1]);
        text(mid-146,height-31,line);
        if(lan.winner || !versus_live(&lan) || enemies.health<=0) {
            rect(mid-205,height/2-39,410,79,.045f,.055f,.07f);
            glColor3f(1,.84f,.5f);
            if(lan.winner) snprintf(line,sizeof line,"%s  |  %s venceu",lan.winner==me->side?"VITORIA":"DERROTA",lan.winner==1?"Azul":"Vermelho");
            else if(!versus_live(&lan)) snprintf(line,sizeof line,"PATIO 07  |  Aguardando adversario");
            else snprintf(line,sizeof line,"Eliminado  |  Retorno em %d s",(int)ceilf(me->respawn));
            text(mid-4*(int)strlen(line),height/2+6,line);
            const char *hint=lan.winner?(lan.role==LAN_HOST?"[T] Nova partida":"Aguarde o anfitriao") :
                !versus_live(&lan)?"Esc > Multiplayer para ver o IP e a porta":"O placar e da equipe";
            text(mid-4*(int)strlen(hint),height/2-19,hint);
        }
        snprintf(line,sizeof line,"VIDA %03d    PATIO 07   |   EQUIPE %s    %s",enemies.health,
                 me->side==1?"AZUL":"VERMELHA",me->shield>0 && versus_live(&lan)?"PROTEGIDO":"");
    }
    glColor3f(.94f,.76f,.65f); text(18,54,line);
    rect(18,37,130,8,.24f,.12f,.13f);
    rect(18,37,130*clampf(enemies.health/100.f,0,1),8,.69f,.16f,.15f);
    if(enemies.wave.enabled) {
        int vote_count=0;
        for(int i=0;i<LAN_PLAYERS;i++) vote_count+=(enemies.wave.votes>>i)&1;
        if(enemies.wave.rest>0 && enemies.wave.number%5==0)
            snprintf(line,sizeof line,"PRAZO DO OBJETIVO %02ds | [B] LOJA | $%d",
                (int)ceilf(enemies.wave.rest),game.wallet);
        else if(enemies.wave.rest>0) snprintf(line,sizeof line,
            "PREPARACAO %02ds | [B] LOJA | [V] PULAR %d/%d | $%d",
            (int)ceilf(enemies.wave.rest),vote_count,enemies.wave.players,game.wallet);
        else snprintf(line,sizeof line,"ONDA %d | RESTAM %d | $%d | ARMAS %s %s %s %s",
            enemies.wave.number,enemies.wave.pending+enemies_alive(&enemies),game.wallet,
            button_name('1'),button_name('2'),button_name('3'),button_name('4'));
        rect(12,height-131,(float)strlen(line)*8+12,19,.105f,.053f,.044f);
        rect(12,height-131,3,19,.66f,.19f,.13f);
        glColor3f(.96f,.85f,.54f); text(18,height-125,line);
    }
    if(world.map!=MAP_HOME && enemies.wave.enabled) {
        const Campaign *c=&enemies.campaign;
        const char *objective="BASE MILITAR | APENAS ESPECIAIS";
        if(world.map==MAP_CITY) {
            snprintf(line,sizeof line,"CIDADE | COMIDA %d/15  AGUA %d/10",c->food,c->water);
            objective=line;
        } else if(world.map==MAP_FOREST) {
            snprintf(line,sizeof line,"MATA | CERVOS %d/5",c->hunted);
            objective=line;
        } else if(world.map==MAP_MANSION) objective="CASA ABANDONADA | SOBREVIVA 5 ONDAS";
        glColor3f(.95f,.84f,.56f); text(18,height-149,objective);
    }
    if(game.infected) {
        glColor3f(1,.43f,.37f);
        if(game.frenzy) snprintf(line,sizeof line,"SURTO - APERTE [E] %d/%d",game.taps,6+3*game.episodes);
        else if(infection_warning(&game)) snprintf(line,sizeof line,"SURTO IMINENTE | %.1fs",game.infection_clock);
        else snprintf(line,sizeof line,"INFECTADO | PROXIMO SURTO %.0fs",ceilf(game.infection_clock));
        text(width/2-145,85,line);
        if(game.frenzy) {
            glColor4f(.69f,.05f,.06f,.22f); glBegin(GL_QUADS);
            glVertex2i(0,0); glVertex2i(width,0); glVertex2i(width,height); glVertex2i(0,height); glEnd();
            glColor4f(.45f,.02f,.04f,.73f); glBegin(GL_LINES);
            for(int i=1;i<10;i++) for(int side=0;side<2;side++) {
                float x=side?(float)width:0, d=side?-1:1, y=height*i/10.f;
                float tip=x+d*(20+i%3*9), mid=y+17*sinf(i*3.f);
                glVertex2f(x,y); glVertex2f(tip,mid);
                glVertex2f(tip,mid); glVertex2f(tip+d*18,mid-17);
                glVertex2f(tip,mid); glVertex2f(tip+d*32,mid+10);
            }
            glEnd();
        }
    }
    if(enemies.feedback>0) {
        glColor3f(enemies.last_headshot?1:.8f,enemies.last_headshot?.35f:.85f,.15f);
        text(width/2-72,height/2+57,enemies.last_headshot?"ACERTO NA CABECA":"ALVO ATINGIDO");
        glBegin(GL_LINES);
        glVertex2f(width/2-12,height/2-12); glVertex2f(width/2-6,height/2-6);
        glVertex2f(width/2+12,height/2-12); glVertex2f(width/2+6,height/2-6);
        glVertex2f(width/2-12,height/2+12); glVertex2f(width/2-6,height/2+6);
        glVertex2f(width/2+12,height/2+12); glVertex2f(width/2+6,height/2+6); glEnd();
    }
    if(enemies.hurt>0) {
        rect(0,38,7,height-38,.65f,.05f,.04f); rect(width-7,38,7,height-38,.65f,.05f,.04f);
    }
    if(help && !lan.versus && !scoped()) {
        glColor3f(.92f,.92f,.82f);
        snprintf(line,sizeof line,"%s %s %s %s mover  |  %s correr  |  %s pular  |  %s atirar  |  [R] recarregar",
            button_name('w'),button_name('a'),button_name('s'),button_name('d'),
            button_name(RUN),button_name(' '),button_name(SHOOT));
        text(18,height-49,line);
        text(18,height-67,"[E] chutar / usar / escapar  |  Corra, pule e chute para dar uma voadora");
        snprintf(line,sizeof line,"ESC pausa  |  [T] reiniciar  |  %s ajuda  |  %s punhos  |  %s ou %s agachar / deslizar",button_name('h'),button_name('f'),button_name('c'),button_name(CTRL_KEY));
        text(18,height-85,line);
    }
    draw_grapple_overlay(&enemies,width,height,button_name('e'));
    if(!locked && screen==PLAY && (enemies.health>0 || grapple_animating(&enemies))) {
        rect(width/2-190,height/2-45,380,90,.08f,.1f,.08f);
        glColor3f(.95f,.85f,.55f); text(width/2-145,height/2+10,lan.role?"LAN ATIVA - ESC PARA VOLTAR":"PAUSADO - ESC OU CLIQUE PARA VOLTAR");
        if(!lan.versus && lan.role!=LAN_GUEST) text(width/2-145,height/2-17,"Clique em SPAWN para ligar/desligar");
    }
    const LanMember *body=&lan.members[lan.slot];
    float revive_progress=0;
    if(!lan.versus && enemies.health<=0 && !grapple_animating(&enemies)) {
        rect(width/2-210,height/2-42,420,84,.12f,.045f,.035f);
        glColor3f(1,.68f,.4f); text(width/2-55,height/2+8,lan.ready?"VOCE CAIU":"VOCE MORREU");
        int living=0;
        for(int i=0;i<LAN_PLAYERS;i++)
            living|=lan.members[i].active && lan.members[i].player.health>0;
        if(lan.ready && living) {
            text(width/2-145,height/2-17,body->drag_owner?"Um parceiro esta arrastando voce":"Aguarde o resgate dos seus parceiros");
            revive_progress=body->revive_progress;
        } else
            text(width/2-148,height/2-17,lan.role==LAN_GUEST?"Aguarde o anfitriao reiniciar":"[T] Reiniciar");
    } else if(!lan.versus && enemies.health>0 && !grapple_busy(&enemies) && !game.frenzy && !infection_warning(&game) && lan.ready) {
        int dragged=lan_dragged_body(&lan,lan.slot);
        int target=lan_rescue_target(&lan,&world,&game);
        glColor3f(1,.84f,.57f);
        if(dragged>=0) {
            snprintf(line,sizeof line,"[G] Soltar J%d",dragged+1);
            text(width/2-55,height/2-52,line);
        } else if(target>=0) {
            snprintf(line,sizeof line,"J%d | [E] Segure para reanimar | [G] Arrastar",target+1);
            text(width/2-179,height/2-52,line);
        }
        for(int i=0;i<LAN_PLAYERS;i++)
            if(lan.members[i].active && lan.members[i].reviver==lan.slot+1)
                revive_progress=lan.members[i].revive_progress;
    }
    if(revive_progress>0) {
        rect(width/2-105,height/2-67,210,10,.13f,.13f,.12f);
        rect(width/2-105,height/2-67,210*clampf(revive_progress/LAN_REVIVE_SECONDS,0,1),10,.30f,.73f,.41f);
    }
    if(roster && lan.role) draw_roster();
    glEnable(GL_FOG); glEnable(GL_DEPTH_TEST);
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
}
static void weapon_barrel(float y,float z,float radius,float length,float shade) {
    glPushMatrix();
    glTranslatef(0,y,z);
    glColor3f(shade,shade+.018f,shade+.027f);
    glutSolidCylinder(radius,length,10,1);
    glPopMatrix();
}

/* Todos os modelos usam o punho como origem e apontam para +Z. */
static void draw_weapon_model(int weapon,float kick,float reload) {
    const float steel=.19f, dark=.095f;
    float muzzle;
    cube(0,-.075f,.01f,.12f,.22f,.13f,.18f,.19f,.19f);
    cube(0,-.025f,.16f,.095f,.041f,.17f,dark,dark,dark);
    switch(weapon) {
    case PISTOL:
        cube(0,.078f,.14f-kick*.026f,.14f,.129f,.36f,steel,.225f,.26f);
        cube(0,.018f,.13f,.125f,.054f,.34f,dark,.10f,.105f);
        cube(0,.154f,.04f,.065f,.023f,.034f,.08f,.09f,.10f);
        cube(0,.153f,.29f,.032f,.028f,.026f,.83f,.80f,.62f);
        weapon_barrel(.071f,.29f,.039f,.055f,.11f);
        for(int j=0;j<4;j++) cube(.073f,.082f,.005f+j*.027f,.007f,.084f,.011f,.11f,.13f,.15f);
        muzzle=.35f;
        break;
    case SHOTGUN:
        cube(0,.047f,.12f,.15f,.146f,.31f,.26f,.26f,.27f);
        cube(0,-.01f,-.20f,.145f,.19f,.37f,.47f,.31f,.16f);
        weapon_barrel(.083f,.23f,.046f,.74f,.14f);
        weapon_barrel(-.007f,.28f,.033f,.55f,.11f);
        cube(0,-.005f,.48f-kick*.09f-reload*.11f,.137f,.126f,.29f,.46f,.27f,.13f);
        for(int j=0;j<6;j++) cube(0,.058f,.37f+j*.037f-kick*.09f-reload*.11f,.14f,.015f,.016f,.26f,.17f,.10f);
        cube(0,.132f,.928f,.022f,.033f,.025f,.81f,.71f,.40f);
        muzzle=.98f;
        break;
    case RIFLE:
        cube(0,.070f,.18f,.15f,.17f,.46f,.19f,.22f,.18f);
        cube(0,.014f,-.23f,.14f,.19f,.32f,.14f,.17f,.15f);
        cube(0,.043f,.50f,.155f,.135f,.30f,.23f,.26f,.21f);
        cube(0,-.04f-reload*.13f,.24f,.105f,.22f,.15f,.12f,.13f,.13f);
        cube(0,-.16f-reload*.13f,.22f,.105f,.095f,.14f,.11f,.12f,.12f);
        for(int j=0;j<6;j++) cube(0,.116f,.345f+j*.054f,.166f,.02f,.023f,.11f,.13f,.12f);
        weapon_barrel(.073f,.64f,.031f,.27f,.12f);
        weapon_barrel(.073f,.86f,.044f,.07f,.14f);
        cube(0,.19f,.12f,.09f,.079f,.085f,.12f,.13f,.12f);
        cube(0,.157f,.71f,.069f,.10f,.032f,.11f,.12f,.11f);
        muzzle=.94f;
        break;
    default:
        cube(0,.04f,.14f,.175f,.16f,.49f,.26f,.30f,.25f);
        cube(0,-.02f,-.24f,.135f,.18f,.38f,.30f,.34f,.26f);
        cube(0,.024f,.48f,.148f,.10f,.31f,.33f,.37f,.27f);
        cube(0,-.08f-reload*.08f,.22f,.106f,.16f,.13f,.15f,.17f,.15f);
        weapon_barrel(.092f,.43f,.033f,.68f,.14f);
        weapon_barrel(.092f,1.06f,.055f,.09f,.12f);
        cube(0,.15f,.20f,.11f,.088f,.23f,.11f,.13f,.13f);
        weapon_barrel(.22f,.035f,.057f,.39f,.10f);
        weapon_barrel(.22f,.34f,.077f,.135f,.12f);
        weapon_barrel(.22f,.474f,.059f,.008f,.27f);
        cube(.114f,.091f,.13f-reload*.11f,.12f,.034f,.048f,.34f,.37f,.40f);
        muzzle=1.16f;
        break;
    }
    if(kick>0) {
        glPushMatrix();
        glTranslatef(0,.079f,muzzle+.069f);
        glScalef(.07f+kick*.065f,.079f+kick*.062f,.10f+kick*.18f);
        glColor3f(1,.70f,.13f); glutSolidOctahedron();
        glPopMatrix();
    }
}

static float weapon_reload_pose(const Game *g) {
    if(!g->reloading) return 0;
    float fraction=clampf(g->reload_left/weapons[g->weapon].reload,0,1);
    return sinf(fraction*PI);
}

static float smooth_step(float t) {
    t=clampf(t,0,1);
    return t*t*(3-2*t);
}

static float kick_extension(const Game *g) {
    float elapsed=KICK_SECONDS-g->kick_left;
    const float hold_end=KICK_IMPACT+.075f;
    if(elapsed<=KICK_IMPACT) return smooth_step((elapsed-.045f)/(KICK_IMPACT-.045f));
    return 1-smooth_step((elapsed-hold_end)/.26f);
}

static void kick_leg_section(const float from[3],const float to[3],float width,float depth,
                             float r,float g,float b) {
    float dx=to[0]-from[0],dy=to[1]-from[1],dz=to[2]-from[2];
    float length=sqrtf(dx*dx+dy*dy+dz*dz);
    if(length<.001f) return;
    glPushMatrix();
    glTranslatef((from[0]+to[0])*.5f,(from[1]+to[1])*.5f,(from[2]+to[2])*.5f);
    glRotatef(atan2f(dx,dz)*180/PI,0,1,0);
    glRotatef(atan2f(hypotf(dx,dz),dy)*180/PI,1,0,0);
    cube(0,0,0,width,length+.035f,depth,r,g,b);
    glPopMatrix();
}

static void draw_first_person_kick(const Game *g,float extension) {
    float elapsed=KICK_SECONDS-g->kick_left;
    float lift=smooth_step(elapsed/.08f)*(1-smooth_step((elapsed-.39f)/.17f));
    if(lift<=0) return;
    /* Coordenadas em relacao aos olhos. Na extensao maxima a biqueira esta
       no ponto do contato validado pela simulacao. */
    float retracted[]={.23f,-.94f+lift*.51f,-.69f};
    float tip[]={g->kick_side,g->kick_height,-fmaxf(.53f,g->kick_forward)};
    float toe[3];
    for(int k=0;k<3;k++) toe[k]=retracted[k]+(tip[k]-retracted[k])*extension;
    float ankle[]={toe[0]+.075f,toe[1]-.13f,toe[2]+.25f};
    float knee[]={.51f+ankle[0]*.34f,-.97f+.39f*lift-.21f*extension,
                  -.40f+(ankle[2]+.40f)*.56f};
    const float hip[]={.58f,-1.15f,-.20f};
    glPushMatrix();
    glRotatef(-g->pitch,1,0,0);
    kick_leg_section(hip,knee,.27f,.27f,.17f,.23f,.29f);
    kick_leg_section(knee,ankle,.21f,.23f,.14f,.19f,.24f);
    glTranslatef(toe[0]+.027f,toe[1]-.037f,toe[2]+.163f);
    glRotatef(-18+extension*10,1,0,0);
    cube(.050f,-.029f,.09f,.25f,.29f,.19f,.24f,.16f,.10f);
    cube(0,-.013f,-.02f,.318f,.25f,.32f,.36f,.24f,.15f);
    cube(0,-.10f,-.05f,.319f,.129f,.27f,.46f,.32f,.20f);
    cube(0,-.158f,.006f,.335f,.057f,.355f,.10f,.08f,.067f);
    for(int i=0;i<3;i++) cube(0,.115f,.048f-i*.050f,.147f,.018f,.024f,.72f,.62f,.46f);
    cube(0,-.066f,-.180f,.286f,.13f,.020f,.52f,.36f,.22f);
    glPopMatrix();
}

#include "fists.inc"
static void draw_first_person_weapon(const Game *g) {
    float kick=clampf(g->flash_left/.09f,0,1);
    float reload=weapon_reload_pose(g);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    gluPerspective(65,(float)width/height,.035,6);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glClear(GL_DEPTH_BUFFER_BIT); glEnable(GL_DEPTH_TEST); glDisable(GL_FOG);
    float extension=kick_extension(g);
    draw_first_person_kick(g,extension);
    glTranslatef(.19f+sinf(g->bob)*.022f*g->motion-extension*.28f,-.27f-reload*.14f-extension*.32f,-.65f+kick*.062f);
    float run=g->run_pose*(1-extension)*(1-reload);
    glTranslatef(run*(.065f*sinf(g->bob)-.08f),run*(.042f*cosf(2*g->bob)-.046f),0);
    glRotatef(run*(29+5*sinf(g->bob)),0,1,0);
    glRotatef(run*(-16+6*cosf(g->bob)),0,0,1);
    glRotatef(180,0,1,0);
    glRotatef(-kick*8-reload*23,1,0,0);
    glRotatef(reload*22,0,0,1);
    glScalef(.65f,.65f,.65f);
    draw_weapon_model(g->weapon,kick,reload);
    if(g->hybrid) hybrid_hand(g->hybrid,-1,-.015f,-.117f,.013f,.15f);
    else cube(-.015f,-.117f,.013f,.17f,.15f,.15f,.69f,.50f,.34f);
    float reach=g->weapon==PISTOL?.15f:.37f;
    if(g->hybrid) hybrid_hand(g->hybrid,1,.09f,-.044f-reload*.09f,reach,.112f);
    else cube(.09f,-.044f-reload*.09f,reach,.12f,.085f,.17f,.71f,.52f,.36f);
    cube(-.10f,-.226f,-.11f,.16f,.19f,.39f,.24f,.30f,.28f);
    glEnable(GL_FOG); glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
}

static float orbit_yaw,orbit_pitch;
static int orbit_active;
static float orbit_distance;

static Zombie player_body(int slot) {
    Zombie body=enemies.zombies[MAX_ZOMBIES+slot];
    if(lan.role==LAN_GUEST) {
        float t=clampf(lan.snapshot_age/fmaxf(.001f,lan.snapshot_span),0,1);
        for(int k=0;k<RAGDOLL_PARTS;k++) {
            RagdollPoint *p=&body.rag_points[k];
            for(int j=0;j<3;j++) p->pos[j]=p->previous[j]+(p->pos[j]-p->previous[j])*t;
        }
    }
    return body;
}
static PlayerView orbit_view(void) {
    if(!orbit_active) { orbit_yaw=game.yaw; orbit_pitch=-18; orbit_active=1; }
    Zombie body=player_body(lan.slot);
    const float *chest=body.rag_points[1].pos;
    float t=body.ragdoll==2?smooth_step(body.age/.42f):0;
    float yaw=orbit_yaw+remainderf(game.yaw-orbit_yaw,360)*t;
    float pitch=orbit_pitch+(game.pitch-orbit_pitch)*t;
    float a=yaw*PI/180,p=pitch*PI/180;
    float back[]={-cosf(a)*cosf(p),-sinf(p),-sinf(a)*cosf(p)};
    float origin[]={chest[0],chest[1]+.17f+.24f*t,chest[2]};
    float length=3.65f*(1-t);
    float distance=fmaxf(0,world_ray(&world,origin,back,length+.18f)-.18f);
    /* Quando o chao intercepta a orbita, deslize sobre ele. */
    if(back[1]<0 && distance<length && origin[1]+distance*back[1]<.28f) {
        back[1]=0;
        distance=fmaxf(0,world_ray(&world,origin,back,length+.18f)-.18f);
        back[1]=(.22f-origin[1])/fmaxf(.22f,distance);
        distance=fmaxf(0,world_ray(&world,origin,back,distance+.18f)-.18f);
    }
    orbit_distance=distance*hypotf(hypotf(back[0],back[2]),back[1]);
    return (PlayerView){origin[0]+distance*back[0],origin[1]+distance*back[1],
        origin[2]+distance*back[2],yaw,pitch,0};
}
static int death_camera(void) {
    return enemies.health<=0 && enemies.zombies[MAX_ZOMBIES+lan.slot].state==Z_DEAD;
}
static void draw_fallen_player(int slot,const float *color) {
    Zombie body=player_body(slot);
    int kind=slot==lan.slot?game.hybrid:lan.members[slot].game.hybrid;
    ZombiePart parts[10]; zombie_parts(&body,parts);
    for(int k=0;k<RAGDOLL_PARTS;k++) {
        ZombiePart p=parts[zombie_rag_piece(k)];
        float a[3][3]; zombie_rag_box(&body,k,&p,a);
        float matrix[]={a[0][0],a[0][1],a[0][2],0,a[1][0],a[1][1],a[1][2],0,
                        a[2][0],a[2][1],a[2][2],0,p.x,p.y,p.z,1};
        glPushMatrix(); glMultMatrixf(matrix);
        int piece=zombie_rag_piece(k);
        if(body.detached&(1u<<piece)) cube(0,p.sy*.4f,0,p.sx*.98f,.085f,p.sz*.96f,.52f,.04f,.03f);
        if(k==0) {
            p.sx=p.sy=p.sz=.36f;
            wounded_part(&body,piece,&p,(float[]){.78f,.61f,.42f});
            if(lan.versus) cube(0,.16f,-.01f,.44f,.19f,.46f,color[0],color[1],color[2]);
            else cube(0,.16f,-.01f,.42f,.17f,.43f,.15f,.27f,.31f);
            cube(0,.09f,.207f,.34f,.065f,.075f,.09f,.12f,.15f);
            hybrid_face(kind);
        } else if(k==1) {
            p.sx=.62f; p.sy=.65f; p.sz=.35f; wounded_part(&body,piece,&p,color);
            cube(0,.04f,-.23f,.45f,.46f,.18f,.12f,.20f,.23f);
            cube(0,-.16f,.19f,.53f,.27f,.07f,.15f,.23f,.29f);
            for(int j=-1;j<=1;j++) cube(j*.16f,-.19f,.24f,.12f,.16f,.05f,.26f,.31f,.32f);
            hybrid_chest(kind);
        } else if(k==5 || k==6) wounded_part(&body,piece,&p,(float[]){.14f,.34f,.53f});
        else if(k==7 || k==8) {
            wounded_part(&body,piece,&p,(float[]){.29f,.43f,.55f});
            hybrid_hand(kind,k==7?-1:1,0,0,.165f,.12f);
        } else {
            wounded_part(&body,piece,&p,(float[]){.15f,.22f,.28f});
            if(k>=9) cube(0,-.15f,.045f,.24f,.14f,.34f,.12f,.15f,.15f);
        }
        glPopMatrix();
    }
}
static void draw_teammate(int slot,const Game *view) {
    if(lan.versus && !playing_slot(&lan,slot)) return;
    static const float colors[LAN_PLAYERS][3]={
        {.10f,.43f,.72f}, {.71f,.34f,.16f}, {.26f,.60f,.26f}, {.54f,.32f,.65f}
    };
    const LanMember *member=&lan.members[slot];
    int local=casting && slot==lan.slot;
    const Game *g=local?view:&member->game;
    LanPose pose_net=local?(LanPose){g->x,g->y,g->z,g->yaw,g->bob,g->motion}:lan_view_member(&lan,slot);
    static const float teams[][3]={{.06f,.46f,1},{1,.11f,.08f}};
    const float *color=lan.versus?teams[member->side==2]:colors[slot%4];
    if(g->fallen || enemies.zombies[MAX_ZOMBIES+slot].state==Z_DEAD) {
        if(casting || slot!=lan.slot || orbit_distance>.49f)
            draw_fallen_player(slot,color);
        return;
    }
    const Grapple *grab=&member->player.grab;
    if((local?enemies.health:member->player.health)<=0 || (grab->prone && grab->state!=GRAB_NONE)) {
        float fall=1;
        if(member->player.health>0 && grab->state==GRAB_ENTER)
            fall=clampf(grab->age/GRAB_ENTER_SECONDS,0,1);
        if(member->player.health>0 && grab->state==GRAB_PUSH)
            fall=1-clampf(grab->age/GRAB_PUSH_SECONDS,0,1);
        fall=fall*fall*(3-2*fall);
        glPushMatrix();
        glTranslatef(pose_net.x,fmaxf(.18f,pose_net.y-EYE_HEIGHT+.18f)+(1-fall)*.91f,pose_net.z);
        glRotatef(90-pose_net.yaw,0,1,0);
        glRotatef(-90*(1-fall),1,0,0);
        cube(0,0,.55f,.60f,.26f,.66f,color[0],color[1],color[2]);
        cube(0,-.01f,1.03f,.35f,.25f,.33f,.73f,.54f,.39f);
        if(g->torn)
            cube(0,0,.21f,.51f,.24f,.09f,.42f,.04f,.04f);
        else
            cube(0,0,.07f,.49f,.25f,.33f,.15f,.23f,.29f);
        for(int side=-1;side<=1;side+=2) {
            cube(side*.36f,0,.43f,.15f,.18f,.61f,.14f,.34f,.53f);
            cube(side*.36f,0,.075f,.14f,.15f,.15f,.76f,.58f,.42f);
            cube(side*.16f,0,-.55f,.23f,.25f,.80f,.16f,.22f,.26f);
            cube(side*.16f,0,-1.00f,.24f,.22f,.23f,.12f,.15f,.15f);
        }
        glPopMatrix();
        return;
    }
    if(!casting && !watching() && hypotf(view->x-pose_net.x,view->z-pose_net.z)<.45f) return;
    glPushMatrix();
    glTranslatef(pose_net.x,pose_net.y-EYE_HEIGHT,pose_net.z);
    glRotatef(90-pose_net.yaw,0,1,0);
    float stride=sinf(pose_net.phase)*pose_net.motion;
    float run=g->run_pose*(1-kick_extension(g));
    float low=g->crouch, skid=g->slide>0?low:0;
    glTranslatef(0,-.63f*low,0);
    glTranslatef(0,.91f+.05f*run*fabsf(stride),0);
    glRotatef(10*run+16*low-42*skid,1,0,0);
    glRotatef(7*stride*run,0,1,0);
    glTranslatef(0,-.91f,0);
    float pose=infection_warning(g)?infection_warning_pose(g):0;
    int unarmed=g->fists || g->frenzy || infection_warning(g);
    int holding=g->frenzy && lan_grabbed_player(&lan,slot)>=0;
    float head_y=1.73f-.12f*pose, head_z=.18f*pose;
    float kick=clampf(g->flash_left/.09f,0,1);
    float reload=weapon_reload_pose(g);
    glPushMatrix(); glTranslatef(0,1.25f,0); hybrid_chest(g->hybrid); glPopMatrix();
    cube(0,1.25f,0,.62f,.65f,.35f,color[0],color[1],color[2]);
    cube(0,1.29f,-.23f,.45f,.46f,.18f,.12f,.20f,.23f);
    cube(0,1.09f,.19f,.53f,.27f,.07f,.15f,.23f,.29f);
    for(int j=-1;j<=1;j++) cube(j*.16f,1.06f,.24f,.12f,.16f,.05f,.26f,.31f,.32f);
    for(int side=-1;side<=1;side+=2) {
        if(lan.versus) cube(side*.33f,1.38f,0,.19f,.25f,.32f,color[0],color[1],color[2]);
        else cube(side*.33f,1.38f,0,.18f,.24f,.28f,.14f,.34f,.53f);
        if(g->fists && !g->frenzy && !pose) {
            float t=punch_pose(g,side);
            float shoulder[]={side*.33f,1.38f,0},hand[]={side*(.29f-.22f*t),1.48f+(g->combo==3?.27f:.08f)*t,.39f+t*.56f};
            float pump=run*(1-t)*stride*side;
            hand[1]+=.23f*pump-.18f*run; hand[2]+=.4f*pump;
            float elbow[]={side*(.37f+.06f*run),1.19f+.09f*pump,.12f+.32f*pump-.18f*run};
            kick_leg_section(shoulder,elbow,.16f,.16f,.17f,.3f,.4f);
            kick_leg_section(elbow,hand,.14f,.14f,.25f,.4f,.47f);
            hybrid_hand(g->hybrid,side,hand[0],hand[1],hand[2],.18f);
        } else if(pose>0) {
            cube(side*.33f,1.48f,.19f,.14f,.30f,.16f,.29f,.43f,.55f);
            cube(side*.23f,head_y,.17f,.12f,.16f,.14f,.76f,.58f,.42f);
        } else {
            float swing=g->frenzy&&!holding?stride*side*.31f:kick*.045f;
            if(!unarmed) swing-=reload*.12f;
            float reach=holding?.19f:0;
            cube(side*.30f,1.23f+swing,.23f+reach,.14f,.14f,.34f,.29f,.43f,.55f);
            hybrid_hand(g->hybrid,side,side*.28f,1.24f+swing,.43f+reach,.12f);
        }
        glPushMatrix();
        glTranslatef(side*.16f,.91f,0);
        float leg=stride*side*(g->frenzy?58:34+26*run);
        if(side==1 && kick_extension(g)>0) leg=-kick_extension(g)*86;
        leg-=low*84;
        glRotatef(leg,1,0,0);
        cube(0,-.20f,0,.23f,.43f,.27f,.15f,.22f,.28f);
        glTranslatef(0,-.41f,0);
        glRotatef(kick_extension(g)>0 && side==1?0:fmaxf(0,-leg)*.65f+low*75-skid*(side==1?112:44),1,0,0);
        cube(0,-.18f,0,.20f,.37f,.23f,.13f,.20f,.25f);
        cube(0,-.40f,.057f,.24f,.14f,.34f,.12f,.15f,.15f);
        glPopMatrix();
    }
    glPushMatrix();
    glTranslatef(0,head_y,head_z); glRotatef(36*pose,1,0,0);
    cube(0,0,0,.36f,.36f,.36f,.78f,.61f,.42f);
    if(lan.versus) cube(0,.16f,-.01f,.44f,.19f,.46f,color[0],color[1],color[2]);
    else cube(0,.16f,-.01f,.42f,.17f,.43f,.15f,.27f,.31f);
    cube(0,.09f,.207f,.34f,.065f,.075f,.09f,.12f,.15f);
    hybrid_face(g->hybrid);
    if(g->infected) cube(0,.01f,.185f,.32f,.10f,.025f,.45f,.60f,.22f);
    glPopMatrix();
    if(!unarmed && member->player.grab.state==GRAB_NONE) {
        glPushMatrix();
        glTranslatef(.27f,1.29f-reload*.12f,.43f-kick*.078f);
        glRotatef(-g->pitch-kick*7+reload*24,1,0,0);
        draw_weapon_model(g->weapon,kick,reload);
        glPopMatrix();
    }
    glPopMatrix();
}
#include "lighting.inc"
static void display(void) {
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    gluPerspective(scoped()?18.1:65,(double)width/height,.08,130);
    glMatrixMode(GL_MODELVIEW);
    climate();
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT); glLoadIdentity();
    Game camera=lan_view_game(&lan,&game,&world);
    if(lan.role==LAN_GUEST) camera.flash_left=flash_weapon==game.weapon?local_flash:0;
    PlayerView view=grapple_view(&enemies,&camera);
    if(watching()) view=watch_view();
    else if(game.fallen || death_camera()) view=orbit_view();
    else {
        orbit_active=0;
        view.roll+=sinf(camera.bob)*camera.run_pose*(camera.fists?2.35f:1.4f);
        if(camera.slide>0) view.roll-=7*sinf(PI*camera.slide/SLIDE_TIME);
        if(camera.fists) view.pitch+=.85f*cosf(2*camera.bob)*camera.run_pose;
        view.y+=.038f*camera.run_pose*cosf(2*camera.bob);
    }
    if(game.special==3) { view.roll=5*sinf(game.ability*17); view.pitch-=5*fabsf(sinf(game.ability*17)); }
    float a=view.yaw*PI/180,p=view.pitch*PI/180,r=view.roll*PI/180;
    float fx=cosf(a)*cosf(p),fy=sinf(p),fz=sinf(a)*cosf(p);
    float ux=-cosf(a)*sinf(p)*cosf(r)-sinf(a)*sinf(r);
    float uy=cosf(p)*cosf(r),uz=-sinf(a)*sinf(p)*cosf(r)+cosf(a)*sinf(r);
    gluLookAt(view.x,view.y,view.z,view.x+fx,view.y+fy,view.z+fz,ux,uy,uz);
    Zombie visual[MAX_ZOMBIES];
    const Zombie *shown=enemies.zombies;
    if(lan.role==LAN_GUEST && lan.ready) {
        lan_view_zombies(&lan,visual,enemies.zombies);
        shown=visual;
    }
    render_world(&camera,shown,view);
    if(option[RAIN]) rain_draw();
    if(wave_highlight(&enemies)) highlight_survivors(shown,enemies.wave.elapsed);
    draw_rope(&game);
    if(lan.ready) for(int i=0;i<LAN_PLAYERS;i++)
        if(i!=lan.slot && lan.members[i].active) draw_rope(&lan.members[i].game);
    if(option[PARTICLES]) {
        draw_player_blood(&enemies,&game);
        if(option[TEXTURES]) draw_bullet_blood(&view);
        if(world.map==MAP_HOME && !(world.roofs&1u)) draw_smoke();
    }
    if(watching() && screen==PLAY) hud();
    else if(!watching() && (screen==PLAY || screen==PAUSE || screen==SESSION || screen==SHOP)) {
        glPushAttrib(GL_LIGHTING_BIT|GL_ENABLE_BIT|GL_CURRENT_BIT);
        float intensity=(.49f+.51f*day_factor)*(1-.18f*rainfall);
        GLfloat tint[]={intensity,intensity+.04f*(1-day_factor),intensity+.17f*(1-day_factor),1};
        glEnable(GL_LIGHTING); glEnable(GL_COLOR_MATERIAL);
        glLightModelfv(GL_LIGHT_MODEL_AMBIENT,tint);
        if(!game.fallen && !death_camera() && grapple_busy(&enemies)) draw_grapple_hands(&enemies,(float)width/height);
        else if(!game.fallen && enemies.health>0 && (game.frenzy || infection_warning(&game)))
            draw_infection_hands(&game,(float)width/height,lan_grabbed_player(&lan,lan.slot)>=0);
        else if(!game.fallen && enemies.health>0 && game.fists) draw_fists(&camera);
        else if(!game.fallen && !scoped() && enemies.health>0) draw_first_person_weapon(&camera);
        glPopAttrib();
        hud();
    }
    if(screen!=PLAY) menu_draw();
    glutSwapBuffers();
    if(smoke_test && ++frame_count>=5) {
        GLenum error=glGetError();
        printf("Renderizacao: 5 frames, erro GL = %u\n",(unsigned)error);
        if(error!=GL_NO_ERROR) exit(EXIT_FAILURE);
        glutLeaveMainLoop();
    }
}
static void reshape(int w,int h) {
    width=w>0?w:1; height=h>0?h:1; glViewport(0,0,width,height);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); gluPerspective(65,(double)width/height,.08,130);
    glMatrixMode(GL_MODELVIEW);
    if(locked) glutWarpPointer(width/2,height/2);
}
static void simulation_step(float step) {
    if(lan.role==LAN_HOST || (lan.role==LAN_OFF && enemies.wave.enabled)) {
        local_input.yaw=game.yaw; local_input.pitch=game.pitch;
        local_input.forward=locked?(float)(keys['w']-keys['s']):0;
        local_input.side=locked?(float)(keys['d']-keys['a']):0;
        if(locked && keys[RIGHT]) local_input.actions|=LAN_ALT;
        if(locked && ducking()) local_input.actions|=LAN_DUCK;
        if(locked && sprinting()) local_input.actions|=LAN_SPRINT;
        if(locked && fire_held) local_input.actions|=LAN_AUTO_FIRE;
        if(locked && keys['e']) local_input.actions|=LAN_REVIVE;
        lan_host_step(&lan,&game,&world,&enemies,&local_input,step);
        local_input=(LanInput){0};
    } else {
    float old_doors[MAX_HOUSES];
    for(int j=0;j<world.house_count;j++) old_doors[j]=world.houses[j].door;
    int held=grapple_busy(&enemies);
    if(enemies.health>0) loot_collect(&enemies,&game);
    world.clock=fmodf(world.clock+step,DAY_TIME);
    game.duck=!held && ducking();
    if(held) game.slide=0;
    game.sprint=!held && sprinting();
    melee_update(&enemies,&world,&game,NULL,0,step,fire_held,keys[RIGHT]);
    game_update(&game,&world,step,held?0:(float)(keys['w']-keys['s']),
                held?0:(float)(keys['d']-keys['a']),held?0:keys[' ']);
    keys[' ']=0;
    for(int j=0;j<world.house_count;j++) for(int k=0;k<MAX_ZOMBIES;k++) {
        Zombie *z=&enemies.zombies[k];
        if(z->state!=Z_UNUSED && z->state!=Z_DEAD &&
           door_blocked(&world.houses[j],world.houses[j].door,z->x,z->z,.35f))
            world.houses[j].door=old_doors[j];
    }
    enemies_kick_tick(&enemies,&game,&world);
    enemies_update(&enemies,&world,&game,step);
    if(!held && grapple_busy(&enemies)) grapple_input(&enemies,keys['e']);
    grapple_update(&enemies,&world,&game,step);
    }
    for(int i=0;i<48;i++) if(smoke[i].life>0) {
        smoke[i].life-=step*.45f; smoke[i].y+=step*.7f;
        smoke[i].x+=step*.14f; smoke[i].size+=step*.16f;
    }
    smoke_clock+=step;
    if(smoke_clock>.15f && game.chimney>=1) { puff(); smoke_clock=0; }
}
#include "updater.inc"
static void timer(int value) {
#ifdef _WIN32
    update_poll();
#endif
    (void)value; int now=glutGet(GLUT_ELAPSED_TIME);
    float dt=clampf((now-last_ms)/1000.0f,0,.1f); last_ms=now;
    local_flash=fmaxf(0,local_flash-dt);
    local_cadence=fmaxf(0,local_cadence-dt);
    if(lan.role==LAN_GUEST) {
        if(fire_held && game.weapon==RIFLE) predict_shot();
        lan.outgoing.actions &= ~(LAN_AUTO_FIRE|LAN_REVIVE|LAN_SPRINT|LAN_DUCK|LAN_ALT);
        if(locked && ducking()) lan.outgoing.actions|=LAN_DUCK;
        if(locked && keys[RIGHT]) lan.outgoing.actions|=LAN_ALT;
        if(locked && sprinting()) lan.outgoing.actions|=LAN_SPRINT;
        if(locked && fire_held) lan.outgoing.actions |= LAN_AUTO_FIRE;
        if(locked && keys['e']) lan.outgoing.actions |= LAN_REVIVE;
        lan.outgoing.yaw=lan.aim_yaw; lan.outgoing.pitch=lan.aim_pitch;
        lan.outgoing.forward=locked?(float)(keys['w']-keys['s']):0;
        lan.outgoing.side=locked?(float)(keys['d']-keys['a']):0;
    }
    lan_poll(&lan,&game,&world,&enemies,dt);
    if(lan.role==LAN_GUEST && screen==MULTIPLAYER) {
        if(lan.ready) { if(lan.versus) team_menu(); else { screen=PLAY; capture(1); } }
        else if(!lan.connected && !lan.connecting) {
            snprintf(menu_status,sizeof menu_status,"%s",lan.status);
            lan_close(&lan);
        }
    } else if(lan.role==LAN_GUEST && !lan.connected && !lan.connecting) {
        snprintf(menu_status,sizeof menu_status,"%s",lan.status);
        lan_close(&lan); screen=MULTIPLAYER; capture(0);
    }
    if(!lan.role && screen==PLAY && enemies.health<=0 && !grapple_animating(&enemies)) {
        Zombie *body=&enemies.zombies[MAX_ZOMBIES];
        if(body->state!=Z_DEAD || body->age<5) {
            accumulator+=dt;
            while(accumulator>=LAN_TICK) {
                enemies_update(&enemies,&world,&game,LAN_TICK);
                accumulator-=LAN_TICK;
            }
        }
    } else if(lan.role==LAN_HOST || (!lan.role && (locked || screen==SHOP || screen==ROUTE) && (enemies.health>0 || grapple_animating(&enemies) || (local_input.actions&LAN_RESET)) && !enemy_render_test && !qte_preview)) {
        accumulator+=dt;
        while(accumulator>=LAN_TICK) {
            float step=LAN_TICK;
            simulation_step(step); accumulator-=step;
            if(!lan.role && enemies.health<=0 && !grapple_animating(&enemies)) { accumulator=0; break; }
        }
    } else accumulator=0;
    confirm_side();
    if(enemies.campaign.phase!=ROUTE_PLAY && (screen==PLAY || screen==SHOP || screen==INVENTORY || screen==PAUSE || screen==SESSION || ((screen==SETTINGS || screen==OPTIONS || screen==CONTROLS) && settings_back==PAUSE))) {
        screen=ROUTE; capture(0);
    } else if(screen==ROUTE && enemies.campaign.phase==ROUTE_PLAY) {
        screen=PLAY; capture(enemies.health>0);
    }
    if(screen==INVENTORY && (enemies.health<=0 || game.fallen || grapple_busy(&enemies) || lan.winner)) {
        screen=PLAY; capture(1);
    }
    if(screen==SHOP && enemies.wave.rest<=0) { screen=PLAY; capture(enemies.health>0); }
    glutPostRedisplay(); glutTimerFunc(8,timer,0);
}
static void capture(int enabled) {
    run_latch=duck_latch=roster=0;
    locked=enabled; fire_held=shifts=controls=0; listening=-1; memset(keys,0,sizeof keys); grapple_input(&enemies,0);
    glutSetCursor(locked?GLUT_CURSOR_NONE:GLUT_CURSOR_INHERIT);
    if(locked) glutWarpPointer(width/2,height/2);
}
static void fire_press(void);
static void press(int button) {
    if(screen==CONTROLS && listening>=0) { rebind(button); return; }
    int key=button==27?27:action_for(button);
    if(screen!=PLAY) {
        if(screen==SHOP || screen==INVENTORY) { if(key) menu_key((unsigned char)key); }
        else if(button<RUN) menu_key((unsigned char)button);
        return;
    }
    if(lan.versus && button=='m' && !key) { team_menu(); return; }
    if(watching() && button!=27 && key!='t') {
        if(button==SHOOT || button==RIGHT) cycle_view(button==SHOOT?1:-1);
        if(button==' ') { follow=-1; watch_yaw=watch_pitch=0; }
        return;
    }
    if(!key) return;
    if(key==SHOOT) { if(locked && enemies.health>0) fire_press(); return; }
    if(key=='i' && locked && enemies.health>0 && !grapple_busy(&enemies) && !game.fallen && !lan.winner) {
        picked=game.weapon; screen=INVENTORY; capture(0); return;
    }
    if(key=='b' && enemies.wave.rest>0 && enemies.health>0) { screen=SHOP; capture(0); return; }
    if(key=='v' && enemies.wave.rest>0) {
        (lan.role==LAN_GUEST?&lan.outgoing:&local_input)->actions|=LAN_VOTE;
        return;
    }
    if(key==27) { screen=PAUSE; capture(0); return; }
    if(key=='h') { help=!help; return; }
    if(key=='z') { if(!lan.versus && lan.role!=LAN_GUEST) enemies_toggle(&enemies); return; }
    if(key=='t') {
        if(lan.role || enemies.wave.enabled) { if(lan.role!=LAN_GUEST) { local_input.actions|=LAN_RESET; capture(1); } return; }
        world_init(&world); game_init(&game); enemies_init(&enemies,(unsigned)time(NULL));
        memset(smoke,0,sizeof smoke); smoke_clock=0; accumulator=0;
        qte_preview=NULL; enemy_render_test=0; capture(1); return;
    }
    if(enemies.health<=0) return;
    if(!locked || keys[key]) return;
    keys[key]=1;
    if(key==RUN && option[RUN_TOGGLE] && moving()) run_latch=!run_latch;
    if((key=='c' || key==CTRL_KEY) && option[DUCK_TOGGLE]) duck_latch=!duck_latch;
    if(lan.role || enemies.wave.enabled) {
        LanInput *i=lan.role==LAN_GUEST?&lan.outgoing:&local_input;
        if(lan.role==LAN_GUEST && !lan.ready) return;
        if(key=='e' && i->interact<QTE_TAPS) i->interact++;
        if(key>='1' && key<='4') i->equip=(unsigned)(key-'0');
        if(key==RIGHT) i->actions|=LAN_ALT_PRESS;
        if(key=='f') i->actions|=LAN_FISTS;
        if(key=='r') i->actions|=LAN_RELOAD;
        if(key=='g' && lan.role) i->actions|=LAN_DRAG;
        if(key==' ') i->actions|=LAN_JUMP;
        if(lan.role!=LAN_GUEST && !grapple_busy(&enemies) && !game.frenzy && !infection_warning(&game)) {
            if(key=='j') game.chimney=0;
            if(key=='5') puff();
        }
        return;
    }
    if(key=='f') game_melee(&game,&world);
    if(key>='1' && key<='4') game_select(&game,&world,key-'1');
    if(grapple_busy(&enemies)) { if(key=='e') grapple_input(&enemies,1); return; }
    if(key=='r') game_reload(&game);
    if(key=='e') enemies_interact(&enemies,&game,&world);
    if(key=='j') game.chimney=0;
    if(key=='5') puff();
}
static void release_button(int button) {
    int key=action_for(button);
    keys[key]=0;
    if(!moving()) run_latch=0;
    if(key==SHOOT) fire_held=0;
    if(key=='e') grapple_input(&enemies,0);
}
static int normal_key(unsigned char key) {
    if(controls && key>0 && key<27) return 'a'+key-1;
    const char *digits=")!@#$%^&*(";
    const char *shifted=key?strchr(digits,key):NULL;
    return shifted?'0'+(int)(shifted-digits):tolower(key);
}
static void key_down(unsigned char key,int x,int y) {
    (void)x; (void)y;
    if(key=='\t' && screen==PLAY && lan.role) { roster=1; return; }
    if(key<128) press(normal_key(key));
}
static void key_up(unsigned char key,int x,int y) {
    (void)x; (void)y;
    if(key=='\t' && roster) { roster=0; return; }
    if(key>0 && key<27 && keys[action_for('a'+key-1)]) release_button('a'+key-1);
    if(key<128) release_button(normal_key(key));
}
static void special_event(int k,int down) {
    int button;
    if(k==GLUT_KEY_CTRL_L || k==GLUT_KEY_CTRL_R) {
        int bit=k==GLUT_KEY_CTRL_L?1:2;
        if(down) controls|=bit;
        else { controls&=~bit; if(controls) return; }
        button=CTRL_KEY;
    } else if(k==GLUT_KEY_SHIFT_L || k==GLUT_KEY_SHIFT_R) {
        int bit=k==GLUT_KEY_SHIFT_L?1:2;
        if(down) { shifts|=bit; }
        else { shifts&=~bit; if(shifts) return; }
        button=RUN;
    } else if(k>=GLUT_KEY_LEFT && k<=GLUT_KEY_DOWN) button=LEFT_ARROW+k-GLUT_KEY_LEFT;
    else return;
    if(down) press(button); else release_button(button);
}
static void special_down(int k,int x,int y) { (void)x;(void)y; special_event(k,1); }
static void special_up(int k,int x,int y) { (void)x;(void)y; special_event(k,0); }
static void mouse_move(int x,int y) {
    pointer_x=x; pointer_y=y;
    if(!locked || screen!=PLAY || (x==width/2 && y==height/2)) return;
    if(watching()) {
        watch_yaw=fmodf(watch_yaw+(x-width/2)*.0015f*sensitivity,360);
        watch_pitch=clampf(watch_pitch+(height/2-y)*.0015f*sensitivity,-68,74);
    } else if(game.fallen || death_camera()) {
        if(!orbit_active) { orbit_yaw=game.yaw; orbit_pitch=-18; orbit_active=1; }
        orbit_yaw=fmodf(orbit_yaw+(x-width/2)*(.0015f*sensitivity),360);
        orbit_pitch=clampf(orbit_pitch+(height/2-y)*(.0015f*sensitivity),-80,65);
    } else if(game.special<2 && !grapple_busy(&enemies) && !game.frenzy && !infection_warning(&game)) {
        game.yaw=fmodf(game.yaw+(x-width/2)*(.0015f*sensitivity)*(scoped()?.25f:1),360);
        game.pitch=clampf(game.pitch+(height/2-y)*(.0015f*sensitivity)*(scoped()?.25f:1),-85,85);
        if(lan.role==LAN_GUEST) { lan.aim_yaw=game.yaw; lan.aim_pitch=game.pitch; }
    }
    glutWarpPointer(width/2,height/2);
}
static void mouse_click(int button,int state,int x,int y) {
    if(button<0 || button>GLUT_RIGHT_BUTTON) return;
    int code=SHOOT+button;
    if(state!=GLUT_DOWN) { release_button(code); return; }
    if((screen==CONTROLS && listening>=0) || (screen==PLAY && locked)) { press(code); return; }
    if(button!=GLUT_LEFT_BUTTON) return;
    if(screen!=PLAY) { menu_click(x,y); return; }
    if(!locked && x>=width-245 && x<=width-18 && y>=12 && y<=44) {
        if(!lan.versus && lan.role!=LAN_GUEST) enemies_toggle(&enemies);
        return;
    }
    if(enemies.health<=0) return;
    capture(1);
}
static void fire_press(void) {
    if(!game.fallen && !grapple_busy(&enemies) && !game.frenzy && !infection_warning(&game)) {
        fire_held=1;
        if(lan.role==LAN_HOST || (enemies.wave.enabled && !lan.role)) local_input.actions|=LAN_FIRE;
        else if(lan.role==LAN_GUEST) { if(lan.ready) { lan.outgoing.actions|=LAN_FIRE; predict_shot(); } }
        else enemies_fire(&enemies,&game,&world);
    }
}
static void entry(int state) {
    if(state==GLUT_LEFT && locked) { screen=PAUSE; capture(0); }
}
static void setup_qte_preview(const char *phase) {
    game.z=18; game.y=EYE_HEIGHT; game.yaw=-90; game.pitch=0;
    Zombie *z=&enemies.zombies[0]; *z=(Zombie){0}; z->state=Z_WALKING; z->z=17;
    grapple_try_start(&enemies,&world,&game,0);
    for(int i=0;i<60;i++) grapple_update(&enemies,&world,&game,1.0f/120);
    for(int i=0;i<6;i++) { grapple_input(&enemies,1); grapple_input(&enemies,0); }
    if(strcmp(phase,"grab")==0) return;
    if(strcmp(phase,"punch")==0||strcmp(phase,"push")==0) {
        for(int i=0;i<6;i++) { grapple_input(&enemies,1); grapple_input(&enemies,0); }
        int n=strcmp(phase,"punch")==0?20:76;
        for(int i=0;i<n;i++) grapple_update(&enemies,&world,&game,1.0f/120);
    } else {
        int n=strcmp(phase,"bite")==0?530:strcmp(phase,"fall")==0?640:850;
        for(int i=0;i<n;i++) grapple_update(&enemies,&world,&game,1.0f/120);
    }
}
static FILE *settings_file(const char *mode) {
    char path[1024];
#ifdef _WIN32
    const char *dir=getenv("APPDATA");
    const char *name="A_Casa.ini";
#else
    const char *dir=getenv("HOME");
    const char *name=".a_casa.ini";
#endif
    if(!dir || !*dir) return NULL;
    int count=snprintf(path,sizeof path,"%s/%s",dir,name);
    return count>0 && (size_t)count<sizeof path?fopen(path,mode):NULL;
}
static void load_sensitivity(void) {
    FILE *f=settings_file("r");
    if(!f) return;
    char line[32]; char *end;
    if(fgets(line,sizeof line,f)) {
        long value=strtol(line,&end,10);
        if(end!=line && value>=25 && value<=300) sensitivity=(int)value;
    }
    int codes[BIND_COUNT],valid=1;
    for(int i=0;i<BIND_COUNT;i++) {
        if(fscanf(f,"%d",&codes[i])!=1) {
            if(i>=21 && codes[20]=='f' && (i==21 || codes[21]=='5')) {
                codes[20]='5'; if(i>21) codes[21]='f';
            }
            if(i!=21 && i!=23 && i!=25) valid=0;
            else if(codes[19]=='c') {
                int taken=0;
                for(int j=0;j<i;j++) if(codes[j]=='j') taken=1;
                if(!taken) codes[19]='j';
            }
            if(valid) for(int j=i;j<BIND_COUNT;j++) {
                int b=bindings[j].action;
                for(int k=0;k<j;k++) if(codes[k]==b) { b=0; break; }
                if(!b) for(int c='a';c<='z';c++) {
                    int free_key=1;
                    for(int k=0;k<j;k++) if(codes[k]==c) free_key=0;
                    if(free_key) { b=c; break; }
                }
                codes[j]=b;
            }
            break;
        }
        if(!bindable(codes[i])) { valid=0; break; }
        for(int j=0;j<i;j++) if(codes[j]==codes[i]) valid=0;
    }
    if(valid) for(int i=0;i<BIND_COUNT;i++) bindings[i].button=codes[i];
    unsigned mask;
    if(fscanf(f," options %u",&mask)==1)
        for(int i=0;i<OPTION_COUNT;i++) option[i]=(mask>>i)&1u;
    fclose(f);
}
static void save_sensitivity(void) {
    FILE *f=settings_file("w");
    if(f) {
        fprintf(f,"%d\n",sensitivity);
        for(int i=0;i<BIND_COUNT;i++) fprintf(f,"%d\n",bindings[i].button);
        unsigned mask=0;
        for(int i=0;i<OPTION_COUNT;i++) mask|=(unsigned)option[i]<<i;
        fprintf(f,"options %u\n",mask);
        fclose(f);
    }
}
static void reset_match(void) {
    local_cadence=local_flash=0;
    world_init(&world); game_init(&game); enemies_init(&enemies,(unsigned)time(NULL));
    memset(smoke,0,sizeof smoke);
    local_input=(LanInput){0}; accumulator=smoke_clock=0;
    enemy_render_test=0; qte_preview=NULL;
}
static void go_home(void) {
    lan_close(&lan); reset_match(); screen=HOME; menu_status[0]='\0'; capture(0);
}
static void resume_game(void) {
    screen=PLAY; capture(lan.role || enemies.health>0 || grapple_animating(&enemies));
}
static int menu_port(void) {
    char *end;
    long port=strtol(port_text,&end,10);
    return *port_text && !*end && port>=1 && port<=65535?(int)port:0;
}
static void start_lan(int role) {
    int port=menu_port();
    if(!port || (role==LAN_GUEST && !lan_valid_ipv4(address))) {
        snprintf(menu_status,sizeof menu_status,"Informe %s.",!port?"uma porta de 1 a 65535":"um IPv4 valido");
        return;
    }
    lan_close(&lan); reset_match();
    if(!lan_start(&lan,role,address,(unsigned short)port)) {
        snprintf(menu_status,sizeof menu_status,"%s",
            role==LAN_HOST?"Nao foi possivel hospedar. Confira se a porta esta livre.":"Falha ao conectar. Confira o IP, a porta e o firewall.");
        return;
    }
    menu_status[0]='\0';
    session_port=(unsigned short)port;
    if(role==LAN_HOST) {
        wave_start(&enemies);
        host_address_count=lan_local_ipv4(host_addresses,10);
        resume_game();
    }
}
static void adjust_sensitivity(int value) {
    sensitivity=(int)clampf((float)value,25,300);
    save_sensitivity();
}
static void menu_key(unsigned char key) {
    if(screen==TEAMS) {
        if(key>='1' && key<='3') request_side(key-'0');
        else if(key==27) { if(lan.members[lan.slot].side) resume_game(); else go_home(); }
        return;
    }
    if(screen==INVENTORY) {
        if(key==27 || key=='i') resume_game();
        else if(key>='1' && key<='4') move_weapon(key-'1');
        return;
    }
    if(screen==ROUTE) {
        LanInput *input=lan.role==LAN_GUEST?&lan.outgoing:&local_input;
        if(enemies.campaign.phase==ROUTE_VOTE && (key=='1'||key=='2')) {
            input->actions&=~(LAN_ROUTE_A|LAN_ROUTE_B);
            input->actions|=key=='1'?LAN_ROUTE_A:LAN_ROUTE_B;
        } else if(enemies.campaign.phase==ROUTE_FAILED && key=='t' && lan.role!=LAN_GUEST)
            local_input.actions|=LAN_RESET;
        return;
    }
    if(key==27) {
        if(screen==CONTROLS || screen==OPTIONS) screen=SETTINGS;
        else if(screen==SETTINGS) screen=settings_back;
        else if(screen==SESSION) screen=PAUSE;
        else if(screen==PAUSE || screen==SHOP) resume_game();
        else if(screen!=HOME) go_home();
        return;
    }
    if(screen==SHOP && (key=='b'||key=='v')) {
        if(key=='v') (lan.role==LAN_GUEST?&lan.outgoing:&local_input)->actions|=LAN_VOTE;
        resume_game(); return;
    }
    if(screen==MULTIPLAYER && !lan.role) {
        if(key==9) field=1-field;
        else if(key==13) start_lan(LAN_GUEST);
        else {
            char *value=field?port_text:address;
            size_t size=field?sizeof port_text:sizeof address;
            size_t length=strlen(value);
            if(key==8 && length) value[length-1]='\0';
            if(length+1<size && ((key>='0'&&key<='9')||(!field&&key=='.'))) {
                value[length]=(char)key; value[length+1]='\0';
            }
        }
    }
}
static int button_hit(float x,float y,float bx,float by,float w,float h) {
    return x>=bx&&x<bx+w&&y>=by&&y<by+h;
}
static int row_hit(float x,float y,int row) {
    return button_hit(x,y,320,(float)row,320,46);
}
static void menu_click(int px,int py) {
    float x=px*960.0f/width, y=600-py*600.0f/height;
    switch(screen) {
    case HOME:
        if(row_hit(x,y,325)) { reset_match(); wave_start(&enemies); resume_game(); }
        else if(row_hit(x,y,268)) { screen=MULTIPLAYER; field=0; menu_status[0]='\0'; }
        else if(row_hit(x,y,211)) { settings_back=HOME; screen=SETTINGS; }
        else if(row_hit(x,y,154)) glutLeaveMainLoop();
        break;
    case OPTIONS:
        for(int i=0;i<OPTION_COUNT;i++) if(button_hit(x,y,228+256*(i%2),379-58*(i/2),248,46)) {
            option[i]=!option[i]; save_sensitivity(); return;
        }
        if(button_hit(x,y,228,120,248,46)) {
            for(int i=0;i<RUN_TOGGLE;i++) option[i]=0;
            save_sensitivity();
        } else if(button_hit(x,y,484,120,248,46)) screen=SETTINGS;
        break;
    case SETTINGS:
        if(row_hit(x,y,386)) screen=OPTIONS;
        else if(button_hit(x,y,340,282,280,38)) adjust_sensitivity((int)(25+(x-340)*275/280));
        else if(row_hit(x,y,225)) adjust_sensitivity(100);
        else if(row_hit(x,y,168)) screen=CONTROLS;
        else if(row_hit(x,y,111)) screen=settings_back;
        break;
    case CONTROLS:
        for(int i=0;i<BIND_COUNT;i++)
            if(button_hit(x,y,222+263*(i/13),406-21*(i%13),253,20)) listening=i;
        if(button_hit(x,y,222,90,253,46)) {
            for(int i=0;i<BIND_COUNT;i++) bindings[i].button=bindings[i].action;
            save_sensitivity();
        } else if(button_hit(x,y,485,90,253,46)) screen=SETTINGS;
        break;
    case MULTIPLAYER:
        if(row_hit(x,y,lan.role?142:88)) go_home();
        else if(!lan.role) {
            if(row_hit(x,y,343)) field=0;
            else if(row_hit(x,y,271)) field=1;
            else if(button_hit(x,y,320,202,153,46)) start_lan(LAN_GUEST);
            else if(button_hit(x,y,487,202,153,46)) start_lan(LAN_HOST);
            else if(button_hit(x,y,320,142,320,46)) {
                start_lan(LAN_HOST);
                if(lan.role==LAN_HOST) { versus_start(&lan,&game,&world,&enemies); team_menu(); }
            }
        }
        break;
    case TEAMS:
        if(button_hit(x,y,235,277,236,125)) request_side(SIDE_BLUE);
        else if(button_hit(x,y,489,277,236,125)) request_side(SIDE_RED);
        else if(button_hit(x,y,235,211,490,46)) request_side(SIDE_WATCH);
        else if(row_hit(x,y,108)) menu_key(27);
        break;
    case PAUSE:
        if(lan.versus && row_hit(x,y,99)) team_menu();
        else if(row_hit(x,y,325)) resume_game();
        else if(row_hit(x,y,268) && lan.role) screen=SESSION;
        else if(row_hit(x,y,211)) go_home();
        else if(row_hit(x,y,154)) { settings_back=PAUSE; screen=SETTINGS; }
        break;
    case SESSION:
        if(row_hit(x,y,153)) screen=PAUSE;
        break;
    case ROUTE:
        if(row_hit(x,y,275)) menu_key('1');
        else if(row_hit(x,y,203)) menu_key('2');
        else if(row_hit(x,y,149)) menu_key('t');
        else if(row_hit(x,y,95)) go_home();
        break;
    case INVENTORY:
        for(int j=0;j<WEAPONS;j++) {
            if((game.owned&(1<<j)) && button_hit(x,y,235,376-53*j,490,47)) picked=j;
            if(button_hit(x,y,235+81*j,148,76,46)) move_weapon(j);
        }
        if(button_hit(x,y,559,148,166,46)) move_weapon(WEAPONS);
        if(button_hit(x,y,235,90,490,45)) resume_game();
        break;
    case SHOP: {
        if(row_hit(x,y,110)) { resume_game(); break; }
        LanInput *i=lan.role==LAN_GUEST?&lan.outgoing:&local_input;
        for(int j=0;j<WEAPONS;j++) {
            float row=386-j*62.f;
            if(!world_weapon_allowed(&world,j)) continue;
            if(j && button_hit(x,y,240,row,230,46)) i->buy=(unsigned)j+1;
            if(button_hit(x,y,480,row,238,46)) i->buy=(unsigned)(WEAPONS+j+1);
        }
        if(world.map==MAP_MANSION)
            for(int j=0;j<TRAP_COUNT;j++)
                if(button_hit(x,y,195+j*194.f,159,188,39)) i->buy=(unsigned)(2*WEAPONS+j+1);
        break;
    }
    case PLAY: break;
    }
}
static void menu_text(float x,float y,const char *label,void *font) {
    glRasterPos2f(x,y);
    while(*label) glutBitmapCharacter(font,(unsigned char)*label++);
}
static void menu_center(float y,const char *label,void *font) {
    int span=glutBitmapLength(font,(const unsigned char *)label);
    /* GLUT mede em pixels, enquanto o painel usa coordenadas de 960 unidades. */
    menu_text(480-span*480.0f/width,y,label,font);
}
static void menu_button(float x,float y,float w,const char *label,int active) {
    int hover=button_hit(pointer_x*960.0f/width,600-pointer_y*600.0f/height,x,y,w,46);
    rect(x,y,w,46,.16f,.19f,.15f);
    rect(x+1,y+1,w-2,44,active?(hover?.23f:.14f):.09f,active?(hover?.28f:.18f):.11f,.09f);
    glColor3f(active?.92f:.53f,active?.87f:.55f,active?.66f:.48f);
    menu_text(x+15,y+17,label,GLUT_BITMAP_HELVETICA_18);
}
static void inventory_draw(void) {
    glColor3f(.93f,.86f,.65f); menu_center(468,"INVENTARIO",GLUT_BITMAP_TIMES_ROMAN_24);
    glColor3f(.72f,.78f,.71f);
    menu_center(441,"Escolha uma arma e clique no destino. Atalhos ocupados trocam de lugar.",GLUT_BITMAP_HELVETICA_12);
    for(int j=0;j<WEAPONS;j++) {
        int owned=game.owned&(1<<j), at=game_slot(&game,j);
        int y=376-53*j, selected=j==picked;
        rect(235,y,490,47,selected?.23f:.10f,selected?.24f:.14f,selected?.14f:.12f);
        if(selected) rect(235,y,4,47,.96f,.71f,.29f);
        silhouette(j,250,y+8,.96f,owned?1:.24f);
        glColor3f(owned?.93f:.42f,owned?.90f:.49f,owned?.78f:.43f);
        menu_text(367,y+17,weapons[j].name,GLUT_BITMAP_HELVETICA_18);
        char label[80];
        if(!owned) snprintf(label,sizeof label,"Nao adquirida");
        else if(!world_weapon_allowed(&world,j)) snprintf(label,sizeof label,"Restrita neste mapa");
        else if(at<0) snprintf(label,sizeof label,"Na mochila");
        else snprintf(label,sizeof label,"Atalho %s%s",button_name('1'+at),(!game.fists && game.weapon==j)?"   /   Em uso":"");
        menu_text(505,y+19,label,GLUT_BITMAP_HELVETICA_12);
    }
    for(int j=0;j<WEAPONS;j++) {
        float x=235+j*81;
        menu_button(x,148,76,button_name('1'+j),1);
        if(game.belt[j]) silhouette(game.belt[j]-1,x+29,164,.42f,.92f);
    }
    menu_button(559,148,166,"Mochila",1);
    glColor3f(.85f,.82f,.68f);
    menu_center(111,"Esc para voltar ao jogo",GLUT_BITMAP_HELVETICA_12);
}
static void draw_teams(void) {
    char line[96];
    const LanMember *me=&lan.members[lan.slot];
    glColor3f(.91f,.84f,.64f);
    menu_center(465,"ESCOLHA SUA EQUIPE",GLUT_BITMAP_TIMES_ROMAN_24);
    glColor3f(.72f,.8f,.75f);
    menu_center(432,"PATIO 07     /     VERSUS     /     15 ABATES",GLUT_BITMAP_HELVETICA_12);
    for(int s=1;s<=2;s++) {
        int x=s==1?235:489, n=side_count(&lan,s);
        int hover=button_hit(pointer_x*960.f/width,600-pointer_y*600.f/height,x,277,236,125);
        rect(x,277,236,125,s==1?.06f:.29f,.115f,s==1?.26f:.09f);
        rect(x,397,236,5,s==1?.13f:1,s==1?.55f:.22f,s==1?1:.15f);
        glColor3f(1,.96f,.84f);
        menu_text(x+17,358,s==1?"1    AZUL":"2    VERMELHO",GLUT_BITMAP_HELVETICA_18);
        snprintf(line,sizeof line,"%d / %d   %s",n,TEAM_CAP,me->side==s?"SUA EQUIPE":n>=TEAM_CAP?"LOTADA":"");
        menu_text(x+17,325,line,GLUT_BITMAP_HELVETICA_12);
        if(hover) rect(x,277,236,3,.95f,.79f,.34f);
        for(int j=0;j<TEAM_CAP;j++) rect(x+17+26*j,298,21,7,j<n?.97f:.34f,j<n?.89f:.33f,j<n?.72f:.32f);
    }
    snprintf(line,sizeof line,"3    Espectador     (%d)",side_count(&lan,SIDE_WATCH));
    menu_button(235,211,490,line,1);
    glColor3f(.93f,.79f,.46f);
    if(requested_side) snprintf(line,sizeof line,"Aguardando o anfitriao...");
    else if(me->change_delay>0) snprintf(line,sizeof line,"Troca liberada em %.0f s",ceilf(me->change_delay));
    else snprintf(line,sizeof line,"Use 1, 2 ou 3. Durante a partida, pressione M para voltar aqui.");
    menu_center(180,line,GLUT_BITMAP_HELVETICA_12);
    menu_button(320,108,320,me->side?"Voltar":"Sair da sala",1);
}
static void menu_draw(void) {
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); gluOrtho2D(0,960,0,600);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG);
    if(screen==HOME||screen==OPTIONS||screen==CONTROLS||(screen==SETTINGS && settings_back==HOME)||screen==MULTIPLAYER) rect(0,0,960,600,.037f,.053f,.045f);
    rect(207,85,546,430,.058f,.079f,.066f);
    rect(207,514,546,2,.59f,.50f,.27f);
    glColor3f(.93f,.86f,.65f);
    const char *title=screen==HOME?"A CASA":screen==CONTROLS?"CONTROLES":screen==OPTIONS?"GRAFICOS E MOVIMENTO":screen==SETTINGS?"CONFIGURACOES":
        screen==PAUSE?"PAUSA":screen==SHOP?"LOJA DA PREPARACAO":screen==SESSION?"DADOS DA PARTIDA":
        screen==ROUTE?(enemies.campaign.phase==ROUTE_FAILED?"EXPEDICAO ENCERRADA":"ESCOLHA O PROXIMO DESTINO"):"MULTIPLAYER";
    if(screen!=INVENTORY && screen!=TEAMS) menu_center(452,title,GLUT_BITMAP_TIMES_ROMAN_24);
    if(screen==TEAMS) draw_teams();
    else if(screen==INVENTORY) inventory_draw();
    else if(screen==HOME) {
        menu_center(400,"v0.0.5",GLUT_BITMAP_HELVETICA_12);
#ifdef _WIN32
        menu_center(113,update_label(),GLUT_BITMAP_HELVETICA_12);
#endif
        menu_button(320,325,320,"Jogo solo",1); menu_button(320,268,320,"Multiplayer",1);
        menu_button(320,211,320,"Configuracoes",1); menu_button(320,154,320,"Sair",1);
    } else if(screen==OPTIONS) {
        const char *names[]={"Luz e sombras","Texturas","Particulas","Chuva","Destrocos","Detalhes do mapa","Correr","Agachar"};
        for(int i=0;i<OPTION_COUNT;i++) {
            int x=228+256*(i%2),y=379-58*(i/2),on=option[i];
            menu_button(x,y,248,names[i],1);
            glColor3f(on?.53f:.82f,on?.89f:.71f,on?.63f:.52f);
            menu_text(x+177,y+18,i>=RUN_TOGGLE?(on?"ALTERNAR":"SEGURAR"):(on?"SIM":"NAO"),GLUT_BITMAP_HELVETICA_12);
        }
        glColor3f(.78f,.81f,.70f);
        menu_center(181,"Ao alternar a corrida, solte todas as direcoes para voltar a andar.",GLUT_BITMAP_HELVETICA_12);
        menu_button(228,120,248,"Modo leve",1); menu_button(484,120,248,"Voltar",1);
    } else if(screen==SETTINGS) {
        menu_button(320,386,320,"Graficos e movimento",1);
        char label[64]; snprintf(label,sizeof label,"Sensibilidade do mouse  %d%%",sensitivity);
        menu_center(355,label,GLUT_BITMAP_HELVETICA_18);
        rect(340,299,280,6,.19f,.23f,.18f);
        rect(340,299,(sensitivity-25)*280.0f/275,6,.64f,.52f,.26f);
        rect(336+(sensitivity-25)*280.0f/275,291,8,22,.91f,.80f,.52f);
        menu_button(320,225,320,"Restaurar para 100%",1);
        menu_button(320,168,320,"Controles",1);
        menu_button(320,111,320,"Voltar",1);
    } else if(screen==CONTROLS) {
        menu_center(433,listening<0?"Clique para mudar. Botoes repetidos trocam de funcao.":
            "Letra, numero, seta, Shift, Ctrl, espaco ou mouse. ESC cancela.",GLUT_BITMAP_HELVETICA_12);
        for(int i=0;i<BIND_COUNT;i++) {
            float x=222+263*(i/13), y=406-21*(i%13);
            int hover=button_hit(pointer_x*960.f/width,600-pointer_y*600.f/height,x,y,253,20);
            rect(x,y,253,20,listening==i?.38f:hover?.21f:.12f,hover?.26f:.17f,.13f);
            glColor3f(.91f,.92f,.83f);
            menu_text(x+9,y+7,bindings[i].name,GLUT_BITMAP_HELVETICA_12);
            glColor3f(1,.77f,.38f);
            menu_text(x+166,y+7,listening==i?"...":button_name(bindings[i].action),GLUT_BITMAP_HELVETICA_12);
        }
        menu_button(222,90,253,"Restaurar controles",1);
        menu_button(485,90,253,"Voltar",1);
    } else if(screen==MULTIPLAYER) {
        menu_text(320,403,"IPv4 do anfitriao",GLUT_BITMAP_HELVETICA_12);
        menu_button(320,343,320,*address?address:"Ex.: 192.168.1.23",!field&&!lan.role);
        menu_text(320,329,"Porta TCP (para entrar ou hospedar)",GLUT_BITMAP_HELVETICA_12);
        menu_button(320,271,320,port_text,field&&!lan.role);
        menu_button(320,202,153,"Conectar",!lan.role);
        menu_button(487,202,153,"Criar horda",!lan.role);
        if(!lan.role) menu_button(320,142,320,"Criar Versus  |  Patio 07",1);
        menu_button(320,lan.role?142:88,320,lan.role?"Cancelar":"Voltar",1);
        glColor3f(.86f,.77f,.52f);
        menu_center(lan.role?111:424,lan.role?lan.status:menu_status,GLUT_BITMAP_HELVETICA_12);
    } else if(screen==ROUTE) {
        const Campaign *c=&enemies.campaign;
        char label[124];
        if(c->phase==ROUTE_FAILED) {
            menu_center(336,world.map==MAP_CITY?"Faltaram suprimentos para deixar a cidade.":"A equipe nao cacou os cinco cervos.",GLUT_BITMAP_HELVETICA_18);
            if(lan.role!=LAN_GUEST) menu_button(320,149,320,"Reiniciar [T]",1);
        } else {
            int supplies=enemies.wave.number%10==5, a=0,b=0;
            for(int j=0;j<LAN_PLAYERS;j++) { a+=(c->route_votes[0]>>j)&1; b+=(c->route_votes[1]>>j)&1; }
            menu_center(396,supplies?"A comida e a agua estao acabando. Para onde vamos?":"Precisamos de abrigo. Qual local vamos ocupar?",GLUT_BITMAP_HELVETICA_18);
            snprintf(label,sizeof label,"Tempo para votar: %ds   |   Votos: %d/%d",(int)ceilf(c->clock),a+b,enemies.wave.players);
            menu_center(356,label,GLUT_BITMAP_HELVETICA_12);
            snprintf(label,sizeof label,"[1] %s (%d votos)",supplies?"Vasculhar a cidade":"Casa abandonada",a);
            menu_button(320,275,320,label,1);
            menu_center(259,supplies?"15 comidas e 10 aguas | Pistola / Escopeta":"Sobreviva 5 ondas | Pistola / Escopeta / Armadilhas",GLUT_BITMAP_HELVETICA_12);
            snprintf(label,sizeof label,"[2] %s (%d votos)",supplies?"Cacar na mata":"Tomar a base militar",b);
            menu_button(320,203,320,label,1);
            menu_center(187,supplies?"Cace 5 cervos | Pistola / M4A4 / AWP":"Apenas zumbis especiais | Todas as armas",GLUT_BITMAP_HELVETICA_12);
        }
        menu_button(320,95,320,"Sair da partida",1);
    } else if(screen==SHOP) {
        char label[80];
        snprintf(label,sizeof label,"Carteira: $%d   |   Preparacao: %d s",game.wallet,(int)ceilf(enemies.wave.rest));
        menu_center(433,label,GLUT_BITMAP_HELVETICA_12);
        for(int j=0;j<WEAPONS;j++) {
            float row=386-j*62.f;
            const WeaponSpec *w=&weapons[j];
            int owned=game.owned&(1<<j);
            if(owned) snprintf(label,sizeof label,"%s  |  %s",w->name,game.weapon==j?"Em uso":"Comprada");
            else snprintf(label,sizeof label,"%s  |  $%d",w->name,w->price);
            int allowed=world_weapon_allowed(&world,j);
            if(!allowed) snprintf(label,sizeof label,"%s | Indisponivel",w->name);
            menu_button(240,row,230,label,allowed && j && !owned && game.wallet>=w->price);
            snprintf(label,sizeof label,"Municao %d  |  $%d",w->pack,w->ammo_price);
            menu_button(480,row,238,label,allowed && owned && game.wallet>=w->ammo_price);
        }
        if(world.map==MAP_MANSION) for(int j=0;j<TRAP_COUNT;j++) {
            snprintf(label,sizeof label,"%s | $%d",trap_names[j],trap_prices[j]);
            int installed=enemies.campaign.traps[j]>0;
            menu_button(195+j*194.f,159,188,installed?"Instalada":label,!installed && game.wallet>=trap_prices[j]);
        }
        snprintf(label,sizeof label,"Voltar [%s]   |   Votar [%s]",button_name('b'),button_name('v'));
        menu_button(320,110,320,enemies.wave.number%5==0?"Voltar":label,1);
    } else if(screen==PAUSE) {
        menu_button(320,325,320,"Jogar",1);
        if(lan.role) menu_button(320,268,320,"Multiplayer",1);
        menu_button(320,211,320,"Retornar a tela inicial",1);
        menu_button(320,154,320,"Configuracoes",1);
        if(lan.versus) menu_button(320,99,320,"Equipes e espectador",1);
        else if(lan.role) {
            glColor3f(.86f,.77f,.52f);
            menu_center(125,"A partida na rede continua com o menu aberto.",GLUT_BITMAP_HELVETICA_12);
        }
    } else if(screen==SESSION) {
        char line[64];
        snprintf(line,sizeof line,"Porta TCP: %hu",session_port);
        menu_center(406,lan.status,GLUT_BITMAP_HELVETICA_12);
        menu_center(380,line,GLUT_BITMAP_HELVETICA_18);
        if(lan.role==LAN_HOST) {
            menu_center(353,host_address_count?"Compartilhe o IPv4 e a porta com ate 15 convidados:":"IPv4 indisponivel. Consulte ipconfig no anfitriao.",GLUT_BITMAP_HELVETICA_12);
            for(size_t i=0;i<host_address_count;i++)
                menu_text(325+(i%2)*155,325-(i/2)*23,host_addresses[i],GLUT_BITMAP_HELVETICA_18);
            menu_center(199,"Na outra maquina: Multiplayer > IPv4, porta e Conectar.",GLUT_BITMAP_HELVETICA_12);
        } else {
            snprintf(line,sizeof line,"Anfitriao: %s",*address?address:"configurado na linha de comando");
            menu_center(335,line,GLUT_BITMAP_HELVETICA_18);
        }
        menu_button(320,153,320,"Voltar",1);
    }
    glEnable(GL_FOG); glEnable(GL_DEPTH_TEST);
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
}

int main(int argc,char **argv) {
#ifdef _WIN32
    if(argc==2 && !strcmp(argv[1],"--verify-release")) {
        if(!query_release()) return 2;
        if(!download_setup()) return 3;
        free(payload); return 0;
    }
#endif
    int role=LAN_OFF,versus=0;
    const char *ip=NULL;
    for(int i=1;i<argc;i++) {
        if(strcmp(argv[i],"--versus")==0) { role=LAN_HOST; versus=1; }
        else if(strcmp(argv[i],"--host")==0) role=LAN_HOST;
        else if(strcmp(argv[i],"--join")==0 && i+1<argc) { role=LAN_GUEST; ip=argv[++i]; }
        else if(strcmp(argv[i],"--join")==0) {
            fprintf(stderr,"Uso: a_casa --join IPV4_DO_ANFITRIAO\n");
            return EXIT_FAILURE;
        }
        if(strcmp(argv[i],"--smoke-test")==0) smoke_test=1;
        if(strcmp(argv[i],"--enemy-render-test")==0) enemy_render_test=1;
        if(strncmp(argv[i],"--qte-preview=",14)==0) qte_preview=argv[i]+14;
    }
    world_init(&world); game_init(&game);
    enemies_init(&enemies,(unsigned)time(NULL));
    if(enemy_render_test) {
        /* Cena reproduzivel para verificar poses e particulas, sem IA. */
        game.z=18; game.y=2.1f; game.pitch=-8;
        for(int i=0;i<4;i++) {
            Zombie *z=&enemies.zombies[i]; z->x=-3.3f+i*2.2f; z->z=12;
            z->state=i==0?Z_RISING:i==1?Z_WALKING:i==2?Z_FALLING:Z_CRAWLING;
            z->age=i==0?1.6f:.35f; z->phase=1; z->yaw=0;
        }
        for(int i=0;i<30;i++) enemies.dirt[i]=(Dirt){-3.3f+(i%5-2)*.16f,.12f+(i/5)*.12f,
            12+(i%3-1)*.23f,0,0,0,1,.07f};
    }
    if(qte_preview) setup_qte_preview(qte_preview);
    if(role && !lan_start(&lan,role,ip,LAN_PORT)) {
        fprintf(stderr,"Falha ao iniciar LAN (TCP %d). Confira o IPv4 ou se a porta ja esta em uso.\n",LAN_PORT);
        return EXIT_FAILURE;
    }
    if(role==LAN_HOST) {
        wave_start(&enemies);
        host_address_count=lan_local_ipv4(host_addresses,10);
    }
    if(role==LAN_HOST && versus) versus_start(&lan,&game,&world,&enemies);
    if(ip) snprintf(address,sizeof address,"%s",ip);
    int glut_argc=1;
    glutInit(&glut_argc,argv); glutInitDisplayMode(GLUT_DOUBLE|GLUT_RGBA|GLUT_DEPTH);
    glutInitWindowSize(width,height); glutCreateWindow("A Casa");
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE,GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glutIgnoreKeyRepeat(1);
    glEnable(GL_DEPTH_TEST); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(.49f,.65f,.68f,1);
    GLfloat fog[]={.49f,.65f,.68f,1}; glEnable(GL_FOG); glFogfv(GL_FOG_COLOR,fog);
    glFogi(GL_FOG_MODE,GL_LINEAR); glFogf(GL_FOG_START,25); glFogf(GL_FOG_END,85);
    glutDisplayFunc(display); glutReshapeFunc(reshape);
    glutSpecialFunc(special_down); glutSpecialUpFunc(special_up);
    glutKeyboardFunc(key_down); glutKeyboardUpFunc(key_up);
    glutPassiveMotionFunc(mouse_move); glutMotionFunc(mouse_move); glutMouseFunc(mouse_click);
    glutEntryFunc(entry);
    load_sensitivity();
    screen=role==LAN_GUEST?MULTIPLAYER:
           (role||enemy_render_test||qte_preview||smoke_test?PLAY:HOME);
    if(role==LAN_HOST && versus) team_menu();
    capture(screen==PLAY); last_ms=glutGet(GLUT_ELAPSED_TIME); glutTimerFunc(8,timer,0);
#ifdef _WIN32
    if(screen==HOME) update_begin(U_CHECK);
#endif
    glutMainLoop(); lan_close(&lan); return 0;
}
