#pragma once
/* The list of saves in the port's overlay (rsx_ui_saves.h). The title's side (infamous-recomp/save_menu.h) hands over the saves, asks once per
 * frame what the player did, and does it. */
#define UI_SAVES_MAX 16
typedef struct { char dir[64], title[160], when[96], detail[1024], pic[1100]; int side; } ui_save;   /* dir "*": a new save; when: date, time and size; detail: one line each; pic: its picture (PNG); side: -1 evil, 0 neutral, 1 good */
enum { UIS_NONE, UIS_TAKE /* save there, or load it */, UIS_DELETE, UIS_BACK, UIS_MOVE, UIS_OPEN /* only for the sounds */ };
int  ui_saves_ready(void);   /* 0: no font or no pictures on the screen, nothing can be drawn */
void ui_saves_show(const ui_save* s, int n, int sel, int saving, int side, const char* logo);   /* opens it, or gives the open one new saves. side: of the player now; logo: for saves without a picture */
int  ui_saves_ask(char dir[64]);   /* each answer once. Not called for 5 seconds: the list closes, so that the pad is never lost */
int  ui_saves_open(void);
void ui_saves_hide(void);
