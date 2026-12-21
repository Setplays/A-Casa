#include <GL/freeglut.h>
#include <math.h>
#include "zombie_render.h"
static void box(float x,float y,float z,float sx,float sy,float sz,float r,float g,float b) {
    glColor3f(r,g,b); glPushMatrix(); glTranslatef(x,y,z); glScalef(sx,sy,sz);
    glutSolidCube(1); glPopMatrix();
}
static void mound(const Zombie *z) {
    float s=z->state==Z_RISING?(.85f+.06f*sinf(z->age*30)):1;
    glPushMatrix(); glTranslatef(z->x,.025f,z->z); glScalef(s,1,s);
    glColor3f(.20f,.12f,.065f); glBegin(GL_TRIANGLE_FAN); glVertex3f(0,.06f,0);
    for(int j=0;j<=16;j++) { float a=j*2*PI/16; glVertex3f(cosf(a)*.7f,0,sinf(a)*.7f); }
    glEnd(); glColor3f(.10f,.065f,.03f); glBegin(GL_LINES);
    for(int j=0;j<8;j++) { float a=j*2*PI/8;
        glVertex3f(cosf(a)*.22f,.07f,sinf(a)*.22f);
        glVertex3f(cosf(a+.12f)*.58f,.015f,sinf(a+.12f)*.58f); }
    glEnd(); glPopMatrix();
}
void draw_enemies(const Enemies *e,const Zombie zombies[]) {
    /* Plano em coordenadas de mundo: esconde a parte ainda enterrada. */
    const GLdouble ground[]={0,1,0,-.012}; glClipPlane(GL_CLIP_PLANE0,ground);
    for(int i=0;i<MAX_ZOMBIES;i++) {
        const Zombie *z=&zombies[i]; if(z->state==Z_UNUSED) continue;
        if(z->state==Z_RISING) mound(z);
        ZombiePose pose=zombie_pose(z); ZombiePart parts[10]; int n=zombie_parts(z,parts);
        glEnable(GL_CLIP_PLANE0); glPushMatrix();
        float scale=zombie_size(z);
        glTranslatef(z->x,zombie_height(z)+pose.y*scale,z->z); glScalef(scale,scale,scale); glRotatef(z->yaw,0,1,0); glRotatef(pose.lean,1,0,0);
        glTranslatef(0,-1,0);
        for(int k=0;k<n;k++) {
            const ZombiePart *p=&parts[k]; float r,g,b;
            if(p->skin) { r=.39f; g=.52f; b=.25f; }
            else if(p->region==HIT_LEG || p->region==HIT_OTHER_LEG) { r=.18f; g=.19f; b=.20f; }
            else { r=.32f; g=.23f; b=.18f; }
            if(z->kind==VIRAL) { r*=1.5f; g*=.73f; b*=.65f; }
            if(z->kind==MUSCLE) { r*=1.25f; g*=.8f; b*=.85f; }
            if(z->kind==SLIME) { r=.07f; g=.09f; b=.10f; }
            if(z->kind==INFECTIOUS) { r*=.55f; g=fminf(1,g*1.65f); b*=.6f; }
            if(z->flash>0) { r=.85f; g=.53f; b=.24f; }
            glPushMatrix();
            glTranslatef(p->x,p->y,p->z);
            glRotatef(p->angle,1,0,0);
            box(0,0,0,p->sx,p->sy,p->sz,r,g,b);
            glPopMatrix();
        }
        /* Olhos, boca e manchas no tecido permanecem dentro das hitboxes. */
        if(pose.lean>45) {
            /* No rastejo o rosto olha para a frente, em vez de encarar o chao. */
            box(-.10f,1.997f,-.07f,.075f,.012f,.045f,.94f,.74f,.16f);
            box(.10f,1.997f,-.07f,.075f,.012f,.045f,.94f,.74f,.16f);
            box(0,1.998f,.10f,.17f,.01f,.045f,.11f,.10f,.07f);
        } else {
            float bite=z->bite_pose;
            box(-.10f,1.84f-bite*.06f,.226f+bite*.22f,.075f,.045f,.012f,.94f,.74f,.16f);
            box(.10f,1.84f-bite*.06f,.226f+bite*.22f,.075f,.045f,.012f,.94f,.74f,.16f);
            box(0,1.68f-bite*.06f,.227f+bite*.22f,.17f,.045f+bite*.13f,.01f,.11f,.10f,.07f);
            if(bite>0) for(int t=0;t<4;t++)
                box(-.06f+t*.04f,1.71f-bite*.06f,.238f+bite*.22f,.024f,.035f,.012f,.82f,.8f,.61f);
        }
        box(-.12f,1.27f,.176f,.12f,.18f,.01f,.15f,.18f,.09f);
        if(z->kind==VIRAL) {
            box(0,1.52f,.177f,.45f,.07f,.035f,.58f,.12f,.10f);
            for(int j=-1;j<=1;j+=2) box(j*.17f,1.77f,.231f,.038f,.17f,.015f,.54f,.19f,.12f);
        } else if(z->kind==MUSCLE) {
            box(0,1.45f,.24f,.62f,.09f,.052f,.44f,.28f,.15f);
            for(int j=-1;j<=1;j+=2) box(j*.44f,1.49f,.06f,.28f,.24f,.41f,.27f,.21f,.18f);
        } else if(z->kind==SLIME || z->kind==INFECTIOUS) {
            for(int j=0;j<5;j++) {
                float x=-.24f+.12f*j,y=1.19f+.06f*(j%3);
                box(x,y,.18f,.08f,.20f,.075f,z->kind==SLIME?.13f:.45f,z->kind==SLIME?.16f:.72f,.15f);
            }
            if(z->kind==SLIME) box(0,.36f,0,.59f,.17f,.35f,.09f,.11f,.12f);
        }
        glPopMatrix(); glDisable(GL_CLIP_PLANE0);
        if(z->kind==SLIME && z->held==2 && !z->severed && z->state!=Z_DEAD) {
            for(int j=1;j<48;j++) {
                float t=j/48.f, width=.19f+.03f*sinf(j*.8f);
                box(z->x+(z->tether_x-z->x)*t,z->elevation+1.21f+(z->tether_y-z->elevation-1.21f)*t,
                    z->z+(z->tether_z-z->z)*t,width,width,width,.09f,.12f,.13f);
            }
        }
    }
    for(int i=0;i<MAX_LOOT;i++) {
        const Loot *drop=&e->loot[i];
        if(!drop->cash && !drop->ammo && !drop->vaccine) continue;
        glPushMatrix(); glTranslatef(0,drop->height,0);
        if(drop->cash) {
            box(drop->x,.12f,drop->z,.34f,.16f,.25f,.22f,.53f,.22f);
            box(drop->x,.21f,drop->z,.08f,.025f,.25f,.79f,.71f,.49f);
        }
        if(drop->ammo) {
            box(drop->x-.26f,.135f,drop->z,.30f,.21f,.27f,.34f,.27f,.16f);
            for(int j=0;j<3;j++)
                box(drop->x-.35f+j*.085f,.25f,drop->z,.048f,.08f,.16f,.83f,.64f,.29f);
        }
        if(drop->vaccine) {
            box(drop->x+.23f,.19f,drop->z,.13f,.32f,.13f,.25f,.83f,.80f);
            box(drop->x+.23f,.37f,drop->z,.10f,.05f,.10f,.68f,.73f,.73f);
        }
        glPopMatrix();
    }
    for(int i=0;i<MAX_DIRT;i++) {
        const Dirt *p=&e->dirt[i]; if(p->life<=0) continue;
        box(p->x,p->y,p->z,p->size,p->size*.7f,p->size,.32f,.20f,.09f);
    }
}
