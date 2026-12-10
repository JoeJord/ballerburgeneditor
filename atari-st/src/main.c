#include <gem.h>
#include <osbind.h>
#include <stdio.h>

#include "about_dialog.h"
#include "app_alerts.h"
#include "app_logger.h"
#include "app_resources.h"
#include "castle_data.h"
#include "document_window.h"
#include "file_open.h"
#include "menu.h"
#include "property_palette.h"
#include "toolbar.h"

/** Interval in milliseconds for refreshing polygon edge hover feedback. */
#define MOUSE_HOVER_POLL_INTERVAL 50L

/**
 * Cancels polygon creation if the action is not polygon-related.
 *
 * @param action The menu action being processed.
 */
static void cancel_polygon_creation_if_needed(MenuAction action)
{
    if (action == MENU_ACTION_ADD_WALL
        || action == MENU_ACTION_ADD_ROOF
        || action == MENU_ACTION_NONE)
    {
        return;
    }
    document_window_cancel_polygon_creation();
}

/**
 * Verifies that the Atari ST is running in its high-resolution monochrome mode.
 *
 * @return Non-zero if the current resolution is supported; otherwise displays
 *         an alert and returns zero.
 */
static int check_display_mode(void)
{
    if (Getrez() >= 2)
    {
        return 1;
    }

    app_alerts_show(APP_ALERT_DISPLAY_MODE_UNSUPPORTED);
    return 0;
}

/**
 * Initializes GEM and coordinates the application's event loop.
 *
 * @return 0 after a normal quit, or a non-zero value when GEM
 *         initialization fails.
 */
int main(void)
{
    /** AES application identifier returned by appl_init(). */
    short application_id;
    /** Eight-word buffer filled by evnt_multi(). */
    short message[8];
    /** Full path returned by the GEM file selector. */
    const char *selected_path;
    /** Action requested by a selected menu item. */
    MenuAction action;
    /** Whether the application should continue waiting for messages. */
    int running;
    /** Events returned by evnt_multi(). */
    short event_flags;
    /** Mouse position and state returned by evnt_multi(). */
    short mouse_x;
    short mouse_y;
    short mouse_button;
    short key_state;
    short key;
    short clicks;

    if (!app_logger_open())
    {
        application_id = appl_init();
        if (application_id >= 0)
        {
            app_alerts_show(APP_ALERT_LOG_OPEN_FAILED);
            app_resources_release();
            appl_exit();
        }
        return 1;
    }
    app_logger_write("Initializing AES.");

    application_id = appl_init();
    if (application_id < 0)
    {
        app_logger_write("AES initialization failed.");
        app_logger_close();
        return 1;
    }
    app_logger_write("AES initialized.");

    if (!check_display_mode())
    {
        app_logger_write("Unsupported display mode; exiting.");
        app_resources_release();
        appl_exit();
        app_logger_close();
        return 1;
    }
    app_logger_write("Display mode accepted.");

    if (!menu_show())
    {
        app_logger_write("Menu initialization failed; exiting.");
        appl_exit();
        app_logger_close();
        return 1;
    }
    app_logger_write("Starting toolbar initialization.");
    if (!toolbar_show())
    {
        app_logger_write("Toolbar initialization failed; exiting.");
        menu_hide();
        appl_exit();
        app_logger_close();
        return 1;
    }
    app_logger_write("Toolbar initialization complete.");
    app_logger_write("Starting property palette initialization.");
    if (!property_palette_show())
    {
        app_logger_write("Property palette initialization failed; exiting.");
        toolbar_hide();
        menu_hide();
        appl_exit();
        app_logger_close();
        return 1;
    }
    app_logger_write("Property palette initialization complete.");
    /* Restore the standard application cursor after AES startup. */
    graf_mouse(ARROW, 0);
    running = 1;
    while (running)
    {
        event_flags = evnt_multi(MU_MESAG | MU_BUTTON | MU_KEYBD | MU_TIMER,
            1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, message,
            MOUSE_HOVER_POLL_INTERVAL, &mouse_x, &mouse_y, &mouse_button,
            &key_state, &key, &clicks);
        if (event_flags & MU_TIMER)
        {
            document_window_handle_mouse_move(mouse_x, mouse_y);
        }
        action = MENU_ACTION_NONE;
        if (event_flags & MU_MESAG)
        {
            if (message[0] == AP_TERM)
            {
                app_logger_write("Received AP_TERM message.");
                if (document_window_has_unsaved_changes())
                {
                    if (!document_window_close_all())
                    {
                        continue;
                    }
                }
                running = 0;
                continue;
            }
            action = menu_handle_message(message);
            document_window_handle_message(message);
            toolbar_handle_message(message);
            property_palette_handle_message(message);
        }
        if ((event_flags & MU_BUTTON) && action == MENU_ACTION_NONE)
        {
            action = toolbar_handle_click(mouse_x, mouse_y);
            if (action == MENU_ACTION_NONE)
            {
                if (!property_palette_handle_click(mouse_x, mouse_y))
                {
                    document_window_handle_click(mouse_x, mouse_y);
                    document_window_handle_mouse_move(mouse_x, mouse_y);
                }
            }
        }
        if ((event_flags & MU_KEYBD) && action == MENU_ACTION_NONE)
        {
            if (!property_palette_handle_key(key))
            {
                if (!document_window_handle_key(key))
                {
                    action = menu_handle_key(key, key_state);
                }
            }
        }
        cancel_polygon_creation_if_needed(action);
        switch (action)
        {
            case MENU_ACTION_NEW:
                app_logger_write("Action: New document.");
                document_window_create();
                break;

            case MENU_ACTION_OPEN:
            {
                short selection_result;

                if (!document_window_has_capacity())
                {
                    app_logger_write(
                        "Document window limit reached; open request ignored."
                    );
                    break;
                }

                app_logger_write("Action: Open document.");
                selection_result = file_open_select(&selected_path);
                if (selection_result > 0)
                {
                    document_window_open_file(selected_path);
                }
                else if (selection_result == 0)
                {
                    app_logger_write("File selection cancelled.");
                }
                break;
            }

            case MENU_ACTION_CLOSE:
                app_logger_write("Action: Close document.");
                document_window_close_top();
                break;

            case MENU_ACTION_SAVE:
                app_logger_write("Action: Save document.");
                document_window_save(0);
                break;

            case MENU_ACTION_SAVE_AS:
                app_logger_write("Action: Save document as.");
                document_window_save(1);
                break;

            case MENU_ACTION_ABOUT:
                app_logger_write("Action: About.");
                about_dialog_show();
                break;

            case MENU_ACTION_UNDO:
                app_logger_write("Edit action requested: undo.");
                document_window_undo();
                break;

            case MENU_ACTION_REDO:
                app_logger_write("Edit action requested: redo.");
                document_window_redo();
                break;

            case MENU_ACTION_PREVIOUS_CASTLE:
                document_window_navigate_castles(DOCUMENT_CASTLE_PREVIOUS);
                break;

            case MENU_ACTION_NEXT_CASTLE:
                document_window_navigate_castles(DOCUMENT_CASTLE_NEXT);
                break;

            case MENU_ACTION_DELETE_CASTLE:
                app_logger_write("Edit action requested: delete castle.");
                document_window_remove_castle();
                break;

            case MENU_ACTION_ADD_CASTLE:
                app_logger_write("Edit action requested: add castle.");
                document_window_add_castle();
                break;

            case MENU_ACTION_ADD_THRONE:
                app_logger_write("Edit action requested: add throne.");
                document_window_add_throne();
                break;

            case MENU_ACTION_ADD_MONEY_STORAGE:
                app_logger_write("Edit action requested: add money storage.");
                document_window_add_money_storage();
                break;

            case MENU_ACTION_ADD_POWDER_STORAGE:
                app_logger_write("Edit action requested: add powder storage.");
                document_window_add_powder_storage();
                break;

            case MENU_ACTION_ADD_BALL_STORAGE:
                app_logger_write("Edit action requested: add cannonball storage.");
                document_window_add_cannonball_storage();
                break;

            case MENU_ACTION_ADD_CANNON:
                app_logger_write("Edit action requested: add cannon.");
                document_window_add_cannon();
                break;

            case MENU_ACTION_ADD_WIND_VANE:
                app_logger_write("Edit action requested: add wind vane.");
                document_window_add_wind_vane();
                break;

            case MENU_ACTION_ADD_WALL:
                app_logger_write("Edit action requested: add wall.");
                document_window_start_wall_creation();
                break;

            case MENU_ACTION_ADD_ROOF:
                app_logger_write("Edit action requested: add roof.");
                document_window_start_roof_creation();
                break;

            case MENU_ACTION_DELETE_ELEMENT:
                app_logger_write("Edit action requested: delete selected element.");
                document_window_remove_selected_object();
                break;

            case MENU_ACTION_ZOOM_IN:
                document_window_step_zoom(1);
                menu_set_zoom_enabled(document_window_has_open_windows());
                break;

            case MENU_ACTION_ZOOM_OUT:
                document_window_step_zoom(-1);
                menu_set_zoom_enabled(document_window_has_open_windows());
                break;

            case MENU_ACTION_ZOOM_900:
                document_window_set_zoom(900);
                menu_set_zoom_enabled(document_window_has_open_windows());
                break;

            case MENU_ACTION_ZOOM_800:
                document_window_set_zoom(800);
                menu_set_zoom_enabled(document_window_has_open_windows());
                break;

            case MENU_ACTION_ZOOM_700:
                document_window_set_zoom(700);
                menu_set_zoom_enabled(document_window_has_open_windows());
                break;

            case MENU_ACTION_ZOOM_600:
                document_window_set_zoom(600);
                menu_set_zoom_enabled(document_window_has_open_windows());
                break;

            case MENU_ACTION_ZOOM_500:
                document_window_set_zoom(500);
                menu_set_zoom_enabled(document_window_has_open_windows());
                break;

            case MENU_ACTION_ZOOM_400:
                document_window_set_zoom(400);
                menu_set_zoom_enabled(document_window_has_open_windows());
                break;

            case MENU_ACTION_ZOOM_300:
                document_window_set_zoom(300);
                menu_set_zoom_enabled(document_window_has_open_windows());
                break;

            case MENU_ACTION_ZOOM_200:
                document_window_set_zoom(200);
                menu_set_zoom_enabled(document_window_has_open_windows());
                break;

            case MENU_ACTION_ZOOM_100:
                document_window_set_zoom(100);
                menu_set_zoom_enabled(document_window_has_open_windows());
                break;

            case MENU_ACTION_ZOOM_50:
                document_window_set_zoom(50);
                menu_set_zoom_enabled(document_window_has_open_windows());
                break;

            case MENU_ACTION_ZOOM_30:
                document_window_set_zoom(30);
                menu_set_zoom_enabled(document_window_has_open_windows());
                break;

            case MENU_ACTION_ZOOM_25:
                document_window_set_zoom(25);
                menu_set_zoom_enabled(document_window_has_open_windows());
                break;

            case MENU_ACTION_QUIT:
                app_logger_write("Action: Quit.");
                if (document_window_has_unsaved_changes())
                {
                    if (!document_window_close_all())
                    {
                        break;
                    }
                }
                running = 0;
                break;

            case MENU_ACTION_NONE:
                break;
        }

        if (event_flags & (MU_MESAG | MU_BUTTON | MU_KEYBD))
        {
            property_palette_refresh();
        }
        if (!menu_set_close_enabled(document_window_has_open_windows()))
        {
            app_alerts_show(APP_ALERT_CLOSE_MENU_UPDATE_FAILED);
        }
        if (!menu_set_document_creation_enabled(
            document_window_has_capacity()
        ))
        {
            app_alerts_show(APP_ALERT_DOCUMENT_MENU_UPDATE_FAILED);
        }
        if (!menu_set_castle_navigation_enabled(
            document_window_can_navigate_castles(DOCUMENT_CASTLE_PREVIOUS),
            document_window_can_navigate_castles(DOCUMENT_CASTLE_NEXT)
        ))
        {
            app_logger_write("Unable to update castle navigation menu items.");
        }
        if (!menu_set_delete_castle_enabled(document_window_has_castle()))
        {
            app_logger_write("Unable to update delete castle menu item.");
        }
        if (!menu_set_add_castle_enabled(document_window_has_open_windows()))
        {
            app_logger_write("Unable to update add castle menu item.");
        }
        if (!menu_set_save_enabled(document_window_is_modified()))
        {
            app_logger_write("Unable to update save menu item.");
        }
        if (!menu_set_save_as_enabled(document_window_has_open_windows()))
        {
            app_logger_write("Unable to update save as menu item.");
        }
        if (!menu_set_delete_element_enabled(document_window_has_selected_object()))
        {
            app_logger_write("Unable to update delete element menu item.");
        }
        if (!menu_set_undo_redo_enabled(
            document_window_can_undo(),
            document_window_can_redo()
        ))
        {
            app_logger_write("Unable to update undo and redo menu items.");
        }
        if (!menu_set_add_throne_enabled(
            document_window_has_castle() && !document_window_has_throne()
        ))
        {
            app_logger_write("Unable to update add throne menu item.");
        }
        if (!menu_set_add_money_enabled(
            document_window_has_castle() && !document_window_has_money()
        ))
        {
            app_logger_write("Unable to update add money menu item.");
        }
        if (!menu_set_add_powder_enabled(
            document_window_has_castle() && !document_window_has_powder()
        ))
        {
            app_logger_write("Unable to update add powder menu item.");
        }
        if (!menu_set_add_cannonball_enabled(
            document_window_has_castle() && !document_window_has_cannonballs()
        ))
        {
            app_logger_write("Unable to update add cannonball menu item.");
        }
        if (!menu_set_add_cannon_enabled(
            document_window_has_castle()
            && document_window_get_cannon_count() < CASTLE_DATA_CANNON_POSITION_COUNT
        ))
        {
            app_logger_write("Unable to update add cannon menu item.");
        }
        if (!menu_set_add_wind_vane_enabled(
            document_window_has_castle() && !document_window_has_wind_vane()
        ))
        {
            app_logger_write("Unable to update add wind vane menu item.");
        }
        if (!menu_set_add_wall_enabled(document_window_has_castle()))
        {
            app_logger_write("Unable to update add wall menu item.");
        }
        if (!menu_set_add_roof_enabled(document_window_has_castle()))
        {
            app_logger_write("Unable to update add roof menu item.");
        }
        if (!menu_set_zoom_enabled(document_window_has_open_windows()))
        {
            app_logger_write("Unable to update zoom menu items.");
        }
        document_window_flush_pending_redraws();
    }

    document_window_shutdown();
    app_logger_write("Document windows shut down.");
    property_palette_hide();
    toolbar_hide();
    menu_hide();
    app_logger_write("Menu and resources released.");
    appl_exit();
    app_logger_close();
    return 0;
}
