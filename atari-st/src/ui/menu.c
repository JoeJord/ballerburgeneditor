#include <gem.h>

#include "BALLERED.h"
#include "app_resources.h"
#include "app_alerts.h"
#include "app_logger.h"
#include "menu.h"
#include "document_window.h"

enum
{
    MENU_KEYBOARD_CTRL_MASK = 0x0004, /**< Control modifier bit from evnt_multi(). */
    MENU_KEYBOARD_ALT_MASK = 0x0008, /**< Alt modifier bit from evnt_multi(). */
    MENU_KEYBOARD_SHIFT_MASK = 0x0003, /**< Shift modifier bits from evnt_multi(). */
    MENU_ASCII_CTRL_Z = 26, /**< ASCII code for Ctrl+Z (Control-Z). */
    MENU_ASCII_CTRL_Y = 25, /**< ASCII code for Ctrl+Y (Control-Y). */
    MENU_SCAN_B = 0x30, /**< Atari ST scan code for B. */
    MENU_SCAN_C = 0x2e, /**< Atari ST scan code for C. */
    MENU_SCAN_L = 0x26, /**< Atari ST scan code for L. */
    MENU_SCAN_M = 0x32, /**< Atari ST scan code for M. */
    MENU_SCAN_N = 0x31, /**< Atari ST scan code for N. */
    MENU_SCAN_O = 0x18, /**< Atari ST scan code for O. */
    MENU_SCAN_P = 0x19, /**< Atari ST scan code for P. */
    MENU_SCAN_Q = 0x10, /**< Atari ST scan code for Q. */
    MENU_SCAN_R = 0x13, /**< Atari ST scan code for R. */
    MENU_SCAN_S = 0x1f, /**< Atari ST scan code for S. */
    MENU_SCAN_T = 0x14, /**< Atari ST scan code for T. */
    MENU_SCAN_W = 0x11, /**< Atari ST scan code for W. */
    MENU_SCAN_CURSOR_LEFT = 0x4b, /**< Atari ST scan code for Cursor Left. */
    MENU_SCAN_CURSOR_RIGHT = 0x4d, /**< Atari ST scan code for Cursor Right. */
    MENU_SCAN_INSERT = 0x52, /**< Atari ST scan code for Insert. */
    MENU_SCAN_DELETE = 0x53, /**< Atari ST scan code for Delete. */
    MENU_SCAN_1 = 0x02, /**< Atari ST scan code for 1. */
    MENU_SCAN_2 = 0x03, /**< Atari ST scan code for 2. */
    MENU_SCAN_3 = 0x04, /**< Atari ST scan code for 3. */
    MENU_SCAN_4 = 0x05, /**< Atari ST scan code for 4. */
    MENU_SCAN_5 = 0x06, /**< Atari ST scan code for 5. */
    MENU_SCAN_6 = 0x07, /**< Atari ST scan code for 6. */
    MENU_SCAN_7 = 0x08, /**< Atari ST scan code for 7. */
    MENU_SCAN_8 = 0x09, /**< Atari ST scan code for 8. */
    MENU_SCAN_9 = 0x0a, /**< Atari ST scan code for 9. */
    MENU_SCAN_PLUS = 0x0c, /**< Atari ST scan code for + on main keyboard (Shift+=). */
    MENU_SCAN_MINUS = 0x0d, /**< Atari ST scan code for - on main keyboard (Shift+_). */
    MENU_SCAN_PLUS_NUMPAD = 0x4e, /**< Atari ST scan code for + on numeric keypad. */
    MENU_SCAN_MINUS_NUMPAD = 0x4a /**< Atari ST scan code for - on numeric keypad. */
};

/**
 * Checks whether the Ctrl modifier is present in the keyboard state.
 *
 * @param key_state GEM modifier state returned by evnt_multi().
 * @return Non-zero if Ctrl is pressed, zero otherwise.
 */
static short is_ctrl_pressed(short key_state)
{
    return (key_state & MENU_KEYBOARD_CTRL_MASK) != 0;
}

/**
 * Checks whether the Shift modifier is present in the keyboard state.
 *
 * @param key_state GEM modifier state returned by evnt_multi().
 * @return Non-zero if Shift is pressed, zero otherwise.
 */
static short is_shift_pressed(short key_state)
{
    return (key_state & MENU_KEYBOARD_SHIFT_MASK) != 0;
}

/** Loaded menu tree owned by the resource system. */
static OBJECT *menu_tree;
/** Whether the resource menu is currently installed. */
static short menu_installed;
/** Current enabled state of the File > Close menu item. */
static short close_enabled;
/** Current shared enabled state of File > New and File > Open. */
static short document_creation_enabled;
/** Current enabled state of the Previous Castle menu item. */
static short previous_castle_enabled;
/** Current enabled state of the Next Castle menu item. */
static short next_castle_enabled;
/** Current enabled state of the Delete Castle menu item. */
static short delete_castle_enabled;
/** Current enabled state of the Add Castle menu item. */
static short add_castle_enabled;
/** Current enabled state of the File > Save menu item. */
static short save_enabled;
/** Current enabled state of the File > Save As menu item. */
static short save_as_enabled;
/** Current enabled state of the Edit > Delete menu item. */
static short delete_element_enabled;
/** Current enabled state of the Edit > Undo menu item. */
static short undo_enabled;
/** Current enabled state of the Edit > Redo menu item. */
static short redo_enabled;
/** Current enabled state of the Add Throne menu item. */
static short add_throne_enabled;
/** Current enabled state of the Add Money Storage menu item. */
static short add_money_enabled;
/** Current enabled state of the Add Powder Storage menu item. */
static short add_powder_enabled;
/** Current enabled state of the Add Cannonball Storage menu item. */
static short add_cannonball_enabled;
/** Current enabled state of the Add Cannon menu item. */
static short add_cannon_enabled;
/** Current enabled state of the Add Wind Vane menu item. */
static short add_wind_vane_enabled;
/** Current enabled state of the Add Wall menu item. */
static short add_wall_enabled;
/** Current enabled state of the Add Roof menu item. */
static short add_roof_enabled;
/** Current enabled state of the Zoom In menu item. */
static short zoom_in_enabled;
/** Current enabled state of the Zoom Out menu item. */
static short zoom_out_enabled;
/** Current enabled state of the zoom level menu items (100%-900%, 50%, 30%, 25%). */
static short zoom_levels_enabled;

/**
 * Loads the menu resource and installs its MAIN tree with AES.
 *
 * @return Non-zero if the menu was installed successfully.
 */
short menu_show(void)
{
    if (!app_resources_load())
    {
        app_alerts_show(APP_ALERT_RESOURCES_LOAD_FAILED);
        return 0;
    }

    menu_tree = app_resources_get_main_menu();
    if (!menu_tree)
    {
        app_alerts_show(APP_ALERT_MAIN_MENU_MISSING);
        app_resources_release();
        return 0;
    }

    menu_tree[MENU_ABOUT].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_FILE_NEW].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_FILE_OPEN].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_FILE_CLOSE].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_QUIT].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_UNDO].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_REDO].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_PREV_CASTLE].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_NEXT_CASTLE].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_CASTLE_DEL].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_CASTLE_ADD].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_THRONE_ADD].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_MONEY_ADD].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_POWDER_ADD].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_BALLS_ADD].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_CANNON_ADD].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_VANE_ADD].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_WALL_ADD].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_ROOF_ADD].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_EDIT_DEL].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_ZOOM_IN].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_ZOOM_OUT].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_ZOOM_900].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_ZOOM_800].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_ZOOM_700].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_ZOOM_600].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_ZOOM_500].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_ZOOM_400].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_ZOOM_300].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_ZOOM_200].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_ZOOM_100].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_ZOOM_50].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_ZOOM_30].ob_flags |= OF_SELECTABLE;
    menu_tree[MENU_ZOOM_25].ob_flags |= OF_SELECTABLE;

    previous_castle_enabled = -1;
    next_castle_enabled = -1;
    delete_castle_enabled = -1;
    add_castle_enabled = -1;
    save_enabled = -1;
    save_as_enabled = -1;
    delete_element_enabled = -1;
    undo_enabled = -1;
    redo_enabled = -1;
    add_throne_enabled = -1;
    add_cannon_enabled = -1;
    add_wind_vane_enabled = -1;
    add_wall_enabled = -1;
    add_roof_enabled = -1;
    zoom_in_enabled = -1;
    zoom_out_enabled = -1;
    if (!menu_set_castle_navigation_enabled(0, 0))
    {
        app_logger_write("Unable to disable castle navigation menu items.");
        app_resources_release();
        menu_tree = 0;
        return 0;
    }

    if (!menu_ienable(menu_tree, MENU_FILE_CLOSE, 0))
    {
        app_alerts_show(APP_ALERT_CLOSE_MENU_DISABLE_FAILED);
        app_resources_release();
        menu_tree = 0;
        return 0;
    }
    close_enabled = 0;
    if (!menu_ienable(menu_tree, MENU_FILE_NEW, 1)
        || !menu_ienable(menu_tree, MENU_FILE_OPEN, 1))
    {
        app_alerts_show(APP_ALERT_DOCUMENT_MENU_UPDATE_FAILED);
        app_resources_release();
        menu_tree = 0;
        return 0;
    }
    document_creation_enabled = 1;
    if (!menu_ienable(menu_tree, MENU_FILE_SAVE, 0)
        || !menu_ienable(menu_tree, MENU_FILE_SAVEAS, 0))
    {
        app_alerts_show(APP_ALERT_DOCUMENT_MENU_UPDATE_FAILED);
        app_resources_release();
        menu_tree = 0;
        return 0;
    }
    save_enabled = 0;
    save_as_enabled = 0;
    if (!menu_set_undo_redo_enabled(0, 0))
    {
        app_logger_write("Unable to disable undo and redo menu items.");
        app_resources_release();
        menu_tree = 0;
        return 0;
    }
    if (!menu_ienable(menu_tree, MENU_CANNON_ADD, 0))
    {
        app_alerts_show(APP_ALERT_DOCUMENT_MENU_UPDATE_FAILED);
        app_resources_release();
        menu_tree = 0;
        return 0;
    }
    add_cannon_enabled = 0;
    add_money_enabled = 0;
    add_powder_enabled = 0;
    add_cannonball_enabled = 0;
    add_wall_enabled = 0;
    add_roof_enabled = 0;
    zoom_in_enabled = 0;
    zoom_out_enabled = 0;
    zoom_levels_enabled = 0;
    if (!menu_ienable(menu_tree, MENU_ZOOM_IN, 0)
        || !menu_ienable(menu_tree, MENU_ZOOM_OUT, 0)
        || !menu_ienable(menu_tree, MENU_ZOOM_900, 0)
        || !menu_ienable(menu_tree, MENU_ZOOM_800, 0)
        || !menu_ienable(menu_tree, MENU_ZOOM_700, 0)
        || !menu_ienable(menu_tree, MENU_ZOOM_600, 0)
        || !menu_ienable(menu_tree, MENU_ZOOM_500, 0)
        || !menu_ienable(menu_tree, MENU_ZOOM_400, 0)
        || !menu_ienable(menu_tree, MENU_ZOOM_300, 0)
        || !menu_ienable(menu_tree, MENU_ZOOM_200, 0)
        || !menu_ienable(menu_tree, MENU_ZOOM_100, 0)
        || !menu_ienable(menu_tree, MENU_ZOOM_50, 0)
        || !menu_ienable(menu_tree, MENU_ZOOM_30, 0)
        || !menu_ienable(menu_tree, MENU_ZOOM_25, 0))
    {
        app_alerts_show(APP_ALERT_DOCUMENT_MENU_UPDATE_FAILED);
        app_resources_release();
        menu_tree = 0;
        return 0;
    }

    if (!menu_bar(menu_tree, 1))
    {
        app_alerts_show(APP_ALERT_GEM_MENU_INSTALL_FAILED);
        app_resources_release();
        menu_tree = 0;
        return 0;
    }

    menu_installed = 1;
    return 1;
}

/**
 * Removes the menu bar and releases its loaded resource.
 */
void menu_hide(void)
{
    if (menu_installed)
    {
        menu_bar(menu_tree, 0);
        menu_installed = 0;
    }

    app_resources_release();
    menu_tree = 0;
    close_enabled = 0;
    document_creation_enabled = 0;
    previous_castle_enabled = 0;
    next_castle_enabled = 0;
    delete_castle_enabled = 0;
    add_castle_enabled = 0;
    save_enabled = 0;
    save_as_enabled = 0;
    delete_element_enabled = 0;
    undo_enabled = 0;
    redo_enabled = 0;
    add_cannon_enabled = 0;
    add_money_enabled = 0;
    add_powder_enabled = 0;
    add_cannonball_enabled = 0;
    add_wind_vane_enabled = 0;
    add_wall_enabled = 0;
    add_roof_enabled = 0;
    zoom_in_enabled = 0;
    zoom_out_enabled = 0;
    zoom_levels_enabled = 0;
}

/**
 * Enables or disables the File > Close menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_close_enabled(short enabled)
{
    short new_state;

    new_state = enabled != 0;
    if (new_state == close_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_FILE_CLOSE, new_state))
    {
        return 0;
    }

    close_enabled = new_state;
    app_logger_write(
        new_state
            ? "File > Close menu item enabled."
            : "File > Close menu item disabled."
    );
    return 1;
}

/**
 * Enables or disables the File > New and File > Open menu items together.
 *
 * @param enabled Non-zero to enable both items.
 * @return Non-zero if AES updated both menu items successfully.
 */
short menu_set_document_creation_enabled(short enabled)
{
    short new_state;

    new_state = enabled != 0;
    if (new_state == document_creation_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_FILE_NEW, new_state)
        || !menu_ienable(menu_tree, MENU_FILE_OPEN, new_state))
    {
        return 0;
    }

    document_creation_enabled = new_state;
    app_logger_write(
        new_state
            ? "File > New and File > Open menu items enabled."
            : "File > New and File > Open menu items disabled."
    );
    return 1;
}

/**
 * Enables or disables the Previous Castle and Next Castle menu items.
 *
 * @param previous_enabled Non-zero to enable Previous Castle.
 * @param next_enabled Non-zero to enable Next Castle.
 * @return Non-zero if AES updated the menu items successfully.
 */
short menu_set_castle_navigation_enabled(
    short previous_enabled,
    short next_enabled
)
{
    short new_previous_state;
    short new_next_state;

    new_previous_state = previous_enabled != 0;
    new_next_state = next_enabled != 0;

    if (new_previous_state != previous_castle_enabled)
    {
        if (!menu_ienable(menu_tree, MENU_PREV_CASTLE, new_previous_state))
        {
            return 0;
        }
        previous_castle_enabled = new_previous_state;
        app_logger_write(
            new_previous_state
                ? "Previous Castle menu item enabled."
                : "Previous Castle menu item disabled."
        );
    }

    if (new_next_state != next_castle_enabled)
    {
        if (!menu_ienable(menu_tree, MENU_NEXT_CASTLE, new_next_state))
        {
            return 0;
        }
        next_castle_enabled = new_next_state;
        app_logger_write(
            new_next_state
                ? "Next Castle menu item enabled."
                : "Next Castle menu item disabled."
        );
    }

    return 1;
}

/**
 * Enables or disables the Delete Castle menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_delete_castle_enabled(short enabled)
{
    short new_state;

    new_state = enabled != 0;
    if (new_state == delete_castle_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_CASTLE_DEL, new_state))
    {
        return 0;
    }

    delete_castle_enabled = new_state;
    app_logger_write(
        new_state
            ? "Delete Castle menu item enabled."
            : "Delete Castle menu item disabled."
    );
    return 1;
}

/**
 * Enables or disables the Add Castle menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_castle_enabled(short enabled)
{
    short new_state;

    new_state = enabled != 0;
    if (new_state == add_castle_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_CASTLE_ADD, new_state))
    {
        return 0;
    }

    add_castle_enabled = new_state;
    app_logger_write(
        new_state
            ? "Add Castle menu item enabled."
            : "Add Castle menu item disabled."
    );
    return 1;
}

/**
 * Enables or disables the File > Save menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_save_enabled(short enabled)
{
    short new_state;

    new_state = enabled != 0;
    if (new_state == save_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_FILE_SAVE, new_state))
    {
        return 0;
    }

    save_enabled = new_state;
    app_logger_write(
        new_state
            ? "File > Save menu item enabled."
            : "File > Save menu item disabled."
    );
    return 1;
}

/**
 * Enables or disables the File > Save As menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_save_as_enabled(short enabled)
{
    short new_state;

    new_state = enabled != 0;
    if (new_state == save_as_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_FILE_SAVEAS, new_state))
    {
        return 0;
    }

    save_as_enabled = new_state;
    app_logger_write(
        new_state
            ? "File > Save As menu item enabled."
            : "File > Save As menu item disabled."
    );
    return 1;
}

/**
 * Enables or disables the Edit > Delete menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_delete_element_enabled(short enabled)
{
    short new_state;

    new_state = enabled != 0;
    if (new_state == delete_element_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_EDIT_DEL, new_state))
    {
        return 0;
    }

    delete_element_enabled = new_state;
    app_logger_write(
        new_state
            ? "Edit > Delete menu item enabled."
            : "Edit > Delete menu item disabled."
    );
    return 1;
}

/**
 * Enables or disables the Edit > Undo and Edit > Redo menu items.
 *
 * @param undo_enabled_value Non-zero to enable Undo.
 * @param redo_enabled_value Non-zero to enable Redo.
 * @return Non-zero if AES updated the menu items successfully.
 */
short menu_set_undo_redo_enabled(
    short undo_enabled_value,
    short redo_enabled_value
)
{
    short new_undo_state;
    short new_redo_state;

    new_undo_state = undo_enabled_value != 0;
    new_redo_state = redo_enabled_value != 0;
    if (new_undo_state == undo_enabled && new_redo_state == redo_enabled)
    {
        return 1;
    }

    if ((new_undo_state != undo_enabled
            && !menu_ienable(menu_tree, MENU_UNDO, new_undo_state))
        || (new_redo_state != redo_enabled
            && !menu_ienable(menu_tree, MENU_REDO, new_redo_state)))
    {
        return 0;
    }

    undo_enabled = new_undo_state;
    redo_enabled = new_redo_state;
    app_logger_write("Updated undo and redo menu item states.");
    return 1;
}

/**
 * Enables or disables the Add Throne menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_throne_enabled(short enabled)
{
    short new_state;

    new_state = enabled != 0;
    if (new_state == add_throne_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_THRONE_ADD, new_state))
    {
        return 0;
    }

    add_throne_enabled = new_state;
    app_logger_write(
        new_state
            ? "Add Throne menu item enabled."
            : "Add Throne menu item disabled."
    );
    return 1;
}

/**
 * Enables or disables the Add Money Storage menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_money_enabled(short enabled)
{
    short new_state;

    new_state = enabled != 0;
    if (new_state == add_money_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_MONEY_ADD, new_state))
    {
        return 0;
    }

    add_money_enabled = new_state;
    app_logger_write(
        new_state
            ? "Add Money Storage menu item enabled."
            : "Add Money Storage menu item disabled."
    );
    return 1;
}

/**
 * Enables or disables the Add Powder Storage menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_powder_enabled(short enabled)
{
    short new_state;

    new_state = enabled != 0;
    if (new_state == add_powder_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_POWDER_ADD, new_state))
    {
        return 0;
    }

    add_powder_enabled = new_state;
    app_logger_write(
        new_state
            ? "Add Powder Storage menu item enabled."
            : "Add Powder Storage menu item disabled."
    );
    return 1;
}

/**
 * Enables or disables the Add Cannonball Storage menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_cannonball_enabled(short enabled)
{
    short new_state;

    new_state = enabled != 0;
    if (new_state == add_cannonball_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_BALLS_ADD, new_state))
    {
        return 0;
    }

    add_cannonball_enabled = new_state;
    app_logger_write(
        new_state
            ? "Add Cannonball Storage menu item enabled."
            : "Add Cannonball Storage menu item disabled."
    );
    return 1;
}

/**
 * Enables or disables the Add Cannon menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_cannon_enabled(short enabled)
{
    short new_state;

    new_state = enabled != 0;
    if (new_state == add_cannon_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_CANNON_ADD, new_state))
    {
        return 0;
    }

    add_cannon_enabled = new_state;
    app_logger_write(
        new_state
            ? "Add Cannon menu item enabled."
            : "Add Cannon menu item disabled."
    );
    return 1;
}

/**
 * Enables or disables the Add Wind Vane menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_wind_vane_enabled(short enabled)
{
    short new_state;

    new_state = enabled != 0;
    if (new_state == add_wind_vane_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_VANE_ADD, new_state))
    {
        return 0;
    }

    add_wind_vane_enabled = new_state;
    app_logger_write(
        new_state
            ? "Add Wind Vane menu item enabled."
            : "Add Wind Vane menu item disabled."
    );
    return 1;
}

/**
 * Enables or disables the Add Wall menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_wall_enabled(short enabled)
{
    short new_state;

    new_state = enabled != 0;
    if (new_state == add_wall_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_WALL_ADD, new_state))
    {
        return 0;
    }

    add_wall_enabled = new_state;
    app_logger_write(
        new_state
            ? "Add Wall menu item enabled."
            : "Add Wall menu item disabled."
    );
    return 1;
}

/**
 * Enables or disables the Add Roof menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_roof_enabled(short enabled)
{
    short new_state;

    new_state = enabled != 0;
    if (new_state == add_roof_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_ROOF_ADD, new_state))
    {
        return 0;
    }

    add_roof_enabled = new_state;
    app_logger_write(
        new_state
            ? "Add Roof menu item enabled."
            : "Add Roof menu item disabled."
    );
    return 1;
}

/**
 * Enables or disables the Zoom In, Zoom Out, and zoom level menu items together.
 *
 * @param enabled Non-zero to enable all zoom menu items.
 * @return Non-zero if AES updated all menu items successfully.
 */
short menu_set_zoom_enabled(short enabled)
{
    short new_state;
    short can_zoom_in;
    short can_zoom_out;

    new_state = enabled != 0;
    can_zoom_in = new_state && document_window_can_zoom_in();
    can_zoom_out = new_state && document_window_can_zoom_out();

    if (can_zoom_in == zoom_in_enabled && can_zoom_out == zoom_out_enabled)
    {
        return 1;
    }

    if (!menu_ienable(menu_tree, MENU_ZOOM_IN, can_zoom_in)
        || !menu_ienable(menu_tree, MENU_ZOOM_OUT, can_zoom_out)
        || !menu_ienable(menu_tree, MENU_ZOOM_900, new_state)
        || !menu_ienable(menu_tree, MENU_ZOOM_800, new_state)
        || !menu_ienable(menu_tree, MENU_ZOOM_700, new_state)
        || !menu_ienable(menu_tree, MENU_ZOOM_600, new_state)
        || !menu_ienable(menu_tree, MENU_ZOOM_500, new_state)
        || !menu_ienable(menu_tree, MENU_ZOOM_400, new_state)
        || !menu_ienable(menu_tree, MENU_ZOOM_300, new_state)
        || !menu_ienable(menu_tree, MENU_ZOOM_200, new_state)
        || !menu_ienable(menu_tree, MENU_ZOOM_100, new_state)
        || !menu_ienable(menu_tree, MENU_ZOOM_50, new_state)
        || !menu_ienable(menu_tree, MENU_ZOOM_30, new_state)
        || !menu_ienable(menu_tree, MENU_ZOOM_25, new_state))
    {
        return 0;
    }

    zoom_in_enabled = can_zoom_in;
    zoom_out_enabled = can_zoom_out;
    zoom_levels_enabled = new_state;
    app_logger_write(
        new_state
            ? "Zoom menu items enabled."
            : "Zoom menu items disabled."
    );
    return 1;
}

/**
 * Handles a message from AES and normalizes selected menu titles.
 *
 * @param message Eight-word AES message buffer.
 * @return The menu action selected by the user, or MENU_ACTION_NONE.
 */
MenuAction menu_handle_message(const short message[8])
{
    /** Application action resulting from the selected resource object. */
    MenuAction action;

    if (message[0] != MN_SELECTED)
    {
        return MENU_ACTION_NONE;
    }

    switch (message[4])
    {
        case MENU_FILE_NEW:
            action = MENU_ACTION_NEW;
            break;

        case MENU_FILE_OPEN:
            action = MENU_ACTION_OPEN;
            break;

        case MENU_FILE_CLOSE:
            action = MENU_ACTION_CLOSE;
            break;

        case MENU_FILE_SAVE:
            action = MENU_ACTION_SAVE;
            break;

        case MENU_FILE_SAVEAS:
            action = MENU_ACTION_SAVE_AS;
            break;

        case MENU_ABOUT:
            action = MENU_ACTION_ABOUT;
            break;

        case MENU_QUIT:
            action = MENU_ACTION_QUIT;
            break;

        case MENU_UNDO:
            action = MENU_ACTION_UNDO;
            break;

        case MENU_REDO:
            action = MENU_ACTION_REDO;
            break;

        case MENU_PREV_CASTLE:
            action = MENU_ACTION_PREVIOUS_CASTLE;
            break;

        case MENU_NEXT_CASTLE:
            action = MENU_ACTION_NEXT_CASTLE;
            break;

        case MENU_CASTLE_DEL:
            action = MENU_ACTION_DELETE_CASTLE;
            break;

        case MENU_CASTLE_ADD:
            action = MENU_ACTION_ADD_CASTLE;
            break;

        case MENU_THRONE_ADD:
            action = MENU_ACTION_ADD_THRONE;
            break;

        case MENU_MONEY_ADD:
            action = MENU_ACTION_ADD_MONEY_STORAGE;
            break;

        case MENU_POWDER_ADD:
            action = MENU_ACTION_ADD_POWDER_STORAGE;
            break;

        case MENU_BALLS_ADD:
            action = MENU_ACTION_ADD_BALL_STORAGE;
            break;

        case MENU_CANNON_ADD:
            action = MENU_ACTION_ADD_CANNON;
            break;

        case MENU_VANE_ADD:
            action = MENU_ACTION_ADD_WIND_VANE;
            break;

        case MENU_WALL_ADD:
            action = MENU_ACTION_ADD_WALL;
            break;

        case MENU_ROOF_ADD:
            action = MENU_ACTION_ADD_ROOF;
            break;

        case MENU_EDIT_DEL:
            action = MENU_ACTION_DELETE_ELEMENT;
            break;

        case MENU_ZOOM_IN:
            action = MENU_ACTION_ZOOM_IN;
            break;

        case MENU_ZOOM_OUT:
            action = MENU_ACTION_ZOOM_OUT;
            break;

        case MENU_ZOOM_900:
            action = MENU_ACTION_ZOOM_900;
            break;

        case MENU_ZOOM_800:
            action = MENU_ACTION_ZOOM_800;
            break;

        case MENU_ZOOM_700:
            action = MENU_ACTION_ZOOM_700;
            break;

        case MENU_ZOOM_600:
            action = MENU_ACTION_ZOOM_600;
            break;

        case MENU_ZOOM_500:
            action = MENU_ACTION_ZOOM_500;
            break;

        case MENU_ZOOM_400:
            action = MENU_ACTION_ZOOM_400;
            break;

        case MENU_ZOOM_300:
            action = MENU_ACTION_ZOOM_300;
            break;

        case MENU_ZOOM_200:
            action = MENU_ACTION_ZOOM_200;
            break;

        case MENU_ZOOM_100:
            action = MENU_ACTION_ZOOM_100;
            break;

        case MENU_ZOOM_50:
            action = MENU_ACTION_ZOOM_50;
            break;

        case MENU_ZOOM_30:
            action = MENU_ACTION_ZOOM_30;
            break;

        case MENU_ZOOM_25:
            action = MENU_ACTION_ZOOM_25;
            break;

        default:
            action = MENU_ACTION_NONE;
            break;
    }

    menu_tnormal(menu_tree, message[3], 1);
    return action;
}

/**
 * Translates keyboard shortcuts into their enabled menu actions.
 * File-menu shortcuts require Ctrl; Delete key works without modifiers.
 *
 * @param key GEM keyboard code returned by evnt_multi().
 * @param key_state GEM modifier state returned by evnt_multi().
 * @return The matching action, or MENU_ACTION_NONE if no active shortcut matches.
 */
MenuAction menu_handle_key(short key, short key_state)
{
    short scan_code;
    short ascii_code;

    if (key_state & MENU_KEYBOARD_ALT_MASK)
    {
        return MENU_ACTION_NONE;
    }

    scan_code = (short)(((unsigned short)key >> 8) & 0x00ff);
    ascii_code = key & 0xff;

    /* Check ASCII codes for +, -, Z, and Y (portable across keyboard layouts) */
    if (ascii_code == '+' && zoom_in_enabled)
    {
        return MENU_ACTION_ZOOM_IN;
    }
    if (ascii_code == '-' && zoom_out_enabled)
    {
        return MENU_ACTION_ZOOM_OUT;
    }
    if (is_ctrl_pressed(key_state))
    {
        if (ascii_code == MENU_ASCII_CTRL_Z)
        {
            return undo_enabled ? MENU_ACTION_UNDO : MENU_ACTION_NONE;
        }
        if (ascii_code == MENU_ASCII_CTRL_Y)
        {
            return redo_enabled ? MENU_ACTION_REDO : MENU_ACTION_NONE;
        }
    }

    switch (scan_code)
    {
        case MENU_SCAN_B:
            return is_ctrl_pressed(key_state) && is_shift_pressed(key_state) && add_cannonball_enabled
                ? MENU_ACTION_ADD_BALL_STORAGE
                : MENU_ACTION_NONE;

        case MENU_SCAN_C:
            return is_ctrl_pressed(key_state) && is_shift_pressed(key_state) && add_cannon_enabled
                ? MENU_ACTION_ADD_CANNON
                : MENU_ACTION_NONE;

        case MENU_SCAN_L:
            return is_ctrl_pressed(key_state) && is_shift_pressed(key_state) && add_wall_enabled
                ? MENU_ACTION_ADD_WALL
                : MENU_ACTION_NONE;

        case MENU_SCAN_M:
            return is_ctrl_pressed(key_state) && is_shift_pressed(key_state) && add_money_enabled
                ? MENU_ACTION_ADD_MONEY_STORAGE
                : MENU_ACTION_NONE;

        case MENU_SCAN_N:
            return is_ctrl_pressed(key_state) && document_creation_enabled
                ? MENU_ACTION_NEW
                : MENU_ACTION_NONE;

        case MENU_SCAN_O:
            return is_ctrl_pressed(key_state) && document_creation_enabled
                ? MENU_ACTION_OPEN
                : MENU_ACTION_NONE;

        case MENU_SCAN_P:
            return is_ctrl_pressed(key_state) && is_shift_pressed(key_state) && add_powder_enabled
                ? MENU_ACTION_ADD_POWDER_STORAGE
                : MENU_ACTION_NONE;

        case MENU_SCAN_Q:
            return is_ctrl_pressed(key_state)
                ? MENU_ACTION_QUIT
                : MENU_ACTION_NONE;

        case MENU_SCAN_R:
            return is_ctrl_pressed(key_state) && is_shift_pressed(key_state) && add_roof_enabled
                ? MENU_ACTION_ADD_ROOF
                : MENU_ACTION_NONE;

        case MENU_SCAN_S:
            if (is_ctrl_pressed(key_state) && is_shift_pressed(key_state))
            {
                return save_as_enabled
                    ? MENU_ACTION_SAVE_AS
                    : MENU_ACTION_NONE;
            }
            return is_ctrl_pressed(key_state) && save_enabled
                ? MENU_ACTION_SAVE
                : MENU_ACTION_NONE;

        case MENU_SCAN_T:
            return is_ctrl_pressed(key_state) && is_shift_pressed(key_state) && add_throne_enabled
                ? MENU_ACTION_ADD_THRONE
                : MENU_ACTION_NONE;

        case MENU_SCAN_W:
            if (is_ctrl_pressed(key_state) && is_shift_pressed(key_state))
            {
                return add_wind_vane_enabled
                    ? MENU_ACTION_ADD_WIND_VANE
                    : MENU_ACTION_NONE;
            }
            return is_ctrl_pressed(key_state) && close_enabled
                ? MENU_ACTION_CLOSE
                : MENU_ACTION_NONE;

        case MENU_SCAN_DELETE:
            if (is_ctrl_pressed(key_state) && is_shift_pressed(key_state))
            {
                return delete_castle_enabled
                    ? MENU_ACTION_DELETE_CASTLE
                    : MENU_ACTION_NONE;
            }
            return delete_element_enabled
                ? MENU_ACTION_DELETE_ELEMENT
                : MENU_ACTION_NONE;

        case MENU_SCAN_INSERT:
            return is_ctrl_pressed(key_state) && is_shift_pressed(key_state) && add_castle_enabled
                ? MENU_ACTION_ADD_CASTLE
                : MENU_ACTION_NONE;

        case MENU_SCAN_CURSOR_LEFT:
            return is_shift_pressed(key_state) && previous_castle_enabled
                ? MENU_ACTION_PREVIOUS_CASTLE
                : MENU_ACTION_NONE;

        case MENU_SCAN_CURSOR_RIGHT:
            return is_shift_pressed(key_state) && next_castle_enabled
                ? MENU_ACTION_NEXT_CASTLE
                : MENU_ACTION_NONE;

        case MENU_SCAN_PLUS:
        case MENU_SCAN_PLUS_NUMPAD:
            return zoom_in_enabled
                ? MENU_ACTION_ZOOM_IN
                : MENU_ACTION_NONE;

        case MENU_SCAN_MINUS:
        case MENU_SCAN_MINUS_NUMPAD:
            return zoom_out_enabled
                ? MENU_ACTION_ZOOM_OUT
                : MENU_ACTION_NONE;

        case MENU_SCAN_1:
            return is_ctrl_pressed(key_state) && zoom_levels_enabled
                ? MENU_ACTION_ZOOM_100
                : MENU_ACTION_NONE;

        case MENU_SCAN_2:
            if (is_ctrl_pressed(key_state) && is_shift_pressed(key_state))
            {
                return zoom_levels_enabled
                    ? MENU_ACTION_ZOOM_50
                    : MENU_ACTION_NONE;
            }
            return is_ctrl_pressed(key_state) && zoom_levels_enabled
                ? MENU_ACTION_ZOOM_200
                : MENU_ACTION_NONE;

        case MENU_SCAN_3:
            if (is_ctrl_pressed(key_state) && is_shift_pressed(key_state))
            {
                return zoom_levels_enabled
                    ? MENU_ACTION_ZOOM_30
                    : MENU_ACTION_NONE;
            }
            return is_ctrl_pressed(key_state) && zoom_levels_enabled
                ? MENU_ACTION_ZOOM_300
                : MENU_ACTION_NONE;

        case MENU_SCAN_4:
            if (is_ctrl_pressed(key_state) && is_shift_pressed(key_state))
            {
                return zoom_levels_enabled
                    ? MENU_ACTION_ZOOM_25
                    : MENU_ACTION_NONE;
            }
            return is_ctrl_pressed(key_state) && zoom_levels_enabled
                ? MENU_ACTION_ZOOM_400
                : MENU_ACTION_NONE;

        case MENU_SCAN_5:
            return is_ctrl_pressed(key_state) && !is_shift_pressed(key_state)
                && zoom_levels_enabled
                ? MENU_ACTION_ZOOM_500
                : MENU_ACTION_NONE;

        case MENU_SCAN_6:
            return is_ctrl_pressed(key_state) && !is_shift_pressed(key_state)
                && zoom_levels_enabled
                ? MENU_ACTION_ZOOM_600
                : MENU_ACTION_NONE;

        case MENU_SCAN_7:
            return is_ctrl_pressed(key_state) && !is_shift_pressed(key_state)
                && zoom_levels_enabled
                ? MENU_ACTION_ZOOM_700
                : MENU_ACTION_NONE;

        case MENU_SCAN_8:
            return is_ctrl_pressed(key_state) && !is_shift_pressed(key_state)
                && zoom_levels_enabled
                ? MENU_ACTION_ZOOM_800
                : MENU_ACTION_NONE;

        case MENU_SCAN_9:
            return is_ctrl_pressed(key_state) && !is_shift_pressed(key_state)
                && zoom_levels_enabled
                ? MENU_ACTION_ZOOM_900
                : MENU_ACTION_NONE;

        default:
            return MENU_ACTION_NONE;
    }
}
