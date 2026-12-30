#include <GL/freeglut.h>
#include <math.h>
#include "zombie_render.h"
static void box(float x,float y,float z,float sx,float sy,float sz,float r,float g,float b) {
    glColor3f(r,g,b); glPushMatrix(); glTranslatef(x,y,z); glScalef(sx,sy,sz);
    glutSolidCube(1); glPopMatrix();
}
static float smooth_step(float x) {
    x=fminf(1,fmaxf(x,0));
    return x*x*(3-2*x);
}
static void gel(float x,float y,float z,float rx,float ry,float rz,float shine) {
    glPushMatrix(); glTranslatef(x,y,z); glScalef(rx,ry,rz);
    glColor3f(.017f+shine*.69f,.023f+shine*.84f,.034f+shine);
    glutSolidSphere(1,10,7);
    glPopMatrix();
}
/* Uma gota cresce, afina no topo e se solta. O ciclo usa o relogio do mapa. */
void black_slime(float x,float y,float z,float scale,float time,int detail,int drops) {
    glPushMatrix(); glTranslatef(x,y,z); glScalef(scale,scale,scale);
    float wave=sinf(time*3.6f);
    gel(0,0,0,.18f+.014f*wave,.17f-.013f*wave,.145f,.018f);
    for(int i=-1;i<=1;i++) {
        float t=time*2.1f+i*2.3f;
        float u=i*.104f+.012f*sinf(t),v=.026f*cosf(t);
        float f=fmodf(time*.77f+1+i*.37f,1);
        float h=.06f+.16f*fminf(f/.76f,1)*(1-smooth_step((f-.76f)/.24f));
        gel(u,v,.077f,.079f,.126f+.018f*sinf(t),.079f,.011f);
        if(!detail) continue;
        gel(u-.029f,v+.056f,.142f,.013f,.026f,.008f,.45f);
        gel(u,-.083f-h*.5f,.098f,.034f,h*.65f,.033f,.012f);
        float fall=fmaxf(0,f-.76f);
        if(!fall || drops) {
            float radius=(.032f+.014f*f)*(1-smooth_step((f-.9f)*10));
            gel(u,-.083f-(fall?.22f:h)-fall*fall*8,.098f,radius,radius*1.24f,radius,.034f);
        }
    }
    glPopMatrix();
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
static void face_vertex(int axis,float depth,float u,float v) {
    float p[3];
    p[axis]=depth; p[(axis+1)%3]=u; p[(axis+2)%3]=v;
    glVertex3fv(p);
}

static void face_quad(int axis,float depth,float u0,float u1,float v0,float v1,int positive) {
    face_vertex(axis,depth,u0,v0);
    face_vertex(axis,depth,positive?u1:u0,positive?v0:v1);
    face_vertex(axis,depth,u1,v1);
    face_vertex(axis,depth,positive?u0:u1,positive?v1:v0);
}

static void draw_wound_cell(int axis,int positive,float depth,float u0,float u1,float v0,float v1,
                            unsigned level,const float color[3]) {
    glColor3fv(color);
    if(!level) { face_quad(axis,depth,u0,u1,v0,v1,positive); return; }
    float center_u=(u0+u1)*.5f,center_v=(v0+v1)*.5f;
    float span=level==1?.30f:.43f;
    float hu=(u1-u0)*span,hv=(v1-v0)*span;
    float lu=center_u-hu,ru=center_u+hu,lv=center_v-hv,rv=center_v+hv;
    float rear=depth*(level==1?.77f:.57f);
    face_quad(axis,depth,u0,lu,v0,v1,positive);
    face_quad(axis,depth,ru,u1,v0,v1,positive);
    face_quad(axis,depth,lu,ru,v0,lv,positive);
    face_quad(axis,depth,lu,ru,rv,v1,positive);
    glColor3f(.56f,.075f,.055f);
    float us[]={lu,ru,ru,lu},vs[]={lv,lv,rv,rv};
    for(int side=0;side<4;side++) {
        int next=(side+1)%4;
        face_vertex(axis,depth,us[side],vs[side]); face_vertex(axis,depth,us[next],vs[next]);
        face_vertex(axis,rear,us[next],vs[next]); face_vertex(axis,rear,us[side],vs[side]);
    }
    glColor3f(.32f,.028f,.024f);
    face_quad(axis,rear,lu,ru,lv,rv,positive);
    float front=rear+(depth-rear)*.28f;
    glColor3f(level>=2?.87f:.66f,level>=2?.78f:.14f,level>=2?.57f:.10f);
    face_quad(axis,front,center_u-hu*.28f,center_u+hu*.16f,lv+hv*.15f,rv-hv*.1f,positive);
    if(level>=2) face_quad(axis,front,center_u,ru-hu*.13f,center_v-hv*.14f,center_v+hv*.2f,positive);
}

void wounded_part(const Zombie *z,int piece,const ZombiePart *p,const float color[3]) {
    unsigned char grid[6][8][8]={0};
    unsigned faces=0;
    for(unsigned i=0;i<z->wound_count;i++) {
        unsigned wound=z->wounds[i];
        if((wound>>11)!=(unsigned)piece) continue;
        unsigned face=(wound>>2)&7;
        grid[face][(wound>>5)&7][(wound>>8)&7]=(unsigned char)(wound&3);
        faces|=1u<<face;
    }
    if(!faces) { box(0,0,0,p->sx,p->sy,p->sz,color[0],color[1],color[2]); return; }
    float half[]={p->sx/2,p->sy/2,p->sz/2};
    glBegin(GL_QUADS);
    for(int face=0;face<6;face++) {
        int axis=face/2,positive=face%2;
        float depth=positive?half[axis]:-half[axis];
        float u=half[(axis+1)%3],v=half[(axis+2)%3];
        if(!(faces&(1u<<face))) {
            glColor3fv(color); face_quad(axis,depth,-u,u,-v,v,positive);
            continue;
        }
        for(int row=0;row<8;row++) {
            float u0=(row*.25f-1)*u,u1=u0+u*.25f;
            for(int col=0;col<8;) {
                unsigned level=grid[face][row][col];
                int next=col+1;
                if(!level) while(next<8 && !grid[face][row][next]) next++;
                draw_wound_cell(axis,positive,depth,u0,u1,(col*.25f-1)*v,(next*.25f-1)*v,level,color);
                col=next;
            }
        }
    }
    glEnd();
}

static void part_color(const Zombie *z,const ZombiePart *p,float color[3]) {
    if(p->skin) { color[0]=.39f; color[1]=.52f; color[2]=.25f; }
    else if(p->region==HIT_LEG || p->region==HIT_OTHER_LEG) {
        color[0]=.18f; color[1]=.19f; color[2]=.20f;
    } else { color[0]=.32f; color[1]=.23f; color[2]=.18f; }
    if(z->kind==VIRAL) { color[0]*=1.5f; color[1]*=.73f; color[2]*=.65f; }
    if(z->kind==MUSCLE) { color[0]*=1.25f; color[1]*=.8f; color[2]*=.85f; }
    if(z->kind==SLIME) { color[0]=.027f; color[1]=.036f; color[2]=.05f; }
    if(z->kind==INFECTIOUS) { color[0]*=.55f; color[1]*=1.65f; color[2]*=.6f; }
    if(z->flash>0 && !z->detached) { color[0]*=1.2f; color[1]*=1.15f; }
}

static void cut_surface(float x,float y,float z,float sx,float sy,float sz) {
    box(x,y,z,sx,sy,sz,.56f,.064f,.06f);
    box(x,y,z,sx*.37f,sy*1.3f,sz*.48f,.81f,.73f,.57f);
}

static void draw_part_details(const Zombie *z,int piece,const ZombiePart *p,int physical) {
    if(piece==0) {
        int face_up=physical?z->rag_points[0].face_up:zombie_pose(z).lean>45;
        float bite=physical?z->rag_points[0].bite:z->bite_pose;
        if(face_up) {
            box(-.10f,.217f,-.09f,.075f,.012f,.045f,.94f,.74f,.16f);
            box(.10f,.217f,-.09f,.075f,.012f,.045f,.94f,.74f,.16f);
            box(0,.218f,.08f,.17f,.01f,.045f,.11f,.10f,.07f);
        } else {
            box(-.10f,.06f,.206f,.075f,.045f,.012f,.94f,.74f,.16f);
            box(.10f,.06f,.206f,.075f,.045f,.012f,.94f,.74f,.16f);
            box(0,-.10f,.207f,.17f,.045f+bite*.13f,.01f,.11f,.10f,.07f);
            if(bite>0) for(int t=0;t<4;t++)
                box(-.06f+t*.04f,-.07f,.218f,.024f,.035f,.012f,.82f,.8f,.61f);
        }
        if(z->kind==VIRAL) for(int side=-1;side<=1;side+=2)
            box(side*.17f,-.01f,.211f,.038f,.17f,.015f,.54f,.19f,.12f);
        return;
    }
    if(piece==1) {
        if(z->detached&1u) cut_surface(0,p->sy/2,0,.25f,.04f,.25f);
        for(int side=0;side<2;side++) if(z->detached&(1u<<(5+side)))
            cut_surface((side?1.f:-1.f)*p->sx/2,.12f,0,.07f,.12f,.16f);
        if(z->kind==VIRAL) box(0,.22f,.177f,.45f,.07f,.035f,.58f,.12f,.10f);
        if(z->kind==MUSCLE) box(0,.15f,.24f,.62f,.09f,.052f,.44f,.28f,.15f);
        if(z->kind==SLIME || z->kind==INFECTIOUS) for(int j=0;j<5;j++)
            box(-.24f+.12f*j,-.11f+.06f*(j%3),.18f,.08f,.20f,.075f,
                z->kind==SLIME?.042f:.45f,z->kind==SLIME?.055f:.72f,z->kind==SLIME?.073f:.15f);
        return;
    }
    if(piece==2) for(int side=0;side<2;side++) if(z->detached&(1u<<(3+side)))
        cut_surface((side?1.f:-1.f)*.16f,-p->sy/2,0,.18f,.05f,.21f);
    if(piece==3 || piece==4) {
        if(z->kind==SLIME) box(piece==3?.16f:-.16f,-.06f,0,.30f,.17f,.35f,.09f,.11f,.12f);
    }
    if(piece==5 || piece==6) {
        if(z->kind==MUSCLE) box(piece==5?.06f:-.06f,.22f,-.11f,.28f,.24f,.41f,.27f,.21f,.18f);
        if(z->detached&(1u<<(piece+2))) cut_surface(0,-p->sy*.4f,0,.17f,.07f,.19f);
    }
}

/* Segunda passagem sem escrever profundidade. A silhueta usa a pose atual,
   inclusive quando o inimigo esta no chao ou perdeu um membro. */
void highlight_survivors(const Zombie zombies[],float elapsed) {
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_CURRENT_BIT|GL_POLYGON_BIT);
    glDisable(GL_FOG); glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_CULL_FACE); glCullFace(GL_BACK);
    glEnable(GL_CLIP_PLANE0);
    float pulse=.5f+.5f*sinf(elapsed*5);
    for(int i=0;i<MAX_ZOMBIES;i++) {
        const Zombie *z=&zombies[i];
        if(z->state==Z_DEAD || z->state==Z_UNUSED) continue;
        ZombiePart parts[10]; zombie_parts(z,parts);
        unsigned pieces=zombie_rag_mask(z);
        for(int k=0;k<RAGDOLL_PARTS;k++) {
            int logical=zombie_rag_piece(k);
            if((z->detached&(1u<<logical)) || (k>=ZOMBIE_PARTS && !z->ragdoll)) continue;
            ZombiePart p=parts[logical];
            float a[3][3],pos[3];
            if(pieces&(1u<<k)) {
                zombie_rag_box(z,k,&p,a);
                pos[0]=p.x; pos[1]=p.y; pos[2]=p.z;
            } else zombie_part_frame(z,&p,pos,a);
            float matrix[]={a[0][0],a[0][1],a[0][2],0,a[1][0],a[1][1],a[1][2],0,
                            a[2][0],a[2][1],a[2][2],0,pos[0],pos[1],pos[2],1};
            float scale=zombie_size(z);
            glPushMatrix(); glMultMatrixf(matrix);
            glScalef(p.sx*scale,p.sy*scale,p.sz*scale);
            glColor4f(1,.41f+.26f*pulse,.055f,.39f+.13f*pulse);
            glutSolidCube(1);
            glColor4f(1,.87f,.26f,.13f);
            glutSolidCube(1.14);
            glPopMatrix();
        }
    }
    glPopAttrib();
}
void draw_enemies(const Enemies *e,const Zombie zombies[],int particles,float clock,int detail) {
    const GLdouble ground[]={0,1,0,-.012}; glClipPlane(GL_CLIP_PLANE0,ground);
    for(int i=0;i<MAX_ZOMBIES;i++) {
        const Zombie *z=&zombies[i]; if(z->state==Z_UNUSED) continue;
        if(z->state==Z_RISING) mound(z);
        ZombiePart parts[10]; int n=zombie_parts(z,parts);
        glEnable(GL_CLIP_PLANE0);
        float scale=zombie_size(z);
        unsigned pieces=zombie_rag_mask(z);
        for(int k=0;k<RAGDOLL_PARTS;k++) {
            int logical=zombie_rag_piece(k),physical=(pieces&(1u<<k))!=0;
            if((k==0 && z->burst_head) || (k>=n && !physical)) continue;
            ZombiePart part=parts[logical];
            int detached=(z->detached&(1u<<logical))!=0;
            float axes[3][3],color[3],center[3];
            if(physical) {
                zombie_rag_box(z,k,&part,axes);
                center[0]=part.x; center[1]=part.y; center[2]=part.z;
            } else zombie_part_frame(z,&part,center,axes);
            float matrix[]={axes[0][0],axes[0][1],axes[0][2],0,
                            axes[1][0],axes[1][1],axes[1][2],0,
                            axes[2][0],axes[2][1],axes[2][2],0,0,0,0,1};
            glPushMatrix(); glTranslatef(center[0],center[1],center[2]);
            glMultMatrixf(matrix); glScalef(scale,scale,scale);
            part_color(z,&part,color);
            if(physical && (logical==3 || logical==4)) {
                /* Mantem a peca visual e suas feridas, divididas pelo plano do joelho. */
                int upper=k<ZOMBIE_PARTS;
                float half=part.sy*.5f;
                GLdouble knee[]={0,upper?1:-1,0,half};
                glClipPlane(GL_CLIP_PLANE1,knee);
                glEnable(GL_CLIP_PLANE1);
                glPushMatrix(); glTranslatef(0,upper?-half:half,0);
                wounded_part(z,logical,&parts[logical],color);
                draw_part_details(z,logical,&parts[logical],physical);
                glPopMatrix();
                glDisable(GL_CLIP_PLANE1);
                box(0,upper?-half:half,0,part.sx*.94f,.026f,part.sz*.95f,
                    color[0]*.84f,color[1]*.84f,color[2]*.84f);
            } else {
                wounded_part(z,logical,&part,color);
                draw_part_details(z,logical,&part,physical);
            }
            if(z->kind==SLIME && logical==1)
                black_slime(-.12f,.1f,.145f,1.12f,clock+i,detail,particles);
            if(detached && k<ZOMBIE_PARTS)
                cut_surface(0,part.sy*.5f,0,part.sx*.88f,.035f,part.sz*.88f);
            glPopMatrix();
        }
        glDisable(GL_CLIP_PLANE0);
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
    for(int i=0;particles && i<MAX_DIRT;i++) {
        const Dirt *p=&e->dirt[i]; if(p->life<=0) continue;
        box(p->x,p->y,p->z,p->size,p->size*.7f,p->size,.32f,.20f,.09f);
    }
}
