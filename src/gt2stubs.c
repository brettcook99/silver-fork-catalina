/*
 * The command line packer (gt2reloc) shares the tracker's modules but has
 * no user interface: these stand in for the GUI functions they refer to.
 */

#include "gui/gui.h"
#include "gretro.h"

void retro_printstatus(void) { }
void retro_fxknob(int value) { (void)value; }
int gui_init(void) { return 0; }
void gui_shutdown(void) { }
void gui_frame(int textscreen) { (void)textscreen; }
int gui_textscreenmousebuttons(void) { return 0; }
int gui_textscreenmousewheel(void) { return 0; }
void gui_changetextsize(int dir) { (void)dir; }
void gui_togglefullscreen(void) { }
void gui_message(const char *fmt, ...) { (void)fmt; }
int gui_designeractive(void) { return 0; }
int gui_designerbrowserpage(void) { return 0; }
int gui_designersidpage(void) { return 0; }
void gui_designerwaitsid(void) { }
void gui_pushkey(int sym, int mod, int repeat) { (void)sym; (void)mod; (void)repeat; }
void gui_designermidicc(int cc, int value) { (void)cc; (void)value; }
int gui_trackermidicc(int cc, int value) { (void)cc; (void)value; return 0; }
