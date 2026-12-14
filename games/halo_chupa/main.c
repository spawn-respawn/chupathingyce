/* Native converted-content front end. No legacy cache or simulation required. */
#include "controls.h"
#include "sound.h"
#include "../room_demo/world.h"
#include "../../port/linux/src/halo_controls.h"
#include <stb_image.h>
#include <math.h>
#include <stdlib.h>

enum screen { HOME, MULTIPLAYER, MAPS, SETTINGS, CONTROLS, MOUSE, AUDIO, PROFILE, CAMPAIGN, QUIT };
enum result { WAIT, START, EXIT_APP, ERROR_APP };
struct menu {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *space, *logo, *buttons, *font;
    unsigned char widths[96];
    enum screen page;
    int row, slot;
    bool capture, dirty, audio, from_profile;
    const char *message;
};
static const char *const headings[] = {"", "MULTIPLAYER", "SELECT MAP", "SETTINGS", "CONTROLS SETUP",
    "MOUSE SETTINGS", "AUDIO SETTINGS", "PLAYER PROFILE", "CAMPAIGN", "QUIT CHUPA?"};
static const int counts[] = {5, 2, 2, 5, ACTION_COUNT+1, 4, 4, 2, 1, 2};
static const char *const labels[][5] = {
    [MULTIPLAYER]={"LOCAL GAME", "BACK"}, [MAPS]={"BLOOD GULCH", "BACK"},
    [SETTINGS]={"CONTROLS SETUP", "MOUSE SETTINGS", "AUDIO SETTINGS", "RESTORE PORT SETTINGS", "BACK"},
    [MOUSE]={"MOUSE SENSITIVITY", "VERTICAL SENSITIVITY", "INVERT MOUSE", "BACK"},
    [AUDIO]={"MASTER VOLUME", "MUSIC VOLUME", "EFFECTS VOLUME", "BACK"},
    [PROFILE]={"EDIT CONTROLS", "BACK"}, [CAMPAIGN]={"BACK"}, [QUIT]={"NO", "YES"}
};

static void *asset(const char *root, const char *name, size_t *size)
{
    char path[4096];
    int n = snprintf(path,sizeof(path),"%s/frontend/%s",root,name);
    return n > 0 && (size_t)n < sizeof(path) ? SDL_LoadFile(path,size) : NULL;
}

static SDL_Texture *texture(struct menu *m, const char *root, const char *name)
{
    size_t size = 0;
    void *bytes = asset(root,name,&size);
    int width, height, channels;
    unsigned char *rgba = bytes && size <= 16*1024*1024 ?
        stbi_load_from_memory(bytes,(int)size,&width,&height,&channels,4) : NULL;
    SDL_free(bytes);
    if (!rgba) return NULL;
    SDL_Surface *surface = SDL_CreateSurfaceFrom(width,height,SDL_PIXELFORMAT_RGBA32,rgba,width*4);
    SDL_Texture *result = surface ? SDL_CreateTextureFromSurface(m->renderer,surface) : NULL;
    if (surface) SDL_DestroySurface(surface);
    stbi_image_free(rgba);
    return result;
}

static bool open_menu(struct menu *m, const char *root, bool smoke)
{
    if (!SDL_Init(SDL_INIT_VIDEO) || !SDL_CreateWindowAndRenderer("Chupa | Halo",1280,720,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (smoke ? SDL_WINDOW_HIDDEN : 0),
        &m->window,&m->renderer)) return false;
    if (!SDL_SetRenderLogicalPresentation(m->renderer,1280,720,SDL_LOGICAL_PRESENTATION_LETTERBOX)) return false;
    SDL_SetRenderVSync(m->renderer,1);
    SDL_SetRenderDrawBlendMode(m->renderer,SDL_BLENDMODE_BLEND);
    controls_load();
    m->space = texture(m,root,"space.png");
    m->logo = texture(m,root,"logo.png");
    m->buttons = texture(m,root,"buttons.png");
    m->font = texture(m,root,"text.png");
    size_t size = 0;
    void *widths = asset(root,"widths.bin",&size);
    if (widths && size == sizeof(m->widths)) memcpy(m->widths,widths,size);
    SDL_free(widths);
    if (!m->space || !m->logo || !m->buttons || !m->font || size != sizeof(m->widths)) {
        fprintf(stderr,"Missing converted menu art under %s/frontend. Run tools/halo_frontend.py.\n",root);
        return false;
    }
    m->audio = sound_open(root,true);
    return true;
}

static void close_menu(struct menu *m)
{
    sound_close();
    if (m->renderer) SDL_DestroyRenderer(m->renderer);
    if (m->window) SDL_DestroyWindow(m->window);
    SDL_Quit();
}

static void text(struct menu *m, const char *s, float center, float y, float scale, bool glow)
{
    float width = 0;
    for (const char *p=s; *p; p++) if (*p >= 32 && *p < 127) width += m->widths[*p-32];
    float x = center-width*scale*.5f;
    SDL_SetTextureColorMod(m->font,glow ? 255 : 123,glow ? 255 : 190,255);
    for (; *s; s++) {
        if (*s < 32 || *s >= 127) continue;
        int i = *s-32;
        SDL_FRect src = {(i%16)*56.f,(i/16)*64.f,56,64};
        SDL_FRect dst = {x-3*scale,y-32*scale,56*scale,64*scale};
        SDL_RenderTexture(m->renderer,m->font,&src,&dst);
        x += m->widths[i]*scale;
    }
}

static int top(const struct menu *m)
{
    if (m->page == HOME) return 294;
    if (m->page == CONTROLS) return 179;
    return 330-(counts[m->page]-1)*30;
}

static int first(const struct menu *m)
{
    return m->page == CONTROLS ? m->row/9*9 : 0;
}

static void draw_row(struct menu *m, int row, float y)
{
    bool focus = row == m->row;
    if (m->page == HOME) {
        SDL_FRect src = {focus ? 512 : 0,row*128.f,512,128};
        SDL_FRect dst = {462,y-42,356,89};
        SDL_RenderTexture(m->renderer,m->buttons,&src,&dst);
        return;
    }
    if (focus) {
        SDL_SetRenderDrawColor(m->renderer,26,100,179,120);
        SDL_RenderFillRect(m->renderer,&(SDL_FRect){214,y-21,852,44});
        SDL_SetRenderDrawColor(m->renderer,136,208,255,255);
        SDL_RenderLine(m->renderer,214,y+23,1066,y+23);
    }
    if (m->page == CONTROLS) {
        if (row == ACTION_COUNT) text(m,"BACK",640,y,.72f,focus);
        else {
            text(m,action_label(row),420,y,.58f,focus);
            for (int slot=0; slot<2; slot++) {
                bool selected = focus && slot == m->slot;
                const char *name = binding_name(prefs.bind[row][slot]);
                if (selected && m->capture) name = "PRESS KEY";
                text(m,*name ? name : "-",730+220*slot,y,.6f,selected);
            }
        }
    } else if ((m->page == MOUSE || m->page == AUDIO) && row < 3) {
        char value[32];
        if (m->page == AUDIO) {
            float v[] = {prefs.volume,prefs.music,prefs.effects};
            snprintf(value,sizeof(value),"<  %.0f%%  >",100*v[row]);
        } else if (row == 2) snprintf(value,sizeof(value),"<  %s  >",prefs.invert ? "ON" : "OFF");
        else if (row == 1 && prefs.vertical == 0) snprintf(value,sizeof(value),"<  SAME  >");
        else snprintf(value,sizeof(value),"<  %.2f  >",row ? prefs.vertical : prefs.sensitivity);
        text(m,labels[m->page][row],465,y,.68f,focus);
        text(m,value,872,y,.7f,focus);
    } else text(m,labels[m->page][row],640,y,.78f,focus);
}

static bool draw_menu(struct menu *m, const char *capture)
{
    SDL_SetRenderDrawColor(m->renderer,0,0,0,255);
    SDL_RenderClear(m->renderer);
    SDL_RenderTexture(m->renderer,m->space,NULL,NULL);
    if (m->page == HOME) {
        /* The Xbox logo occupies the first 640 columns of its padded 1024-wide bitmap. */
        SDL_RenderTexture(m->renderer,m->logo,&(SDL_FRect){0,0,640,256},&(SDL_FRect){315,7,650,260});
    } else {
        SDL_SetRenderDrawColor(m->renderer,0,9,25,168);
        SDL_RenderFillRect(m->renderer,&(SDL_FRect){180,45,920,578});
        text(m,headings[m->page],640,95,1.08f,true);
        if (m->page == CONTROLS) text(m,"ACTION                                      PRIMARY                  SECONDARY",640,139,.46f,false);
        if (m->page == CAMPAIGN) text(m,"NO CAMPAIGN LEVELS CONVERTED",640,234,.68f,false);
        if (m->page == PROFILE) text(m,"LOCAL PLAYER",640,211,.68f,false);
        if (m->page == MAPS) text(m,"STANDALONE  /  LOCAL PRACTICE",640,213,.56f,false);
    }
    for (int i=first(m); i<counts[m->page] && i<first(m)+9; i++)
        draw_row(m,i,top(m)+(i-first(m))*(m->page == CONTROLS ? 48 : 60));
    const char *hint = "ARROWS   NAVIGATE          ENTER   SELECT          ESC   BACK";
    if (m->page == CONTROLS) hint = m->capture ? "PRESS A KEY OR MOUSE BUTTON       ESC   CANCEL" :
        "LEFT / RIGHT   SLOT       ENTER   BIND       DELETE   CLEAR       ESC   BACK";
    if (m->page == AUDIO || m->page == MOUSE) hint = "LEFT / RIGHT   ADJUST          ESC   BACK";
    text(m,m->message ? m->message : hint,640,666,.52f,true);
    if (!m->audio) text(m,"AUDIO UNAVAILABLE",640,696,.46f,false);
    if (capture) {
        SDL_Surface *image = SDL_RenderReadPixels(m->renderer,NULL);
        bool ok = image && SDL_SaveBMP(image,capture);
        if (image) SDL_DestroySurface(image);
        if (!ok) return false;
    }
    return SDL_RenderPresent(m->renderer);
}

static void page(struct menu *m, enum screen screen, int row)
{
    m->page = screen;
    m->row = row;
    m->slot = 0;
    m->capture = false;
    m->message = NULL;
}

static void back(struct menu *m)
{
    static const enum screen parent[] = {QUIT,HOME,MULTIPLAYER,HOME,SETTINGS,SETTINGS,SETTINGS,HOME,HOME,HOME};
    static const int selection[] = {0,1,0,3,0,1,2,2,0,4};
    if (m->dirty) {
        if (!controls_save()) { m->message = "COULD NOT SAVE SETTINGS"; sound_play(MENU_ERROR); return; }
        m->dirty = false;
    }
    sound_play(MENU_BACK);
    if (m->page == CONTROLS && m->from_profile) page(m,PROFILE,0);
    else page(m,parent[m->page],selection[m->page]);
}

static void adjust(struct menu *m, int direction)
{
    if (m->page == CONTROLS) m->slot ^= 1;
    else if ((m->page == MOUSE || m->page == AUDIO) && m->row < 3) {
        if (m->page == MOUSE && m->row == 2) prefs.invert = !prefs.invert;
        else {
            float *options[] = {&prefs.volume,&prefs.music,&prefs.effects,&prefs.sensitivity,&prefs.vertical};
            bool mouse = m->page == MOUSE;
            float *value = options[m->row+(mouse ? 3 : 0)];
            *value = fminf(mouse ? 10 : 1,fmaxf(mouse && !m->row ? .1f : 0,*value+direction*(mouse ? .1f : .05f)));
        }
        m->dirty = true;
        sound_update();
    } else return;
    sound_play(MENU_CURSOR);
}

static enum result choose(struct menu *m)
{
    if (m->page != HOME && m->page != QUIT && m->row == counts[m->page]-1) {
        back(m);
        return WAIT;
    }
    sound_play(MENU_ACCEPT);
    switch (m->page) {
    case HOME: {
        const enum screen next[] = {CAMPAIGN,MULTIPLAYER,PROFILE,SETTINGS,QUIT};
        page(m,next[m->row],0);
        break;
    }
    case MULTIPLAYER: page(m,MAPS,0); break;
    case MAPS: return START;
    case PROFILE: m->from_profile = true; page(m,CONTROLS,0); break;
    case SETTINGS:
        m->from_profile = false;
        if (m->row == 3) { controls_restore(); m->dirty = true; m->message = "PORT SETTINGS RESTORED"; }
        else page(m,m->row == 0 ? CONTROLS : m->row == 1 ? MOUSE : AUDIO,0);
        break;
    case CONTROLS: m->capture = true; break;
    case AUDIO: case MOUSE: adjust(m,1); break;
    case QUIT: if (m->row) return EXIT_APP; page(m,HOME,4); break;
    case CAMPAIGN: break;
    }
    return WAIT;
}

static enum result event(struct menu *m, const SDL_Event *ev)
{
    if (ev->type == SDL_EVENT_QUIT || ev->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        if (m->dirty && !controls_save()) fprintf(stderr,"Could not save Chupa settings\n");
        return EXIT_APP;
    }
    if (m->capture) {
        int code = binding_code(ev);
        if (code == SDL_SCANCODE_ESCAPE) m->capture = false;
        else if (code > 0 && *binding_name(code)) {
            m->capture = false;
            prefs.bind[m->row][m->slot] = code;
            m->dirty = true;
            sound_play(MENU_ACCEPT);
        }
        return WAIT;
    }
    bool click = ev->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    if (click && (ev->button.button == SDL_BUTTON_RIGHT || ev->button.button == SDL_BUTTON_X1)) {
        back(m);
        return WAIT;
    }
    if (ev->type == SDL_EVENT_MOUSE_MOTION || click) {
        float x, y;
        if (!SDL_RenderCoordinatesFromWindow(m->renderer,click ? ev->button.x : ev->motion.x,
            click ? ev->button.y : ev->motion.y,&x,&y)) return ERROR_APP;
        float spacing = m->page == CONTROLS ? 48 : 60;
        int i = (int)roundf((y-top(m))/spacing);
        if (fabsf(x-640) > (m->page == HOME ? 180 : 425) || i < 0 || i >= 9 || i+first(m) >= counts[m->page]) return WAIT;
        i += first(m);
        if (m->row != i) { m->row = i; sound_play(MENU_CURSOR); }
        if (m->page == CONTROLS) m->slot = x > 840;
        if (click && ev->button.button == SDL_BUTTON_LEFT) {
            if ((m->page == AUDIO || m->page == MOUSE) && m->row < 3) adjust(m,x > 872 ? 1 : -1);
            else return choose(m);
        }
        return WAIT;
    }
    int step = 0;
    if (ev->type == SDL_EVENT_MOUSE_WHEEL) step = ev->wheel.y > 0 ? -1 : 1;
    if (ev->type == SDL_EVENT_KEY_DOWN) {
        m->message = NULL;
        switch (ev->key.scancode) {
        case SDL_SCANCODE_UP: case SDL_SCANCODE_W: step = -1; break;
        case SDL_SCANCODE_DOWN: case SDL_SCANCODE_S: step = 1; break;
        case SDL_SCANCODE_LEFT: case SDL_SCANCODE_A: adjust(m,-1); break;
        case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_D: adjust(m,1); break;
        case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_BACKSPACE: if (!ev->key.repeat) back(m); break;
        case SDL_SCANCODE_SPACE: case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER:
            if (!ev->key.repeat) return choose(m);
            break;
        case SDL_SCANCODE_DELETE: case SDL_SCANCODE_E:
            if (m->page == CONTROLS && m->row < ACTION_COUNT) {
                prefs.bind[m->row][m->slot] = -1;
                m->dirty = true;
            }
            break;
        default: break;
        }
    }
    if (step) {
        m->row = (m->row+counts[m->page]+step)%counts[m->page];
        sound_play(MENU_CURSOR);
    }
    return WAIT;
}

static enum result navigate(struct menu *m, bool smoke)
{
    if (smoke) {
        if (!m->audio || !sound_check_music() || !draw_menu(m,getenv("CHUPA_MENU_CAPTURE"))) return ERROR_APP;
        /* Exercise pointer selection and rebinding without touching the user's settings. */
        int old = prefs.bind[0][0];
        SDL_Event click = {.button={.type=SDL_EVENT_MOUSE_BUTTON_DOWN,.button=SDL_BUTTON_LEFT}};
        if (!SDL_RenderCoordinatesToWindow(m->renderer,640,474,&click.button.x,&click.button.y) ||
            event(m,&click) != WAIT || m->page != SETTINGS || choose(m) != WAIT || m->page != CONTROLS ||
            choose(m) != WAIT || !m->capture) return ERROR_APP;
        click.button.button = SDL_BUTTON_X1;
        if (event(m,&click) != WAIT || prefs.bind[0][0] != INPUT_MOUSE+SDL_BUTTON_X1 ||
            !draw_menu(m,getenv("CHUPA_CONTROLS_CAPTURE"))) return ERROR_APP;
        prefs.bind[0][0] = old;
        m->dirty = false;
        page(m,HOME,1);
        const SDL_Scancode route[] = {SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_RETURN,
            SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN,
            SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_UP,
            SDL_SCANCODE_UP, SDL_SCANCODE_RETURN, SDL_SCANCODE_RETURN, SDL_SCANCODE_RETURN};
        for (size_t i=0; i<SDL_arraysize(route); i++) {
            SDL_Event key = {.key={.type=SDL_EVENT_KEY_DOWN,.scancode=route[i]}};
            enum result result = event(m,&key);
            if (result != WAIT) return i+1 == SDL_arraysize(route) ? result : ERROR_APP;
            if (!draw_menu(m,NULL)) return ERROR_APP;
        }
        return ERROR_APP;
    }
    for (;;) {
        SDL_Event ev;
        for (unsigned i=0; i<128 && SDL_PollEvent(&ev); i++) {
            enum result result = event(m,&ev);
            if (result != WAIT) return result;
        }
        sound_update();
        if (!draw_menu(m,NULL)) return ERROR_APP;
        SDL_Delay(8);
    }
}

int main(int argc, char **argv)
{
    bool smoke = argc > 1 && !strcmp(argv[1],"--smoke");
    int index = smoke ? 2 : 1;
    if (argc > index+1) { fprintf(stderr,"usage: chupa [--smoke] [converted-directory]\n"); return 2; }
    const char *root = argc > index ? argv[index] : getenv("CHUPA_BLOODGULCH");
    char path[4096];
    if (!root) {
        const char *base = SDL_GetBasePath();
        if (!base || snprintf(path,sizeof(path),"%sbg-demo/standalone",base) >= (int)sizeof(path)) return 1;
        root = path;
    }
    bool closed = false;
    do {
        struct menu menu = {.row=1};
        enum result result = open_menu(&menu,root,smoke) ? navigate(&menu,smoke) : ERROR_APP;
        if (result == ERROR_APP) fprintf(stderr,"Chupa menu failed: %s\n",SDL_GetError());
        close_menu(&menu);
        if (result != START) return result == EXIT_APP && !smoke ? 0 : 1;
        puts("Chupa: Multiplayer > Local Game > Blood Gulch");
        if (!room_world(root,"world/bloodgulch.map",smoke,&closed)) return 1;
    } while (!closed && !smoke);
    return 0;
}
