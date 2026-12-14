#include "controls.h"
#include "../../port/third_party/tomlc17/tomlc17.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const action_names[ACTION_COUNT] = {
    "Move forward", "Move backward", "Strafe left", "Strafe right", "Jump", "Action / pick up",
    "Fire", "Return to menu", "Demo guide"
};
static const char *const keys[ACTION_COUNT] = {
    "move_forward", "move_backward", "strafe_left", "strafe_right", "jump", "action", "fire", "pause", "guide"
};
static const char *const mouse[] = {"", "Mouse Left", "Mouse Middle", "Mouse Right", "Mouse 4", "Mouse 5"};
struct preferences prefs;
static struct preferences base;
static char overrides[4096];
static bool initialized;

const char *binding_name(int code)
{
    if (code == WHEEL_UP) return "Wheel Up";
    if (code == WHEEL_DOWN) return "Wheel Down";
    if (code == WHEEL) return "Wheel";
    if (code > BIND_MOUSE && code <= BIND_MOUSE+5) return mouse[code-BIND_MOUSE];
    return code > 0 && code < SDL_SCANCODE_COUNT ? SDL_GetScancodeName((SDL_Scancode)code) : "";
}

int binding_code(const SDL_Event *event)
{
    if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat) return event->key.scancode;
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.button <= 5)
        return BIND_MOUSE+event->button.button;
    if (event->type == SDL_EVENT_MOUSE_WHEEL && event->wheel.y != 0)
        return event->wheel.y > 0 ? WHEEL_UP : WHEEL_DOWN;
    return 0;
}

static int parse_key(char *text)
{
    while (*text == ' ') text++;
    size_t n = strlen(text);
    while (n && text[n-1] == ' ') text[--n] = 0;
    if (!n) return 0;
    for (int i=BIND_MOUSE+1; i<=WHEEL; i++)
        if (!SDL_strcasecmp(text,binding_name(i))) return i;
    return SDL_GetScancodeFromName(text);
}

static float setting(toml_datum_t table, const char *path, const char *env, float fallback, float max)
{
    toml_datum_t d = toml_seek(table,path);
    double value = d.type == TOML_FP64 ? d.u.fp64 : d.type == TOML_INT64 ? (double)d.u.int64 : fallback;
    const char *s = env ? getenv(env) : NULL;
    if (s && *s) {
        char *end;
        double v = strtod(s,&end);
        if (!*end) value = v;
    }
    return isfinite(value) && value >= 0 && value <= max ? (float)value : fallback;
}

static void apply(toml_datum_t table, bool environment)
{
    for (int i=0; i<ACTION_COUNT; i++) {
        char path[80], name[80], text[128];
        snprintf(path,sizeof(path),"controls.%s",keys[i]);
        snprintf(name,sizeof(name),"HALO_KEY_%s",keys[i]);
        toml_datum_t d = toml_seek(table,path);
        const char *s = environment ? getenv(SDL_strupr(name)) : NULL;
        if (!s && d.type == TOML_STRING) s = d.u.s;
        if (!s || SDL_strlcpy(text,s,sizeof(text)) >= sizeof(text)) continue;
        char *second = strchr(text,',');
        if (second) *second++ = 0;
        prefs.bind[i][0] = parse_key(text);
        prefs.bind[i][1] = second ? parse_key(second) : 0;
    }
    prefs.sensitivity = setting(table,"input.mouse_sensitivity",environment ? "HALO_MOUSE_SENSITIVITY" : NULL,prefs.sensitivity,100);
    if (!prefs.sensitivity) prefs.sensitivity = 1;
    prefs.vertical = setting(table,"input.mouse_vertical_sensitivity",environment ? "HALO_MOUSE_VERTICAL_SENSITIVITY" : NULL,prefs.vertical,100);
    prefs.volume = setting(table,"audio.volume",environment ? "HALO_VOLUME" : NULL,prefs.volume,1);
    prefs.music = setting(table,"audio.music_volume",environment ? "HALO_MUSIC_VOLUME" : NULL,prefs.music,1);
    prefs.effects = setting(table,"audio.effects_volume",environment ? "HALO_EFFECTS_VOLUME" : NULL,prefs.effects,1);
    toml_datum_t invert = toml_seek(table,"input.invert_mouse");
    if (invert.type == TOML_BOOLEAN) prefs.invert = invert.u.boolean;
    const char *override = environment ? getenv("HALO_MOUSE_INVERT") : NULL;
    if (override) prefs.invert = *override && strcmp(override,"0") && SDL_strcasecmp(override,"false");
}

static void read_config(const char *path)
{
    FILE *file = fopen(path,"rb");
    if (!file) return;
    toml_result_t config = toml_parse_file(file);
    fclose(file);
    if (config.ok) apply(config.toptab,false);
    else fprintf(stderr,"Could not parse %s: %s\n",path,config.errmsg);
    toml_free(config);
}

void controls_load(void)
{
    if (initialized) return;
    initialized = true;
    prefs = (struct preferences){.sensitivity=1,.volume=1,.music=1,.effects=1,
        .bind={{SDL_SCANCODE_W},{SDL_SCANCODE_S},{SDL_SCANCODE_A},{SDL_SCANCODE_D},
               {SDL_SCANCODE_SPACE},{SDL_SCANCODE_E},{BIND_MOUSE+SDL_BUTTON_LEFT},{SDL_SCANCODE_ESCAPE},{SDL_SCANCODE_G}}};
    const char *root = getenv("HALO_SAVE_ROOT"), *home = getenv("HOME");
    char path[4096];
    if (!root || !*root) {
#ifdef CHUPA_METAL
        snprintf(path,sizeof(path),"%s/Library/Application Support/ChupathingyCE",home ? home : ".");
#else
        const char *xdg = getenv("XDG_DATA_HOME");
        if (xdg && *xdg) snprintf(path,sizeof(path),"%s/chupathingyce",xdg);
        else snprintf(path,sizeof(path),"%s/.local/share/chupathingyce",home ? home : ".");
#endif
        root = path;
    }
    char file[4096];
    if (strlen(root)+32 < sizeof(file)) {
        snprintf(file,sizeof(file),"%s/config.toml",root);
        read_config(file);
        base = prefs;
        snprintf(overrides,sizeof(overrides),"%s/chupa-viewer.toml",root);
        read_config(overrides);
    }
    apply((toml_datum_t){0},true);
}

/* Only store differences. Never rewrite the port's original config.toml. */
bool controls_save(void)
{
    char temp[4120];
    if (!*overrides) return false;
    snprintf(temp,sizeof(temp),"%s.tmp",overrides);
    FILE *file = fopen(temp,"wb");
    if (!file) return false;
    fprintf(file,"[controls]\n");
    for (int i=0; i<ACTION_COUNT; i++) {
        if (!memcmp(base.bind[i],prefs.bind[i],sizeof(prefs.bind[i]))) continue;
        fprintf(file,"%s = \"",keys[i]);
        for (int slot=0; slot<2; slot++) {
            if (slot) fputs(", ",file);
            const char *key = binding_name(prefs.bind[i][slot]);
            for (; *key; key++) {
                if (*key == '\\' || *key == '"') fputc('\\',file);
                fputc(*key,file);
            }
        }
        fprintf(file,"\"\n");
    }
    fprintf(file,"\n[input]\n");
    if (prefs.sensitivity != base.sensitivity) fprintf(file,"mouse_sensitivity = %.5f\n",prefs.sensitivity);
    if (prefs.vertical != base.vertical) fprintf(file,"mouse_vertical_sensitivity = %.5f\n",prefs.vertical);
    if (prefs.invert != base.invert) fprintf(file,"invert_mouse = %s\n",prefs.invert ? "true" : "false");
    fprintf(file,"\n[audio]\n");
    if (prefs.volume != base.volume) fprintf(file,"volume = %.5f\n",prefs.volume);
    if (prefs.music != base.music) fprintf(file,"music_volume = %.5f\n",prefs.music);
    if (prefs.effects != base.effects) fprintf(file,"effects_volume = %.5f\n",prefs.effects);
    bool ok = !ferror(file);
    if (fclose(file) || !ok || rename(temp,overrides)) { remove(temp); return false; }
    return true;
}

struct chupa_host_input controls_poll(double *yaw, double *pitch, bool *closed)
{
    SDL_Event event;
    bool down[WHEEL+1] = {0};
    for (int i=0; i<256 && SDL_PollEvent(&event); i++) {
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) *closed = true;
        int code = binding_code(&event);
        if (code > 0 && code <= WHEEL) down[code] = true;
    }
    int count;
    const bool *keyboard = SDL_GetKeyboardState(&count);
    for (int i=1; i<count && i<SDL_SCANCODE_COUNT; i++) down[i] |= keyboard[i];
    float dx, dy;
    SDL_MouseButtonFlags buttons = SDL_GetRelativeMouseState(&dx,&dy);
    for (int i=1; i<=5; i++) down[BIND_MOUSE+i] |= (buttons & SDL_BUTTON_MASK(i)) != 0;
    down[WHEEL] = down[WHEEL_UP] || down[WHEEL_DOWN];
    bool held[ACTION_COUNT];
    for (int i=0; i<ACTION_COUNT; i++) held[i] = down[prefs.bind[i][0]] || down[prefs.bind[i][1]];
    *yaw -= dx*.0022*prefs.sensitivity;
    *pitch = fmax(-1.5,fmin(1.5,*pitch+(prefs.invert ? dy : -dy)*.0022*(prefs.vertical > 0 ? prefs.vertical : prefs.sensitivity)));
    return (struct chupa_host_input){.x=held[RIGHT]-held[LEFT],.y=held[BACKWARD]-held[FORWARD],
        .rise=down[SDL_SCANCODE_E]-down[SDL_SCANCODE_Q],
        .jump=held[JUMP],.fire=held[FIRE],.interact=held[ACTION],.guide=held[GUIDE],.quit=held[PAUSE] || *closed};
}
