#ifndef BALLERBURGENEDITOR_ATARI_ST_MENU_H
#define BALLERBURGENEDITOR_ATARI_ST_MENU_H

#include <gem.h>

/**
 * Actions reported by the GEM menu and toolbar event handlers.
 */
typedef enum
{
    /** No actionable menu selection was present in the AES message. */
    MENU_ACTION_NONE,
    /** The user selected the New document item. */
    MENU_ACTION_NEW,
    /** The user selected the Open document item. */
    MENU_ACTION_OPEN,
    /** The user selected the Close document item. */
    MENU_ACTION_CLOSE,
    /** The user requested saving the active document. */
    MENU_ACTION_SAVE,
    /** The user requested saving the active document with a new filename. */
    MENU_ACTION_SAVE_AS,
    /** The user selected the application information item. */
    MENU_ACTION_ABOUT,
    /** The user selected the quit item. */
    MENU_ACTION_QUIT,
    /** The user requested undoing the latest document change. */
    MENU_ACTION_UNDO,
    /** The user requested redoing the latest undone document change. */
    MENU_ACTION_REDO,
    /** The user requested the previous castle in the active document. */
    MENU_ACTION_PREVIOUS_CASTLE,
    /** The user requested the next castle in the active document. */
    MENU_ACTION_NEXT_CASTLE,
    /** The user requested removing the current castle. */
    MENU_ACTION_DELETE_CASTLE,
    /** The user requested adding a castle. */
    MENU_ACTION_ADD_CASTLE,
    /** The user requested adding the throne. */
    MENU_ACTION_ADD_THRONE,
    /** The user requested adding the money storage area. */
    MENU_ACTION_ADD_MONEY_STORAGE,
    /** The user requested adding the powder storage area. */
    MENU_ACTION_ADD_POWDER_STORAGE,
    /** The user requested adding the cannonball storage area. */
    MENU_ACTION_ADD_BALL_STORAGE,
    /** The user requested adding a cannon. */
    MENU_ACTION_ADD_CANNON,
    /** The user requested adding the wind vane. */
    MENU_ACTION_ADD_WIND_VANE,
    /** The user requested creating a wall polygon. */
    MENU_ACTION_ADD_WALL,
    /** The user requested creating a roof polygon. */
    MENU_ACTION_ADD_ROOF,
    /** The user requested deleting the selected editor element. */
    MENU_ACTION_DELETE_ELEMENT,
    /** The user requested zooming in. */
    MENU_ACTION_ZOOM_IN,
    /** The user requested zooming out. */
    MENU_ACTION_ZOOM_OUT,
    /** The user requested zooming to 900%. */
    MENU_ACTION_ZOOM_900,
    /** The user requested zooming to 800%. */
    MENU_ACTION_ZOOM_800,
    /** The user requested zooming to 700%. */
    MENU_ACTION_ZOOM_700,
    /** The user requested zooming to 600%. */
    MENU_ACTION_ZOOM_600,
    /** The user requested zooming to 500%. */
    MENU_ACTION_ZOOM_500,
    /** The user requested zooming to 400%. */
    MENU_ACTION_ZOOM_400,
    /** The user requested zooming to 300%. */
    MENU_ACTION_ZOOM_300,
    /** The user requested zooming to 200%. */
    MENU_ACTION_ZOOM_200,
    /** The user requested zooming to 100%. */
    MENU_ACTION_ZOOM_100,
    /** The user requested zooming to 50%. */
    MENU_ACTION_ZOOM_50,
    /** The user requested zooming to 30%. */
    MENU_ACTION_ZOOM_30,
    /** The user requested zooming to 25%. */
    MENU_ACTION_ZOOM_25
} MenuAction;

/**
 * Loads and displays the application's resource-defined GEM menu bar.
 *
 * @return Non-zero if the resource and menu bar were loaded successfully.
 */
short menu_show(void);

/**
 * Hides the application's GEM menu bar.
 */
void menu_hide(void);

/**
 * Enables or disables the File > Close menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_close_enabled(short enabled);

/**
 * Enables or disables the File > New and File > Open menu items together.
 *
 * @param enabled Non-zero to enable both items.
 * @return Non-zero if AES updated both menu items successfully.
 */
short menu_set_document_creation_enabled(short enabled);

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
);

/**
 * Enables or disables the Delete Castle menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_delete_castle_enabled(short enabled);

/**
 * Enables or disables the Add Castle menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_castle_enabled(short enabled);

/**
 * Enables or disables the File > Save menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_save_enabled(short enabled);

/**
 * Enables or disables the File > Save As menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_save_as_enabled(short enabled);

/**
 * Enables or disables the Edit > Delete menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_delete_element_enabled(short enabled);

/**
 * Enables or disables the Edit > Undo and Edit > Redo menu items.
 *
 * @param undo_enabled Non-zero to enable Undo.
 * @param redo_enabled Non-zero to enable Redo.
 * @return Non-zero if AES updated the menu items successfully.
 */
short menu_set_undo_redo_enabled(short undo_enabled, short redo_enabled);

/**
 * Enables or disables the Add Throne menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_throne_enabled(short enabled);

/**
 * Enables or disables the Add Money Storage menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_money_enabled(short enabled);

/**
 * Enables or disables the Add Powder Storage menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_powder_enabled(short enabled);

/**
 * Enables or disables the Add Cannonball Storage menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_cannonball_enabled(short enabled);

/**
 * Enables or disables the Add Cannon menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_cannon_enabled(short enabled);

/**
 * Enables or disables the Add Wind Vane menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_wind_vane_enabled(short enabled);

/**
 * Enables or disables the Add Wall menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_wall_enabled(short enabled);

/**
 * Enables or disables the Add Roof menu item.
 *
 * @param enabled Non-zero to enable the item.
 * @return Non-zero if AES updated the menu item successfully.
 */
short menu_set_add_roof_enabled(short enabled);

/**
 * Enables or disables the Zoom In and Zoom Out menu items together.
 *
 * @param enabled Non-zero to enable both items.
 * @return Non-zero if AES updated both menu items successfully.
 */
short menu_set_zoom_enabled(short enabled);

/**
 * Handles a message from the application's AES event loop.
 *
 * @param message Eight-word AES message buffer.
 * @return The selected menu action, or MENU_ACTION_NONE for other messages.
 */
MenuAction menu_handle_message(const short message[8]);

/**
 * Translates a Ctrl-key shortcut into its enabled File-menu action.
 *
 * @param key GEM keyboard code returned by evnt_multi().
 * @param key_state GEM modifier state returned by evnt_multi().
 * @return The matching action, or MENU_ACTION_NONE if no active shortcut matches.
 */
MenuAction menu_handle_key(short key, short key_state);

#endif
