#include <rex/gtav_port_version.h>
/*
 * Silent deaths on Switch: abort(), exit() and whatever goes to stderr.
 *
 * newlib's abort() returns to the HOME menu without a word (measured on the first
 * boot of the SDK, see switch_libc_supplement.c). rex::FatalError ends there, as do
 * std::terminate (an uncaught exception, a std::thread destroyed without join) and
 * Mesa's aborts. And they all warn on stderr first, which goes nowhere in an NRO.
 *
 * It has to be in the executable, in rexglue_switch_startup, and not in a library:
 * the definition of abort has to reach the link before the one in libc.a to
 * replace it.
 *
 *   stderr  -> <NRO folder>/logs/rex/rex_stderr.log, unbuffered, rewritten on every boot
 *   abort() -> <NRO folder>/logs/rex/rex_crash.log with the stack, and error 2345-0101
 *   exit()  -> the same, error 2345-0103. The orderly shutdown does not go through exit()
 *              (see windowed_app_main_switch.cpp), so getting here means some library
 *              decided to end the process on its own.
 *
 * The rexglue logs go to <NRO folder>/logs/rex/ and not to sdmc:/switch/, so they do not mix with
 * those of other programs or with the game's, which go to <NRO folder>/logs/. The folder comes from
 * argv[0], which libnx fills in before the constructors. Without argv[0], sdmc:/switch/ is used.
 */

#include <stdio.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <switch.h>
#include "../core/log_session_layout.h"

/* Filled in by libnx (argv.c), which does not declare them in its headers. */
extern int __system_argc;
extern char** __system_argv;

/* Ends in '/'. Computed once at startup and never changes: the fault handler reads it without allocating memory. */
static char g_rex_log_dir[FS_MAX_PATH] = "sdmc:/switch/";
static uint64_t g_session_id;
static uint32_t g_fixed_logs_mask;
bool RexSwitchFixedLogsInitialized(void) { return g_fixed_logs_mask==REX_SESSION_ALL_BITS; }
uint32_t RexSwitchFixedLogsMask(void) { return g_fixed_logs_mask; }
uint64_t RexSwitchSessionId(void) { return g_session_id; }


const char* RexSwitchLogDir(void) {
    return g_rex_log_dir;
}

const char* RexSwitchNroPath(void) {
    if (__system_argc < 1 || !__system_argv || !__system_argv[0] || !__system_argv[0][0]) {
        return "sdmc:/switch/GTA-V-Port/GTA-V-Port.nro";
    }
    return __system_argv[0];
}

static void RexSwitchInitLogDir(void) {
    const char* nro = RexSwitchNroPath();
    const char* bar = strrchr(nro, '/');
    if (!bar) {
        return;
    }
    /* without a device ("/switch/..."), the SD one: the path must also work for fsdevTranslatePath */
    const char* vulkan_device = strchr(nro, ':') ? "" : "sdmc:";
    char dir[FS_MAX_PATH];
    int n = snprintf(dir, sizeof(dir), "%s%.*slogs", vulkan_device, (int)(bar - nro + 1), nro);
    if (n <= 0 || (size_t)n + sizeof("/rex/") > sizeof(dir)) {
        return;
    }
    mkdir(dir, 0777);
    strcat(dir, "/rex");
    mkdir(dir, 0777);
    struct stat st;
    if (stat(dir, &st) == 0 && S_ISDIR(st.st_mode)) {
        strcat(dir, "/");
        strcpy(g_rex_log_dir, dir);
    }
}

void RexSwitchCrashLog(const char* reason, const ThreadExceptionDump* ctx, u64 stack, u64 pc);

void abort(void) {
    RexSwitchCrashLog("abort()", NULL, (u64)__builtin_frame_address(0),
                      (u64)__builtin_return_address(0));
    diagAbortWithResult(MAKERESULT(Module_Libnx, 101));
}

static void RexSwitchExitHook(void) {
    RexSwitchCrashLog("exit() outside an orderly shutdown", NULL, (u64)__builtin_frame_address(0),
                      (u64)__builtin_return_address(0));
    diagAbortWithResult(MAKERESULT(Module_Libnx, 103));
}

/*
 * Priority 101, the first one allowed: before any static constructor of the
 * SDK, which can also die. The SD is already mounted: __appInit runs before the
 * constructors.
 */
__attribute__((constructor(101)))
static void RexSwitchCrashHooksInit(void) {
    RexSwitchInitLogDir();
    char path[FS_MAX_PATH];
    g_session_id = armGetSystemTick();
    if (strstr(g_rex_log_dir, "/GTA-V-Port/logs/rex/") || strstr(g_rex_log_dir, "/GTA V-Port/logs/rex/")) {
        const char* categories[] = {REX_SESSION_CATEGORY_NAMES};
        for (unsigned i = 0; i <= sizeof(categories)/sizeof(categories[0]); ++i) {
            if(i==0)snprintf(path,sizeof(path),"%.*sgtav.log",(int)strlen(g_rex_log_dir)-4,g_rex_log_dir);
            else snprintf(path,sizeof(path),"%.*s%s.log",(int)strlen(g_rex_log_dir)-4,g_rex_log_dir,categories[i-1]);
            FILE* reset = fopen(path, "wb");
            if (!reset) continue;
            bool ok= fprintf(reset,GTA_V_PORT_LOG_ID " | session=%016" PRIx64 "\n",g_session_id)>=0;
            if(fclose(reset)!=0)ok=false;
            if(ok)g_fixed_logs_mask|=UINT32_C(1)<<i;
        }
        snprintf(path,sizeof(path),"%.*sFATAL.log",(int)strlen(g_rex_log_dir)-4,g_rex_log_dir);
        FILE* fatal=fopen(path,"wb");
        if(fatal){fprintf(fatal,GTA_V_PORT_LOG_ID " | session=%016" PRIx64 "\n",g_session_id);fclose(fatal);}
        snprintf(path, sizeof(path), "%.*sCAPTURE.bin", (int)strlen(g_rex_log_dir)-4, g_rex_log_dir);
        FILE* cap = fopen(path, "wb");
        if (cap) {
            unsigned char h[16] = {'L','X','C','P',2,0,0,0};
            for (unsigned i=0;i<8;++i) h[8+i]=(unsigned char)(g_session_id>>(8*i));
            bool ok=fwrite(h,1,sizeof(h),cap)==sizeof(h);
            if (fclose(cap)!=0) ok=false;
            if(ok)g_fixed_logs_mask|=REX_SESSION_BINARY_BIT;
        }
        const char* aux[]={"rex_crash.log","rex_profile.log"};
        for (unsigned i=0;i<sizeof(aux)/sizeof(aux[0]);++i) {
            snprintf(path,sizeof(path),"%s%s",g_rex_log_dir,aux[i]);
            FILE* f=fopen(path,"wb");
            if(f){fprintf(f,GTA_V_PORT_LOG_ID " | session=%016" PRIx64 "\n",g_session_id);fclose(f);}
        }
    }
    snprintf(path, sizeof(path), "%srex_stderr.log", g_rex_log_dir);
    if (freopen(path, "w", stderr)) {
        setvbuf(stderr, NULL, _IONBF, 0);
        fprintf(stderr, GTA_V_PORT_LOG_ID " | session=%016" PRIx64 " fixed_logs_ready=%d\n", g_session_id,RexSwitchFixedLogsInitialized());
    }
    atexit(RexSwitchExitHook);
}
