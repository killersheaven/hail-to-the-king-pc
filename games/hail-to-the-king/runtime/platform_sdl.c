/* SDL2 platform: window + OpenGL ES 3 context, keyboard and gamepad -> Maple controller.
 * Works on Windows, Linux, macOS and Android (SDL provides the GLES context;
 * on desktop drivers this is the ES profile of the native GL driver).
 *
 * Keyboard: arrows = d-pad, Z = A, X = B, A = X, S = Y, Enter = Start,
 *           Q/W = left/right trigger, Esc = quit, F11 = fullscreen,
 *           F10 = cycle render resolution, F9 = 4:3 / stretch, F12 = screenshot.
 *
 * Display settings live in settings.ini next to the program (written with
 * defaults on first run; changes made with the hotkeys are saved back):
 *   display = fullscreen | windowed     fullscreen uses the monitor's own resolution
 *   monitor = 0                          which monitor (0 = primary)
 *   window = 1280x960                    window size when windowed
 *   render = auto | 2x | 1920x1440 ...   auto = match the screen/window (sharpest)
 *   aspect = 4:3 | stretch
 *   ui_upscale = text | all | off        sharpening of menu and HUD art
 */
#include "platform.h"
#include "render_gl.h"
#include "maple.h"
#include "touch.h"
#include "overlay_chord.h"
#include "respawn.h"
#include "saveany.h"
#include "perf.h"
#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#ifdef __ANDROID__
#include <jni.h>
#include <SDL2/SDL_system.h>
#elif defined(__linux__)
#include <spawn.h>
extern char **environ;
#endif

#define HTTK_WINDOW_TITLE "Evil Dead: Hail to the King | RECOMPILED BY KILLERS' HEAVEN, 2026"

static SDL_Window *win;
static SDL_GLContext ctx;
static SDL_GameController *pad;
static void controller_touch_update(void);
static int have_frame;
static int swap_setup = 5;           /* pictures left that set the swap interval again */
static SDL_AudioDeviceID audio;
static int resize_pending, cfg_dirty;
int aica_audio_read(int16_t *dst, int frames);
void aica_use_thread(int on);
int aica_audio_available(void);
void aica_audio_skip(int frames);
static void audio_pump(void) {
    if (!audio) return;
    static int16_t buf[8192 * 2];
    Uint32 queued = SDL_GetQueuedAudioSize(audio) / 4;        /* frames waiting in the device queue */
    int avail = aica_audio_available();
    if (queued > 44100 / 4) { aica_audio_skip(avail); return; }   /* more than 250 ms behind: drop to stay in sync */
    while (avail > 0) {
        int n = aica_audio_read(buf, avail > 8192 ? 8192 : avail);
        if (n <= 0) break;
        SDL_QueueAudio(audio, buf, (Uint32)n * 4);
        avail -= n;
    }
}

#ifdef __ANDROID__
#include <dlfcn.h>
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>
static void *getproc(const char *n) {        /* Android's EGL may not hand out core GLES 3 functions */
    static void *gles; if (!gles) gles = dlopen("libGLESv3.so", RTLD_NOW);
    void *p = gles ? dlsym(gles, n) : NULL;
    return p ? p : SDL_GL_GetProcAddress(n);
}
/* Before anything else on Android: work in the app's own folder on shared storage
 * (Android/data/<app>/files, reachable from a PC over USB), copy the bundled textures
 * there once, log to log.txt, and find the disc (.cue + .bin) the player copied in. */
static const char *android_assets[] = { "textures/prompts/dreamcast/icons.png", "textures/prompts/xbox/icons.png",
    "textures/prompts/playstation/icons.png", "textures/prompts/switch/icons.png", NULL };
static void copy_asset(const char *name) {
    struct stat st; if (stat(name, &st) == 0) return;
    SDL_RWops *in = SDL_RWFromFile(name, "rb"); if (!in) return;          /* reads the APK's assets */
    char dir[512]; snprintf(dir, sizeof dir, "%s", name);
    for (char *p = dir; *p; p++) if (*p == '/') { *p = 0; mkdir(dir, 0755); *p = '/'; }
    FILE *out = fopen(name, "wb");
    if (out) { char buf[65536]; size_t n; while ((n = SDL_RWread(in, buf, 1, sizeof buf)) > 0) fwrite(buf, 1, n, out); fclose(out); }
    SDL_RWclose(in);
}
static int find_cue(const char *dir, char *out, size_t n) {
    DIR *d = opendir(dir); if (!d) return 0;
    struct dirent *e; int found = 0;
    while (!found && (e = readdir(d))) {
        size_t l = strlen(e->d_name);
        if (l > 4 && !SDL_strcasecmp(e->d_name + l - 4, ".cue")) { snprintf(out, n, "%s/%s", dir, e->d_name); found = 1; }
    }
    closedir(d); return found;
}
/* The disc somewhere on the phone's shared storage or SD card (ROMs folders and the like):
 * a .cue whose name has "hail to the king" in it, in a folder at most DISC_SCAN_DEPTH below
 * the storage root (cocoon/roms/dc/<disc folder>/ is four). Readable only once the player has
 * given the app "All files access" (HTTKActivity asks on first start). If it isn't found, the
 * message in platform_prepare names the app's own folder, which always works. */
enum { DISC_SCAN_DEPTH = 6 };
static int has_title(const char *name) {
    static const char t[] = "hail to the king";
    for (const char *p = name; *p; p++) if (!SDL_strncasecmp(p, t, sizeof t - 1)) return 1;
    return 0;
}
static int scan_for_cue(const char *dir, int depth, char *out, size_t n) {
    DIR *d = opendir(dir); if (!d) return 0;
    struct dirent *e; int found = 0;
    while (!found && (e = readdir(d))) {
        const char *nm = e->d_name; size_t l = strlen(nm);
        if (nm[0] == '.' || !strcmp(nm, "Android")) continue;     /* hidden folders; other apps' private folders */
        char p[1024]; snprintf(p, sizeof p, "%s/%s", dir, nm);
        struct stat st; if (stat(p, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) { if (depth > 0) found = scan_for_cue(p, depth - 1, out, n); }
        else if (l > 4 && !SDL_strcasecmp(nm + l - 4, ".cue") && has_title(nm)) { snprintf(out, n, "%s", p); found = 1; }
    }
    closedir(d); return found;
}
static int find_shared_cue(char *out, size_t n) {
    /* internal storage and SD cards, as Android reports them (HTTKActivity) */
    const char *roots = getenv("HTTK_STORAGE_ROOTS");
    if (roots && *roots) {
        char list[2048]; snprintf(list, sizeof list, "%s", roots);
        for (char *r = strtok(list, ":"); r; r = strtok(NULL, ":"))
            if (scan_for_cue(r, DISC_SCAN_DEPTH, out, n)) return 1;
    }
    /* fallback guesses: the primary storage, then whatever /storage lists (often nothing) */
    const char *ext = getenv("EXTERNAL_STORAGE");
    if (scan_for_cue(ext && *ext ? ext : "/storage/emulated/0", DISC_SCAN_DEPTH, out, n)) return 1;
    DIR *d = opendir("/storage"); if (!d) return 0;                 /* SD cards: /storage/XXXX-XXXX */
    struct dirent *e; int found = 0;
    while (!found && (e = readdir(d))) {
        if (e->d_name[0] == '.' || !strcmp(e->d_name, "emulated") || !strcmp(e->d_name, "self")) continue;
        char p[512]; snprintf(p, sizeof p, "/storage/%s", e->d_name);
        found = scan_for_cue(p, DISC_SCAN_DEPTH, out, n);
    }
    closedir(d); return found;
}
void platform_prepare(int *argc, char ***argv) {
    const char *home = SDL_AndroidGetExternalStoragePath();
    if (home) { mkdir(home, 0755); if (chdir(home) != 0) home = NULL; }
    freopen("log.txt", "w", stderr); setvbuf(stderr, NULL, _IOLBF, 0);
    perf_use_fast_cores();
    for (int i = 0; android_assets[i]; i++) copy_asset(android_assets[i]);
    static char cue[1024];
    if (!find_cue(".", cue, sizeof cue) && !find_cue("disc", cue, sizeof cue) && !find_shared_cue(cue, sizeof cue)) {
        /* home is .../Android/data/<app id>/files: name the app id the way a PC shows the path */
        char id[256] = "(this app)";
        const char *a = home ? strstr(home, "/Android/data/") : NULL;
        if (a) { snprintf(id, sizeof id, "%s", a + 14); char *sl = strchr(id, '/'); if (sl) *sl = 0; }
        char msg[2000];
        snprintf(msg, sizeof msg, "The game needs your disc image: the .cue file and all its .bin files.\n\n"
                 "Either keep them anywhere on the device or SD card (for example a ROMs folder) with \"Hail to the King\" "
                 "in the .cue's name, and allow \"All files access\" for this app; or copy them into this folder:\n\n%s\n\n"
                 "From a PC: connect the device with USB, choose File transfer, and open Android > data > %s > files.\n\n"
                 "Then start the game again.", home ? home : "(app folder)", id);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, HTTK_WINDOW_TITLE, msg, NULL);
        exit(0);
    }
    fprintf(stderr, "[android] folder %s, disc %s\n", home ? home : "?", cue);
    static char *args[4]; args[0] = (*argv)[0]; args[1] = cue; args[2] = "--launcher"; args[3] = NULL;
    *argc = 3; *argv = args;
}
#else
static void *getproc(const char *n) { return SDL_GL_GetProcAddress(n); }
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#endif
/* Started without arguments (double-clicked): work in the program's folder, log to
 * log.txt, find the disc and open the launcher. The disc is the one remembered in
 * disc.txt, else a .cue in this folder or up to two folders below it, else (Windows)
 * the player picks it in a file dialog. */
static int is_file(const char *p) { struct stat st; return stat(p, &st) == 0 && (st.st_mode & S_IFMT) == S_IFREG; }
static int is_dir(const char *p) { struct stat st; return stat(p, &st) == 0 && (st.st_mode & S_IFMT) == S_IFDIR; }
static int search_cue(const char *dir, int depth, char *out, size_t n) {
    DIR *d = opendir(dir); if (!d) return 0;
    struct dirent *e; int found = 0;
    char sub[64][512]; int ns = 0;
    while (!found && (e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char p[1024]; snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        size_t l = strlen(e->d_name);
        if (l > 4 && !SDL_strcasecmp(e->d_name + l - 4, ".cue") && is_file(p)) { snprintf(out, n, "%s", p); found = 1; }
        else if (depth > 0 && ns < 64 && is_dir(p)) snprintf(sub[ns++], sizeof sub[0], "%s", p);
    }
    closedir(d);
    for (int i = 0; !found && i < ns; i++) found = search_cue(sub[i], depth - 1, out, n);
    return found;
}
void platform_prepare(int *argc, char ***argv) {
    if (*argc > 1) return;                          /* the .bat files and developers pass the disc themselves */
    char *base = SDL_GetBasePath();
    if (base) { if (chdir(base) != 0) { /* keep the current folder */ } SDL_free(base); }
    if (!freopen("log.txt", "w", stderr)) { /* no log */ } else setvbuf(stderr, NULL, _IOLBF, 0);
    static char cue[1024]; int ok = 0;
    FILE *f = fopen("disc.txt", "r");
    if (f) {
        if (fgets(cue, sizeof cue, f)) { cue[strcspn(cue, "\r\n")] = 0; ok = cue[0] && is_file(cue); }
        fclose(f);
    }
    if (!ok) ok = search_cue(".", 2, cue, sizeof cue);
#ifdef _WIN32
    if (!ok) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, HTTK_WINDOW_TITLE,
            "Please choose your disc image: the .cue file of your Evil Dead: Hail to the King (USA) disc.\n\n"
            "The game is made from your own disc each time it starts; nothing from the game comes with this program.", NULL);
        OPENFILENAMEA o; memset(&o, 0, sizeof o); cue[0] = 0;
        o.lStructSize = sizeof o; o.lpstrFilter = "Disc image (*.cue)\0*.cue\0All files\0*.*\0"; o.lpstrFile = cue; o.nMaxFile = sizeof cue;
        o.lpstrTitle = HTTK_WINDOW_TITLE " | Choose your disc (.cue)"; o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        ok = GetOpenFileNameA(&o) && is_file(cue);
    }
#endif
    if (!ok) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, HTTK_WINDOW_TITLE,
            "No disc image found. Put this program's folder next to your disc image (the .cue file and its .bin files), "
            "or start it with the .cue file as its argument.", NULL);
        exit(0);
    }
    f = fopen("disc.txt", "w"); if (f) { fprintf(f, "%s\n", cue); fclose(f); }
    fprintf(stderr, "[start] disc %s\n", cue);
    static char *args[4]; args[0] = (*argv)[0]; args[1] = cue; args[2] = "--launcher"; args[3] = NULL;
    *argc = 3; *argv = args;
}
#endif

/* Reset is a normal process exit, never an in-place guest reset. Register
 * desktop relaunch before guest/audio starts so later AICA atexit cleanup runs first.
 * Android requests a separate foreground Activity before normal exit. */
static int restart_requested, restart_registered;
#if defined(__linux__) && !defined(__ANDROID__)
static char **restart_argv;
#endif
static void reset_desktop_relaunch(void) {
    if(!restart_requested)return;
    fflush(NULL);
#ifdef _WIN32
    wchar_t exe[32768];
    DWORD n=GetModuleFileNameW(NULL,exe,(DWORD)(sizeof exe/sizeof *exe));
    const wchar_t *original=GetCommandLineW();
    if(n>0&&n<sizeof exe/sizeof *exe&&original) {
        size_t len=wcslen(original)+1;
        wchar_t *cmd=malloc(len*sizeof *cmd);
        if(cmd) {
            memcpy(cmd,original,len*sizeof *cmd);
            STARTUPINFOW si={0}; PROCESS_INFORMATION pi={0}; si.cb=sizeof si;
            BOOL ok=CreateProcessW(exe,cmd,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi);
            free(cmd);
            if(ok){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return;}
        }
    }
    fprintf(stderr,"[reset] desktop relaunch failed; reopen manually\n");
#elif defined(__linux__) && !defined(__ANDROID__)
    char exe[4096]; ssize_t n=readlink("/proc/self/exe",exe,sizeof exe-1);
    if(n>0&&n<(ssize_t)sizeof exe-1&&restart_argv){exe[n]=0;pid_t pid;if(posix_spawn(&pid,exe,NULL,NULL,restart_argv,environ)==0)return;}
    fprintf(stderr,"[reset] desktop relaunch failed; reopen manually\n");
#endif
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION,HTTK_WINDOW_TITLE,"Could not restart automatically. Reopen the game to reset it.",NULL);
}
static void reset_prepare(char **argv) {
#if defined(__linux__) && !defined(__ANDROID__)
    restart_argv=argv;
#else
    (void)argv;
#endif
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
    if(!restart_registered) { restart_registered=atexit(reset_desktop_relaunch)==0; }
#endif
}
#ifdef __ANDROID__
static int reset_android_request(void) {
    JNIEnv *env=(JNIEnv*)SDL_AndroidGetJNIEnv();
    jobject activity=(jobject)SDL_AndroidGetActivity();
    if(!env||!activity)return 0;
    jclass cls=(*env)->GetObjectClass(env,activity);
    jmethodID method=cls?(*env)->GetMethodID(env,cls,"requestGameRestart","()Z"):NULL;
    int ok=method&&(*env)->CallBooleanMethod(env,activity,method)==JNI_TRUE;
    if((*env)->ExceptionCheck(env)){(*env)->ExceptionClear(env);ok=0;}
    if(cls)(*env)->DeleteLocalRef(env,cls);
    (*env)->DeleteLocalRef(env,activity);
    return ok;
}
#endif
static void reset_now(void) {
    if(!maple_reset_allowed())return; /* final guard, no VMU writes here */
#ifdef __ANDROID__
    if(!reset_android_request()) {
        fprintf(stderr,"[reset] Android relaunch unavailable; reopen app manually\n");
        /* Confirmation already explains manual reopen; never wait on a second UI call after a timeout. */
    } else fprintf(stderr,"[reset] Android clean relaunch requested\n");
#elif defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
    if(restart_registered) restart_requested=1;
    else SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION,HTTK_WINDOW_TITLE,"Reset will close the game. Reopen it manually to start again.",NULL);
#else
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION,HTTK_WINDOW_TITLE,"Reset will close the game. Reopen it manually to start again.",NULL);
#endif
    exit(0); /* existing normal exit path; synchronous card writes already closed */
}

/* ---- settings.ini ---- */
typedef struct {
    int fullscreen, monitor, win_w, win_h;
    int render_mode;            /* 0 auto, N>0: N x 640x480, -1: fixed size */
    int render_w, render_h, stretch, ui_mode;
    int sharp, hd, prompts;     /* texture_filter, hd_textures, button_prompts */
    int cheats;                 /* bit 0 immortality, 1 ammo, 2 fuel, 3 Damascene blade, 4 save anywhere with a tape, 5 free */
    int sound_thread;           /* 1: the emulated sound chip runs on its own CPU thread */
    int touch;                  /* touch_controls: TOUCH_OFF, TOUCH_ON or TOUCH_AUTO (touch.h) */
    int respawn;                /* stay_dead. 1: endless enemy waves get a total (respawn.c) */
} settings;
static const settings cfg_default = { 1, 0, 1280, 960, 0, 0, 0, 0, 1, 0, 1, 0, 0, 1, TOUCH_AUTO, 0 };
static settings cfg = { 1, 0, 1280, 960, 0, 0, 0, 0, 1, 0, 1, 0, 0, 1, TOUCH_AUTO, 0 };   /* = cfg_default */
/* keyboard -> Dreamcast pad (rebindable in the options window; key_* in settings.ini) */
enum { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_A, K_B, K_X, K_Y, K_START, K_L, K_R, NKEYS };
static const char *key_cfg[NKEYS] = { "key_up", "key_down", "key_left", "key_right", "key_a", "key_b", "key_x", "key_y", "key_start", "key_ltrigger", "key_rtrigger" };
static const char *key_label[NKEYS] = { "Up", "Down", "Left", "Right", "A button", "B button", "X button", "Y button", "Start", "Left trigger", "Right trigger" };
static const SDL_Scancode key_default[NKEYS] = { SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
    SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_RETURN, SDL_SCANCODE_Q, SDL_SCANCODE_W };
static SDL_Scancode keymap[NKEYS] = { SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
    SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_RETURN, SDL_SCANCODE_Q, SDL_SCANCODE_W };
static int key_reserved(SDL_Scancode s) {   /* hotkeys that can't be used for the pad */
    return s == SDL_SCANCODE_ESCAPE || (s >= SDL_SCANCODE_F8 && s <= SDL_SCANCODE_F12) || s == SDL_SCANCODE_UNKNOWN;
}
enum { NCHEATS = 6 };
static const char *cheat_keys[NCHEATS] = { "cheat_immortality", "cheat_unlimited_ammo", "cheat_unlimited_fuel", "cheat_damascene_blade",
    "cheat_save_anywhere_tape", "cheat_save_anywhere_free" };
extern int hw_cheats;
static const char *prompt_names[4] = { "dreamcast", "xbox", "playstation", "switch" };
static char cfg_path[1024];
static int pending_save_slots; /* desired next-launch slots, never change live map */
static int cfg_save(void) {      /* 0 if settings.ini can't be written */
    FILE *f = fopen(cfg_path, "w");
    if (!f) return 0;
    fprintf(f, "# Evil Dead: Hail to the King - display settings\n"
               "# display: fullscreen (uses your monitor's own resolution) or windowed\n"
               "display = %s\n"
               "# monitor: which monitor to use for fullscreen (0 = primary)\n"
               "monitor = %d\n"
               "# window: window size when windowed\n"
               "window = %dx%d\n"
               "# render: internal resolution. auto = match the screen (sharpest);\n"
               "#         1x = original 640x480, 2x, 3x, 4x; or a size such as 1920x1440\n",
            cfg.fullscreen ? "fullscreen" : "windowed", cfg.monitor, cfg.win_w, cfg.win_h);
    if (cfg.render_mode == 0) fprintf(f, "render = auto\n");
    else if (cfg.render_mode > 0) fprintf(f, "render = %dx\n", cfg.render_mode);
    else fprintf(f, "render = %dx%d\n", cfg.render_w, cfg.render_h);
    fprintf(f, "# aspect: 4:3 (original, black bars on wide screens) or stretch\n"
               "aspect = %s\n"
               "# ui_upscale: sharpen menu/HUD art at high resolutions: text, all or off\n"
               "ui_upscale = %s\n"
               "# texture_filter: smooth (original bilinear filtering) or sharp (unfiltered pixels)\n"
               "texture_filter = %s\n"
               "# hd_textures: on = draw HD font/prompt art; the original game legal notice and fixed credit stay independent\n"
               "hd_textures = %s\n"
               "# button_prompts: dreamcast, xbox, playstation or switch (icons shown in menus)\n"
               "button_prompts = %s\n"
               "#\n# Hotkeys: F11 fullscreen, F10 render resolution, F9 aspect, F12 screenshot\n"
               "# Run options.bat for a settings window.\n"
               "#\n# save_slots: 2 (Save Slots 1-2, the two cards on controller A, each holding\n"
               "#   several saves) or 6 (adds cards on controllers B and C: Slots 3-6)\n"
               "save_slots = %d\n"
               "#\n# sound_thread: on = the emulated sound chip runs on its own CPU core (faster,\n"
               "#   especially on handhelds and phones); off = everything on one core as before\n"
               "sound_thread = %s\n"
               "#\n# touch_controls: auto = an on-screen pad appears when you touch the screen and\n"
               "#   hides when you use a controller or the keyboard; on = always; off = never\n"
               "touch_controls = %s\n"
               "#\n# stay_dead: off = as the game was made (on the forest paths enemies keep coming for\n"
               "#   as long as you stay); on = those endless waves stop after a few enemies\n"
               "stay_dead = %s\n"
               "#\n# Cheats (on/off). The save_anywhere ones are at your own risk: keep a normal save too.\n"
               "#   save_anywhere_tape uses up a save tape, save_anywhere_free uses nothing\n",
            cfg.stretch ? "stretch" : "4:3", cfg.ui_mode == 0 ? "off" : cfg.ui_mode == 2 ? "all" : "text",
            cfg.sharp ? "sharp" : "smooth", cfg.hd ? "on" : "off", prompt_names[cfg.prompts & 3], pending_save_slots ? pending_save_slots : maple_save_slots,
            cfg.sound_thread ? "on" : "off", cfg.touch == TOUCH_ON ? "on" : cfg.touch == TOUCH_OFF ? "off" : "auto", cfg.respawn ? "on" : "off");
    for (int i = 0; i < NCHEATS; i++) fprintf(f, "%s = %s\n", cheat_keys[i], cfg.cheats >> i & 1 ? "on" : "off");
    {   char l[96];
        fprintf(f, "#\n# On-screen controls moved or resized with Options > Controls > Touch layout (touch.h)\n");
        for (int i = 0; touch_layout_line(i, l, sizeof l); i++) fprintf(f, "%s\n", l); }
    fprintf(f, "#\n# Keyboard: which key acts as each Dreamcast pad button (key names as SDL writes them)\n");
    for (int i = 0; i < NKEYS; i++) fprintf(f, "%s = %s\n", key_cfg[i], SDL_GetScancodeName(keymap[i]));
    return fclose(f) == 0;
}
/* every option and key back to its default (not saved until cfg_save) */
static void cfg_defaults(void) {
    cfg = cfg_default; maple_save_slots = 2;
    touch_layout_reset();
    memcpy(keymap, key_default, sizeof keymap);
}
static void cfg_load(void) {
    pending_save_slots=0;
    char *base = SDL_GetBasePath();
    snprintf(cfg_path, sizeof cfg_path, "%ssettings.ini", base ? base : "");
    SDL_free(base);
    memcpy(keymap, key_default, sizeof keymap);
    touch_layout_reset();
    FILE *f = fopen(cfg_path, "r");
    if (!f) { (void)cfg_save(); return; }
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char k[64], v[64];
        if (line[0] == '#' || sscanf(line, " %63[^= ] = %63[^\r\n]", k, v) != 2) continue;
        for (size_t l = strlen(v); l && (v[l - 1] == ' ' || v[l - 1] == '\t'); ) v[--l] = 0;
        if (!SDL_strncasecmp(k, "key_", 4)) {
            for (int i = 0; i < NKEYS; i++) if (!SDL_strcasecmp(k, key_cfg[i])) {
                SDL_Scancode s = SDL_GetScancodeFromName(v); if (!key_reserved(s)) keymap[i] = s; }
            continue;
        }
        int a, b;
        if (!SDL_strcasecmp(k, "display")) cfg.fullscreen = SDL_strcasecmp(v, "windowed") != 0;
        else if (!SDL_strcasecmp(k, "monitor")) cfg.monitor = atoi(v);
        else if (!SDL_strcasecmp(k, "window") && sscanf(v, "%dx%d", &a, &b) == 2 && a >= 320 && b >= 240) { cfg.win_w = a; cfg.win_h = b; }
        else if (!SDL_strcasecmp(k, "render")) {
            if (!SDL_strcasecmp(v, "auto")) cfg.render_mode = 0;
            else if (sscanf(v, "%dx%d", &a, &b) == 2 && a >= 64 && b >= 48) { cfg.render_mode = -1; cfg.render_w = a; cfg.render_h = b; }
            else if (sscanf(v, "%dx", &a) == 1 && a >= 1 && a <= 8) cfg.render_mode = a;
        }
        else if (!SDL_strcasecmp(k, "sound_thread")) cfg.sound_thread = SDL_strcasecmp(v, "off") != 0 && strcmp(v, "0") != 0;
        else if (!SDL_strcasecmp(k, "touch_controls")) cfg.touch = !SDL_strcasecmp(v, "on") ? TOUCH_ON : !SDL_strcasecmp(v, "off") ? TOUCH_OFF : TOUCH_AUTO;
        else if (touch_layout_set(k, v)) { }
        else if (!SDL_strcasecmp(k, "stay_dead")) cfg.respawn = !SDL_strcasecmp(v, "on");
        else if (!SDL_strcasecmp(k, "respawn")) cfg.respawn = !SDL_strcasecmp(v, "limited");   /* its name before 0.18.0 */
        else if (!SDL_strcasecmp(k, "save_slots")) maple_save_slots = atoi(v) >= 3 ? 6 : 2;
        else if (!SDL_strcasecmp(k, "aspect")) cfg.stretch = !SDL_strcasecmp(v, "stretch");
        else if (!SDL_strncasecmp(k, "cheat_", 6)) { for (int i = 0; i < NCHEATS; i++) if (!SDL_strcasecmp(k, cheat_keys[i])) {
            if (!SDL_strcasecmp(v, "on")) cfg.cheats |= 1 << i; else cfg.cheats &= ~(1 << i); } }
        else if (!SDL_strcasecmp(k, "texture_filter")) cfg.sharp = !SDL_strcasecmp(v, "sharp");
        else if (!SDL_strcasecmp(k, "hd_textures")) cfg.hd = SDL_strcasecmp(v, "off") != 0;
        else if (!SDL_strcasecmp(k, "button_prompts")) { for (int i = 0; i < 4; i++) if (!SDL_strcasecmp(v, prompt_names[i])) cfg.prompts = i; }
        else if (!SDL_strcasecmp(k, "ui_upscale")) cfg.ui_mode = !SDL_strcasecmp(v, "off") || !strcmp(v, "0") ? 0 : !SDL_strcasecmp(v, "all") ? 2 : 1;
    }
    fclose(f);
}
#include "options_ui.c"
/* Use the OS's normal window/app icon in this art-review candidate. */
static void set_window_icon(SDL_Window *w) { (void)w; }
static char osd[96];                   /* last setting change, shown in the window title */
static void show_setting(const char *msg) {
    SDL_strlcpy(osd, msg, sizeof osd);
    char t[256]; snprintf(t, sizeof t, HTTK_WINDOW_TITLE " | %s", msg);
    SDL_SetWindowTitle(win, t);
    fprintf(stderr, "[sdl] %s\n", msg);
}
void platform_notice(const char *msg) { show_setting(msg); }
static void on_render(const pvr_frame *f) { uint64_t t = perf_now(); render_gl_frame(f); perf_add(PERF_DRAW, t); have_frame = 1; }

int platform_init(int argc, char **argv) {
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");   /* real pixels on scaled (125%/150%) Windows displays */
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");   /* a phone held upright showed the launcher upright */
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_AUDIO) != 0) { fprintf(stderr, "[sdl] %s\n", SDL_GetError()); return 0; }
    reset_prepare(argv);
    cfg_load();
    for (int i = 1; i < argc; i++) if (!strcmp(argv[i], "--options") || !strcmp(argv[i], "--launcher")) {   /* options.bat / launcher.bat */
        if (!options_window_ex(!strcmp(argv[i], "--launcher"))) { SDL_Quit(); exit(0); }
        break;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);       /* opaque window: the game uses alpha only for blending */
    if (getenv("DC_WINDOWED")) cfg.fullscreen = 0;
    if (cfg.monitor < 0 || cfg.monitor >= SDL_GetNumVideoDisplays()) cfg.monitor = 0;
    Uint32 wflags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (cfg.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    if (getenv("DC_HIDDEN")) { wflags = (wflags & ~SDL_WINDOW_FULLSCREEN_DESKTOP) | SDL_WINDOW_HIDDEN; cfg.fullscreen = 0; }   /* developer non-playing screenshot/smoke mode: no window on screen */
    win = SDL_CreateWindow(HTTK_WINDOW_TITLE, SDL_WINDOWPOS_CENTERED_DISPLAY(cfg.monitor), SDL_WINDOWPOS_CENTERED_DISPLAY(cfg.monitor),
                           cfg.win_w, cfg.win_h, wflags);
    if (!win) { fprintf(stderr, "[sdl] window: %s\n", SDL_GetError()); return 0; }
    ctx = SDL_GL_CreateContext(win);
    int desktop = 0;
    if (!ctx || getenv("DC_DESKTOPGL")) {        /* no OpenGL ES on this driver: use desktop OpenGL 3.3 core */
        if (ctx) SDL_GL_DeleteContext(ctx);
        fprintf(stderr, "[sdl] OpenGL ES 3 unavailable (%s); trying OpenGL 3.3 core\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        win = SDL_CreateWindow(HTTK_WINDOW_TITLE, SDL_WINDOWPOS_CENTERED_DISPLAY(cfg.monitor), SDL_WINDOWPOS_CENTERED_DISPLAY(cfg.monitor),
                               cfg.win_w, cfg.win_h, wflags);
        ctx = win ? SDL_GL_CreateContext(win) : NULL;
        desktop = 1;
    }
    if (!ctx) { fprintf(stderr, "[sdl] no OpenGL context: %s\n", SDL_GetError()); return 0; }
    set_window_icon(win);
    SDL_GL_SetSwapInterval(0);           /* the game paces itself on its own vblank interrupts */
    int scale = getenv("DC_SCALE") ? atoi(getenv("DC_SCALE")) : 2;
    if (!render_gl_init(getproc, scale, desktop)) return 0;
    pvr_set_renderer(on_render);
    render_gl_set_stretch(cfg.stretch);
    render_gl_set_options(cfg.sharp, cfg.hd, cfg.prompts);
    if (!getenv("DC_CHEATS")) hw_cheats = cfg.cheats;
    respawn_limit = getenv("DC_RESPAWN") ? !strcmp(getenv("DC_RESPAWN"), "limited") : cfg.respawn;   /* DC_RESPAWN: for tests */
    save_anywhere = getenv("DC_SAVE_ANYWHERE") ? atoi(getenv("DC_SAVE_ANYWHERE")) : cfg.cheats & 32 ? SAVE_ANYWHERE_FREE : cfg.cheats & 16 ? SAVE_ANYWHERE_TAPE : SAVE_AT_CHESTS;
    if (!getenv("DC_UIUPSCALE")) render_gl_set_ui_mode(cfg.ui_mode);
    { SDL_DisplayMode dm; if (SDL_GetDesktopDisplayMode(cfg.monitor, &dm) == 0)
        fprintf(stderr, "[sdl] monitor %d: %dx%d @ %d Hz, %s\n", cfg.monitor, dm.w, dm.h, dm.refresh_rate, cfg.fullscreen ? "fullscreen" : "windowed"); }
    aica_use_thread(cfg.sound_thread);
    if (!getenv("DC_NOAUDIO")) {
        SDL_AudioSpec want = {0}, got;
        want.freq = 44100; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 1024;
        audio = SDL_OpenAudioDevice(NULL, 0, &want, &got, 0);
        if (audio) SDL_PauseAudioDevice(audio, 0);
        else fprintf(stderr, "[sdl] no audio device: %s\n", SDL_GetError());
    }
    for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_IsGameController(i)) { pad = SDL_GameControllerOpen(i); break; }
    {   /* touch controls (touch.c); DC_TOUCH=on/off/auto overrides settings.ini for tests */
        const char *t = getenv("DC_TOUCH"); int m = cfg.touch;
        if (t) m = !SDL_strcasecmp(t, "on") ? TOUCH_ON : !SDL_strcasecmp(t, "off") ? TOUCH_OFF : TOUCH_AUTO;
        touch_set_mode(m); touch_set_style(0);       /* always the Dreamcast pad (touch_set_style keeps the others for tests) */
#ifdef __ANDROID__
        touch_shown_at_start(!pad);        /* a phone with no controller: show the pad from the start */
#endif
        fprintf(stderr, "[touch] controls %s\n", m == TOUCH_ON ? "on" : m == TOUCH_OFF ? "off" : "auto");
    }
    int skip_internal_test_splash = 0;
#if defined(KH_DEVELOPER_TESTS)
    skip_internal_test_splash = getenv("DC_NOSPLASH") != NULL && (wflags & SDL_WINDOW_HIDDEN) != 0;
#endif
    if (!skip_internal_test_splash) {     /* fixed credit splash; official builds have no bypass setting */
        Uint32 t0 = SDL_GetTicks(), shown_at = 0;
        int shown = 0;
        for (int done = 0; !done; ) {
            Uint32 ms = SDL_GetTicks() - t0;
            Uint32 visible_ms = shown ? SDL_GetTicks() - shown_at : 0;
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT) exit(0);
                /* Allow ordinary skip only after the credit becomes fully visible. */
                if (shown && visible_ms >= 400 && (e.type == SDL_KEYDOWN || e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_FINGERDOWN)) done = 1;
                if (e.type == SDL_CONTROLLERDEVICEADDED && !pad) pad = SDL_GameControllerOpen(e.cdevice.which);
            }
            /* The clock for ordinary skip/fade-out starts only after the first full
             * opacity frame is successfully swapped, never on a queued input. */
            if (shown && visible_ms >= 2600) break;
            float a = !shown ? (ms < 400 ? ms / 400.0f : 1.0f) : visible_ms > 2200 ? (2600 - visible_ms) / 400.0f : 1.0f;
            int w, h; SDL_GL_GetDrawableSize(win, &w, &h);
            if (!render_gl_splash_frame(a, w, h)) { fprintf(stderr, "[sdl] credit splash render unavailable\n"); break; }
            SDL_GL_SwapWindow(win);
            if (!shown && a >= 1.0f) { shown = 1; shown_at = SDL_GetTicks(); }
            SDL_Delay(15);
        }
        render_gl_splash_frame(-1, 0, 0);
    }
    controller_touch_update(); /* actual controller state after startup; respects DC_TOUCH tests */
    return 1;
}

static uint16_t key_buttons(void) {
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    uint16_t b = 0;
    static const uint16_t bit[K_START + 1] = { MAPLE_UP, MAPLE_DOWN, MAPLE_LEFT, MAPLE_RIGHT, MAPLE_A, MAPLE_B, MAPLE_X, MAPLE_Y, MAPLE_START };
    for (int i = 0; i <= K_START; i++) if (k[keymap[i]]) b |= bit[i];
    return b;
}

static maple_pad_t sample_physical_pad(void) {
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    maple_pad_t p = { key_buttons(), k[keymap[K_R]] ? 255 : 0, k[keymap[K_L]] ? 255 : 0, 0x80, 0x80 };
    if (pad) {
        static const struct { SDL_GameControllerButton b; uint16_t m; } map[] = {
            {SDL_CONTROLLER_BUTTON_A, MAPLE_A}, {SDL_CONTROLLER_BUTTON_B, MAPLE_B}, {SDL_CONTROLLER_BUTTON_X, MAPLE_X},
            {SDL_CONTROLLER_BUTTON_Y, MAPLE_Y}, {SDL_CONTROLLER_BUTTON_START, MAPLE_START},
            {SDL_CONTROLLER_BUTTON_DPAD_UP, MAPLE_UP}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN, MAPLE_DOWN},
            {SDL_CONTROLLER_BUTTON_DPAD_LEFT, MAPLE_LEFT}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, MAPLE_RIGHT}};
        for (size_t i = 0; i < sizeof map / sizeof *map; i++) if (SDL_GameControllerGetButton(pad, map[i].b)) p.buttons |= map[i].m;
        int lt = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT), rt = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
        int lx = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX), ly = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY);
        if (lt > p.ltrig * 128) p.ltrig = (uint8_t)(lt >> 7);
        if (rt > p.rtrig * 128) p.rtrig = (uint8_t)(rt >> 7);
        /* on/off triggers: LB/RB, and (Android) L2/R2 sent as keys, which SDL gives as joystick
           buttons 15/16 without mapping them to the trigger axes; either counts as fully pressed */
        int ldig = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
        int rdig = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
#ifdef __ANDROID__
        { SDL_Joystick *js = SDL_GameControllerGetJoystick(pad);
          if (js && SDL_JoystickNumButtons(js) > 16) { ldig |= SDL_JoystickGetButton(js, 15); rdig |= SDL_JoystickGetButton(js, 16); } }
#endif
        if (ldig) p.ltrig = 255;
        if (rdig) p.rtrig = 255;
        if (lx < -4000 || lx > 4000) p.joyx = (uint8_t)((lx + 32768) >> 8);
        if (ly < -4000 || ly > 4000) p.joyy = (uint8_t)((ly + 32768) >> 8);
    }
    return p;
}

void hw_host_pause(int on);
void aica_modal_pause(int on);
static int presented_once, overlay_resume_block, overlay_filter_motion;
static overlay_chord_t overlay_chord;
static unsigned exit_key_held;
static int temporary_touch;
static unsigned exit_key_bit(SDL_Keycode key) {
    return key == SDLK_ESCAPE ? 1u : key == SDLK_AC_BACK ? 2u : 0;
}
static int touch_effective_mode(void) { return temporary_touch ? TOUCH_AUTO : cfg.touch; }
static void controller_touch_update(void) {
#ifdef __ANDROID__
    if (getenv("DC_TOUCH")) return;
    int fallback = overlay_touch_fallback(cfg.touch,pad != NULL,1) != cfg.touch;
    if (fallback != temporary_touch) {
        temporary_touch = fallback;
        touch_set_mode(touch_effective_mode());
        if (fallback) touch_shown_at_start(1);
    }
#endif
}
static void draw_resumed_frame(void) {
    int w,h,ow,oh,dirty;
    SDL_GL_GetDrawableSize(win,&w,&h);
    if (w <= 0 || h <= 0) return;
    touch_set_size(w,h);
    render_gl_present(w,h);   /* always replace cached PAUSED image, even without a new guest frame */
    const uint8_t *ov = touch_image(&ow,&oh,&dirty);
    render_gl_overlay(ov,ow,oh,1,w,h);
    SDL_GL_SwapWindow(win);
}
/* Menu uses actual launcher value/change callbacks, without the separate SDL renderer.
 * Display choices requiring a window change and gameplay flags are saved for restart only. */
static const char *overlay_label(int id) {
    switch(id) {
    case OS_SOUND:return "Sound worker";
    case OS_RESET_KEYS:return "Reset keyboard defaults";
    case OS_RESET_GAME:return "Reset Game";
    default:
        if (id>=OS_KEY0&&id<=OS_KEY_LAST) return key_label[id-OS_KEY0];
        for (int p=0;p<(int)(sizeof pages/sizeof pages[0]);p++)
            for (int i=0;i<pages[p].nrows;i++) if (pages[p].rows[i].id==id) return pages[p].rows[i].label;
        return "Option";
    }
}
static void overlay_value(int id,char *v,size_t n) {
    if (id>=OS_KEY0&&id<=OS_KEY_LAST) { key_row_value(id-OS_KEY0,v,n); return; }
    if (id==OS_RESET_KEYS) { snprintf(v,n,"Reset");return; }
    if (id==OS_RESET_GAME) { snprintf(v,n,"Restart / reopen");return; }
    if (id==OS_SOUND) snprintf(v,n,"%s",cfg.sound_thread?"On":"Off");
    else if (id==R_SLOTS) snprintf(v,n,"%d",pending_save_slots?pending_save_slots:maple_save_slots);
    else if (id==R_KEYS) snprintf(v,n,"Open keyboard pages");
    else if (id==R_LAYOUT) snprintf(v,n,"Open layout editor");
    else row_value(id,v,n);
#ifdef __ANDROID__
    if (os_pc_only(id)) { snprintf(v,n,"PC only");return; }
#endif
    if (os_restart(id)) { size_t k=strlen(v); if(k<n) snprintf(v+k,n-k," [NEXT]"); }
}
static void overlay_save_status(char *status,size_t n,int id) {
    snprintf(status,n,"%s",cfg_save()?(os_restart(id)?"Saved - applies next launch":"Saved - live effect untested"):"Could not save settings.ini");
}
static void overlay_layout_run(void) {
    touch_modal_clear(); touch_edit(1);
    while(touch_editing()) {
        SDL_Event e; int w,h,ww,wh; SDL_GL_GetDrawableSize(win,&w,&h); SDL_GetWindowSize(win,&ww,&wh);
        touch_set_size(w,h);
        while(SDL_PollEvent(&e)) {
            if(e.type==SDL_QUIT) exit(0);
            if ((e.type==SDL_KEYDOWN||e.type==SDL_KEYUP)&&overlay_exit_event(&exit_key_held,exit_key_bit(e.key.keysym.sym),e.type==SDL_KEYDOWN,e.key.repeat,1)) touch_edit(0);
            else if(e.type==SDL_KEYDOWN&&!e.key.repeat&&e.key.keysym.sym==SDLK_RETURN) touch_edit(0);
            else if(e.type==SDL_CONTROLLERBUTTONDOWN&&(e.cbutton.button==SDL_CONTROLLER_BUTTON_B||e.cbutton.button==SDL_CONTROLLER_BUTTON_START)) touch_edit(0);
            else if(e.type==SDL_CONTROLLERDEVICEADDED&&!pad) { pad=SDL_GameControllerOpen(e.cdevice.which); controller_touch_update(); }
            else if(e.type==SDL_CONTROLLERDEVICEREMOVED&&pad&&e.cdevice.which==SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))) { SDL_GameControllerClose(pad); pad=NULL; controller_touch_update(); }
            else if(e.type==SDL_FINGERDOWN||e.type==SDL_FINGERUP||(e.type==SDL_FINGERMOTION&&touch_finger_known((int64_t)e.tfinger.fingerId)))
                touch_finger((int64_t)e.tfinger.fingerId,e.type!=SDL_FINGERUP,e.tfinger.x,e.tfinger.y);
            else if((e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEBUTTONUP)&&e.button.which!=SDL_TOUCH_MOUSEID&&e.button.button==SDL_BUTTON_LEFT&&ww>0&&wh>0)
                touch_finger(-1,e.type==SDL_MOUSEBUTTONDOWN,(float)e.button.x/ww,(float)e.button.y/wh);
            else if(e.type==SDL_MOUSEMOTION&&e.motion.which!=SDL_TOUCH_MOUSEID&&(e.motion.state&SDL_BUTTON_LMASK)&&touch_finger_known(-1)&&ww>0&&wh>0)
                touch_finger(-1,1,(float)e.motion.x/ww,(float)e.motion.y/wh);
            if(!touch_editing())break;
        }
        if(!touch_editing())break;
        if(w>0&&h>0) {
            int ow,oh,dirty; const uint8_t *img=touch_image(&ow,&oh,&dirty);
            render_gl_present(w,h); render_gl_overlay(img,ow,oh,1,w,h); SDL_GL_SwapWindow(win);
        }
        SDL_Delay(16);
    }
    touch_modal_clear();
}
static void overlay_apply(int id,int d,char *status,size_t n) {
    if(id==OS_SOUND) cfg.sound_thread=!cfg.sound_thread;
    else if(id==R_SLOTS) pending_save_slots=os_next_slots(pending_save_slots,maple_save_slots);
    else if(id==OS_RESET_KEYS) key_rows_reset();
    else if(id>=R_IMMORTAL&&id<=R_SAVE_FREE) cfg.cheats=os_change_cheat(cfg.cheats,id);
    else row_change(id,d);
    if(id==R_ASPECT) { render_gl_set_stretch(cfg.stretch); resize_pending=1; }
    else if(id==R_RENDER) resize_pending=1;
    else if(id==R_TOUCH) {
        const char *override=getenv("DC_TOUCH");
#ifdef __ANDROID__
        if(!pad&&cfg.touch==TOUCH_OFF) cfg.touch=TOUCH_ON;
#endif
        temporary_touch=0;
        if(!override) { touch_set_mode(cfg.touch); touch_shown_at_start(1); controller_touch_update(); }
    }
    overlay_save_status(status,n,id);
}
typedef struct { int page, selected, done, confirm, capture; char status[96]; } menu_state;
static void overlay_page(menu_state *m,int delta) {
    m->page=os_move(m->page,delta,OS_PAGE_COUNT); m->selected=0; m->confirm=m->capture=-1; m->status[0]=0;
}
static void overlay_back(menu_state *m) {
    if(m->capture>=0||m->confirm>=0) { m->capture=m->confirm=-1; snprintf(m->status,sizeof m->status,"Cancelled"); }
    else m->done=1;
}
static void overlay_select(menu_state *m,int direction,int confirm_allowed) {
    int id=os_pages[m->page].id[m->selected];
#ifdef __ANDROID__
    if(os_pc_only(id)) { snprintf(m->status,sizeof m->status,"PC only - Android always fills the screen"); return; }
#endif
    if(m->capture>=0) return;
    if(m->confirm>=0&&m->confirm!=id) { m->confirm=-1; }
    if(id==R_KEYS) { m->page=OS_PAGE_KEYS; m->selected=0; m->status[0]=0; return; }
    if(id==R_LAYOUT) { overlay_layout_run(); overlay_save_status(m->status,sizeof m->status,id);return; }
    if(id>=OS_KEY0&&id<=OS_KEY_LAST) { m->capture=id-OS_KEY0; snprintf(m->status,sizeof m->status,"Press new keyboard key; B / Back cancels");return; }
    if(id==OS_RESET_GAME&&!maple_reset_allowed()) { m->confirm=-1; snprintf(m->status,sizeof m->status,"Recent save write. Resume and wait before reset.");return; }
    int confirmation=os_confirm_step(id,&m->confirm,confirm_allowed);
    if(confirmation==0) {
        snprintf(m->status,sizeof m->status,"%s",os_save_cheat(id)?"Risk: loads at room entrance; keep a normal save. [NEXT]":id==R_SLOTS?"Slots remain on disk; change applies next launch.":id==OS_RESET_KEYS?"Reset key bindings only?":id==OS_RESET_GAME?"Unsaved progress lost. Reopen manually if restart fails.":"Experimental; change applies next launch.");
        return;
    }
    if(confirmation<0)return;
    if(id==OS_RESET_GAME){reset_now();return;}
    overlay_apply(id,direction,m->status,sizeof m->status);
}
static void overlay_view(menu_state *m,os_view_t *v) {
    memset(v,0,sizeof *v); v->page=m->page;v->selected=m->selected;v->count=os_pages[m->page].count;
    v->confirm=m->confirm>=0;v->capture=m->capture>=0;
    snprintf(v->title,sizeof v->title,"PAUSED - %s (%d/%d)",os_pages[m->page].name,m->page+1,OS_PAGE_COUNT);
    for(int i=0;i<v->count;i++) {
        int id=os_pages[m->page].id[i]; snprintf(v->label[i],sizeof v->label[i],"%s",overlay_label(id)); overlay_value(id,v->value[i],sizeof v->value[i]);
#ifdef __ANDROID__
        v->disabled[i]=os_pc_only(id);
#endif
    }
    snprintf(v->status,sizeof v->status,"%s",m->status[0]?m->status:"[NEXT] means restart required");
    snprintf(v->detail,sizeof v->detail,"%s",v->confirm?"A / tap same row: confirm   B: cancel":v->capture?"Use physical keyboard   B / Back: cancel":"D-pad: rows / value   L/R: page   A: select   B: resume");
}
static void in_game_menu(void) {
    menu_state m={.confirm=-1,.capture=-1};
    maple_pad_t prev=sample_physical_pad();
    overlay_chord_t close_chord={1};
    touch_modal_clear(); hw_host_pause(1); aica_modal_pause(1);
    if(audio) SDL_PauseAudioDevice(audio,1);
    int first=1;
    while(!m.done) {
        SDL_Event e;
        int acted=0;
        while(SDL_PollEvent(&e)) {
            if(e.type==SDL_QUIT) exit(0);
            if((e.type==SDL_KEYDOWN||e.type==SDL_KEYUP)&&overlay_exit_event(&exit_key_held,exit_key_bit(e.key.keysym.sym),e.type==SDL_KEYDOWN,e.key.repeat,1)) { overlay_back(&m); acted=1; }
            else if(m.capture>=0&&e.type==SDL_KEYDOWN&&!e.key.repeat) {
                if(e.key.keysym.sym!=SDLK_AC_BACK&&key_row_set(m.capture,&e)>0) { m.capture=-1; overlay_save_status(m.status,sizeof m.status,R_KEYS); }
                else snprintf(m.status,sizeof m.status,"Reserved key - choose another or Back");
                acted=1;
            }
            if(e.type==SDL_CONTROLLERDEVICEADDED&&!pad) { pad=SDL_GameControllerOpen(e.cdevice.which);controller_touch_update(); }
            if(e.type==SDL_CONTROLLERDEVICEREMOVED&&pad&&e.cdevice.which==SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))) { SDL_GameControllerClose(pad);pad=NULL;controller_touch_update(); }
            int hit=-1; float x=0;
            if(e.type==SDL_FINGERDOWN) { x=e.tfinger.x;hit=os_row_hit(x,e.tfinger.y,os_pages[m.page].count); }
            else if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT&&e.button.which!=SDL_TOUCH_MOUSEID) { int w,h;SDL_GetWindowSize(win,&w,&h); if(w>0&&h>0){x=(float)e.button.x/w;hit=os_row_hit(x,(float)e.button.y/h,os_pages[m.page].count);} }
            if(!m.done&&hit!=-1) {
                if(hit==OS_RESUME) overlay_back(&m);
                else if(m.capture<0) {
                    if(hit==OS_PREV) overlay_page(&m,-1);
                    else if(hit==OS_NEXT) overlay_page(&m,1);
                    else if(hit>=0){m.selected=hit;overlay_select(&m,x<.22f?-1:1,1);first=1;}
                }
                acted=1;
            }
            if(m.done)break;
        }
        maple_pad_t p=sample_physical_pad();
        uint16_t edge=p.buttons&~prev.buttons;
        int lrise=p.ltrig>=OVERLAY_TRIGGER_ON&&prev.ltrig<OVERLAY_TRIGGER_ON;
        int rrise=p.rtrig>=OVERLAY_TRIGGER_ON&&prev.rtrig<OVERLAY_TRIGGER_ON;
        prev=p;
        if(overlay_chord_step(&close_chord,&p)) { overlay_back(&m); acted=1; }
        if(!m.done&&!acted) {
            if(edge&MAPLE_B) overlay_back(&m);
            else if(m.capture<0) {
                if(!close_chord.latched) { if(lrise)overlay_page(&m,-1);else if(rrise)overlay_page(&m,1); }
                int n=os_pages[m.page].count;
                if(edge&MAPLE_UP){m.selected=os_move(m.selected,-1,n);m.confirm=-1;m.status[0]=0;}
                if(edge&MAPLE_DOWN){m.selected=os_move(m.selected,1,n);m.confirm=-1;m.status[0]=0;}
                if(edge&(MAPLE_LEFT|MAPLE_RIGHT|MAPLE_A)) { overlay_select(&m,(edge&MAPLE_LEFT)?-1:1,(edge&MAPLE_A)!=0);first=1;prev=sample_physical_pad(); }
            }
        }
        if(!m.done) {
            int w,h,ow,oh,dirty;SDL_GL_GetDrawableSize(win,&w,&h);
            if(w>0&&h>0) {
                touch_set_size(w,h);os_view_t v;overlay_view(&m,&v);
                const uint8_t *img=touch_settings_image(&ow,&oh,&dirty,&v);
                render_gl_present(w,h);render_gl_overlay(img,ow,oh,first||dirty,w,h);
                SDL_GL_SwapWindow(win);first=0;
            }
            SDL_Delay(16);
        }
    }
    touch_modal_clear();draw_resumed_frame();
    overlay_resume_block=overlay_filter_motion=1;
    hw_host_pause(0);aica_modal_pause(0);
    perf_pause();
    if(audio)SDL_PauseAudioDevice(audio,0);
}

void platform_vblank(void) {
    audio_pump();
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT || ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) &&
            overlay_exit_event(&exit_key_held,exit_key_bit(e.key.keysym.sym),e.type == SDL_KEYDOWN,e.key.repeat,0))) {
            fprintf(stderr, "[exit] %s\n", e.type == SDL_QUIT ? "window closed" : "Escape or Back pressed");
            exit(0);
        }
        if (e.type == SDL_APP_DIDENTERFOREGROUND || e.type == SDL_RENDER_DEVICE_RESET ||
            (e.type == SDL_WINDOWEVENT && (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED || e.window.event == SDL_WINDOWEVENT_RESTORED))) swap_setup = 5;
        if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F11) {
            Uint32 fs = SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP;
            SDL_SetWindowFullscreen(win, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
            cfg.fullscreen = !fs; cfg_save();
            show_setting(cfg.fullscreen ? "fullscreen" : "windowed");
        }
        if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F10) {
            /* auto -> 1x -> 2x -> 3x -> 4x -> auto */
            cfg.render_mode = cfg.render_mode < 0 ? 0 : cfg.render_mode >= 4 ? 0 : cfg.render_mode + 1;
            cfg_save();
            resize_pending = 1;
        }
        if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F9) {
            cfg.stretch = !cfg.stretch; render_gl_set_stretch(cfg.stretch); cfg_save();
            resize_pending = 1;
            show_setting(cfg.stretch ? "aspect: stretch" : "aspect: 4:3");
        }
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED && !cfg.fullscreen &&
            !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP)) {
            int ww, wh; SDL_GetWindowSize(win, &ww, &wh);
            if (ww >= 320 && wh >= 240 && (ww != cfg.win_w || wh != cfg.win_h)) { cfg.win_w = ww; cfg.win_h = wh; cfg_dirty = 1; }
        }
        if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F8) {   /* save the models on screen (captures/) */
            extern int render_gl_capture_pending; render_gl_capture_pending = 1;
        }
        if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F12) {
            int png_write(const char *path, const uint8_t *rgba, int w, int h, int bottom_up);
            static int shot; int w, h; render_gl_read(NULL, &w, &h);
            uint8_t *buf = malloc((size_t)w * h * 4); render_gl_read(buf, &w, &h);
            char p[64]; snprintf(p, sizeof p, "screenshot_%03d.png", ++shot);
            png_write(p, buf, w, h, 1); free(buf);
            fprintf(stderr, "[sdl] saved %s\n", p);
        }
        if (e.type == SDL_CONTROLLERDEVICEADDED && !pad) { pad = SDL_GameControllerOpen(e.cdevice.which); controller_touch_update(); }
        if (e.type == SDL_CONTROLLERDEVICEREMOVED && pad && e.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))) { SDL_GameControllerClose(pad); pad = NULL; controller_touch_update(); }
        if (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERUP ||
            (e.type == SDL_FINGERMOTION && (!overlay_filter_motion || touch_finger_known((int64_t)e.tfinger.fingerId))))
            touch_finger((int64_t)e.tfinger.fingerId, e.type != SDL_FINGERUP, e.tfinger.x, e.tfinger.y);
        if ((e.type == SDL_KEYDOWN && !e.key.repeat) || e.type == SDL_CONTROLLERBUTTONDOWN) touch_physical_input();
    }
    maple_pad_t p = sample_physical_pad();
    {   static int sim; float sx, sy;      /* test: DC_TOUCH_SIM=x,y holds one finger there (0..1 of the window) */
        if (!sim && getenv("DC_TOUCH_SIM") && sscanf(getenv("DC_TOUCH_SIM"), "%f,%f", &sx, &sy) == 2) { touch_finger(-1, 1, sx, sy); sim = 1; } }
    p.buttons |= touch_buttons(&p.ltrig, &p.rtrig);
    { uint8_t jx, jy; if (touch_stick(&jx, &jy)) { p.joyx = jx; p.joyy = jy; } }
    extern int render_frame3d;
    if (!getenv("DC_INPUT")) {
        if (!overlay_resume_block && (have_frame || presented_once) && overlay_chord_step(&overlay_chord,&p)) {
            maple_pad = (maple_pad_t){0,0,0,128,128};
            in_game_menu();
            p = (maple_pad_t){0,0,0,128,128};
        } else if (overlay_resume_block) {
            if (!p.buttons && p.ltrig <= OVERLAY_TRIGGER_OFF && p.rtrig <= OVERLAY_TRIGGER_OFF) {
                overlay_resume_block = 0; overlay_chord.latched = 0;
            }
            p = (maple_pad_t){0,0,0,128,128};
        }
        maple_pad = p;
    }
    if (cfg_dirty && !(SDL_GetMouseState(NULL, NULL) & SDL_BUTTON_LMASK)) { cfg_dirty = 0; cfg_save(); }   /* window resized: remember the size */
    if (have_frame) {
        int w, h; SDL_GL_GetDrawableSize(win, &w, &h);
        if (!getenv("DC_SCALE")) {
            int vw, vh;
            if (cfg.render_mode > 0) { vw = 640 * cfg.render_mode; vh = 480 * cfg.render_mode; }
            else if (cfg.render_mode < 0) { vw = cfg.render_w; vh = cfg.render_h; }
            else if (cfg.stretch) { vw = w; vh = h; }   /* auto: the screen's own pixels */
            else { vw = w; vh = w * 3 / 4; if (vh > h) { vh = h; vw = h * 4 / 3; } }
            render_gl_resize(vw, vh);
            if (resize_pending) {
                resize_pending = 0;
                char m[64];
                if (cfg.render_mode > 0) snprintf(m, sizeof m, "render %dx (%dx%d)", cfg.render_mode, vw, vh);
                else if (cfg.render_mode < 0) snprintf(m, sizeof m, "render %dx%d", vw, vh);
                else snprintf(m, sizeof m, "render auto (%dx%d)", vw, vh);
                show_setting(m);
            }
        }
        uint64_t show_t = perf_now();
        render_gl_present(w, h);
        {   int ow, oh, dirty; touch_set_size(w, h);
            const uint8_t *ov = touch_image(&ow, &oh, &dirty);
            render_gl_overlay(ov, ow, oh, dirty, w, h);
            /* test: DC_WINSHOT=N saves the window as shown (overlay included) every Nth frame, winshot_<field>.png */
            static int shown_frames, every = -1; if (every < 0) every = getenv("DC_WINSHOT") ? atoi(getenv("DC_WINSHOT")) : 0;
            if (every > 0 && ++shown_frames % every == 0) {
                int png_write(const char *path, const uint8_t *rgba, int w, int h, int bottom_up);
                uint64_t dc_frame_count(void);
                uint8_t *buf = malloc((size_t)w * h * 4);
                if (buf) { char nm[64]; snprintf(nm, sizeof nm, "winshot_%06llu.png", (unsigned long long)dc_frame_count());
                    if (getenv("DC_HIDDEN")) { int fw, fh; render_gl_read(NULL, &fw, &fh); uint8_t *b2 = realloc(buf, (size_t)fw * fh * 4);
                        if (b2) { buf = b2; render_gl_read(buf, &fw, &fh); png_write(nm, buf, fw, fh, 1); } }   /* the game's picture (no overlay) */
                    else { render_gl_read_window(buf, w, h); png_write(nm, buf, w, h, 1); }
                    free(buf); }
            } }
        /* A new Android surface (after the launcher, or coming back to the app) starts out waiting
         * for the screen at every handover, which took up to 8 ms from the game: turn that off again. */
        if (swap_setup > 0) { swap_setup--; if (SDL_GL_SetSwapInterval(0) != 0) fprintf(stderr, "[sdl] swap interval: %s\n", SDL_GetError()); }
        uint64_t swap_t = perf_now();
        SDL_GL_SwapWindow(win);
        perf_add(PERF_SWAP, swap_t); perf_add(PERF_SHOW, show_t);
        {   int fw, fh; render_gl_read(NULL, &fw, &fh); perf_shown(fw, fh); }
        have_frame = 0; presented_once = 1;
    }
}
void platform_shutdown(void) { if (ctx) SDL_GL_DeleteContext(ctx); if (win) SDL_DestroyWindow(win); SDL_Quit(); }
