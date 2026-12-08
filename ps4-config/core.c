#define _POSIX_C_SOURCE 200809L
#include "core.h"
#include "../plugin/source/power.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <time.h>

#define LIMIT (2u*1024u*1024u)
#define PATHMAX 1024
static const char *targets[3]={"GoldHEN/plugins/bx-mine.prx","bx-mine.ini","GoldHEN/plugins.ini"};
static const char entry[]="/data/GoldHEN/plugins/bx-mine.prx";
typedef struct { unsigned char *p; size_t n; int present; } blob;
#ifdef BX_TEST
static int fail_at=-1;
void bx_test_fail_at(int n) { fail_at=n; }
#endif
static int error(bx_result *r,const char *fmt,...) {
    va_list args; va_start(args,fmt); vsnprintf(r->message,sizeof(r->message),fmt,args);va_end(args);return -1;
}
static int path(char *out,const char *root,const char *suffix) {
    int n=snprintf(out,PATHMAX,"%s/%s",root,suffix);
    if(n<0||n>=PATHMAX){errno=ENAMETOOLONG;return -1;}return 0;
}
static void release(blob *b) { free(b->p);memset(b,0,sizeof(*b)); }
static int read_file(const char *name,blob *b) {
    struct stat st;memset(b,0,sizeof(*b));
    if(lstat(name,&st)<0)return errno==ENOENT?0:-1;
    if(!S_ISREG(st.st_mode)||st.st_size<0||(uint64_t)st.st_size>LIMIT){errno=EINVAL;return -1;}
    FILE *f=fopen(name,"rb");if(!f)return -1;
    b->n=(size_t)st.st_size;b->p=malloc(b->n+1);
    if(!b->p){fclose(f);return -1;}
    size_t n=fread(b->p,1,b->n,f);int extra=fgetc(f);int bad=ferror(f);
    int closed=fclose(f);
    if(n!=b->n||extra!=EOF||bad||closed){release(b);errno=EIO;return -1;}
    b->p[b->n]=0;b->present=1;return 0;
}
static uint32_t checksum(const blob *b) {
    uint32_t c=0xffffffffu;
    for(size_t i=0;i<b->n;i++){
        c^=b->p[i];
        for(int j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);
    }
    return ~c;
}
static int equal(const blob *a,const blob *b) {
    return a->present==b->present&&(!a->present||(a->n==b->n&&!memcmp(a->p,b->p,a->n)));
}
static int directory(const char *name,int create) {
    struct stat st;if(lstat(name,&st)==0){if(S_ISDIR(st.st_mode))return 0;errno=ENOTDIR;return -1;}
    if(errno!=ENOENT||!create)return -1;
    return mkdir(name,0700);
}
static int dirs(const char *root,int create) {
    char p[PATHMAX];if(directory(root,0))return -1;
    if(path(p,root,"GoldHEN")||directory(p,0))return -1;
    if(path(p,root,"GoldHEN/plugins")||directory(p,create))return -1;
    if(create){
        if(path(p,root,"bx-mine-config")||directory(p,1))return -1;
        if(path(p,root,"bx-mine-config/backups")||directory(p,1))return -1;
    }
    return 0;
}
static int write_file(const char *name,const blob *b) {
#ifdef BX_TEST
    if(fail_at==0){fail_at=-1;errno=EIO;return -1;}
    if(fail_at>0)fail_at--;
#endif
    if(!b->present){
        if(unlink(name)<0&&errno!=ENOENT)return -1;
        struct stat st;if(lstat(name,&st)==0||errno!=ENOENT){errno=EIO;return -1;}return 0;
    }
    struct stat st;
    if(lstat(name,&st)==0&&!S_ISREG(st.st_mode)){errno=EINVAL;return -1;}
    char tmp[PATHMAX];static unsigned serial=0;int fd=-1;
    for(int attempt=0;attempt<32;attempt++){
        int n=snprintf(tmp,sizeof(tmp),"%s.bxmc-tmp-%ld-%u",name,(long)getpid(),serial++);
        if(n<0||n>=(int)sizeof(tmp)){errno=ENAMETOOLONG;return -1;}
        fd=open(tmp,O_WRONLY|O_CREAT|O_EXCL,0644);
        if(fd>=0)break;
        if(errno!=EEXIST)return -1;
    }
    if(fd<0)return -1;
    size_t off=0;int failed=0;
    while(off<b->n){ssize_t n=write(fd,b->p+off,b->n-off);
        if(n<0&&errno==EINTR)continue;
        if(n<=0){failed=1;break;}off+=(size_t)n;}
    if(!failed&&fsync(fd))failed=1;
    if(close(fd))failed=1;
    if(failed){int saved=errno;unlink(tmp);errno=saved;return -1;}
    if(rename(tmp,name)){int saved=errno;unlink(tmp);errno=saved;return -1;}
    blob check={0};if(read_file(name,&check))return -1;
    int ok=equal(b,&check);release(&check);if(!ok){errno=EIO;return -1;}return 0;
}
static blob view(const void *p,size_t n) {blob b={(unsigned char *)p,n,1};return b;}
/* Byte-preserving INI edit. Refuse ambiguous sections and entries in other sections. */
static int merge_ini(const blob *old,blob *merged,bx_result *r) {
    const unsigned char *s=old->p?old->p:(const unsigned char *)"";
    size_t n=old->n;if(n>65536||memchr(s,0,n))return error(r,"plugins.ini invalido ou maior que 64 KiB. Nada foi substituido.");
    size_t pos=0,insert=n;int target=0,count=0,found=0,has_crlf=0;
    if(n>=3&&!memcmp(s,"\xef\xbb\xbf",3))pos=3;
    while(pos<n){
        size_t end=pos;while(end<n&&s[end]!='\n')end++;
        if(end>pos&&s[end-1]=='\r')has_crlf=1;
        size_t a=pos,b=end;
        while(a<b&&(s[a]==' '||s[a]=='\t'||s[a]=='\r'))a++;
        while(b>a&&(s[b-1]==' '||s[b-1]=='\t'||s[b-1]=='\r'))b--;
        if(a<b&&s[a]=='['){
            size_t close=a+1;while(close<b&&s[close]!=']')close++;
            if(close==b)return error(r,"Secao invalida em plugins.ini. Nada foi substituido.");
            size_t tail=close+1;while(tail<b&&(s[tail]==' '||s[tail]=='\t'))tail++;
            if(tail<b&&s[tail]!=';'&&s[tail]!='#')return error(r,"Secao ambigua em plugins.ini.");
            int is_target=close-a==10&&!strncasecmp((const char *)s+a+1,"CUSA00265",9);
            if(target&&insert==n)insert=pos;
            target=is_target;
            if(target&&++count>1)return error(r,"CUSA00265 duplicado em plugins.ini. Revise o arquivo antes de instalar.");
        }else if(b-a==sizeof(entry)-1&&!memcmp(s+a,entry,sizeof(entry)-1)){
            if(!target)return error(r,"BX-MINE registrado fora de CUSA00265. Nada foi substituido.");
            found=1;
        }
        pos=end<n?end+1:end;
    }
    if(found){
        merged->p=malloc(n+1);if(!merged->p)return error(r,"Sem memoria.");
        memcpy(merged->p,s,n);merged->p[n]=0;merged->n=n;merged->present=1;return 0;
    }
    const char *nl=has_crlf?"\r\n":"\n";char added[160];int k;
    int separator=insert>0&&s[insert-1]!='\n'&&s[insert-1]!='\r';
    if(count)k=snprintf(added,sizeof(added),"%s%s%s",separator?nl:"",entry,nl);
    else k=snprintf(added,sizeof(added),"%s%s[CUSA00265]%s%s%s",separator?nl:"",nl,nl,entry,nl);
    if(k<0||(size_t)k>=sizeof(added))return error(r,"Erro no tamanho do INI.");
    merged->p=malloc(n+(size_t)k+1);if(!merged->p)return error(r,"Sem memoria.");
    memcpy(merged->p,s,insert);memcpy(merged->p+insert,added,(size_t)k);
    memcpy(merged->p+insert+(size_t)k,s+insert,n-insert);
    merged->n=n+(size_t)k;merged->p[merged->n]=0;merged->present=1;return 0;
}
static int ipv4(const char *ip) {
    unsigned a,b,c,d;char tail;
    if(!ip||sscanf(ip,"%u.%u.%u.%u%c",&a,&b,&c,&d,&tail)!=4)return 0;
    if(a>255||b>255||c>255||d>255||a==0||a==127||a>=224)return 0;
    for(const char *s=ip;*s;s++)if((*s<'0'||*s>'9')&&*s!='.')return 0;
    return strlen(ip)<16;
}
static int originals(const char *root,blob old[3],bx_result *r) {
    for(int i=0;i<3;i++){char p[PATHMAX];
        if(path(p,root,targets[i])||read_file(p,&old[i]))return error(r,"Falha ao ler %s: %s. Nada foi substituido.",targets[i],strerror(errno));}
    return 0;
}
static int apply(const char *root,const blob old[3],const blob next[3],bx_result *r) {
    char folder[PATHMAX],token[96],p[PATHMAX],name[160];int made=0;
    for(unsigned k=0;k<32;k++){
        snprintf(token,sizeof(token),"%lld-%ld-%u",(long long)time(NULL),(long)getpid(),k);
        snprintf(name,sizeof(name),"bx-mine-config/backups/%s",token);
        if(path(folder,root,name))return error(r,"Caminho de backup muito longo.");
        if(mkdir(folder,0700)==0){made=1;break;}
        if(errno!=EEXIST)return error(r,"Nao foi possivel criar backup: %s.",strerror(errno));
    }
    if(!made)return error(r,"Nao foi possivel criar pasta exclusiva de backup.");
    snprintf(r->backup,sizeof(r->backup),"%.*s",(int)sizeof(r->backup)-1,folder);
    for(int i=0;i<3;i++){
        snprintf(name,sizeof(name),"before-%d.bin",i);
        if(old[i].present&&(path(p,folder,name)||write_file(p,&old[i])))return error(r,"Falha no backup verificado. Nenhum arquivo instalado foi substituido.");
        snprintf(name,sizeof(name),"after-%d.bin",i);
        if(next[i].present&&(path(p,folder,name)||write_file(p,&next[i])))return error(r,"Falha ao preparar recuperacao. Nenhum arquivo instalado foi substituido.");
    }
    char manifest[68]="BXMC2\n000000\n";
    for(int i=0;i<3;i++){manifest[6+i]=old[i].present?'1':'0';manifest[9+i]=next[i].present?'1':'0';}
    for(int i=0;i<6;i++){
        const blob *item=i<3?&old[i]:&next[i-3];
        snprintf(manifest+13+i*9,10,"%08x\n",checksum(item));
    }
    blob m=view(manifest,67);
    if(path(p,folder,"state")||write_file(p,&m))return error(r,"Falha ao salvar o estado do backup.");
    m=view(token,strlen(token));
    if(path(p,root,"bx-mine-config/latest")||write_file(p,&m))return error(r,"Falha ao registrar o backup. Nenhum arquivo instalado foi substituido.");
    int touched=-1;
    for(int i=0;i<3;i++){
        touched=i;
        if(path(p,root,targets[i])||write_file(p,&next[i])){
            int saved=errno,rollback=0;
            for(int j=touched;j>=0;j--){if(path(p,root,targets[j])||write_file(p,&old[j]))rollback=1;}
            return error(r,rollback?"Falha (%s). Restauracao incompleta; use Restaurar backup. Backup: %s":"Falha (%s). Arquivos anteriores restaurados. Backup: %s",
                         strerror(saved),r->backup);
        }
    }
    snprintf(r->message,sizeof(r->message),"Arquivos gravados e relidos com sucesso.\nBackup: %s",r->backup);return 0;
}
int bx_install(const char *root,const unsigned char *prx,size_t size,const char *ip,int enabled,bx_result *r) {
    memset(r,0,sizeof(*r));blob old[3]={{0}},next[3]={{0}};int rc=-1;
    if(!prx||!size||size>LIMIT||!ipv4(ip))return error(r,"PRX ou IPv4 local invalido. Nada foi alterado.");
    /* Check the existing GoldHEN tree; never invent a GoldHEN installation. */
    char p[PATHMAX];
    if(directory(root,0)||path(p,root,"GoldHEN")||directory(p,0))return error(r,"Sem acesso a /data/GoldHEN: %s. Ative GoldHEN e abra novamente.",strerror(errno));
    if(path(p,root,"GoldHEN/plugins"))return error(r,"Caminho invalido.");
    struct stat st;if(lstat(p,&st)==0&&!S_ISDIR(st.st_mode))return error(r,"GoldHEN/plugins nao e uma pasta.");
    if(originals(root,old,r)||merge_ini(&old[2],&next[2],r))goto done;
    next[0]=view(prx,size);
    char config[256];int n=snprintf(config,sizeof(config),"enabled=%s\nremote_ip=167.235.93.185\nremote_port=24919\nconsole_ip=%s\nlisten_port=19132\n",enabled?"true":"false",ip);
    next[1]=view(config,(size_t)n);
    if(dirs(root,1)){error(r,"Nao foi possivel preparar as pastas: %s.",strerror(errno));goto done;}
    rc=apply(root,old,next,r);
done:
    for(int i=0;i<3;i++)release(&old[i]);
    release(&next[2]);return rc;
}
int bx_restore(const char *root,bx_result *r) {
    memset(r,0,sizeof(*r));blob current[3]={{0}},before[3]={{0}},after[3]={{0}},latest={0},state={0};char p[PATHMAX],folder[PATHMAX],suffix[256];int rc=-1;
    if(dirs(root,0)){error(r,"Sem acesso as pastas do GoldHEN.");goto done;}
    if(path(p,root,"bx-mine-config")||directory(p,0)||path(p,root,"bx-mine-config/backups")||directory(p,0)){error(r,"Nenhum backup do BX-MINE Config foi encontrado.");goto done;}
    if(path(p,root,"bx-mine-config/latest")||read_file(p,&latest)||!latest.present||!latest.n||latest.n>=96){error(r,"Backup mais recente nao encontrado.");goto done;}
    for(size_t i=0;i<latest.n;i++)if((latest.p[i]<'0'||latest.p[i]>'9')&&latest.p[i]!='-'){error(r,"Referencia de backup invalida.");goto done;}
    snprintf(suffix,sizeof(suffix),"bx-mine-config/backups/%s",(char *)latest.p);
    if(path(folder,root,suffix)||directory(folder,0)||path(p,folder,"state")||read_file(p,&state)||!state.present||state.n!=67||memcmp(state.p,"BXMC2\n",6)||state.p[12]!='\n'){error(r,"Estado do backup invalido.");goto done;}
    for(int i=0;i<6;i++)if(state.p[6+i]!='0'&&state.p[6+i]!='1'){error(r,"Estado do backup invalido.");goto done;}
    for(int i=0;i<3;i++){
        snprintf(suffix,sizeof(suffix),"before-%d.bin",i);
        if(state.p[6+i]=='1'&&(path(p,folder,suffix)||read_file(p,&before[i])||!before[i].present)){error(r,"Backup anterior ausente ou ilegivel.");goto done;}
        snprintf(suffix,sizeof(suffix),"after-%d.bin",i);
        if(state.p[9+i]=='1'&&(path(p,folder,suffix)||read_file(p,&after[i])||!after[i].present)){error(r,"Registro da instalacao ausente ou ilegivel.");goto done;}
    }
    for(int i=0;i<6;i++){
        const blob *item=i<3?&before[i]:&after[i-3];char expected[10];
        snprintf(expected,sizeof(expected),"%08x\n",checksum(item));
        if(memcmp(state.p+13+i*9,expected,9)){error(r,"Backup corrompido. Nenhum arquivo foi substituido.");goto done;}
    }
    if(originals(root,current,r))goto done;
    for(int i=0;i<3;i++)if(!equal(&current[i],&before[i])&&!equal(&current[i],&after[i])){
        error(r,"%s foi alterado depois. Restauracao interrompida para preservar essas alteracoes.",targets[i]);goto done;}
    rc=apply(root,current,before,r);
    if(!rc)snprintf(r->message,sizeof(r->message),"Estado anterior restaurado. A operacao tambem recebeu backup.\n%s",r->backup);
done:
    for(int i=0;i<3;i++){release(&current[i]);release(&before[i]);release(&after[i]);}
    release(&latest);release(&state);return rc;
}
int bx_import_power(const char *root,const char *source,bx_result *r) {
    memset(r,0,sizeof(*r));blob original={0},input={0};char dest[PATHMAX],backup[PATHMAX],folder[PATHMAX],suffix[160],token[65];int enabled=0,rc=-1;
    if(dirs(root,1)||path(dest,root,"bx-mine-power.ini")||read_file(dest,&original)){error(r,"Sem acesso a configuracao de automacao.");goto done;}
    if(source){
        if(read_file(source,&input)||!input.present||bx_power_parse((char *)input.p,input.n,token,&enabled)){error(r,"Arquivo de ativacao ausente ou invalido. Baixe bx-mine-power.ini pelo site de automacao.");goto done;}
    }else{
        if(!original.present||bx_power_parse((char *)original.p,original.n,token,&enabled)){error(r,"Nao existe uma automacao valida para desativar.");goto done;}
        enabled=0;
    }
    int made=0;
    for(unsigned k=0;k<32;k++){
        snprintf(suffix,sizeof(suffix),"bx-mine-config/backups/power-%lld-%ld-%u",(long long)time(NULL),(long)getpid(),k);
        if(path(folder,root,suffix))goto done;
        if(!mkdir(folder,0700)){made=1;break;}
        if(errno!=EEXIST)break;
    }
    if(!made){error(r,"Nao foi possivel preparar backup da automacao.");goto done;}
    snprintf(r->backup,sizeof(r->backup),"%.*s",(int)sizeof(r->backup)-1,folder);
    if(original.present&&(path(backup,folder,"bx-mine-power.ini")||write_file(backup,&original))){error(r,"Falha no backup da automacao. Configuracao preservada.");goto done;}
    char text[96];int n=snprintf(text,sizeof(text),"enabled=%s\ntoken=%s\n",enabled?"true":"false",token);blob next=view(text,(size_t)n);
    if(write_file(dest,&next)){
        if(write_file(dest,&original))error(r,"Falha na gravacao e na restauracao da automacao. Consulte o backup.");
        else error(r,"Falha ao gravar automacao. Estado anterior restaurado.");
        goto done;
    }
    snprintf(r->message,sizeof(r->message),"Automacao %s.\n\n%s\n\nBackup anterior, se existia:\n%s",enabled?"ATIVADA":"DESATIVADA",enabled?"Instale o plugin desta versao por Instalar tudo. Ao abrir Minecraft ele pedira para ligar o BX-MINE. A Falix pode exigir verificacao no navegador.":"O plugin deixara de enviar pedidos automaticos de inicio.",r->backup);rc=0;
done:
    memset(token,0,sizeof(token));release(&original);release(&input);return rc;
}
int bx_diagnose(const char *root,const unsigned char *prx,size_t size,bx_result *r) {
    memset(r,0,sizeof(*r));blob files[3]={{0}},log={0};char p[PATHMAX];int rc=-1;
    if(originals(root,files,r))goto done;
    blob expected=view(prx,size);
    const char *binary=equal(&files[0],&expected)?"PRX confere com este aplicativo":"PRX ausente ou diferente";
    const char *enabled=files[1].present&&strstr((char *)files[1].p,"enabled=true\n")?"Ponte configurada como ATIVA":"Ponte desativada ou sem configuracao";
    if(path(p,root,"bx-mine.log")||read_file(p,&log)){error(r,"Falha ao ler log do plugin.");goto done;}
    const char *tail=log.present?(char *)log.p+(log.n>1000?log.n-1000:0):"Sem log do plugin. Abra o Minecraft com Plugin Loader ativado.";
    snprintf(r->message,sizeof(r->message),"%s\n%s\nServidor configurado: 167.235.93.185:24919\n\n%.1000s\n\nEste diagnostico nao comprova entrada no servidor.",binary,enabled,tail);rc=0;
done:
    for(int i=0;i<3;i++){ release(&files[i]); }
    release(&log);return rc;
}
