/**
 * @file ui_utils.c
 * @brief Shared UI utilities for coordinating GEM screen updates and cursor
 *        visibility.
 */

#include <gem.h>
#include <stddef.h>

#include "ui_utils.h"

/** Number of outstanding requests to keep the GEM mouse cursor hidden. */
static unsigned long cursor_hide_count;
/** Number of active coordinated screen-update scopes. */
static unsigned long screen_update_count;

/**
 * Hides the GEM mouse cursor on the first outstanding hide request.
 *
 * Further calls increase the nesting count without issuing redundant AES
 * cursor operations. Pair every call with screen_cursor_show().
 */
void screen_cursor_hide(void)
{
    if (cursor_hide_count == 0)
    {
        graf_mouse(M_OFF, NULL);
    }

    cursor_hide_count++;
}

/**
 * Releases one outstanding cursor hide request.
 *
 * Does nothing when no hide request is active and shows the cursor when the
 * final outstanding request is released.
 */
void screen_cursor_show(void)
{
    if (cursor_hide_count == 0)
    {
        return;
    }

    cursor_hide_count--;
    if (cursor_hide_count == 0)
    {
        graf_mouse(M_ON, NULL);
    }
}

/**
 * Starts a nested screen-update scope.
 *
 * The outermost scope acquires GEM's update lock; every scope hides the cursor
 * through the shared nesting counter. A failed initial lock leaves both
 * counters unchanged.
 *
 * @return Non-zero if the scope was acquired; zero if GEM refused the lock
 *         or the nesting counter cannot be incremented.
 */
short screen_update_begin(void)
{
    if (screen_update_count == 0)
    {
        if (!wind_update(BEG_UPDATE))
        {
            return 0;
        }
    }

    if (screen_update_count == (unsigned long)-1)
    {
        return 0;
    }

    screen_cursor_hide();
    screen_update_count++;
    return 1;
}

/**
 * Releases one active screen-update scope.
 *
 * Restores cursor visibility for the scope and releases GEM's update lock
 * after the outermost scope ends. Calls without an active scope are ignored.
 */
void screen_update_end(void)
{
    if (screen_update_count == 0)
    {
        return;
    }

    screen_update_count--;
    screen_cursor_show();
    if (screen_update_count == 0)
    {
        wind_update(END_UPDATE);
    }
}
