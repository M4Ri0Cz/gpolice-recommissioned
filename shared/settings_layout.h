#ifndef GP_SETTINGS_LAYOUT_H
#define GP_SETTINGS_LAYOUT_H
/* Native settings use the Weapons of Justice frontend's 512 by 256 canvas.
 * Row positions describe both painting and pointer targets. */
enum {
    GP_PAGE_W = 512, GP_PAGE_H = 256,
    GP_PAGE_PLATE_X = 28, GP_PAGE_PLATE_Y = 5, GP_PAGE_PLATE_W = 456, GP_PAGE_PLATE_H = 244,
    GP_LIST_Y = 66, GP_LIST_PITCH = 16, GP_LIST_VISIBLE = 9,
    GP_PRESET_Y = 41, GP_LABEL_X = 48, GP_ARROW_LEFT = 239, GP_ARROW_RIGHT = 442,
    GP_VALUE_X = 263, GP_SLIDER_WIDTH = 89, GP_NUMBER_X = 366, GP_BAR_X = 466,
    GP_CANCEL_X = 72, GP_OK_X = 409, GP_FOOTER_Y = 224,
    GP_CONTROL_LABEL = 44, GP_KEY_X = 249, GP_MOUSE_X = 356,
    GP_OPTIONS_Y = 48, GP_OPTIONS_PITCH = 30
};
#endif
