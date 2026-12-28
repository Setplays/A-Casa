/* Native Windows updater. No network requests on the rendering thread. */
#ifdef _WIN32
#include "update.h"
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <wchar.h>
static Release latest;
enum { U_IDLE,U_CHECK,U_FOUND,U_DOWNLOAD,U_READY,U_ERROR,U_OFFLINE,U_CURRENT };
static volatile LONG update_state;
static unsigned char *payload;
static DWORD payload_size;

static unsigned char *https_get(const wchar_t *server,const wchar_t *path,DWORD limit,DWORD *length) {
    HINTERNET session=WinHttpOpen(L"A-Casa/" GAME_VERSION,WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                  WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    if(!session) return NULL;
    WinHttpSetTimeouts(session,4000,6000,8000,12000);
    HINTERNET conn=WinHttpConnect(session,server,INTERNET_DEFAULT_HTTPS_PORT,0);
    HINTERNET req=conn?WinHttpOpenRequest(conn,L"GET",path,NULL,WINHTTP_NO_REFERER,
                                           WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE):NULL;
    DWORD status=0,size=sizeof status,bytes=0,used=0,capacity=16384;
    DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    unsigned char *data=NULL;
    if(!req || !WinHttpSetOption(req,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof policy) ||
       !WinHttpSendRequest(req,WINHTTP_NO_ADDITIONAL_HEADERS,0,NULL,0,0,0) ||
       !WinHttpReceiveResponse(req,NULL) ||
       !WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                            NULL,&status,&size,NULL) || status!=200) goto done;
    data=malloc(capacity+1);
    while(data) {
        if(used==capacity) {
            if(used>=limit) break;
            capacity*=2;
            unsigned char *next=realloc(data,capacity+1);
            if(!next) break;
            data=next;
        }
        if(!WinHttpReadData(req,data+used,capacity-used,&bytes)) break;
        if(!bytes && used) { data[used]=0; *length=used; goto done; }
        if(!bytes) break;
        used+=bytes;
    }
    free(data); data=NULL;
done:
    if(req) WinHttpCloseHandle(req);
    if(conn) WinHttpCloseHandle(conn);
    WinHttpCloseHandle(session);
    return data;
}
static int check_hash(unsigned char *data,DWORD length,const char *expected) {
    BCRYPT_ALG_HANDLE algorithm=NULL;
    BCRYPT_HASH_HANDLE hash=NULL;
    unsigned char result[32];
    char hex[65];
    int ok=0;
    if(BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,NULL,0)<0) return 0;
    if(BCryptCreateHash(algorithm,&hash,NULL,0,NULL,0,0)>=0 &&
       BCryptHashData(hash,data,length,0)>=0 && BCryptFinishHash(hash,result,sizeof result,0)>=0) {
        for(int i=0;i<32;i++) snprintf(hex+2*i,3,"%02x",result[i]);
        ok=!strcmp(hex,expected);
    }
    if(hash) BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(algorithm,0);
    return ok;
}
static int query_release(void) {
    DWORD n=0;
    unsigned char *data=https_get(L"api.github.com",L"/repos/Setplays/A-Casa/releases/latest",1048576,&n);
    int ok=data && release_info((char *)data,&latest);
    free(data);
    return ok;
}
static int download_setup(void) {
    wchar_t path[200],tag[40];
    if(!MultiByteToWideChar(CP_UTF8,0,latest.tag,-1,tag,40)) return 0;
    swprintf(path,200,L"/Setplays/A-Casa/releases/download/%ls/A_Casa_Setup.exe",tag);
    payload=https_get(L"github.com",path,64*1024*1024,&payload_size);
    if(payload && payload_size>2 && payload[0]=='M' && payload[1]=='Z' &&
       check_hash(payload,payload_size,latest.hash)) return 1;
    free(payload); payload=NULL;
    return 0;
}
static DWORD WINAPI update_worker(void *unused) {
    (void)unused;
    int result;
    if(InterlockedCompareExchange(&update_state,0,0)==U_CHECK)
        result=!query_release()?U_OFFLINE:newer(latest.tag)?U_FOUND:U_CURRENT;
    else result=download_setup()?U_READY:U_ERROR;
    InterlockedExchange(&update_state,result);
    return 0;
}
static void update_begin(int state) {
    InterlockedExchange(&update_state,state);
    HANDLE thread=CreateThread(NULL,0,update_worker,NULL,0,NULL);
    if(thread) CloseHandle(thread);
    else InterlockedExchange(&update_state,state==U_CHECK?U_OFFLINE:U_ERROR);
}
static int launch_setup(void) {
    wchar_t root[MAX_PATH],dir[MAX_PATH],path[MAX_PATH],cmd[MAX_PATH*2+32],game_dir[MAX_PATH];
    DWORD n=GetTempPathW(MAX_PATH,root);
    if(!n || n>MAX_PATH-60) return 0;
    n=GetModuleFileNameW(NULL,game_dir,MAX_PATH);
    if(!n || n>=MAX_PATH || !wcsrchr(game_dir,L'\\')) return 0;
    *wcsrchr(game_dir,L'\\')=0;
    swprintf(dir,MAX_PATH,L"%lsA_Casa_%lu_%lu",root,GetCurrentProcessId(),GetTickCount());
    if(!CreateDirectoryW(dir,NULL)) return 0;
    swprintf(path,MAX_PATH,L"%ls\\A_Casa_Setup.exe",dir);
    HANDLE file=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE) { RemoveDirectoryW(dir); return 0; }
    DWORD written=0;
    int ok=WriteFile(file,payload,payload_size,&written,NULL) && written==payload_size && FlushFileBuffers(file);
    CloseHandle(file);
    STARTUPINFOW si={0}; si.cb=sizeof si;
    PROCESS_INFORMATION pi={0};
    /* NSIS /D must be last and unquoted, including paths containing spaces. */
    swprintf(cmd,MAX_PATH*2+32,L"\"%ls\" /D=%ls",path,game_dir);
    if(ok && CreateProcessW(path,cmd,NULL,NULL,FALSE,0,NULL,dir,&si,&pi)) {
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        return 1;
    }
    DeleteFileW(path); RemoveDirectoryW(dir); return 0;
}
static void update_poll(void) {
    if(screen!=HOME) return;
    LONG status=InterlockedCompareExchange(&update_state,0,0);
    if(status==U_FOUND) {
        char prompt[280];
        snprintf(prompt,sizeof prompt,"Versao instalada: %s\nNova versao: %s\n\nBaixar e abrir o instalador? O jogo sera fechado ao concluir o download. Suas configuracoes serao mantidas.",GAME_VERSION,latest.tag);
        InterlockedExchange(&update_state,U_IDLE);
        if(MessageBoxA(NULL,prompt,"A Casa | Atualizacao disponivel",MB_YESNO|MB_ICONINFORMATION|MB_SETFOREGROUND)==IDYES)
            update_begin(U_DOWNLOAD);
    } else if(status==U_READY || status==U_ERROR) {
        InterlockedExchange(&update_state,U_IDLE);
        int ok=status==U_READY && launch_setup();
        free(payload); payload=NULL;
        if(ok) glutLeaveMainLoop();
        else MessageBoxA(NULL,"Falha ao baixar, verificar ou abrir o instalador. A versao atual foi mantida.","A Casa",MB_ICONWARNING);
    }
}
static const char *update_label(void) {
    switch(InterlockedCompareExchange(&update_state,0,0)) {
        case U_CHECK: return "Consultando o GitHub...";
        case U_DOWNLOAD: return "Baixando e verificando a atualizacao...";
        case U_OFFLINE: return "Nao foi possivel verificar atualizacoes";
        case U_CURRENT: return "Versao atualizada";
        default: return "";
    }
}
#endif
