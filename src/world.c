#include "game.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static void box(World *w,float x,float y,float z,float sx,float sy,float sz,
                float r,float g,float b,int solid) {
    if(w->box_count>=MAX_BOXES) { fputs("Limite de objetos excedido\n",stderr); abort(); }
    w->boxes[w->box_count++]=(Box){x,y,z,sx,sy,sz,r,g,b,solid};
}
static void house(World *w,float x,float z,float width,float depth,int main_house) {
    House h={x,z,width,depth,3.0f,main_house,0,0};
    float a=width/2,b=depth/2;
    float r=main_house?.99f:.44f,g=main_house?.69f:.26f,bl=main_house?0:.13f;
    w->houses[w->house_count++]=h;
    /* Fachada dividida: vao central de 1.4 m e verga a 2.4 m. */
    box(w,x-a,1.5f,z,.2f,3,depth,r,g,bl,1);
    box(w,x+a,1.5f,z,.2f,3,depth,r,g,bl,1);
    box(w,x,1.5f,z-b,width,3,.2f,r,g,bl,1);
    box(w,x-(a+.7f)/2,1.5f,z+b,a-.7f,3,.2f,r,g,bl,1);
    box(w,x+(a+.7f)/2,1.5f,z+b,a-.7f,3,.2f,r,g,bl,1);
    box(w,x,2.7f,z+b,1.4f,.6f,.2f,r,g,bl,0);
    box(w,x,.015f,z,width,.03f,depth,.36f,.25f,.17f,0);
    box(w,x,3.0f,z,width,.08f,depth,.32f,.20f,.13f,0);
    /* Mesa, cama e estante: mesma geometria para desenho e colisao. */
    box(w,x+.45f,.68f,z+.1f,1.1f,.12f,.8f,.48f,.25f,.10f,1);
    for(int i=0;i<4;i++) box(w,x+.45f+(i%2? .44f:-.44f),.33f,
        z+.1f+(i/2?.3f:-.3f),.1f,.66f,.1f,.30f,.16f,.06f,0);
    box(w,x-a+.9f,.30f,z-b+1.4f,1.25f,.6f,2.0f,.38f,.20f,.1f,1);
    box(w,x-a+.9f,.66f,z-b+1.4f,1.2f,.12f,1.95f,.8f,.83f,.8f,0);
    box(w,x-a+.9f,.75f,z-b+1.7f,1.22f,.12f,1.2f,.16f,.32f,.62f,0);
    box(w,x-a+.9f,.79f,z-b+.68f,.85f,.14f,.35f,.96f,.95f,.88f,0);
    box(w,x+a-.4f,1.0f,z-b+1.1f,.5f,2,1.3f,.3f,.16f,.08f,1);
    for(int i=0;i<3;i++) {
        box(w,x+a-.68f,.4f+i*.6f,z-b+1.1f,.06f,.07f,1.3f,.6f,.39f,.2f,0);
        box(w,x+a-.72f,.56f+i*.6f,z-b+.9f,.08f,.28f,.3f,.2f+i*.2f,.25f,.6f-i*.15f,0);
    }
}
/* PRNG local: floresta reproduzivel, sem afetar os futuros spawns. */
static unsigned seed=314159u;
static float random01(void) { seed=1664525u*seed+1013904223u; return (seed>>8)/16777216.0f; }
void world_init(World *w) {
    *w=(World){0}; seed=314159u;
    house(w,0,0,6,6,1);
    house(w,-13,-10,5,5,0); house(w,13,-9,5,5,0); house(w,12,12,5,5,0);
    /* Caminhos sem collider, inclusive ate as portas das cabanas. */
    box(w,0,.008f,10,2,.01f,14,.57f,.48f,.32f,0);
    box(w,0,.009f,7,36,.01f,1.8f,.57f,.48f,.32f,0);
    box(w,-13,.009f,-.75f,1.8f,.01f,15.5f,.57f,.48f,.32f,0);
    box(w,13,.009f,1,1.8f,.01f,15,.57f,.48f,.32f,0);
    /* Acesso pela frente da cabana sudeste, contornando a parede de fundo. */
    box(w,17,.009f,12,1.8f,.01f,10,.57f,.48f,.32f,0);
    box(w,14.5f,.009f,17,6.8f,.01f,1.8f,.57f,.48f,.32f,0);
    box(w,12,.009f,16,1.8f,.01f,3,.57f,.48f,.32f,0);
    /* Jardim a esquerda da casa, canteiros elevados e flores. */
    for(int row=0;row<3;row++) {
        float z=1.0f+row*2.1f;
        box(w,-7,.16f,z,4,.32f,1.15f,.32f,.20f,.10f,1);
        box(w,-7,.33f,z,3.8f,.03f,.95f,.17f,.10f,.05f,0);
        for(int j=0;j<7;j++) {
            float x=-8.6f+j*.53f;
            box(w,x,.56f,z,.06f,.45f,.06f,.15f,.42f,.08f,0);
            box(w,x,.82f,z,.23f,.18f,.23f,row==1?1:.8f,row==2?.7f:.14f,.36f,0);
        }
    }
    /* Banco ao lado do jardim. */
    box(w,-5,.52f,7.3f,2,.18f,.65f,.42f,.24f,.10f,1);
    box(w,-5,.9f,7.6f,2,.8f,.12f,.42f,.24f,.10f,1);
    /* Arvores ao redor da clareira central. Tronco com collider; copa decorativa. */
    for(int i=0;i<180;i++) {
        float x=-35+random01()*70,z=-35+random01()*70;
        if(fabsf(x)<19 && fabsf(z)<19) continue;
        float s=.8f+random01()*.6f;
        w->trees[w->tree_count++]=(Tree){x,z,s};
        box(w,x,1.5f*s,z,.48f*s,3*s,.48f*s,.27f,.16f,.08f,1);
    }
}

static void street_building(World *w,float x,float z,float height) {
    box(w,x,height/2,z,8,height,8,.42f,.43f,.44f,BOX_GROUND);
    for(int i=-1;i<=1;i++) for(int floor=0;floor<(int)(height/2.5f);floor++) {
        float y=1.5f+floor*2.4f;
        box(w,x+2.5f*i,y,z+4.03f,1.12f,.87f,.05f,.17f,.27f,.29f,0);
        box(w,x+2.5f*i,y,z-4.03f,1.12f,.87f,.05f,.17f,.27f,.29f,0);
    }
}

static void city(World *w) {
    box(w,0,.013f,0,74,.026f,74,.30f,.31f,.31f,0);
    for(int i=-2;i<=2;i++) for(int j=-2;j<=2;j++) if(i && j)
        street_building(w,i*12.f,j*12.f,5.f+((i+j+8)%3)*2.5f);
    for(int i=-3;i<=3;i++) {
        box(w,0,.033f,i*9.f,.13f,.01f,3.5f,.77f,.69f,.39f,0);
        box(w,i*9.f,.033f,0,3.5f,.01f,.13f,.77f,.69f,.39f,0);
    }
    for(int i=0;i<MAX_SUPPLIES;i++) {
        float x=(float[]){-30,-6,6,30}[i%4], z=-29.f+(i/4)*8.f;
        /* Os suprimentos ficam nas ruas, inclusive nas travessas. */
        w->supplies[w->supply_count++]=(Supply){x,z,i>=18};
    }
    for(int i=-2;i<=2;i++) {
        box(w,2.5f,.43f,i*11.f,1.5f,.86f,3.4f,.20f,.34f,.39f,BOX_GROUND);
        box(w,2.5f,1.03f,i*11.f,1.35f,.40f,1.7f,.31f,.41f,.44f,BOX_GROUND);
    }
}

static void campaign_forest(World *w) {
    for(int i=0;i<175;i++) {
        float x=-35+random01()*70,z=-35+random01()*70;
        if(hypotf(x,z-8)<5 || fabsf(x)<2 || fabsf(z)<1.5f ||
           world_blocked(w,x,z,.6f)) continue;
        float s=.75f+random01()*.7f;
        w->trees[w->tree_count++]=(Tree){x,z,s};
        box(w,x,1.45f*s,z,.45f*s,2.9f*s,.45f*s,.27f,.16f,.08f,BOX_GROUND);
    }
    box(w,0,.017f,0,2.6f,.03f,72,.39f,.31f,.20f,0);
    box(w,0,.019f,0,72,.03f,2.1f,.39f,.31f,.20f,0);
}

static void mansion(World *w) {
    w->houses[w->house_count++]=(House){0,0,18,14,6.0f,0,1,1};
    for(int level=0;level<2;level++) {
        float floor=level*3.f;
        int solid=level?BOX_UPPER:BOX_GROUND;
        for(int side=-1;side<=1;side+=2) {
            box(w,side*9,floor+1.5f,0,.24f,3,14,.39f,.33f,.29f,solid);
            float z=side*7;
            for(int col=-1;col<=1;col++) {
                float x=col*6.f;
                if(!level && side==1 && !col) {
                    box(w,-1.86f,1.5f,z,2.28f,3,.24f,.49f,.39f,.33f,solid);
                    box(w,1.86f,1.5f,z,2.28f,3,.24f,.49f,.39f,.33f,solid);
                    box(w,0,2.72f,z,1.44f,.56f,.24f,.49f,.39f,.33f,solid);
                } else {
                    box(w,x,floor+.50f,z,6,1,.24f,.49f,.39f,.33f,solid);
                    box(w,x,floor+2.66f,z,6,.68f,.24f,.49f,.39f,.33f,solid);
                    for(int flank=-1;flank<=1;flank+=2)
                        box(w,x+flank*2.08f,floor+1.66f,z,1.84f,1.32f,.24f,.49f,.39f,.33f,solid);
                    box(w,x,floor+1.66f,z,.075f,1.32f,.16f,.30f,.23f,.16f,0);
                }
            }
        }
        for(int room=-1;room<=1;room+=2) {
            box(w,room*5.5f,floor+.35f,-3.4f,2.9f,.7f,1.05f,.24f,.35f,.31f,solid);
            box(w,room*5.5f,floor+.88f,-3.84f,2.9f,.52f,.28f,.24f,.35f,.31f,solid);
            box(w,room*5.5f,floor+.45f,-1.75f,2.3f,.9f,1.04f,.40f,.25f,.17f,solid);
            box(w,room*7.8f,floor+.83f,-5.8f,.75f,1.66f,1.35f,.32f,.22f,.16f,solid);
            box(w,room*4.65f,floor+.45f,3.6f,1.75f,.9f,2.5f,.45f,.25f,.22f,solid);
            box(w,room*4.65f,floor+.94f,3.6f,1.70f,.08f,2.45f,.69f,.61f,.47f,0);
        }
    }
    box(w,0,.015f,0,17.8f,.03f,13.8f,.31f,.24f,.19f,0);
    /* A abertura da escada ocupa o corredor central, ao norte. */
    box(w,-5.25f,2.93f,0,7.3f,.14f,13.8f,.36f,.27f,.19f,BOX_PLATFORM);
    box(w,5.25f,2.93f,0,7.3f,.14f,13.8f,.36f,.27f,.19f,BOX_PLATFORM);
    box(w,0,2.93f,2.6f,3.2f,.14f,8.6f,.36f,.27f,.19f,BOX_PLATFORM);
    for(int i=0;i<12;i++) {
        float height=(i+1)*.25f;
        box(w,0,height*.5f,-2.f-i*.31f,2.7f,height,.31f,.44f,.33f,.23f,BOX_PLATFORM);
    }
    box(w,0,2.93f,-6.24f,3.2f,.14f,1.38f,.36f,.27f,.19f,BOX_PLATFORM);
    box(w,0,6.03f,0,18.6f,.24f,14.6f,.25f,.19f,.16f,BOX_UPPER);
}

static void base(World *w) {
    box(w,0,.012f,0,68,.024f,68,.29f,.31f,.27f,0);
    for(int side=-1;side<=1;side+=2) {
        box(w,side*30,1.5f,0,.45f,3,60,.42f,.43f,.34f,BOX_GROUND);
        box(w,side*18,1.5f,side*30,24,3,.45f,.42f,.43f,.34f,BOX_GROUND);
        box(w,side*17,2,-8,12,4,8,.24f,.31f,.25f,BOX_GROUND);
        for(int i=0;i<4;i++)
            box(w,side*(7+i*4),.85f,3+(i%2)*5,2.7f,1.7f,2.5f,.38f,.39f,.25f,BOX_GROUND);
    }
    for(int i=-3;i<=3;i++) box(w,0,.026f,i*8.f,.18f,.01f,3.1f,.72f,.67f,.37f,0);
}

void world_load(World *w,MapId map) {
    if(map==MAP_HOME) { world_init(w); return; }
    *w=(World){.map=map};
    seed=337391u;
    switch(map) {
    case MAP_CITY: city(w); break;
    case MAP_FOREST: campaign_forest(w); break;
    case MAP_MANSION: mansion(w); break;
    case MAP_BASE: base(w); break;
    default: world_init(w); break;
    }
}
