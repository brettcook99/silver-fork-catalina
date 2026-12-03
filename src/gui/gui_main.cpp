// GoatTracker user interface: window, event loop, fonts, layout

#include "gui_internal.h"
#include "../imgui/imgui_impl_sdl2.h"
#include "../imgui/imgui_impl_sdlrenderer2.h"
#ifdef GT_PLUGIN
#include "../plugin/gtplugin.h"
#endif

#include <stdarg.h>

static SDL_Window *window = NULL;
static SDL_Renderer *renderer = NULL;
static bool initted = false;
static char configdir[MAX_PATHNAME] = "";
static char inipath[MAX_PATHNAME] = "";
static char recentlistpath[MAX_PATHNAME] = "";
static int fullscreen = 0;
static Uint32 lastframeticks = 0;

namespace gui
{
  bool showtracks = true;
  bool showpattern = true;
  bool showlibrary = true;
  bool showinspector = true;
  bool showtables = true;
  bool showsong = true;
  bool showhelp = false;
  bool resetlayout = false;

  char statusmessage[256] = "";
  double statusmessagetime = -100.0;

  int tsmousebuttons = 0;
  int tsmousewheel = 0;
}

using namespace gui;

/*
 * Configuration directory (~/.goattrk), recent files
 */

#define MAX_RECENT 10
static char recentfiles[MAX_RECENT][MAX_PATHNAME];
static int numrecent = 0;

static void initconfigdir(void)
{
#ifdef GT_PLUGIN
  // The plugin's config folder. No imgui.ini: the retro interface has no
  // panels to remember
  gtplugin_configpath("", configdir, MAX_PATHNAME);
  inipath[0] = 0;
  snprintf(recentlistpath, MAX_PATHNAME, "%srecent.txt", configdir);
  return;
#endif
#ifdef __WIN32__
  char *base = SDL_GetBasePath();
  if (base)
  {
    snprintf(configdir, MAX_PATHNAME, "%s", base);
    SDL_free(base);
  }
#else
  const char *home = getenv("HOME");
  if (home)
  {
    snprintf(configdir, MAX_PATHNAME, "%s/.goattrk/", home);
    mkdir(configdir, S_IRUSR | S_IWUSR | S_IXUSR);
  }
#endif
  snprintf(inipath, MAX_PATHNAME, "%simgui.ini", configdir);
  snprintf(recentlistpath, MAX_PATHNAME, "%srecent.txt", configdir);
}

static void loadrecent(void)
{
  FILE *handle = fopen(recentlistpath, "rt");
  char line[MAX_PATHNAME];

  numrecent = 0;
  if (!handle) return;
  while ((numrecent < MAX_RECENT) && (fgets(line, MAX_PATHNAME, handle)))
  {
    size_t len = strlen(line);
    while ((len) && ((line[len - 1] == '\n') || (line[len - 1] == '\r'))) line[--len] = 0;
    if (len) strcpy(recentfiles[numrecent++], line);
  }
  fclose(handle);
}

static void saverecent(void)
{
  FILE *handle = fopen(recentlistpath, "wt");
  int c;

  if (!handle) return;
  for (c = 0; c < numrecent; c++) fprintf(handle, "%s\n", recentfiles[c]);
  fclose(handle);
}

extern "C" void gui_addrecentfile(const char *path)
{
  int c;

  if ((!path) || (!path[0]) || (strlen(path) >= MAX_PATHNAME)) return;
  for (c = 0; c < numrecent; c++)
  {
    if (!strcmp(recentfiles[c], path))
    {
      // Move to the top
      for (; c > 0; c--) strcpy(recentfiles[c], recentfiles[c - 1]);
      strcpy(recentfiles[0], path);
      saverecent();
      return;
    }
  }
  if (numrecent < MAX_RECENT) numrecent++;
  for (c = numrecent - 1; c > 0; c--) strcpy(recentfiles[c], recentfiles[c - 1]);
  strcpy(recentfiles[0], path);
  saverecent();
}

int gui::recentcount(void)
{
  return numrecent;
}

const char *gui::configdirectory(void)
{
  return configdir;
}

const char *gui::recentpath(int index)
{
  if ((index < 0) || (index >= numrecent)) return NULL;
  return recentfiles[index];
}

extern "C" int gui_recentfilecount(void)
{
  return numrecent;
}

extern "C" const char *gui_recentfile(int index)
{
  return gui::recentpath(index);
}

/*
 * Has the song been modified since it was loaded / saved?
 */

static unsigned long long savedhash = 0;

static unsigned long long hashbytes(unsigned long long h, const void *data, size_t size)
{
  const unsigned char *p = (const unsigned char *)data;
  while (size--)
  {
    h ^= *p++;
    h *= 1099511628211ULL;
  }
  return h;
}

static unsigned long long songhash(void)
{
  unsigned long long h = 14695981039346656037ULL;
  h = hashbytes(h, songorder, sizeof songorder);
  h = hashbytes(h, pattern, sizeof pattern);
  h = hashbytes(h, instr, sizeof instr);
  h = hashbytes(h, ltable, sizeof ltable);
  h = hashbytes(h, rtable, sizeof rtable);
  h = hashbytes(h, songname, sizeof songname);
  h = hashbytes(h, authorname, sizeof authorname);
  h = hashbytes(h, copyrightname, sizeof copyrightname);
  return h;
}

extern "C" void gui_marksongsaved(void)
{
  savedhash = songhash();
}

extern "C" int gui_songmodified(void)
{
  return songhash() != savedhash;
}

extern "C" unsigned long long gui_songhash(void)
{
  return songhash();
}

/*
 * Status bar message
 */

extern "C" void gui_message(const char *fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(statusmessage, sizeof statusmessage, fmt, ap);
  va_end(ap);
  statusmessagetime = initted ? ImGui::GetTime() : 0.0;
}

/*
 * Fonts
 */

static bool findfile(const char *name, char *out, int outsize)
{
#ifdef GT_PLUGIN
  // The plugin's resource folder (SDL_GetBasePath() would be the host's)
  char *base = SDL_strdup(gtplugin_resourcedir);
#else
  char *base = SDL_GetBasePath();
#endif
  const char *prefixes[] = { "fonts/", "../fonts/", "../../fonts/", "../Resources/fonts/", NULL };
  int c;

  for (c = 0; prefixes[c]; c++)
  {
    FILE *handle;
    snprintf(out, outsize, "%s%s%s", base ? base : "", prefixes[c], name);
    handle = fopen(out, "rb");
    if (handle)
    {
      fclose(handle);
      if (base) SDL_free(base);
      return true;
    }
  }
  if (base) SDL_free(base);
  return false;
}

static ImFont *loadfont(const char *name, float size)
{
  char path[MAX_PATHNAME * 2];
  ImFontConfig cfg;
  ImGuiIO &io = ImGui::GetIO();

  if (!findfile(name, path, sizeof path)) return NULL;
  cfg.OversampleH = 2;
  cfg.OversampleV = 1;
  return io.Fonts->AddFontFromFileTTF(path, size, &cfg);
}

static void loadfonts(void)
{
  ImGuiIO &io = ImGui::GetIO();

  fontui = loadfont("Inter-Regular.ttf", uisize);
  if (!fontui)
  {
    // Fonts missing: use the built-in font for everything
    fontui = io.Fonts->AddFontDefault();
    fontbold = fontui;
    fontmono = fontui;
    return;
  }
  fontbold = loadfont("Inter-SemiBold.ttf", uisize);
  if (!fontbold) fontbold = fontui;
  fontmono = loadfont("JetBrainsMono-Regular.ttf", monosize);
  if (!fontmono) fontmono = io.Fonts->AddFontDefault();
}

/*
 * Window
 */

static void loadicon(void)
{
#if (!defined(__APPLE__)) && (!defined(GT_PLUGIN))
  // On macOS the app bundle's icon is used
  int handle = io_open((char *)"goattrk2.bmp");
  if (handle != -1)
  {
    int size = io_lseek(handle, 0, SEEK_END);
    char *buffer;

    io_lseek(handle, 0, SEEK_SET);
    buffer = (char *)malloc(size);
    if (buffer)
    {
      SDL_RWops *rw;
      SDL_Surface *icon;

      io_read(handle, buffer, size);
      rw = SDL_RWFromMem(buffer, size);
      icon = SDL_LoadBMP_RW(rw, 1);
      if (icon)
      {
        SDL_SetWindowIcon(window, icon);
        SDL_FreeSurface(icon);
      }
      free(buffer);
    }
    io_close(handle);
  }
#endif
}

extern "C" int gui_init(void)
{
  int w = (int)windowedxsize;
  int h = (int)windowedysize;
  SDL_Rect usable;
  Uint32 flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;

  if (initted) return 1;

  initconfigdir();
  restorebrowserlocation();
  loadrecent();

  SDL_SetHint(SDL_HINT_MAC_CTRL_CLICK_EMULATE_RIGHT_CLICK, "1");
  SDL_SetHint(SDL_HINT_IME_SHOW_UI, "1");
#ifdef SDL_HINT_RENDER_SCALE_QUALITY
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
#endif

#ifdef GT_PLUGIN
  // The plugin: a window in memory, the size of the editor in pixels, drawn
  // by the software renderer
  {
    float scale;
    gtplugin_viewsize(&w, &h, &scale);
    window = SDL_CreateWindow("GoatTracker Ultimate", 0, 0, w, h, SDL_WINDOW_RESIZABLE);
    if (!window) return 0;
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) return 0;
    fullscreen = 0;
  }
#else

  // Default window size: fits the desktop
  if (SDL_GetDisplayUsableBounds(0, &usable) != 0)
  {
    usable.w = 1440;
    usable.h = 900;
  }
  if ((w < 640) || (h < 400))
  {
    w = usable.w * 9 / 10;
    h = usable.h * 9 / 10;
    if (w > 1680) w = 1680;
    if (h > 1050) h = 1050;
  }
  if (w > usable.w) w = usable.w;
  if (h > usable.h) h = usable.h;

  fullscreen = win_fullscreen ? 1 : 0;
  if (fullscreen) flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;

  // Where the window was last, if its top is on a screen now (else
  // centered)
  {
    int x = SDL_WINDOWPOS_CENTERED;
    int y = SDL_WINDOWPOS_CENTERED;

    if ((windowposset) && (!fullscreen))
    {
      SDL_Rect top, r, cut;
      int d;

      top.x = windowedxpos;
      top.y = windowedypos;
      top.w = w;
      top.h = 32;
      for (d = 0; d < SDL_GetNumVideoDisplays(); d++)
      {
        if ((SDL_GetDisplayUsableBounds(d, &r) == 0) && (SDL_IntersectRect(&top, &r, &cut)) && (cut.w >= 100) && (cut.h >= 16))
        {
          x = windowedxpos;
          y = windowedypos;
          break;
        }
      }
    }
    window = SDL_CreateWindow("GoatTracker Ultimate", x, y, w, h, flags);
  }
  if (!window) return 0;
  SDL_SetWindowMinimumSize(window, 960, 600);
  loadicon();

  renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
  if (!renderer) return 0;
#endif

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO &io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
  io.ConfigWindowsMoveFromTitleBarOnly = true;
  io.ConfigDockingWithShift = false;
  io.IniFilename = inipath[0] ? inipath : NULL;
  io.ConfigErrorRecoveryEnableAssert = false;
  io.ConfigErrorRecoveryEnableTooltip = false;

  loadfonts();
  applytheme();

  ImGui_ImplSDL2_InitForSDLRenderer(window, renderer);
  ImGui_ImplSDLRenderer2_Init(renderer);
#ifdef GT_PLUGIN
  // Text fields copy to the host's clipboard (the window in memory has none)
  {
    ImGuiPlatformIO &pio = ImGui::GetPlatformIO();
    pio.Platform_SetClipboardTextFn = [](ImGuiContext *, const char *text) { gtplugin_setclipboard(text); };
    pio.Platform_GetClipboardTextFn = [](ImGuiContext *) -> const char * { return gtplugin_getclipboard(); };
  }
#endif

  // Files dropped on the window (and opened from the Finder on macOS)
  SDL_EventState(SDL_DROPFILE, SDL_ENABLE);
  SDL_StartTextInput();

  initted = true;

  // macOS menu bar (does nothing elsewhere)
  macmenu_init();
  return 1;
}

extern "C" void gui_shutdown(void)
{
  if (!initted) return;
  initted = false;
  closedesigner();
  freeretroscreen();
  ImGui_ImplSDLRenderer2_Shutdown();
  ImGui_ImplSDL2_Shutdown();
  ImGui::DestroyContext();
  if (renderer) SDL_DestroyRenderer(renderer);
  if (window) SDL_DestroyWindow(window);
  renderer = NULL;
  window = NULL;
}

extern "C" void gui_togglefullscreen(void)
{
#ifdef GT_PLUGIN
  // The host's window
  return;
#endif
  if (!window) return;
  fullscreen ^= 1;
  win_fullscreen = fullscreen;
  SDL_SetWindowFullscreen(window, fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

static const unsigned textsizes[] = { 70, 80, 90, 100, 110, 120, 135, 150, 175, 200 };
#define NUM_TEXTSIZES ((int)(sizeof textsizes / sizeof textsizes[0]))

/*
 * Retro interface window: 100x37 characters of 8x14 pixels at 1x
 */

#define RETRO_MINXSIZE 800
#define RETRO_MINYSIZE 518

// Window sizes (in % of 1x) that CTRL/CMD + and - step through in the retro
// interface, as in the classic version
static const int zoomsteps[] = { 100, 125, 150, 175, 200, 225, 250, 275, 300, 350, 400, 500, 600 };
#define NUM_ZOOMSTEPS ((int)(sizeof zoomsteps / sizeof zoomsteps[0]))

static void zoomsize(int percent, int *w, int *h)
{
  *w = MAX_COLUMNS * ((8 * percent + 50) / 100);
  *h = MAX_ROWS * ((14 * percent + 50) / 100);
}

// Largest retro window that fits the given percentage of the desktop
static void retrofitsize(int xpercent, int ypercent, int *w, int *h)
{
  SDL_Rect usable;
  int cw, ch;

  if (SDL_GetDisplayUsableBounds(SDL_GetWindowDisplayIndex(window), &usable) != 0)
  {
    usable.w = 1440;
    usable.h = 900;
  }
  retrofitcell(usable.w * xpercent / 100, usable.h * ypercent / 100, &cw, &ch);
  if ((cw < 8) || (ch < 14))
  {
    cw = 8;
    ch = 14;
  }
  *w = cw * MAX_COLUMNS;
  *h = ch * MAX_ROWS;
}

// The desktop's usable area (without the menu bar, Dock or taskbar) and the
// window's title bar and borders around the inside
static void usablearea(SDL_Rect *usable, int *top, int *left, int *bottom, int *right)
{
  if (SDL_GetDisplayUsableBounds(SDL_GetWindowDisplayIndex(window), usable) != 0)
  {
    usable->x = usable->y = 0;
    usable->w = 1440;
    usable->h = 900;
  }
  *top = *left = *bottom = *right = 0;
  // Not known on every system (macOS): a title bar's height
  if ((SDL_GetWindowBordersSize(window, top, left, bottom, right) != 0) || (*top <= 0))
  {
    *top = 32;
    *left = *bottom = *right = 0;
  }
}

// Largest retro window: one that fills the usable area of the desktop
static void retromaxsize(int *w, int *h)
{
  SDL_Rect usable;
  int top, left, bottom, right, cw, ch;

  usablearea(&usable, &top, &left, &bottom, &right);
  retrofitcell(usable.w - left - right, usable.h - top - bottom, &cw, &ch);
  if ((cw < 8) || (ch < 14))
  {
    cw = 8;
    ch = 14;
  }
  *w = cw * MAX_COLUMNS;
  *h = ch * MAX_ROWS;
}

// Moves the window so that it is all on the desktop's usable area
static void keeponscreen(int w, int h)
{
  SDL_Rect usable;
  int top, left, bottom, right, x, y, nx, ny;

  usablearea(&usable, &top, &left, &bottom, &right);
  SDL_GetWindowPosition(window, &x, &y);
  nx = x;
  ny = y;
  if (nx + w + right > usable.x + usable.w) nx = usable.x + usable.w - w - right;
  if (ny + h + bottom > usable.y + usable.h) ny = usable.y + usable.h - h - bottom;
  if (nx - left < usable.x) nx = usable.x + left;
  if (ny - top < usable.y) ny = usable.y + top;
  if ((nx != x) || (ny != y)) SDL_SetWindowPosition(window, nx, ny);
}

// CTRL/CMD + - 0 in the retro interface (A- / A+ in the menu bar): the next
// larger or smaller window size, or the default size. The largest size fills
// the desktop
static void retrozoom(int dir)
{
  int winw, winh, cellw, cellh;
  int neww = 0;
  int newh = 0;
  int w, h, c;

#ifdef GT_PLUGIN
  // The plugin asks the host for the editor's next size (logical pixels)
  {
    float scale;
    int pw, ph;

    gtplugin_viewsize(&pw, &ph, &scale);
    if (scale <= 0.0f) scale = 1.0f;
    winw = (int)(pw / scale);
    winh = (int)(ph / scale);
    retrofitcell(winw, winh, &cellw, &cellh);
    if (!dir)
      zoomsize(150, &neww, &newh);
    else if (dir > 0)
    {
      for (c = 0; c < NUM_ZOOMSTEPS; c++)
      {
        zoomsize(zoomsteps[c], &w, &h);
        if (h / MAX_ROWS > cellh)
        {
          neww = w;
          newh = h;
          break;
        }
      }
    }
    else
    {
      for (c = NUM_ZOOMSTEPS - 1; c >= 0; c--)
      {
        zoomsize(zoomsteps[c], &w, &h);
        if (h / MAX_ROWS < cellh)
        {
          neww = w;
          newh = h;
          break;
        }
      }
    }
    if (!neww) return;
    if (neww < RETRO_MINXSIZE) neww = RETRO_MINXSIZE;
    if (newh < RETRO_MINYSIZE) newh = RETRO_MINYSIZE;
    gtplugin_requestresize(neww, newh);
    return;
  }
#endif

  if ((!window) || (fullscreen)) return;
  if (SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED) SDL_RestoreWindow(window);
  SDL_GetWindowSize(window, &winw, &winh);
  retrofitcell(winw, winh, &cellw, &cellh);

  if (!dir)
    retrofitsize(90, 80, &neww, &newh);
  else if (dir > 0)
  {
    int maxw, maxh;

    retromaxsize(&maxw, &maxh);
    for (c = 0; c < NUM_ZOOMSTEPS; c++)
    {
      zoomsize(zoomsteps[c], &w, &h);
      if (h / MAX_ROWS > cellh)
      {
        neww = w;
        newh = h;
        break;
      }
    }
    // The next step doesn't fit: the largest size that does
    if ((!neww) || (neww > maxw) || (newh > maxh))
    {
      neww = maxw;
      newh = maxh;
    }
    if (newh / MAX_ROWS <= cellh) return;
  }
  else
  {
    for (c = NUM_ZOOMSTEPS - 1; c >= 0; c--)
    {
      zoomsize(zoomsteps[c], &w, &h);
      if (h / MAX_ROWS < cellh)
      {
        neww = w;
        newh = h;
        break;
      }
    }
    if (!neww) return; // Already the smallest size
  }

  if (neww < RETRO_MINXSIZE) neww = RETRO_MINXSIZE;
  if (newh < RETRO_MINYSIZE) newh = RETRO_MINYSIZE;
  SDL_SetWindowSize(window, neww, newh);
  if (dir >= 0) keeponscreen(neww, newh);
  windowedxsize = neww;
  windowedysize = newh;
}

extern "C" void gui_setretro(int on)
{
  macmenu_setretro(on);
  if (!window) return;
#ifdef GT_PLUGIN
  // The host sets the editor's size limits
  SDL_SetWindowMinimumSize(window, 1, 1);
  return;
#endif
  if (on)
    SDL_SetWindowMinimumSize(window, RETRO_MINXSIZE, RETRO_MINYSIZE);
  else
    SDL_SetWindowMinimumSize(window, 960, 600);
}

extern "C" void gui_changetextsize(int dir)
{
  int c;
  int current = 3;

  // The retro interface has the classic window sizes instead (the dialogs
  // keep their text size)
  if (retromode)
  {
    retrozoom(dir);
    return;
  }

  if (!dir)
  {
    textsizepercent = 100;
    return;
  }
  for (c = 0; c < NUM_TEXTSIZES; c++)
  {
    if (textsizes[c] <= textsizepercent) current = c;
  }
  current += dir;
  if (current < 0) current = 0;
  if (current >= NUM_TEXTSIZES) current = NUM_TEXTSIZES - 1;
  textsizepercent = textsizes[current];
}

extern "C" int gui_command(int cmd)
{
  switch (cmd)
  {
    // The retro interface has the classic online help screen instead
    case GTCMD_HELP: if (retromode) return 0; showhelp = !showhelp; return 1;
    case GTCMD_ZOOMIN: gui_changetextsize(1); return 1;
    case GTCMD_ZOOMOUT: gui_changetextsize(-1); return 1;
    case GTCMD_ZOOMRESET: gui_changetextsize(0); return 1;
    case GTCMD_FULLSCREEN: gui_togglefullscreen(); return 1;
    case GTCMD_RESETLAYOUT:
      resetlayout = true;
      showtracks = showpattern = showlibrary = showinspector = showtables = showsong = true;
      return 1;
    case GTCMD_TOGGLELIBRARY: showlibrary = !showlibrary; return 1;
    case GTCMD_TOGGLEINSPECTOR: showinspector = !showinspector; return 1;
    case GTCMD_TOGGLETRACKS: showtracks = !showtracks; return 1;
    case GTCMD_TOGGLETABLES: showtables = !showtables; return 1;
    case GTCMD_TOGGLESONG: showsong = !showsong; return 1;
    case GTCMD_DESIGNER:
      if (showdesigner) closedesigner();
      else opendesigner();
      return 1;
    case GTCMD_RETROGRADIENT:
      retrogradient ^= 1;
      return 1;
    case GTCMD_METERCOLORS: openmetercolors(); return 1;
    case GTCMD_ABOUT: openabout(); return 1;
    case GTCMD_PREFERENCES: openpreferences(); return 1;
  }
  return 0;
}

/*
 * Events
 */

static int modbits(Uint16 mod)
{
  int mods = 0;
  if (mod & KMOD_SHIFT) mods |= KMOD_GT_SHIFT;
  if (mod & KMOD_CTRL) mods |= KMOD_GT_CTRL;
  if (mod & KMOD_ALT) mods |= KMOD_GT_ALT;
  if (mod & KMOD_GUI) mods |= KMOD_GT_META;
  return mods;
}

static bool editorsblocked(void)
{
  ImGuiIO &io = ImGui::GetIO();
  if (io.WantTextInput) return true;
  if (ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup)) return true;
  return false;
}

// textscreen: a classic full-screen dialog (file selector, online help...)
// has the keyboard. The retro interface's main screen doesn't count as one:
// there the keys work as in the modern interface
static void handlekeydown(const SDL_KeyboardEvent &k, int textscreen)
{
  SDL_Keycode sym = k.keysym.sym;
  Uint16 mod = k.keysym.mod;
  int ch = 0;

  switch (sym)
  {
    // Modifier keys alone do nothing
    case SDLK_LSHIFT: case SDLK_RSHIFT: case SDLK_LCTRL: case SDLK_RCTRL:
    case SDLK_LALT: case SDLK_RALT: case SDLK_LGUI: case SDLK_RGUI:
    case SDLK_CAPSLOCK: case SDLK_NUMLOCKCLEAR: case SDLK_MODE:
    return;
  }

  // Holding CTRL/CMD+C or X doesn't repeat: the first copy / cut takes the
  // selection away, so a repeat would copy (or clear!) the whole pattern.
  // Neither do the CMD+A/F toggles (they would flip back and forth)
  if ((k.repeat) && (mod & (KMOD_CTRL | KMOD_GUI)) && (!(mod & KMOD_ALT)))
  {
    if ((sym == SDLK_c) || (sym == SDLK_x)) return;
    if ((mod & KMOD_GUI) && ((sym == SDLK_a) || (sym == SDLK_f))) return;
  }

  // ALT/OPTION + numpad 5: the instrument designer, from anywhere (also while
  // typing into a field or with a dialog open). The scancode works with
  // NumLock on and off. While a classic full-screen dialog has the keyboard
  // the command waits until it closes
  if ((k.keysym.scancode == SDL_SCANCODE_KP_5) && (mod & KMOD_ALT) && (!(mod & (KMOD_CTRL | KMOD_GUI))))
  {
    if (!k.repeat) cmd_post(GTCMD_DESIGNER);
    return;
  }

  // CTRL + numpad 7 (CMD + numpad 7 too on macOS): switch between the tracker
  // and the SID designer, from anywhere, like ALT/OPTION + numpad 5
  if ((k.keysym.scancode == SDL_SCANCODE_KP_7) && (mod & (KMOD_CTRL | KMOD_GUI)) && (!(mod & (KMOD_ALT | KMOD_SHIFT))))
  {
    if (!k.repeat) cmd_post(GTCMD_DESIGNER);
    return;
  }

  // CTRL + [ ] \ (CMD too on macOS): mute / unmute channel 1, 2 or 3, also
  // in the SID designer (its oscillators play on those SID voices). By
  // scancode: the three keys right of P whatever the keyboard layout
  // (ISO keyboards may report \ as NONUSHASH)
  if (((k.keysym.scancode == SDL_SCANCODE_LEFTBRACKET) || (k.keysym.scancode == SDL_SCANCODE_RIGHTBRACKET) ||
    (k.keysym.scancode == SDL_SCANCODE_BACKSLASH) || (k.keysym.scancode == SDL_SCANCODE_NONUSHASH)) &&
    (mod & (KMOD_CTRL | KMOD_GUI)) && (!(mod & (KMOD_ALT | KMOD_SHIFT))))
  {
    if ((!k.repeat) && (!textscreen) && (!editorsblocked()))
    {
      int c = (k.keysym.scancode == SDL_SCANCODE_LEFTBRACKET) ? 0 : (k.keysym.scancode == SDL_SCANCODE_RIGHTBRACKET) ? 1 : 2;
      mutechannel(c);
      gui_message(chn[c].mute ? "Channel %d muted" : "Channel %d unmuted", c + 1);
    }
    return;
  }

  // ALT/OPTION + numpad 1-3: 1-3 PATTERNS for the MIDI INPUT setting shown
  // (by scancode: works with NumLock on and off)
  if ((k.keysym.scancode >= SDL_SCANCODE_KP_1) && (k.keysym.scancode <= SDL_SCANCODE_KP_3) &&
    (mod & KMOD_ALT) && (!(mod & (KMOD_CTRL | KMOD_GUI))))
  {
    if ((!k.repeat) && (!textscreen)) setmidiinputcount(k.keysym.scancode - SDL_SCANCODE_KP_1 + 1);
    return;
  }

  // CTRL+D (CMD+D on macOS): the instrument designer
#ifdef __APPLE__
  if ((sym == SDLK_d) && (mod & KMOD_GUI) && (!(mod & (KMOD_ALT | KMOD_SHIFT | KMOD_CTRL))))
#else
  if ((sym == SDLK_d) && (mod & KMOD_CTRL) && (!(mod & (KMOD_ALT | KMOD_SHIFT | KMOD_GUI))))
#endif
  {
    if ((!k.repeat) && (!textscreen)) cmd_post(GTCMD_DESIGNER);
    return;
  }

#ifndef GT_PLUGIN
  // ALT/OPTION+ENTER: fullscreen
  if (((sym == SDLK_RETURN) || (sym == SDLK_KP_ENTER)) && (mod & KMOD_ALT))
  {
    if (!k.repeat) gui_togglefullscreen();
    return;
  }
#endif

  // CTRL/CMD + = - 0: text size
  if ((mod & (KMOD_CTRL | KMOD_GUI)) && (!(mod & KMOD_ALT)))
  {
    int cmd = 0;
    switch (sym)
    {
      case SDLK_EQUALS: case SDLK_PLUS: case SDLK_KP_PLUS: cmd = GTCMD_ZOOMIN; break;
      case SDLK_MINUS: case SDLK_KP_MINUS: cmd = GTCMD_ZOOMOUT; break;
      case SDLK_0: case SDLK_KP_0: cmd = GTCMD_ZOOMRESET; break;
    }
    if (cmd)
    {
      cmd_post(cmd);
      return;
    }
  }

#ifdef __APPLE__
  // CMD shortcuts of the File and View menus
  if ((mod & KMOD_GUI) && (!(mod & KMOD_ALT)))
  {
    bool shift = (mod & KMOD_SHIFT) != 0;
    bool ctrl = (mod & KMOD_CTRL) != 0;
    int cmd = 0;

    switch (sym)
    {
      case SDLK_n: cmd = GTCMD_NEW; break;
      case SDLK_o: cmd = shift ? GTCMD_MERGE : GTCMD_OPEN; break;
      case SDLK_s: cmd = shift ? GTCMD_SAVEAS : GTCMD_SAVE; break;
      case SDLK_i: cmd = shift ? GTCMD_IMPORTSID : GTCMD_IMPORTMIDI; break;
      case SDLK_e: cmd = GTCMD_EXPORT; break;
      case SDLK_f: if (ctrl) cmd = GTCMD_FULLSCREEN; break;
      case SDLK_SLASH: if (shift) cmd = GTCMD_HELP; break;
    }
    if (cmd)
    {
      if ((!k.repeat) && (!textscreen)) cmd_post(cmd);
      return;
    }
  }
#endif

  // Typing into a text field or answering a dialog
  if ((!textscreen) && (editorsblocked())) return;

  // The instrument designer has the keyboard
  if (designerwanted(textscreen))
  {
    designerkey(k, true);
    return;
  }

  switch (sym)
  {
    case SDLK_RETURN: case SDLK_KP_ENTER: ch = 13; break;
    case SDLK_BACKSPACE: ch = 8; break;
    case SDLK_TAB: ch = 9; break;
    // ESC switches edit / jam mode: held down it doesn't repeat (it would
    // flip back and forth)
    case SDLK_ESCAPE: if (k.repeat) return; ch = 27; break;
    case SDLK_DELETE: ch = 127; break;
  }
  input_pushkey((int)sym, ch, modbits(mod));
}

// First character of an UTF-8 string, if it fits in 8 bits
static int utf8first(const char *text)
{
  const unsigned char *t = (const unsigned char *)text;

  if (t[0] < 0x80) return t[0];
  if (((t[0] & 0xe0) == 0xc0) && ((t[1] & 0xc0) == 0x80))
  {
    int c = ((t[0] & 0x1f) << 6) | (t[1] & 0x3f);
    if (c < 256) return c;
  }
  return 0;
}

// CTRL+SHIFT+wheel (CMD+SHIFT+wheel too on macOS): the next / previous
// instrument, with the pointer anywhere. Returns true if the wheel event was
// used for that
static bool instrumentwheel(const SDL_MouseWheelEvent &w, int textscreen)
{
  SDL_Keymod mod = SDL_GetModState();
  int up;

  if ((!(mod & KMOD_SHIFT)) || (!(mod & (KMOD_CTRL | KMOD_GUI)))) return false;
  if ((textscreen) || (designerwanted(textscreen)) || (ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup))) return false;

  // macOS turns SHIFT+wheel into a sideways wheel (wheel down = right)
  up = w.y ? w.y : -w.x;
  if (up > 0) nextinstr();
  if (up < 0) previnstr();
  return true;
}

static void pollevents(int textscreen)
{
  SDL_Event e;

  // On the retro interface's main screen the keys work as in the modern
  // interface; only its classic dialogs are "text screens"
  if ((retromode) && (retroatmainscreen)) textscreen = 0;

  tsmousewheel = 0;
#ifdef GT_PLUGIN
  // Keys, mouse and dropped files from the plugin's editor
  gtplugin_feedevents(window);
#endif
  while (SDL_PollEvent(&e))
  {
    // The instrument wheel doesn't scroll or zoom the panels too
    if ((e.type == SDL_MOUSEWHEEL) && (e.wheel.windowID == SDL_GetWindowID(window)) && (instrumentwheel(e.wheel, textscreen)))
      continue;

    ImGui_ImplSDL2_ProcessEvent(&e);

    switch (e.type)
    {
      case SDL_QUIT:
      win_quitted = 1;
      break;

      case SDL_WINDOWEVENT:
      if (e.window.windowID != SDL_GetWindowID(window)) break;
#ifdef GT_PLUGIN
      // The host's window: its size and position are not remembered here
      break;
#endif
      if (e.window.event == SDL_WINDOWEVENT_CLOSE) win_quitted = 1;
      if ((e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) && (!fullscreen))
      {
        if (!(SDL_GetWindowFlags(window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP)))
        {
          windowedxsize = e.window.data1;
          windowedysize = e.window.data2;
        }
      }
      // Where the window is, for the next start
      if ((e.window.event == SDL_WINDOWEVENT_MOVED) && (!fullscreen))
      {
        if (!(SDL_GetWindowFlags(window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_MINIMIZED | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP)))
        {
          windowedxpos = e.window.data1;
          windowedypos = e.window.data2;
          windowposset = 1;
        }
      }
      break;

      case SDL_DROPFILE:
      if (e.drop.file)
      {
        // A file dropped onto the window is opened. A file opened from the
        // Finder (double-click, Open With) comes without a window: it is
        // opened and played
        cmd_postfile(e.drop.windowID ? GTCMD_OPENFILE : GTCMD_OPENFILEPLAY, e.drop.file);
        SDL_free(e.drop.file);
      }
      break;

      case SDL_KEYDOWN:
      handlekeydown(e.key, textscreen);
      break;

      case SDL_KEYUP:
      // The designer plays a note while its key is held
      if (designerwanted(textscreen)) designerkey(e.key, false);
      break;

      case SDL_TEXTINPUT:
      if (designerwanted(textscreen))
      {
        if (!editorsblocked()) designertext(utf8first(e.text.text));
        break;
      }
      if ((textscreen) || (!editorsblocked()))
      {
        int ch = utf8first(e.text.text);
        if (ch >= 32) input_pushtext(ch, modbits(SDL_GetModState()));
      }
      break;

      case SDL_MOUSEWHEEL:
      if (e.wheel.y > 0) tsmousewheel--;
      if (e.wheel.y < 0) tsmousewheel++;
      break;

      case SDL_MOUSEBUTTONDOWN:
      // Middle button: switch between edit mode and jam mode. The retro
      // interface's main screen does this itself
      if ((e.button.button == SDL_BUTTON_MIDDLE) && (e.button.windowID == SDL_GetWindowID(window)) && (!retromode) &&
        (!textscreen) && (!designerwanted(textscreen)) && (!editorsblocked()))
        cmd_post(GTCMD_RECORD);
      break;
    }
  }
}

/*
 * Layout
 */

static void buildlayout(ImGuiID dockid, ImVec2 size)
{
  ImGuiID center, left, right, top, lefttop, leftbottom, righttop, rightbottom;

  ImGui::DockBuilderRemoveNode(dockid);
  ImGui::DockBuilderAddNode(dockid, ImGuiDockNodeFlags_DockSpace);
  ImGui::DockBuilderSetNodeSize(dockid, size);

  center = dockid;
  left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.21f, NULL, &center);
  right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.30f, NULL, &center);
  top = ImGui::DockBuilderSplitNode(center, ImGuiDir_Up, 0.30f, NULL, &center);
  lefttop = ImGui::DockBuilderSplitNode(left, ImGuiDir_Up, 0.36f, NULL, &leftbottom);
  righttop = ImGui::DockBuilderSplitNode(right, ImGuiDir_Up, 0.74f, NULL, &rightbottom);

  ImGui::DockBuilderDockWindow(WIN_LIBRARY, lefttop);
  ImGui::DockBuilderDockWindow(WIN_INSPECTOR, leftbottom);
  ImGui::DockBuilderDockWindow(WIN_TRACKS, top);
  ImGui::DockBuilderDockWindow(WIN_PATTERN, center);
  ImGui::DockBuilderDockWindow(WIN_TABLES, righttop);
  ImGui::DockBuilderDockWindow(WIN_SONG, rightbottom);
  ImGui::DockBuilderFinish(dockid);
}

static void drawall(int textscreen)
{
  ImGuiViewport *vp = ImGui::GetMainViewport();
  ImGuiStyle &style = ImGui::GetStyle();
  float controlh;
  float statush;
  ImVec2 pos, size;
  ImGuiWindowFlags barflags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings |
    ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus;

  // The instrument designer fills the window in both interfaces (but not over
  // a classic full-screen dialog), with the dialogs on top. The text screen
  // gets no mouse input meanwhile
  if (designerwanted(textscreen))
  {
    drawdesigner(renderer);
    drawdialogs();
    tsmousebuttons = 0;
    tsmousewheel = 0;
    return;
  }

  // Retro interface: the classic text screen fills the window (also while a
  // classic dialog runs on it), with the dialogs on top
  if (retromode)
  {
    drawretroscreen(renderer);
    drawdialogs();
    return;
  }

#ifndef __APPLE__
  // macOS has its own menu bar
  drawmenubar();
#endif

  controlh = ImGui::GetFontSize() * 4.4f;
  statush = ImGui::GetFontSize() + style.FramePadding.y * 2.0f + 4.0f;

  // Control bar (transport, display, settings)
  ImGui::SetNextWindowPos(vp->WorkPos);
  ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, controlh));
  ImGui::PushStyleColor(ImGuiCol_WindowBg, theme.bgraised);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 6.0f));
  if (ImGui::Begin("##controlbar", NULL, barflags))
    drawcontrolbar(controlh);
  ImGui::End();

  // Status bar
  ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x, vp->WorkPos.y + vp->WorkSize.y - statush));
  ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, statush));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 2.0f));
  if (ImGui::Begin("##statusbar", NULL, barflags))
    drawstatusbar(statush);
  ImGui::End();
  ImGui::PopStyleVar(4);
  ImGui::PopStyleColor();

  // Dock space for the panels between them
  pos = ImVec2(vp->WorkPos.x, vp->WorkPos.y + controlh);
  size = ImVec2(vp->WorkSize.x, vp->WorkSize.y - controlh - statush);
  ImGui::SetNextWindowPos(pos);
  ImGui::SetNextWindowSize(size);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
  ImGui::PushStyleColor(ImGuiCol_WindowBg, theme.bgdeep);
  if (ImGui::Begin("##dockhost", NULL, barflags | ImGuiWindowFlags_NoNavFocus))
  {
    ImGuiID dockid = ImGui::GetID("MainDockSpace");
    if ((resetlayout) || (!ImGui::DockBuilderGetNode(dockid)))
    {
      buildlayout(dockid, size);
      resetlayout = false;
    }
    ImGui::DockSpace(dockid, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_NoWindowMenuButton);
  }
  ImGui::End();
  ImGui::PopStyleColor();
  ImGui::PopStyleVar(3);

  if (showtracks) drawtracks(&showtracks);
  if (showlibrary) drawlibrary(&showlibrary);
  if (showinspector) drawinspector(&showinspector);
  if (showtables) drawtables(&showtables);
  if (showsong) drawsong(&showsong);
  // The pattern editor is always there
  drawpatterneditor(NULL);
  if (showhelp) drawhelp(&showhelp);

  drawdialogs();

  if (textscreen) drawtextscreen();
}

// Testing aid: with the environment variable GT_SCREENSHOT=file.bmp the
// window is saved to that file after GT_SCREENSHOT_FRAMES frames (default
// 30) and the program quits. GT_SCREENSHOT_CMDS can list commands to run
// first (comma-separated GTCMD numbers), e.g. to open a dialog.
// GT_SCREENSHOT_KEYS can list key presses (comma-separated SDL keycodes in
// decimal, each optionally followed by :c for CTRL, :s for SHIFT, :a for
// ALT) that are sent as SDL key events, one every other frame from frame 10
// on (the commands have taken effect by then)
static void testscreenshot(void)
{
  static int frames = 0;
  static const char *keys = NULL;
  const char *path = getenv("GT_SCREENSHOT");
  const char *wait = getenv("GT_SCREENSHOT_FRAMES");
  int target = wait ? atoi(wait) : 30;
  int w, h;
  SDL_Surface *surface;

#ifdef GT_PLUGIN
  path = NULL;
#endif
  if ((!path) || (!path[0])) return;
  frames++;
  if (frames == 2)
  {
    const char *cmds = getenv("GT_SCREENSHOT_CMDS");
    while ((cmds) && (*cmds))
    {
      int cmd = atoi(cmds);
      if (cmd) cmd_post(cmd);
      while ((*cmds) && (*cmds != ',')) cmds++;
      if (*cmds == ',') cmds++;
    }
    keys = getenv("GT_SCREENSHOT_KEYS");
  }
  if ((frames >= 10) && (frames & 1) && (keys) && (*keys))
  {
    SDL_Event e;
    memset(&e, 0, sizeof e);
    e.type = SDL_KEYDOWN;
    e.key.state = SDL_PRESSED;
    e.key.windowID = SDL_GetWindowID(window);
    e.key.keysym.sym = (SDL_Keycode)atoi(keys);
    e.key.keysym.scancode = SDL_GetScancodeFromKey(e.key.keysym.sym);
    while ((*keys) && (*keys != ','))
    {
      if (*keys == 'c') e.key.keysym.mod |= KMOD_LCTRL;
      if (*keys == 's') e.key.keysym.mod |= KMOD_LSHIFT;
      if (*keys == 'a') e.key.keysym.mod |= KMOD_LALT;
      keys++;
    }
    if (*keys == ',') keys++;
    SDL_PushEvent(&e);
  }
  if (frames != target) return;
  if (SDL_GetRendererOutputSize(renderer, &w, &h) != 0) return;
  surface = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
  if (!surface) return;
  if (SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_ARGB8888, surface->pixels, surface->pitch) == 0)
    SDL_SaveBMP(surface, path);
  SDL_FreeSurface(surface);
  exitprogram = 1;
}

// Window events, then a new ImGui frame
static void beginframe(int textscreen)
{
  pollevents(textscreen);

  ImGui::GetStyle().FontScaleMain = textsizepercent / 100.0f;

  ImGui_ImplSDLRenderer2_NewFrame();
  ImGui_ImplSDL2_NewFrame();
#ifdef GT_PLUGIN
  // The window in memory has the editor's physical pixels; ImGui works in
  // the editor's logical pixels, as on a Retina display
  {
    ImGuiIO &io = ImGui::GetIO();
    int pw, ph;
    float scale;

    gtplugin_viewsize(&pw, &ph, &scale);
    SDL_GetWindowSize(window, &pw, &ph);
    if (scale <= 0.0f) scale = 1.0f;
    io.DisplaySize = ImVec2(pw / scale, ph / scale);
    io.DisplayFramebufferScale = ImVec2(scale, scale);
  }
#endif
  ImGui::NewFrame();
}

// Renders the frame and shows it. bg is the color behind everything
static void endframe(ImU32 bg)
{
  ImDrawData *drawdata;
  float sx, sy;
  Uint32 now;

  ImGui::Render();
  drawdata = ImGui::GetDrawData();

  // ImGui works in points, the renderer in pixels. On a Retina (HiDPI)
  // display there are 2 pixels per point, and the SDL_Renderer backend
  // leaves scaling the vertices to the renderer: without this everything is
  // drawn at half size into the top left quarter of the window
  sx = drawdata->FramebufferScale.x > 0.0f ? drawdata->FramebufferScale.x : 1.0f;
  sy = drawdata->FramebufferScale.y > 0.0f ? drawdata->FramebufferScale.y : 1.0f;
  SDL_RenderSetScale(renderer, sx, sy);

#ifdef GT_PLUGIN
  gtplugin_setcursor(ImGui::GetMouseCursor());
  // Nothing is drawn while the editor is closed. The program goes on (MIDI
  // recording, the host's project state), at about 30 frames per second
  if (!gtplugin_editorvisible())
  {
    now = SDL_GetTicks();
    if ((lastframeticks) && (now - lastframeticks < 33))
      SDL_Delay(33 - (now - lastframeticks));
    lastframeticks = SDL_GetTicks();
    return;
  }
#endif
  SDL_SetRenderDrawColor(renderer, bg & 0xff, (bg >> 8) & 0xff, (bg >> 16) & 0xff, 255);
  SDL_RenderClear(renderer);
  ImGui_ImplSDLRenderer2_RenderDrawData(drawdata, renderer);
  testscreenshot();
  SDL_RenderPresent(renderer);
#ifdef GT_PLUGIN
  gtplugin_publishframe(window);
  // About 60 frames per second (the CPU draws)
  now = SDL_GetTicks();
  if ((lastframeticks) && (now - lastframeticks < 16))
    SDL_Delay(16 - (now - lastframeticks));
  lastframeticks = SDL_GetTicks();
  return;
#endif

  // Without vsync (or when minimized) don't run faster than about 100 fps
  now = SDL_GetTicks();
  if (SDL_GetWindowFlags(window) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN))
    SDL_Delay(20);
  else if ((lastframeticks) && (now - lastframeticks < 10))
    SDL_Delay(10 - (now - lastframeticks));
  lastframeticks = SDL_GetTicks();
}

extern "C" void gui_frame(int textscreen)
{
#ifdef GT_PLUGIN
  gtplugin_checkquit();
#endif
  if (!initted) return;
  ImGuiIO &io = ImGui::GetIO();

  beginframe(textscreen);
  updatemeters(io.DeltaTime);
  drawall(textscreen);
  gui_designerccservice();
  // The classic screen has black margins around it
  endframe(retromode ? IM_COL32(0, 0, 0, 255) : theme.bgdeep);
#ifdef GT_PLUGIN
  // The host's project state, recorded notes
  gtplugin_service();
#endif
}

extern "C" void gui_pushkey(int sym, int mod, int repeat)
{
  SDL_Event e;

  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.state = SDL_PRESSED;
  e.key.repeat = repeat ? 1 : 0;
  e.key.windowID = window ? SDL_GetWindowID(window) : 0;
  e.key.keysym.sym = (SDL_Keycode)sym;
  e.key.keysym.scancode = SDL_GetScancodeFromKey(e.key.keysym.sym);
  e.key.keysym.mod = (Uint16)mod;
  SDL_PushEvent(&e);
  // Let go at once, so that nothing sees the key held
  e.type = SDL_KEYUP;
  e.key.state = SDL_RELEASED;
  e.key.repeat = 0;
  SDL_PushEvent(&e);
}

extern "C" int gui_chooseinterface(int current)
{
  int selected = (current == UI_MODERN) ? UI_MODERN : UI_RETRO;
  int result = UI_ASK;

  if (!initted) return selected;

  for (;;)
  {
    beginframe(0);
    result = drawchooser(&selected);
    endframe(theme.bgdeep);
    if (result != UI_ASK) break;
    // Window closed (or the screenshot test aid is done)
    if ((win_quitted) || (exitprogram)) break;
  }

  // Keys pressed in the chooser are not for the editors. Commands (files
  // opened from the Finder meanwhile) stay queued
  input_clearkeys();
  return result;
}

extern "C" const char *gui_currentmessage(void)
{
  if ((!initted) || (!statusmessage[0])) return NULL;
  if (ImGui::GetTime() - statusmessagetime >= 8.0) return NULL;
  return statusmessage;
}

extern "C" int gui_textscreenmousebuttons(void)
{
  return tsmousebuttons;
}

extern "C" int gui_mousebuttonsheld(void)
{
  ImGuiIO &io = ImGui::GetIO();
  int b = 0;

  if (!initted) return 0;
  if (io.MouseDown[0]) b |= MOUSEB_LEFT;
  if (io.MouseDown[1]) b |= MOUSEB_RIGHT;
  if (io.MouseDown[2]) b |= MOUSEB_MIDDLE;
  return b;
}

extern "C" int gui_textscreenmousewheel(void)
{
  return tsmousewheel;
}
