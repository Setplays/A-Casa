#ifndef AC_UPDATE_H
#define AC_UPDATE_H
#include <stddef.h>
#include <string.h>
#include <ctype.h>
#define GAME_VERSION "0.0.4"
#define SETUP_NAME "A_Casa_Setup.exe"
typedef struct { char tag[40],hash[65]; } Release;

/* Read only direct JSON members. Escaped quotes inside release notes are data. */
static const char *spaces(const char *p) {
    while(*p && isspace((unsigned char)*p)) p++;
    return p;
}
static const char *json_next(const char *p) {
    int depth=0,quoted=0;
    for(;*p;p++) {
        if(quoted) {
            if(*p=='\\' && p[1]) p++;
            else if(*p=='"') quoted=0;
        } else if(*p=='"') quoted=1;
        else if(*p=='{' || *p=='[') depth++;
        else if(*p=='}' || *p==']') { if(!depth) break; depth--; }
        else if(!depth && *p==',') break;
    }
    return p;
}
static const char *field_value(const char *obj,const char *key) {
    if(*obj!='{') return "";
    const char *p=spaces(obj+1);
    size_t len=strlen(key);
    while(*p=='"') {
        if(!strncmp(p+1,key,len) && p[len+1]=='"') {
            const char *v=spaces(p+len+2);
            if(*v==':') return spaces(v+1);
        }
        p=json_next(p);
        if(*p!=',') break;
        p=spaces(p+1);
    }
    return "";
}
static int version_parts(const char *p,int out[3]) {
    if(*p=='v') p++;
    for(int i=0;i<3;i++) {
        if(!isdigit((unsigned char)*p)) return 0;
        int n=0;
        while(isdigit((unsigned char)*p)) {
            if(n>999999) return 0;
            n=n*10+*p++-'0';
        }
        out[i]=n;
        if(i<2 && *p++!='.') return 0;
    }
    return !*p;
}
static int newer(const char *tag) {
    int a[3],b[3];
    if(!version_parts(tag,a) || !version_parts(GAME_VERSION,b)) return 0;
    for(int i=0;i<3;i++) if(a[i]!=b[i]) return a[i]>b[i];
    return 0;
}
static int release_info(const char *json,Release *out) {
    json=spaces(json);
    if(strncmp(field_value(json,"draft"),"false",5) ||
       strncmp(field_value(json,"prerelease"),"false",5)) return 0;
    const char *t=field_value(json,"tag_name");
    if(*t!='"') return 0;
    const char *end=strchr(++t,'"');
    if(!end || (size_t)(end-t)>=sizeof out->tag) return 0;
    memcpy(out->tag,t,end-t); out->tag[end-t]=0;
    int parts[3];
    if(!version_parts(out->tag,parts)) return 0;
    const char *p=field_value(json,"assets");
    if(*p!='[') return 0;
    p=spaces(p+1);
    while(*p=='{') {
        const char *name=field_value(p,"name");
        if(!strncmp(name,"\"" SETUP_NAME "\"",sizeof SETUP_NAME+1) &&
           !strncmp(field_value(p,"state"),"\"uploaded\"",10)) {
            const char *h=field_value(p,"digest");
            if(strncmp(h,"\"sha256:",8)) return 0;
            h+=8;
            for(int i=0;i<64;i++) {
                if(!isxdigit((unsigned char)h[i])) return 0;
                out->hash[i]=(char)tolower((unsigned char)h[i]);
            }
            out->hash[64]=0;
            return h[64]=='"';
        }
        p=json_next(p);
        if(*p!=',') break;
        p=spaces(p+1);
    }
    return 0;
}
#endif
