/* GLSL compatibility renderer, loaded after creation of the GLUT context. */
#define GL_CALLS(X) \
 X(CREATESHADER,CreateShader) X(SHADERSOURCE,ShaderSource) X(COMPILESHADER,CompileShader) \
 X(GETSHADERIV,GetShaderiv) X(GETSHADERINFOLOG,GetShaderInfoLog) X(DELETESHADER,DeleteShader) \
 X(CREATEPROGRAM,CreateProgram) X(ATTACHSHADER,AttachShader) X(LINKPROGRAM,LinkProgram) \
 X(GETPROGRAMIV,GetProgramiv) X(USEPROGRAM,UseProgram) X(GETUNIFORMLOCATION,GetUniformLocation) \
 X(UNIFORM1I,Uniform1i) X(UNIFORM1F,Uniform1f) X(UNIFORM3FV,Uniform3fv) X(UNIFORMMATRIX4FV,UniformMatrix4fv) \
 X(ACTIVETEXTURE,ActiveTexture) X(GENFRAMEBUFFERS,GenFramebuffers) X(BINDFRAMEBUFFER,BindFramebuffer) \
 X(FRAMEBUFFERTEXTURE2D,FramebufferTexture2D) X(CHECKFRAMEBUFFERSTATUS,CheckFramebufferStatus)
#define DECL(type,name) static PFNGL##type##PROC gfx##name;
GL_CALLS(DECL)
#undef DECL
static GLuint scene_program,sky_program,depth_map,shadow_buffer,cover_tex;
static float day_factor,rainfall,light_dir[3],horizon[4],sun_view[16],camera_matrix[16],eye_pos[3];
static GLuint shader_stage(GLenum type,const char *source) {
    GLuint shader=gfxCreateShader(type);
    gfxShaderSource(shader,1,&source,NULL);
    gfxCompileShader(shader);
    GLint ok=0;
    gfxGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if(!ok) {
        char log[1024]={0};
        gfxGetShaderInfoLog(shader,sizeof log,NULL,log);
        fprintf(stderr,"%s\n",log);
        return 0;
    }
    return shader;
}
static GLuint shader_pair(const char *vs,const char *fs) {
    GLuint vertex=shader_stage(GL_VERTEX_SHADER,vs),fragment=shader_stage(GL_FRAGMENT_SHADER,fs);
    if(!vertex || !fragment) return 0;
    GLuint prog=gfxCreateProgram();
    gfxAttachShader(prog,vertex); gfxAttachShader(prog,fragment);
    gfxLinkProgram(prog);
    gfxDeleteShader(vertex); gfxDeleteShader(fragment);
    GLint ok=0; gfxGetProgramiv(prog,GL_LINK_STATUS,&ok);
    return ok?prog:0;
}
static const char sky_vs[] =
"#version 120\n"
"uniform mat4 view;\n"
"uniform float aspect,lens;\n"
"varying vec3 ray;\n"
"void main(){\n"
"    gl_Position=gl_Vertex;\n"
"    ray=(vec4(gl_Vertex.x*aspect*lens,gl_Vertex.y*lens,-1.,0.)*view).xyz;\n"
"}\n";
static const char sky_fs[] =
"#version 120\n"
"varying vec3 ray;\n"
"uniform vec3 lamp,mist;\n"
"uniform float day,rain,seconds;\n"
"float hash(vec2 p){return fract(sin(dot(p,vec2(17.31,73.51)))*43758.54);}\n"
"float noise(vec2 p){\n"
"    vec2 i=floor(p),f=fract(p);\n"
"    f=f*f*(3.-2.*f);\n"
"    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);\n"
"}\n"
"void main(){\n"
"    vec3 d=normalize(ray);\n"
"    float y=max(d.y,0.);\n"
"    vec3 sky=mix(mist,mix(vec3(.012,.025,.085),vec3(.09,.37,.78),day),smoothstep(0.,.85,y));\n"
"    float l=max(dot(d,lamp),0.);\n"
"    vec3 sun=mix(vec3(.6,.76,1.),vec3(1.,.73,.39),day);\n"
"    sky+=smoothstep(.035,.13,lamp.y)*sun*(.38*pow(l,14.)+.35*pow(l,150.)+1.35*smoothstep(.99925,.99955,l));\n"
"    sky+=step(.997,hash(floor(d.xz*360.)))*(1.-day)*y*.85;\n"
"    vec2 p=d.xz*3./(y+.09)-seconds*vec2(.048,.012);\n"
"    float n=.55*noise(p)+.28*noise(p*2.2)+.12*noise(p*5.)+.05*noise(p*11.);\n"
"    float cloud=smoothstep(.47,.77,n+rain*.42)*smoothstep(.0,.23,y);\n"
"    vec3 grey=mix(vec3(.10,.14,.22),vec3(1.,.98,.94),day)*(.8+.3*n-.44*rain);\n"
"    gl_FragColor=vec4(mix(sky,grey,cloud),1.);\n"
"}\n";
static const char world_vs[] =
"#version 120\n"
"uniform mat4 view;\n"
"uniform vec3 eye;\n"
"varying vec3 pos;\n"
"varying vec4 tint;\n"
"varying vec2 uv;\n"
"void main(){\n"
"    vec4 v=gl_ModelViewMatrix*gl_Vertex;\n"
"    gl_ClipVertex=v;\n"
"    gl_Position=gl_ProjectionMatrix*v;\n"
"    pos=(vec4(v.xyz,0.)*view).xyz+eye;\n"
"    tint=gl_Color;\n"
"    uv=gl_MultiTexCoord0.xy;\n"
"}\n";
static const char world_fs[] =
"#version 120\n"
"uniform sampler2D diffuse,cover;\n"
"uniform sampler2DShadow depths;\n"
"uniform mat4 sunView;\n"
"uniform vec3 lamp,mist,eye;\n"
"uniform float day,rain,flash;\n"
"varying vec3 pos;\n"
"varying vec4 tint;\n"
"varying vec2 uv;\n"
"void main(){\n"
"    vec3 n=normalize(cross(dFdx(pos),dFdy(pos)));\n"
"    vec3 v=eye-pos;\n"
"    float dist=length(v);\n"
"    v/=max(dist,.01);\n"
"    float nl=max(dot(n,lamp),0.);\n"
"    vec3 q=(sunView*vec4(pos,1.)).xyz;\n"
"    vec3 s=vec3(.5+q.xy/112.,(-q.z-1.)/160.-.00022-.00065*(1.-nl));\n"
"    vec3 o=vec3(.00031,.00031,0.);\n"
"    float shade=.25*(shadow2D(depths,s+o).r+shadow2D(depths,s-o).r+\n"
"        shadow2D(depths,s+vec3(o.x,-o.y,0.)).r+shadow2D(depths,s+vec3(-o.x,o.y,0.)).r);\n"
"    float openSky=step(texture2D(cover,pos.xz/80.+.5).r*64.,pos.y+.16);\n"
"    vec3 ambient=mix(vec3(.31,.39,.55),vec3(.59,.66,.77),day)*(.82+.18*n.y)*(.76+.24*openSky);\n"
"    vec3 sun=mix(vec3(.23,.32,.54),mix(vec3(1.3,.62,.29),vec3(.98,.89,.72),smoothstep(.1,.6,lamp.y)),day);\n"
"    sun*=shade*(1.-.84*rain)*smoothstep(.0,.23,lamp.y);\n"
"    float wet=rain*openSky*max(0.,n.y);\n"
"    vec3 base=tint.rgb*texture2D(diffuse,uv).rgb;\n"
"    ambient+=vec3(.21,.22,.23)*(1.-day)/(1.+.022*dist*dist);\n"
"    float local=flash/(1.+dist*dist*.48);\n"
"    vec3 rgb=base*((ambient*(1.-rain*.17)+sun*nl)*(1.-.16*wet)+vec3(3.,1.5,.46)*local);\n"
"    rgb+=wet*(.36*mist*pow(1.-max(0.,dot(n,v)),3.)+sun*pow(max(0.,dot(n,normalize(v+lamp))),42.));\n"
"    float fog=smoothstep(5.,86.-rain*38.,dist);\n"
"    gl_FragColor=vec4(mix(rgb,mist,fog),tint.a);\n"
"}\n";
static void init_light(void) {
    static int tried;
    if(tried) return;
    tried=1;
    if(getenv("A_CASA_CLASSICO") || (!glutExtensionSupported("GL_ARB_framebuffer_object") &&
       atoi((const char*)glGetString(GL_VERSION))<3)) return;
#define FETCH(type,name) gfx##name=(PFNGL##type##PROC)(void (*)(void))glutGetProcAddress("gl"#name); if(!gfx##name) return;
    GL_CALLS(FETCH)
#undef FETCH
    GLint limit;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
    if(limit<2048) return;
    sky_program=shader_pair(sky_vs,sky_fs);
    if(!sky_program) return;
    glGenTextures(1,&depth_map);
    glBindTexture(GL_TEXTURE_2D,depth_map);
    glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,2048,2048,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,NULL);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_R_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    gfxGenFramebuffers(1,&shadow_buffer);
    gfxBindFramebuffer(GL_FRAMEBUFFER,shadow_buffer);
    gfxFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,depth_map,0);
    glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE);
    int valid=gfxCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
    gfxBindFramebuffer(GL_FRAMEBUFFER,0);
    glGenTextures(1,&cover_tex);
    glBindTexture(GL_TEXTURE_2D,cover_tex);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D,0);
    unsigned white=~0u;
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,&white);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    if(valid) scene_program=shader_pair(world_vs,world_fs);
}
/* Height atlas shared by precipitation, diffuse skylight and wet surfaces. */
#define GRID 512
static float shelter[GRID][GRID];
static int cell(float p) { return (int)clampf((p/80+.5f)*GRID,0,GRID-1); }
static void update_cover(void) {
    static int map=-1;
    static unsigned damage,roofs;
    static GLuint program;
    if(map==(int)world.map && damage==world.damage_id && roofs==world.roofs && program==scene_program) return;
    program=scene_program;
    map=world.map; damage=world.damage_id; roofs=world.roofs;
    memset(shelter,0,sizeof shelter);
    for(int i=0;i<world.box_count;i++) {
        const Box *b=&world.boxes[i];
        if(world.broken[i/32]&(1u<<(i%32))) continue;
        for(int z=cell(b->z-b->sz/2);z<=cell(b->z+b->sz/2);z++)
            for(int x=cell(b->x-b->sx/2);x<=cell(b->x+b->sx/2);x++)
                shelter[z][x]=fmaxf(shelter[z][x],b->y+b->sy/2);
    }
    for(int i=0;i<world.house_count && map!=MAP_MANSION;i++) {
        if(roofs&(1u<<i)) continue;
        House h=world.houses[i];
        float w=h.w/2+.3f,d=h.d/2+.3f;
        for(int z=cell(h.z-d);z<=cell(h.z+d);z++)
            for(int x=cell(h.x-w);x<=cell(h.x+w);x++)
                shelter[z][x]=fmaxf(shelter[z][x],h.h+1.4f*(1-fabsf((x+.5f)*80/GRID-40-h.x)/w));
    }
    if(scene_program) {
        static unsigned char heights[GRID][GRID];
        for(int z=0;z<GRID;z++) for(int x=0;x<GRID;x++)
            heights[z][x]=(unsigned char)clampf(shelter[z][x]*255/64,0,255);
        glBindTexture(GL_TEXTURE_2D,cover_tex);
        glTexImage2D(GL_TEXTURE_2D,0,GL_LUMINANCE,GRID,GRID,0,GL_LUMINANCE,GL_UNSIGNED_BYTE,heights);
        glBindTexture(GL_TEXTURE_2D,0);
    }
}
static void climate(void) {
    if(option[SHADING]) init_light();
    if(option[RAIN] || (option[SHADING] && scene_program)) update_cover();
    float t=world.clock,angle=2*PI*(t/DAY_TIME+1.f/12),alt=sinf(angle);
    float sign=alt>=0?1:-1;
    day_factor=clampf(.5f+alt*2.8f,0,1);
    float storm=fmodf(t,240);
    rainfall=clampf(fminf(storm-50,128-storm)/14,0,1);
    float y=fmaxf(.045f,fabsf(alt)),x=sign*cosf(angle),z=sign*.39f;
    float mag=sqrtf(x*x+y*y+z*z);
    light_dir[0]=x/mag; light_dir[1]=y/mag; light_dir[2]=z/mag;
    float dusk=(1-fabsf(2*day_factor-1))*(1-rainfall);
    horizon[0]=.065f+.69f*day_factor+.39f*dusk;
    horizon[1]=.105f+.76f*day_factor-.09f*dusk;
    horizon[2]=.19f+.77f*day_factor-.28f*dusk;
    horizon[3]=1;
    for(int i=0;i<3;i++) horizon[i]*=1-.41f*rainfall;
    glClearColor(horizon[0],horizon[1],horizon[2],1);
    glFogfv(GL_FOG_COLOR,horizon);
    glFogf(GL_FOG_END,85-rainfall*40);
}
static void rain_draw(void) {
    if(rainfall<=0) return;
    glPushAttrib(GL_DEPTH_BUFFER_BIT|GL_ENABLE_BIT|GL_CURRENT_BIT);
    glDisable(GL_FOG); glDepthMask(GL_FALSE); glEnable(GL_BLEND);
    glColor4f(.58f+.22f*day_factor,.69f+.19f*day_factor,1,(.19f+.19f*day_factor)*rainfall);
    glBegin(GL_LINES);
    unsigned seed=23493;
    for(int i=0;i<3300*rainfall;i++) {
        seed=1664525*seed+1013904223u;
        float x=eye_pos[0]-13+fmodf(130+(seed>>16)*(26.f/65536)+world.clock*1.95f-eye_pos[0],26);
        float z=eye_pos[2]-13+fmodf(130+(seed&65535)*(26.f/65536)-eye_pos[2],26);
        float y=eye_pos[1]+9-fmodf(130+i*3.842f+world.clock*15+eye_pos[1],13);
        float top=shelter[cell(z)][cell(x)];
        if(y<top) continue;
        if(y-top<.18f) {
            glVertex3f(x-.055f,top+.06f,z); glVertex3f(x,top+.012f,z);
            glVertex3f(x,top+.012f,z); glVertex3f(x+.055f,top+.06f,z);
        } else {
            glVertex3f(x,y,z); glVertex3f(x-.041f,y+.32f,z);
        }
    }
    glEnd(); glPopAttrib();
}
static void geometry(const Game *camera,const Zombie *visual) {
    draw_world(); draw_objectives();
    for(int i=0;i<LAN_PLAYERS;i++)
        if((i==lan.slot && (casting || game.fallen || death_camera())) || (i!=lan.slot && lan.ready && lan.members[i].active))
            draw_teammate(i,camera);
    draw_enemies(&enemies,visual,option[PARTICLES] && !casting,world.clock,option[DETAILS] && !casting);
}
static void render_world(const Game *camera,const Zombie *visual,PlayerView view) {
    eye_pos[0]=view.x; eye_pos[1]=view.y; eye_pos[2]=view.z;
    if(!option[SHADING] || !scene_program) {
        glPushAttrib(GL_LIGHTING_BIT|GL_ENABLE_BIT|GL_CURRENT_BIT);
        GLfloat tone[]={.49f+.51f*day_factor,.55f+.45f*day_factor,.70f+.30f*day_factor,1};
        glEnable(GL_LIGHTING); glEnable(GL_COLOR_MATERIAL);
        glLightModelfv(GL_LIGHT_MODEL_AMBIENT,tone);
        geometry(camera,visual);
        glPopAttrib();
        return;
    }
    glGetFloatv(GL_MODELVIEW_MATRIX,camera_matrix);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    gfxBindFramebuffer(GL_FRAMEBUFFER,shadow_buffer);
    glViewport(0,0,2048,2048); glColorMask(0,0,0,0);
    glDisable(GL_BLEND); glDisable(GL_FOG);
    glClear(GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glOrtho(-56,56,-56,56,1,161);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    gluLookAt(81*light_dir[0],81*light_dir[1],81*light_dir[2],0,0,0,0,1,0);
    glGetFloatv(GL_MODELVIEW_MATRIX,sun_view);
    casting=1; geometry(camera,visual); casting=0;
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    gfxBindFramebuffer(GL_FRAMEBUFFER,0);
    glPopAttrib();
    glDisable(GL_DEPTH_TEST);
    for(int pass=0;pass<2;pass++) {
        GLuint program=pass?scene_program:sky_program;
        gfxUseProgram(program);
#define U(s) gfxGetUniformLocation(program,s)
        gfxUniformMatrix4fv(U("view"),1,GL_FALSE,camera_matrix);
        gfxUniform3fv(U("lamp"),1,light_dir);
        gfxUniform3fv(U("mist"),1,horizon);
        gfxUniform1f(U("day"),day_factor);
        gfxUniform1f(U("rain"),rainfall);
        if(!pass) {
            gfxUniform1f(U("lens"),scoped()?.15925f:.637f);
            gfxUniform1f(U("aspect"),(float)width/height);
            gfxUniform1f(U("seconds"),world.clock);
            glBegin(GL_QUADS);
            glVertex2f(-1,-1); glVertex2f(1,-1); glVertex2f(1,1); glVertex2f(-1,1);
            glEnd();
            glEnable(GL_DEPTH_TEST);
        } else {
            gfxUniformMatrix4fv(U("sunView"),1,GL_FALSE,sun_view);
            gfxUniform3fv(U("eye"),1,eye_pos);
            gfxUniform1f(U("flash"),clampf(camera->flash_left/.09f,0,1));
            gfxUniform1i(U("diffuse"),0); gfxUniform1i(U("depths"),1); gfxUniform1i(U("cover"),2);
            gfxActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D,cover_tex);
            gfxActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D,depth_map);
            gfxActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,0);
            geometry(camera,visual);
            gfxActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D,0);
            gfxActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D,0);
            gfxActiveTexture(GL_TEXTURE0);
        }
#undef U
    }
    gfxUseProgram(0);
}
