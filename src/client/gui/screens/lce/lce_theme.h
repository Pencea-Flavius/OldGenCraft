
#ifndef LCE_THEME_H
#define LCE_THEME_H

#include "gpu/gui_atlas.h"
#include "client/gui/ui_large.h"

#define LCE_SCREEN_W 480.0f
#define LCE_SCREEN_H 272.0f

#define LCE_TEXT_H    8.0f
#define LCE_LINE_H   10.0f

#define LCE_TEXT_1   1.0f
#define LCE_TEXT_2   2.0f

#define LCE_WHITE     0xFFFFFFFFu

#define LCE_TEXT_COL  0xFFFFFFFFu
#define LCE_DIM       0xFF909090u
#define LCE_DISABLED  0xFF606060u

#define LCE_ACCENT    0xFF00FFFFu

#define LCE_PANEL_TEXT 0xFF303030u
#define LCE_PANEL_DIM  0xFF585858u

#define LCE_FIELD_BG     0xFF646464u
#define LCE_FIELD_BORDER 0xFF323232u

#define LCE_TRACK_BG     0xFF2C2C2Cu
#define LCE_TRACK_BORDER 0xFF000000u

#define LCE_TRACK_FOCUS  0xFF806B4Du

#define LCE_TICK_SCALE  1.0f
#define LCE_TICK_DY    -1.0f
#define LCE_SHADE     0xC0000000u

#define LCE_BTN_W    200.0f
#define LCE_BTN_H     20.0f
#define LCE_BTN_X    140.0f

#define LCE_BTN_Y0    88.0f
#define LCE_BTN_STEP  22.0f

#define LCE_TITLE_W  256.0f
#define LCE_TITLE_H   46.0f
#define LCE_TITLE_X  112.0f

#define LCE_TITLE_Y    6.0f

#define LCE_SPLASH_X   348.0f
#define LCE_SPLASH_Y    48.0f
#define LCE_SPLASH_BOX  95.0f
#define LCE_SPLASH_COL 0xFF00FFFFu

#define LCE_JOIN_FRAME_X   16.0f
#define LCE_JOIN_FRAME_W  448.0f
#define LCE_JOIN_FRAME_Y   56.0f

#define LCE_JOIN_FRAME_H  183.0f
#define LCE_JOIN_PAD        8.0f

#define LCE_JOIN_GUTTER     4.0f

#define LCE_JOIN_HDR_H     21.0f

#define LCE_JOIN_HDR_TY     8.0f
#define LCE_JOIN_W        214.0f
#define LCE_JOIN_L_X       24.0f
#define LCE_JOIN_R_X      242.0f
#define LCE_JOIN_LIST_Y    64.0f

#define LCE_JOIN_LIST_H   167.0f

#if defined(PLATFORM_3DS)
#define LCE_JOIN_ROWS         6
#else
#define LCE_JOIN_ROWS         5
#endif
#define LCE_JOIN_ARROW_H     16.0f

#define LCE_JOIN_ARROW_TY     0.0f

#define LCE_JOIN_ROW_DX     7.0f

#define LCE_JOIN_WELL_IDLE   0x7AFFFFFFu
#define LCE_JOIN_WELL_FOCUS  0xFFFFFFFFu

#define LCE_JOIN_FADE        0.25f

#define LCE_JOIN_HDR_COL    0xFF333333u

#define LCE_JOIN_SAVES_S   0.8f

#define LCE_SPIN_SQ       16.0f
#define LCE_SPIN_PITCH    19.0f
#define LCE_SPIN_STEPS      8

#define LCE_SPIN_LAP      2.667f
#define LCE_SPIN_HOLD     1.0f

#define LCE_SPIN_HEAD     0xFFu
#define LCE_SPIN_TAIL     0xA4u

#define LCE_JOIN_SEARCH_S  2.0f

#define LCE_ROW_W        200.0f
#define LCE_ROW_H         26.0f

#define LCE_ROW_STEP      26.0f

#define LCE_ARROW_GAP      4.0f

#define LCE_ARROW_FLASH    0.320f

#define LCE_ROW_ICON_X0    6.0f
#define LCE_ROW_ICON_GAP   4.0f

#define LCE_LABEL_H       14.0f

#define LCE_CHECK_H       15.0f
#define LCE_CHECK_GAP      6.0f

#define LCE_CORNER        LA_PANEL_CELL

#define LCE_TIP_H     14.0f
#define LCE_TIP_X0      8.0f
#define LCE_TIP_GAP     4.0f
#define LCE_TIP_STEP   12.0f

#define LCE_LOADSET_X      130.0f
#define LCE_LOADSET_W      220.0f

#define LCE_LOADSET_Y       (MENU_BIG ? 30.0f : 52.0f)
#define LCE_LOADSET_H      202.0f

#define LCE_LOADSET_ICON    24.0f

#define LCE_WORLD_ICON      22
#define LCE_LOADSET_ICON_DY  6.0f
#define LCE_LOADSET_NAME_DY  7.0f
#define LCE_LOADSET_MODE_DY 18.0f
#define LCE_LOADSET_SEED_DY 32.0f

#define LCE_LOADSET_TYPE_DY 42.0f
#define LCE_LOADSET_DIFF_DY 66.0f

#define LCE_LOADSET_PACKS_DY 86.0f

#define LCE_LOADSET_STRIP_H  LCE_CREATE_STRIP_H
#define LCE_LOADSET_ONLINE_DY 139.0f
#define LCE_LOADSET_MORE_DY 156.0f
#define LCE_LOADSET_LOAD_DY 178.0f

#define LCE_LOADSET_SLID_X  50.0f
#define LCE_LOADSET_DETAIL_X (LCE_LOADSET_SLID_X + LCE_LOADSET_W - 2.0f)

#define LCE_CREATE_PAD        8.0f
#define LCE_CREATE_PANEL_Y   (MENU_BIG ? 30.0f : 20.0f)
#define LCE_CREATE_PANEL_H  (MENU_BIG ? 202.0f : 228.0f)
#define LCE_CREATE_X         50.0f
#define LCE_CREATE_W        222.0f

#define LCE_CREATE_COL_X     61.0f
#define LCE_CREATE_COL_W    200.0f
#define LCE_CREATE_EDIT_H    20.0f

#define LCE_CREATE_NAME_Y    (MENU_BIG ? 8.0f : 15.0f)
#define LCE_CREATE_MODE_Y    (MENU_BIG ? 42.0f : 51.0f)
#define LCE_CREATE_DIFF_Y    (MENU_BIG ? 66.0f : 77.0f)
#define LCE_CREATE_PACKS_Y  (MENU_BIG ? 86.0f : 100.0f)
#define LCE_CREATE_ONLINE_Y (MENU_BIG ? 139.0f : 156.0f)
#define LCE_CREATE_MORE_Y   (MENU_BIG ? 156.0f : 174.0f)
#define LCE_CREATE_MAKE_Y   (MENU_BIG ? 178.0f : 199.0f)

#define LCE_PACK_ICON        32.0f
#define LCE_PACK_COMPARE_W  145.0f
#define LCE_PACK_COMPARE_H   72.0f
#define LCE_CREATE_STRIP_DY  12.0f
#define LCE_CREATE_STRIP_H   40.0f
#define LCE_CREATE_PACK_X0   20.0f
#define LCE_CREATE_PACK_STEP 34.0f

#define LCE_CREATE_SLIDE     0.30f

#define LCE_CREATE_ONLINE_H  LA_TICKBOX_H

#define LCE_CREATE_DETAIL_X (LCE_CREATE_X + LCE_CREATE_W - 2.0f)
#define LCE_CREATE_DETAIL_Y (LCE_CREATE_PANEL_Y + 5.0f)
#define LCE_CREATE_DETAIL_H (LCE_CREATE_PANEL_H - 10.0f)
#define LCE_CREATE_DETAIL_W 161.0f

#define LCE_CREATE_DETAIL_ICON_X  7.0f
#define LCE_CREATE_DETAIL_ICON_Y  5.0f
#define LCE_CREATE_DETAIL_NAME_X 40.0f
#define LCE_CREATE_DETAIL_NAME_Y  8.0f
#define LCE_CREATE_DETAIL_DESC_X  5.0f
#define LCE_CREATE_DETAIL_DESC_H  8.0f
#define LCE_CREATE_DETAIL_DESC_Y 40.0f

#define LCE_CREATE_DETAIL_PIC_Y \
    (LCE_CREATE_DETAIL_H - LCE_CREATE_PAD - LCE_PACK_COMPARE_H)

#define LCE_LOAD_BAR_X     52.0f
#define LCE_LOAD_BAR_W    376.0f
#define LCE_LOAD_BAR_H     10.0f

#define LCE_LOAD_BAR_Y    160.0f
#define LCE_LOAD_BAR_INSET  2.0f
#define LCE_LOAD_TITLE_Y  126.0f
#define LCE_LOAD_STATUS_Y 150.0f

#define LCE_LOAD_TIP_Y    208.0f
#define LCE_LOAD_TIP_H     44.0f
#define LCE_LOAD_TIP_PAD   10.0f

#define LCE_LOAD_BAR_BG   0xFF606060u
#define LCE_LOAD_BAR_FILL 0xFF00FF00u

#define LCE_LOAD_TIP_SECS  7.0f

#define LCE_LOAD_SECS      6.0f

#define LCE_SETP_X        120.0f
#define LCE_SETP_W        240.0f

#define LCE_SETP_PAD        8.0f
#define LCE_SETP_INSET      6.0f
#define LCE_SETP_ROW_H    LCE_CHECK_H
#define LCE_SETP_SLIDER_H  (MENU_BIG ? 21.0f : 24.0f)

#define LCE_SETP_OPTIONS_Y  (MENU_BIG ? 30.0f : 63.0f)
#define LCE_SETP_AUDIO_Y   102.0f
#define LCE_SETP_CONTROL_Y 106.0f
#define LCE_SETP_GRAPHICS_Y 82.0f
#define LCE_SETP_UI_Y       76.0f

#if defined(PLATFORM_3DS)
#define LCE_SETP_DESC_X     84.0f
#define LCE_SETP_DESC_W    312.0f
#else
#define LCE_SETP_DESC_X     (MENU_BIG ? 88.0f : 48.0f)
#define LCE_SETP_DESC_W    (MENU_BIG ? 304.0f : 384.0f)
#endif
#define LCE_SETP_DESC_PAD    4.0f

#define LCE_SKIN_TINT_Y     52.0f
#define LCE_SKIN_TINT_H    167.0f
#define LCE_SKIN_TINT      0x60000000u

#define LCE_SKIN_BAR_Y      30.0f

#define LCE_SKIN_BAR_CAP    26.0f

#define LCE_SKIN_PACK_Y     25.0f

#define LCE_SKIN_BAR_LINE_Y (LCE_SKIN_BAR_Y + 15.0f)
#define LCE_SKIN_TAB_BOT    LCE_SKIN_BAR_LINE_Y

#define LCE_SKIN_TAB_CAPY    4.0f
#define LCE_SKIN_PACK_C_DY   4.0f

#define LCE_SKIN_PACK_C_LAP  2.0f
#define LCE_SKIN_PACK_C_GROW 2.0f

#define LCE_SKIN_PACK_W    143.0f
#define LCE_SKIN_PACK_CAP    6.0f
#define LCE_SKIN_PACK_C_X  168.0f

#define LCE_SKIN_PACK_STEP LCE_SKIN_PACK_W
#define LCE_SKIN_PACK_L_X   (LCE_SKIN_PACK_C_X - LCE_SKIN_PACK_STEP)
#define LCE_SKIN_PACK_R_X   (LCE_SKIN_PACK_C_X + LCE_SKIN_PACK_STEP)

#define LCE_SKIN_BAR2_Y    197.0f

#define LCE_SKIN_SEL_X     202.0f

#define LCE_SKIN_SEL_Y     148.0f
#define LCE_SKIN_SEL_W      76.0f
#define LCE_SKIN_SEL_H      14.0f

#define LCE_SKIN_SEL_FILL  0xC8EBA20Fu
#define LCE_SKIN_SEL_EDGE  0xC8323232u
#define LCE_SKIN_NAME_FILL 0xFFA0A0A0u

#define LCE_SKIN_CHAR_Y     78.0f
#define LCE_SKIN_CHAR_H     83.0f
#define LCE_SKIN_NAME_X    168.0f
#define LCE_SKIN_NAME_Y    164.0f
#define LCE_SKIN_NAME_W    144.0f
#define LCE_SKIN_NAME_H     24.0f

#define LCE_HTP_X         132.0f
#define LCE_HTP_Y          (MENU_BIG ? 74.0f : 68.0f)
#define LCE_HTP_W         216.0f
#define LCE_HTP_H         (MENU_BIG ? 156.0f : 180.0f)
#define LCE_HTP_PAD         8.0f
#define LCE_HTP_ROW0       (MENU_BIG ? 80.0f : 76.0f)
#define LCE_HTP_ROWS          (MENU_BIG ? 6 : 7)
#define LCE_HTP_ARROW_Y   (MENU_BIG ? 213.0f : 232.0f)

#if defined(PLATFORM_3DS)
#define LCE_HTP_PANEL_X    84.0f
#else
#define LCE_HTP_PANEL_X     (MENU_BIG ? 88.0f : 8.0f)
#endif
#define LCE_HTP_PANEL_Y    (MENU_BIG ? 30.0f : 14.0f)
#if defined(PLATFORM_3DS)
#define LCE_HTP_PANEL_W   312.0f
#define LCE_HTP_PANEL_WIDE 312.0f
#else
#define LCE_HTP_PANEL_W   (MENU_BIG ? 170.0f : 204.0f)
#define LCE_HTP_PANEL_WIDE (MENU_BIG ? 304.0f : 464.0f)
#endif
#define LCE_HTP_PANEL_H   (MENU_BIG ? 200.0f : 230.0f)
#define LCE_HTP_TEXT_PAD    8.0f

#define LCE_HTP_TEXT_ROWS    (MENU_BIG ? 18 : 21)

#define LCE_HTP_T1_COL    0xFF1E1EC8u
#define LCE_HTP_T2_COL    0xFFD6601Cu
#define LCE_HTP_T3_COL    0xFF24952Au

#if defined(PLATFORM_TV)
#define LCE_HTP_MAX_LINES  256
#else
#define LCE_HTP_MAX_LINES  192
#endif

#define LCE_HTP_IMG_X     (MENU_BIG ? 262.0f : 220.0f)
#define LCE_HTP_IMG_W     (MENU_BIG ? 130.0f : 252.0f)
#define LCE_HTP_IMG_Y      (MENU_BIG ? 30.0f : 14.0f)
#define LCE_HTP_IMG_H     (MENU_BIG ? 200.0f : 230.0f)

#define LCE_CTRL_PANEL_X  103.0f
#define LCE_CTRL_PANEL_Y   77.0f
#define LCE_CTRL_PANEL_W  274.0f
#define LCE_CTRL_PANEL_H   51.0f
#define LCE_CTRL_TITLE_Y   81.0f
#define LCE_CTRL_BTN_Y     95.0f
#define LCE_CTRL_BTN_W     83.0f
#define LCE_CTRL_BTN_X0   109.0f
#define LCE_CTRL_BTN_STEP  89.0f
#define LCE_CTRL_CHECK_Y  110.0f
#define LCE_CTRL_INVERT_X 118.0f
#define LCE_CTRL_PAW_X    243.0f

#define LCE_CTRL_ART_X    144.0f
#define LCE_CTRL_ART_Y    140.0f
#define LCE_CTRL_ART_W    192.0f
#define LCE_CTRL_ART_H    110.0f

#define LCE_CTRL_LEFT_R   140.0f
#define LCE_CTRL_RIGHT_X  340.0f
#define LCE_CTRL_LABEL_Y0 146.0f
#define LCE_CTRL_LABEL_DY  18.0f

#define LCE_CTRL_LINE_COL LCE_ACCENT
#define LCE_CTRL_LINE_DY    4.0f

#define LCE_MSG_X         116.0f

#define LCE_MSG_Y          83.0f
#define LCE_MSG_W         248.0f

#define LCE_MSG_H         106.0f
#define LCE_MSG_PAD        10.0f

#define LCE_MSG_TEXT_Y    (LCE_MSG_Y + 26.0f)
#define LCE_MSG_BTN_Y     (LCE_MSG_Y + 56.0f)

#define LCE_SAVE_MSG_X      90.0f
#define LCE_SAVE_MSG_W     300.0f

#define LCE_SAVE_MSG_Y      58.0f
#define LCE_SAVE_MSG_H     186.0f
#define LCE_SAVE_MSG_BTN_Y 214.0f
#define LCE_SAVE_MSG_TXT_X 108.0f

#define LCE_SAVE_MSG_TXT_Y 142.0f
#define LCE_SAVE_MSG_TXT_W 264.0f

#define LCE_SAVE_ICON_Y     64.0f
#define LCE_SAVE_CHEST_DY   25.0f

#define LCE_SAVE_BOB_PX     5.0f
#define LCE_SAVE_BOB_SECS   2.0f

#if defined(PLATFORM_3DS)
#define LCE_MORE_X        129.0f
#else
#define LCE_MORE_X        (MENU_BIG ? 88.0f : LCE_CREATE_X)
#endif
#define LCE_MORE_W        (MENU_BIG ? 182.0f : LCE_CREATE_W)
#define LCE_MORE_TAB_Y      8.0f

#define LCE_MORE_TAB_H     (MENU_BIG ? 22.0f : 28.0f)

#define LCE_MORE_TAB_W    (LCE_MORE_W * 0.5f)

#define LCE_MORE_TAB_LAP    LA_PANEL_CELL
#define LCE_MORE_TAB_INSET  5.0f

#define LCE_MORE_TAB_OVER   3.0f

#define LCE_MORE_Y         (MENU_BIG ? 54.0f : 38.0f)

#define LCE_MORE_H        (MENU_BIG ? 178.0f : 210.0f)

#define LCE_MORE_TAB_OFF  0xFFC7C7C7u

#define LCE_PANEL_FILL    0xFFC6C6C6u

#define LCE_PANEL_EDGE      3.0f
#define LCE_PANEL_OUTLINE 0xFF000000u
#define LCE_PANEL_LIT     0xFFFFFFFFu
#define LCE_PANEL_SHADE   0xFF555555u

#define LCE_MORE_ROW_X     12.0f
#define LCE_MORE_ROW_W    (LCE_MORE_W - 2.0f * LCE_MORE_ROW_X)
#define LCE_MORE_ROW_Y0     8.0f

#define LCE_MORE_SEED_Y     8.0f

#define LCE_MORE_SEED_H    16.0f
#define LCE_MORE_INFO_Y    40.0f
#define LCE_MORE_WORLD_Y0  56.0f
#define LCE_MORE_GAP        9.0f

#define LCE_MORE_DESC_X   (LCE_MORE_X + LCE_MORE_W - 3.0f)
#define LCE_MORE_DESC_W   (MENU_BIG ? 125.0f : LCE_CREATE_DETAIL_W)
#define LCE_MORE_DESC_Y   (LCE_MORE_Y + 5.0f)
#define LCE_MORE_DESC_H   (LCE_MORE_H - 10.0f)
#define LCE_MORE_DESC_PAD   8.0f
#define LCE_MORE_DESC_LINE LCE_LINE_H

#define LCE_HINT_Y       258.0f

#define LCE_TAB_W         53.0f
#define LCE_TAB_H         42.0f

#endif
