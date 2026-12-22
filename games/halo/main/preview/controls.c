#include "controls.h"
#include "../../../../port/linux/src/halo_controls.h"
#include "../../../../port/third_party/tomlc17/tomlc17.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const struct halo_control_definition actions[NUMBER_OF_HALO_KEYBOARD_ACTIONS];

const char *action_label(int i) { return actions[i].label; }

struct preferences prefs;
static struct preferences base;
static char overrides[4096];
static bool initialized;

void controls_restore(void)
{
    prefs = base;
}

const char *binding_name(int code)
{
    static char names[INPUT_WHEEL_DOWN+1][64];
    if (code < 0 || code > INPUT_WHEEL_DOWN) return "";
    if (!names[code][0]) halo_binding_name(code,names[code],sizeof(names[code]));
    return names[code];
}

int binding_code(const SDL_Event *event)
{
    if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat) return event->key.scancode;
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.button < PLATFORM_MOUSE_BUTTON_COUNT)
        return INPUT_MOUSE+event->button.button;
    if (event->type == SDL_EVENT_MOUSE_WHEEL && event->wheel.y != 0)
        return event->wheel.y > 0 ? INPUT_WHEEL_UP : INPUT_WHEEL_DOWN;
    return 0;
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
        char path[80], name[80];
        snprintf(path,sizeof(path),"controls.%s",actions[i].setting);
        snprintf(name,sizeof(name),"HALO_KEY_%s",actions[i].setting);
        toml_datum_t d = toml_seek(table,path);
        const char *s = environment ? getenv(SDL_strupr(name)) : NULL;
        if (!s && d.type == TOML_STRING) s = d.u.s;
        if (!s) continue;
        halo_binding_read(s,prefs.bind[i],path,NULL);
        /* The port treats comma-separated names as a compact list. Keep an
         * explicitly empty primary slot in the viewer's two-column editor. */
        if (s[0] == ',' && prefs.bind[i][1] < 0) {
            prefs.bind[i][1] = prefs.bind[i][0];
            prefs.bind[i][0] = -1;
        }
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
    prefs = (struct preferences){.sensitivity=1,.volume=1,.music=1,.effects=1};
    for (int i=0; i<ACTION_COUNT; i++)
        halo_binding_read(actions[i].initial,prefs.bind[i],actions[i].setting,NULL);
    base = prefs;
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
    char temp[sizeof(overrides)+8];
    if (!*overrides) return false;
    snprintf(temp,sizeof(temp),"%s.tmp",overrides);
    FILE *file = fopen(temp,"wb");
    if (!file) return false;
    fprintf(file,"[controls]\n");
    for (int i=0; i<ACTION_COUNT; i++) {
        if (!memcmp(base.bind[i],prefs.bind[i],sizeof(prefs.bind[i]))) continue;
        fprintf(file,"%s = \"",actions[i].setting);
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
    unsigned char keys[SDL_SCANCODE_COUNT] = {0}, mouse[PLATFORM_MOUSE_BUTTON_COUNT] = {0};
    int wheel = 0;
    for (int i=0; i<256 && SDL_PollEvent(&event); i++) {
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) *closed = true;
        int code = binding_code(&event);
        if (code > 0 && code < INPUT_MOUSE) keys[code] = 1;
        else if (code >= INPUT_MOUSE && code < INPUT_WHEEL) mouse[code-INPUT_MOUSE] = 1;
        else if (code == INPUT_WHEEL_UP || code == INPUT_WHEEL_DOWN) wheel = code == INPUT_WHEEL_UP ? 1 : -1;
    }
    int count;
    const bool *keyboard = SDL_GetKeyboardState(&count);
    for (int i=1; i<count && i<SDL_SCANCODE_COUNT; i++) keys[i] |= keyboard[i];
    float dx, dy, turn = 0, tilt = 0;
    SDL_MouseButtonFlags buttons = SDL_GetRelativeMouseState(&dx,&dy);
    for (int i=1; i<PLATFORM_MOUSE_BUTTON_COUNT; i++) mouse[i] |= (buttons & SDL_BUTTON_MASK(i)) != 0;
    unsigned long held = halo_binding_actions(keys,mouse,wheel != 0,wheel,0,prefs.bind);
    halo_mouse_delta(dx,dy,prefs.sensitivity,prefs.vertical > 0 ? prefs.vertical : prefs.sensitivity,
                     prefs.invert,&turn,&tilt);
    *yaw += turn;
    *pitch = fmax(-1.5,fmin(1.5,*pitch+tilt));
#define HELD(name) ((held & (1UL << HALO_KEYBOARD_##name)) != 0)
    return (struct chupa_host_input){.x=HELD(STRAFE_RIGHT)-HELD(STRAFE_LEFT),
        .y=HELD(MOVE_BACKWARD)-HELD(MOVE_FORWARD),.rise=keys[SDL_SCANCODE_E]-keys[SDL_SCANCODE_Q],
        .jump=HELD(JUMP),.fire=HELD(FIRE),.interact=HELD(ACTION),.walk=HELD(WALK),
        .guide=keys[SDL_SCANCODE_F9],.quit=HELD(PAUSE) || *closed};
#undef HELD
}
