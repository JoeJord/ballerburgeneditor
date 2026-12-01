#include <gem.h>

#include "BALLERED.h"
#include "app_resources.h"
#include "app_alerts.h"
#include "app_logger.h"
#include "about_dialog.h"
#include "util/ui_utils.h"

/**
 * Displays the application information dialog.
 */
void about_dialog_show(void)
{
    /** About dialog object tree from the loaded resource file. */
    OBJECT *about_tree;
    /** Centered dialog bounds. */
    short x;
    short y;
    short width;
    short height;
    /** Object returned by form_do() when the dialog is dismissed. */
    short exit_object;

    about_tree = app_resources_get_about_dialog();
    if (!about_tree)
    {
        app_alerts_show(APP_ALERT_ABOUT_RESOURCE_MISSING);
        return;
    }

    form_center(about_tree, &x, &y, &width, &height);
    if (!screen_update_begin())
    {
        app_logger_write("Unable to lock screen updates for About dialog.");
        return;
    }
    form_dial(FMD_START, 0, 0, 0, 0, x, y, width, height);
    objc_draw(about_tree, ROOT, MAX_DEPTH, x, y, width, height);
    screen_update_end();
    exit_object = form_do(about_tree, 0);
    if (exit_object >= 0)
    {
        exit_object &= 0x7fff;
        if (exit_object == BTN_ABOUT_OK)
        {
            about_tree[BTN_ABOUT_OK].ob_state &= ~OS_SELECTED;
        }
    }
    if (!screen_update_begin())
    {
        app_logger_write("Unable to lock screen updates to close About dialog.");
        screen_cursor_hide();
        form_dial(FMD_FINISH, 0, 0, 0, 0, x, y, width, height);
        screen_cursor_show();
        return;
    }
    form_dial(FMD_FINISH, 0, 0, 0, 0, x, y, width, height);
    screen_update_end();
}
