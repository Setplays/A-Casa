#include "game.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static void box(World *w,float x,float y,float z,float sx,float sy,float sz,
                float r,float g,float b,int solid) {
    if(w->box_count>=MAX_BOXES) { fputs("Limite de objetos excedido\n",stderr); abort(); }
    w->boxes[w->box_count++]=(Box){x,y,z,sx,sy,sz,r,g,b,solid,TEX_NONE};
}
/* Identificadores estaveis em todos os PCs. Mantem degraus inteiros. */
static void panels(World *w) {
    int original=w->box_count;
    for(int i=0;i<original;i++) {
        Box b=w->boxes[i];
        if(w->map==MAP_MANSION) {
            b.material=b.solid==BOX_STEP || b.solid==BOX_PLATFORM || b.sy<.4f ||
                (b.sx>.4f && b.sz>.4f)?TEX_WOOD:TEX_BRICK;
            if(b.y>5.9f && b.sy<.3f) b.material=TEX_ROOF;
        }
        if(w->map==MAP_CITY && b.solid && b.sy>2 && b.solid!=BOX_STEP) b.material=TEX_BRICK;
        w->boxes[i]=b;
        if(b.solid==BOX_STEP || (!b.solid && b.y<.08f && (b.sx>20 || b.sz>20 || b.sy<.025f)) || (!b.solid && b.sy>.1f)) continue;
        int nx=(int)ceilf(b.sx/2.7f),nz=(int)ceilf(b.sz/2.7f),ny=(int)ceilf(b.sy/3.1f);
        if(nx*ny*nz<=1) continue;
        for(int a=0;a<nx;a++) for(int k=0;k<nz;k++) for(int j=0;j<ny;j++) {
            Box p=b;
            p.sx/=nx; p.sz/=nz; p.sy/=ny;
            p.x+=p.sx*(a+.5f-nx*.5f); p.z+=p.sz*(k+.5f-nz*.5f); p.y+=p.sy*(j+.5f-ny*.5f);
            if(w->box_count>=MAX_BOXES) abort();
            w->boxes[a+k+j?w->box_count++:i]=p;
        }
    }
}
static void texture_boxes(World *w,int first,Material material) {
    for(int i=first;i<w->box_count;i++) w->boxes[i].material=material;
}
static void house(World *w,float x,float z,float width,float depth,int main_house) {
    House h={x,z,width,depth,3.0f,main_house,0,0};
    float a=width/2,b=depth/2;
    float r=main_house?.99f:.44f,g=main_house?.69f:.26f,bl=main_house?0:.13f;
    w->houses[w->house_count++]=h;
    int first=w->box_count;
    /* Fachada dividida: vao central de 1.4 m e verga a 2.4 m. */
    box(w,x-a,1.5f,z,.2f,3,depth,r,g,bl,1);
    box(w,x+a,1.5f,z,.2f,3,depth,r,g,bl,1);
    box(w,x,1.5f,z-b,width,3,.2f,r,g,bl,1);
    box(w,x-(a+.7f)/2,1.5f,z+b,a-.7f,3,.2f,r,g,bl,1);
    box(w,x+(a+.7f)/2,1.5f,z+b,a-.7f,3,.2f,r,g,bl,1);
    box(w,x,2.7f,z+b,1.4f,.6f,.2f,r,g,bl,0);
    texture_boxes(w,first,main_house?TEX_BRICK:TEX_WOOD);
    first=w->box_count;
    box(w,x,.015f,z,width,.03f,depth,.36f,.25f,.17f,0);
    box(w,x,3.0f,z,width,.08f,depth,.32f,.20f,.13f,0);
    texture_boxes(w,first,TEX_WOOD);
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
    int paths=w->box_count;
    /* Caminhos sem collider, inclusive ate as portas das cabanas. */
    box(w,0,.008f,10,2,.01f,14,.57f,.48f,.32f,0);
    box(w,0,.009f,7,36,.01f,1.8f,.57f,.48f,.32f,0);
    box(w,-13,.009f,-.75f,1.8f,.01f,15.5f,.57f,.48f,.32f,0);
    box(w,13,.009f,1,1.8f,.01f,15,.57f,.48f,.32f,0);
    /* Acesso pela frente da cabana sudeste, contornando a parede de fundo. */
    box(w,17,.009f,12,1.8f,.01f,10,.57f,.48f,.32f,0);
    box(w,14.5f,.009f,17,6.8f,.01f,1.8f,.57f,.48f,.32f,0);
    box(w,12,.009f,16,1.8f,.01f,3,.57f,.48f,.32f,0);
    texture_boxes(w,paths,TEX_DIRT);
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
    int trunks=w->box_count;
    for(int i=0;i<180;i++) {
        float x=-35+random01()*70,z=-35+random01()*70;
        if(fabsf(x)<19 && fabsf(z)<19) continue;
        float s=.8f+random01()*.6f;
        w->trees[w->tree_count++]=(Tree){x,z,s};
        box(w,x,1.5f*s,z,.48f*s,3*s,.48f*s,.27f,.16f,.08f,1);
    }
    texture_boxes(w,trunks,TEX_WOOD);
    panels(w);
}

static void shop_interiors(World *w,float x,float z,ShopKind kind) {
    box(w,x-2.5f,.52f,z+.95f,1.75f,1.04f,.68f,.38f,.23f,.15f,BOX_GROUND);
    box(w,x-2.5f,1.085f,z+.95f,1.83f,.09f,.74f,.56f,.46f,.34f,0);
    box(w,x-2.9f,1.22f,z+.81f,.36f,.26f,.28f,.19f,.22f,.22f,0);
    if(kind==CLOTHING) {
        for(int rack=0;rack<2;rack++) {
            float rz=z-1.35f-rack*1.45f;
            box(w,x-2.44f,.88f,rz,2.3f,1.76f,.42f,.27f,.30f,.30f,BOX_GROUND);
            for(int i=0;i<7;i++)
                box(w,x-3.34f+i*.30f,1.33f,rz,.19f,.65f,.50f,.25f+i*.07f,.29f+(i%3)*.12f,.40f+(i%2)*.20f,0);
            box(w,x-2.43f,1.70f,rz,2.5f,.06f,.09f,.44f,.47f,.49f,0);
        }
    } else if(kind==BAKERY || kind==CONVENIENCE) {
        for(int shelf=0;shelf<2;shelf++) {
            float rz=z-1.05f-shelf*1.55f;
            box(w,x-2.41f,.85f,rz,2.31f,1.70f,.48f,.27f,.22f,.18f,BOX_GROUND);
            for(int level=0;level<3;level++) for(int i=0;i<6;i++) {
                float y=.53f+level*.45f;
                box(w,x-3.31f+i*.36f,y,rz+.25f,.25f,kind==BAKERY?.14f:.28f,.22f,
                    kind==BAKERY?.67f:.34f+(i%2)*.24f,.38f+(i%3)*.10f,.17f+(i%3)*.12f,0);
            }
        }
        if(kind==BAKERY) {
            box(w,x-2.65f,.40f,z+2.77f,1.50f,.8f,.7f,.49f,.37f,.25f,BOX_GROUND);
            for(int i=0;i<4;i++) box(w,x-3.20f+.37f*i,.88f,z+2.72f,.30f,.16f,.35f,.72f,.47f,.22f,0);
        }
    } else {
        for(int desk=0;desk<3;desk++) {
            float rz=z-.55f-desk*1.25f;
            box(w,x-2.38f,.43f,rz,1.75f,.86f,.60f,.35f,.29f,.24f,BOX_GROUND);
            box(w,x-2.71f,1.13f,rz,.37f,.31f,.09f,.15f,.22f,.23f,0);
            box(w,x-2.02f,.95f,rz,.31f,.09f,.20f,.61f,.63f,.57f,0);
            box(w,x-3.46f,.37f,rz,.42f,.72f,.44f,.24f,.31f,.32f,BOX_GROUND);
        }
    }
}

static void street_building(World *w,float x,float z,ShopKind kind) {
    const float edge=4.f, stair_x=2.38f;
    float height=6.75f+kind*.45f;
    w->buildings[w->building_count++]=(Building){x,z,height,kind};
    static const float facade[4][3]={{.51f,.39f,.36f},{.66f,.49f,.31f},{.37f,.48f,.43f},{.45f,.48f,.52f}};
    const float *c=facade[kind];
    for(int side=-1;side<=1;side+=2) {
        box(w,x+side*edge,height/2,z,.25f,height,8,c[0],c[1],c[2],BOX_GROUND);
        box(w,x+side*3.41f,height/2,z+edge,1.17f,height,.24f,c[0],c[1],c[2],BOX_GROUND);
        box(w,x+side*1.99f,.46f,z+edge,1.69f,.92f,.24f,c[0],c[1],c[2],BOX_GROUND);
        box(w,x+side*1.17f,1.35f,z+edge,.14f,2.7f,.24f,c[0],c[1],c[2],BOX_GROUND);
        box(w,x+side*2.5f,2.64f,z+edge+.16f,2.9f,.11f,.93f,
            .40f+kind*.039f,.22f+kind*.056f,.18f+kind*.055f,0);
    }
    box(w,x,(height+2.37f)/2,z+edge,8,height-2.37f,.24f,c[0],c[1],c[2],BOX_GROUND);
    box(w,x,height/2,z-edge,8,height,.24f,c[0],c[1],c[2],BOX_GROUND);
    box(w,x,.021f,z,7.76f,.042f,7.76f,.51f,.46f,.38f,0);
    shop_interiors(w,x,z,kind);

    /* Beiral cobre toda a fachada, incluindo o raio do jogador ao cair. */
    const float roof_edge=4.48f, tread=.18f, stair_width=1.60f;
    int steps=(int)ceilf(height/.25f);
    float first=2.45f,last=first-(steps-1)*tread;
    for(int i=0;i<steps;i++) {
        float rise=height*(i+1)/steps;
        box(w,x+stair_x,rise/2,z+first-i*tread,stair_width,rise,tread,
            .47f,.38f,.29f,BOX_STEP);
    }
    float left=stair_x-stair_width/2,right=stair_x+stair_width/2;
    box(w,x+(left-roof_edge)/2,height-.08f,z,left+roof_edge,.16f,2*roof_edge,.38f,.38f,.34f,BOX_PLATFORM);
    box(w,x+(right+roof_edge)/2,height-.08f,z,roof_edge-right,.16f,2*roof_edge,.38f,.38f,.34f,BOX_PLATFORM);
    float back=last-tread/2,front=first+tread/2;
    box(w,x+stair_x,height-.08f,z+(back-roof_edge)/2,stair_width,.16f,back+roof_edge,.40f,.40f,.36f,BOX_PLATFORM);
    box(w,x+stair_x,height-.08f,z+(front+roof_edge)/2,stair_width,.16f,roof_edge-front,.40f,.40f,.36f,BOX_PLATFORM);
    for(int floor=1;floor<=2;floor++) for(int pane=-2;pane<=2;pane++) {
        float y=2.8f+floor*(height-2.8f)/2.8f;
        box(w,x+pane*1.37f,y,z+4.13f,.85f,.75f,.035f,.17f,.26f,.29f,0);
        box(w,x+4.14f,y,z+pane*1.37f,.035f,.75f,.85f,.17f,.26f,.29f,0);
    }
    box(w,x-2.51f,height+.28f,z-.20f,1.36f,.56f,.86f,.23f,.29f,.29f,BOX_UPPER);
    box(w,x-2.51f,height+.592f,z-.20f,1.28f,.07f,.72f,.39f,.43f,.42f,0);
    box(w,x-2.65f,height+.15f,z-3.95f,2.53f,.30f,.14f,c[0],c[1],c[2],BOX_UPPER);
}

static void city(World *w) {
    box(w,0,.013f,0,74,.026f,74,.30f,.31f,.31f,0);
    for(int i=-2;i<=2;i++) for(int j=-2;j<=2;j++) if(i && j)
        street_building(w,i*12.f,j*12.f,(ShopKind)(((i+2)*5+j+2)%4));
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
                    box(w,0,2.72f,z,1.44f,.56f,.24f,.49f,.39f,.33f,BOX_UPPER);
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
    box(w,0,2.93f,2.5275f,3.2f,.14f,8.745f,.36f,.27f,.19f,BOX_PLATFORM);
    for(int i=0;i<12;i++) {
        float height=(i+1)*.25f;
        box(w,0,height*.5f,-2.f-i*.31f,3.2f,height,.31f,.44f,.33f,.23f,BOX_STEP);
    }
    box(w,0,2.93f,-6.2325f,3.2f,.14f,1.395f,.36f,.27f,.19f,BOX_PLATFORM);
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

/* Patio 07: corredores laterais, porticos e linhas de carga espelhadas. */
static void yard(World *w) {
    box(w,0,.006f,0,74,.012f,74,.29f,.32f,.34f,0);
    w->boxes[0].material=TEX_DIRT;
    for(int s=-1;s<=1;s+=2) {
        float red=s>0?.87f:.12f,blue=s>0?.10f:.92f;
        box(w,s*30,2.5f,0,.65f,5,44,.35f,.38f,.41f,1);
        box(w,0,2.5f,s*22,60,5,.65f,.35f,.38f,.41f,1);
        box(w,s*29.5f,2,0,.5f,4,16,red,.29f,blue,1);
        for(int i=-1;i<=1;i+=2) {
            box(w,s*19,1.55f,i*7,2.6f,3.1f,6,red,.3f,blue,1);
            box(w,s*12,1.4f,i*12,9,2.8f,2.6f,.18f,.48f,.46f,1);
            box(w,s*6,1.5f,i*5,7,3,2.6f,red,.3f,blue,1);
            box(w,s*9,.68f,i*17,3,1.36f,2,.69f,.48f,.27f,1);
            w->boxes[w->box_count-1].material=TEX_WOOD;
            box(w,s*2,3.6f,i*13,.65f,7.2f,.65f,.97f,.6f,.08f,1);
            box(w,s*19,1.55f,i*7,2.7f,3.16f,.16f,.92f,.86f,.67f,1);
            box(w,s*23,.023f,i*11,11,.012f,.13f,red,.34f,blue,0);
            for(int j=0;j<7;j++) box(w,s*(3+j*3),.022f,i*2,1.6f,.012f,.14f,.97f,.73f,.2f,0);
        }
        box(w,s*2,7.3f,0,.85f,.7f,28,.94f,.56f,.09f,0);
        box(w,0,7.3f,s*13,4,.7f,.8f,.94f,.56f,.09f,0);
        box(w,0,1.4f,s*17,2.8f,2.8f,5,.77f,.37f,.12f,1);
        box(w,s*12,.65f,s*1.5f,2,1.3f,2,.67f,.47f,.29f,1);
        w->boxes[w->box_count-1].material=TEX_WOOD;
    }
    box(w,0,1.05f,0,3,2.1f,3,.58f,.46f,.32f,1);
    w->boxes[w->box_count-1].material=TEX_WOOD;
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
    case MAP_YARD: yard(w); break;
    default: world_init(w); return;
    }
    panels(w);
}

/* Estilhacos locais, sem consumir o gerador usado pela IA. */
static float scatter(unsigned *s) {
    *s=*s*1664525u+1013904223u;
    return (*s>>8)/8388608.f-1;
}
static void burst(World *w,float x,float y,float z,float dx,float dy,float dz,
                  float size,float r,float g,float b,int count,int large) {
    unsigned seed=17+w->fragment;
    for(int i=0;i<count;i++) {
        Fragment *p=&w->fragments[w->fragment++%RUBBLE];
        int slab=i<large;
        float scale=slab?size*(.55f+.18f*scatter(&seed)):.028f+.021f*scatter(&seed);
        *p=(Fragment){.x=x,.y=y,.z=z,.r=r,.g=g,.b=b,.size=scale,.aspect=slab?.38f:1,.depth=.8f,
                      .life=slab?4.5f:.48f};
        p->x+=scatter(&seed)*size*.5f; p->z+=scatter(&seed)*size*.5f;
        p->y=fmaxf(scale,y+scatter(&seed)*size);
        p->vx=dx*.33f+scatter(&seed)*2; p->vz=dz*.33f+scatter(&seed)*2;
        p->vy=dy*.17f+2+scatter(&seed)*2; p->spin=scatter(&seed)*440;
    }
}
static Box event_box(const World *w,int id) {
    if(id<MAX_BOXES) return w->boxes[id];
    const House *h=&w->houses[(id-MAX_BOXES)%MAX_HOUSES];
    if(id>=MAX_BOXES+MAX_HOUSES)
        return (Box){.x=h->x,.z=h->z,.y=h->h+.5f,.sx=h->w,.sz=h->d,.sy=1,.r=.59f,.g=.22f,.b=.13f};
    return (Box){.x=h->x-.7f+.7f*cosf(h->door*PI/2),.z=h->z+h->d*.5f+.11f-.7f*sinf(h->door*PI/2),
                 .y=1.2f,.sx=1.4f,.sy=2.4f,.sz=.12f,.r=.48f,.g=.28f,.b=.2f};
}
void world_shatter(World *w,int id,float dx,float dy,float dz) {
    Box b=event_box(w,id);
    float force=sqrtf(dx*dx+dy*dy+dz*dz);
    float size=fminf(1.5f,cbrtf(b.sx*b.sy*b.sz));
    unsigned first=w->fragment;
    burst(w,b.x,b.y,b.z,dx,dy,dz,size,b.r,b.g,b.b,10+(int)fminf(30,force*1.2f),3+(int)(size*3));
    /* Duas placas preservam material, orientacao e proporcoes da secao. */
    if(b.sx*b.sy*b.sz>.18f) for(int j=0;j<2;j++) {
        Fragment *p=&w->fragments[(first+j)%RUBBLE];
        float sx=fminf(3,b.sx),sy=fminf(3,b.sy),sz=fminf(3,b.sz);
        p->material=b.material;
        p->axis=sx<sz;
        p->x=b.x; p->y=b.y; p->z=b.z;
        if(sy>.6f) { p->y+=(j?.25f:-.25f)*sy; sy*=.47f; }
        else if(sx>sz) { p->x+=(j?.25f:-.25f)*sx; sx*=.47f; }
        else { p->z+=(j?.25f:-.25f)*sz; sz*=.47f; }
        p->size=fmaxf(.11f,sx*.8f); p->aspect=sy/p->size; p->depth=sz*.8f/p->size;
        p->spin=copysignf(70+fminf(250,force*10),p->axis?-p->vx:p->vz);
        p->vy*=.42f;
    }
}
static void destroy_panel(World *w,int id,float dx,float dy,float dz) {
    if(id<MAX_BOXES) {
        unsigned mask=1u<<(id%32);
        if(w->broken[id/32]&mask) return;
        w->broken[id/32]|=mask;
        w->boxes[id].solid=0;
    } else if(id<MAX_BOXES+MAX_HOUSES) {
        w->doors|=1u<<(id-MAX_BOXES); w->houses[id-MAX_BOXES].open=2;
    } else w->roofs|=1u<<(id-MAX_BOXES-MAX_HOUSES);
    w->events[w->damage_id++%BREAK_EVENTS]=(BreakEvent){id,dx,dy,dz};
    world_shatter(w,id,dx,dy,dz);
}
void world_hit(World *w,float x,float y,float z,float dx,float dy,float dz,float radius,float power) {
    int id=-1;
    float best=radius*radius+.00001f;
    for(int i=0;i<w->box_count;i++) {
        Box *b=&w->boxes[i];
        if(w->broken[i/32]&(1u<<(i%32)) || (b->y<.08f && (b->sx>20 || b->sz>20 || b->sy<.025f)) || (!b->solid && radius>.08f)) continue;
        float u=fmaxf(0,fabsf(x-b->x)-b->sx/2),v=fmaxf(0,fabsf(y-b->y)-b->sy/2);
        float t=fmaxf(0,fabsf(z-b->z)-b->sz/2),d=u*u+v*v+t*t;
        if(d<best) { best=d; id=i; }
    }
    for(int i=0;i<w->house_count;i++) {
        House *h=&w->houses[i];
        if(y<=2.4f+radius && door_blocked(h,h->door,x,z,radius+.015f)) id=MAX_BOXES+i;
        if(w->map==MAP_HOME && !(w->roofs&(1u<<i)) && y>h->h+.04f &&
           fabsf(x-h->x)<h->w/2+.36f && fabsf(z-h->z)<h->d/2+.36f) id=MAX_BOXES+MAX_HOUSES+i;
    }
    if(id<0) return;
    if(w->map==MAP_YARD && id<MAX_BOXES && (fabsf(w->boxes[id].x)>29.8f || fabsf(w->boxes[id].z)>21.8f)) return;
    if(id>=MAX_BOXES && power+w->cracks[id]<4) {
        w->cracks[id]+=(unsigned char)power;
        return;
    }
    if(id<MAX_BOXES) {
        Box *b=&w->boxes[id];
        float strength=b->material==TEX_WOOD?4:6;
        if(power+w->cracks[id]<strength) { w->cracks[id]+=(unsigned char)power; return; }
    }
    destroy_panel(w,id,dx,dy,dz);
    if(id>=MAX_BOXES) return;
    Box b=w->boxes[id];
    /* Remove adornos fixos da mesma parede e secoes diretamente sem apoio. */
    for(int j=0;j<w->box_count;j++) {
        Box *p=&w->boxes[j];
        if(p->y<.08f || (w->broken[j/32]&(1u<<(j%32)))) continue;
        if(!p->solid && fabsf(p->x-b.x)<b.sx*.5f+.2f && fabsf(p->z-b.z)<b.sz*.5f+.2f &&
           fabsf(p->y-b.y)<b.sy*.5f+.15f) destroy_panel(w,j,dx,dy,dz);
        if(p->solid && fabsf(b.x-p->x)<.01f && fabsf(b.z-p->z)<.01f &&
           fabsf(p->sx-b.sx)<.01f && fabsf(p->sz-b.sz)<.01f && p->y>b.y && b.sy>1)
            destroy_panel(w,j,dx*.5f,0,dz*.5f);
    }
}
void world_debris(World *w,float dt) {
    for(int i=0;i<RUBBLE;i++) {
        Fragment *p=&w->fragments[i];
        if(p->life<=0) continue;
        p->life-=dt;
        float old=p->y;
        p->vy-=15*dt;
        float nx=p->x+p->vx*dt,nz=p->z+p->vz*dt;
        if(p->size>.08f && (fabsf(p->vx)+fabsf(p->vz))>.2f)
            for(int k=0;k<w->box_count;k++) {
                const Box *b=&w->boxes[k];
                if(!b->solid || fabsf(p->y-b->y)>b->sy*.5f || fabsf(nx-b->x)>b->sx*.5f ||
                   fabsf(nz-b->z)>b->sz*.5f) continue;
                if(fabsf(p->x-b->x)>b->sx*.5f) { p->vx*=-.38f; nx=p->x; }
                if(fabsf(p->z-b->z)>b->sz*.5f) { p->vz*=-.38f; nz=p->z; }
            }
        p->x=nx; p->y+=p->vy*dt; p->z=nz; p->angle+=p->spin*dt;
        float angle=p->angle*PI/180;
        float width=p->axis?1:p->depth;
        float extent=p->size*.5f*(fabsf(cosf(angle))*p->aspect+fabsf(sinf(angle))*width);
        float floor=(p->size>.08f?world_surface(w,p->x,p->z,old):0)+extent;
        if(p->y<floor) {
            p->y=floor;
            if(p->vy<-3 && p->size>.1f) {
                int count=(int)fminf(14,2-p->vy*p->size*1.7f);
                burst(w,p->x,p->y,p->z,p->vx,0,p->vz,.08f,p->r,p->g,p->b,count,0);
            }
            p->vy*=-.27f; p->vx*=.7f; p->vz*=.7f; p->spin*=.5f;
            if(p->vy<.45f) {
                float flat=width<p->aspect?90:0;
                p->angle+=.2f*remainderf(flat-p->angle,180);
                if(fabsf(p->vx)+fabsf(p->vz)<.04f && fabsf(remainderf(flat-p->angle,180))<1) p->spin=0;
            }
        }
    }
}
