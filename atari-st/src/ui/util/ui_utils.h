#ifndef BALLERBURGENEDITOR_ATARI_ST_UI_UTIL_UI_UTILS_H
#define BALLERBURGENEDITOR_ATARI_ST_UI_UTIL_UI_UTILS_H

/**
 * @file ui_utils.h
 * @brief Declarations for shared user-interface utility functions.
 */

/**
 * Hides the mouse cursor until the matching screen_cursor_show() call.
 *
 * Hide calls can be nested; each call must be balanced by a corresponding
 * screen_cursor_show() call. The cursor is hidden by the first call and
 * remains hidden until the last matching show call.
 */
void screen_cursor_hide(void);

/**
 * Releases one cursor hide acquired by screen_cursor_hide().
 *
 * The cursor is shown only after the outermost hide has been released.
 */
void screen_cursor_show(void);

/**
 * Acquires a coordinated screen-update scope and hides the mouse cursor.
 *
 * Scopes can be nested. Every successful call must be paired with
 * screen_update_end(); only the outermost scope acquires/releases the GEM
 * update lock and restores cursor visibility. If GEM cannot grant the
 * outermost update lock, no scope is acquired and the caller must not call
 * screen_update_end() for that attempt.
 *
 * @return Non-zero if the scope was acquired, otherwise zero.
 */
short screen_update_begin(void);

/**
 * Releases one screen-update scope acquired by screen_update_begin().
 *
 * Calls without a matching successful screen_update_begin() have no effect.
 */
void screen_update_end(void);

#endif
