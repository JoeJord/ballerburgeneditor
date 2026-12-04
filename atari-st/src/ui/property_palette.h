#ifndef BALLERBURGENEDITOR_ATARI_ST_PROPERTY_PALETTE_H
#define BALLERBURGENEDITOR_ATARI_ST_PROPERTY_PALETTE_H

/**
 * Creates and displays the fixed property palette beside document windows.
 *
 * @return Non-zero if the palette was created and opened successfully.
 */
short property_palette_show(void);

/**
 * Closes the property palette and releases its VDI workstation.
 */
void property_palette_hide(void);

/**
 * Returns the horizontal screen area reserved for the property palette.
 *
 * @return Palette width in pixels.
 */
short property_palette_get_width(void);

/**
 * Redraws the palette when the active castle or its values have changed.
 */
void property_palette_refresh(void);

/**
 * Handles palette redraw messages.
 *
 * @param message Eight-word AES message buffer.
 */
void property_palette_handle_message(const short message[8]);

/**
 * Handles clicks on the palette's resource adjustment buttons.
 *
 * @param x Mouse X coordinate.
 * @param y Mouse Y coordinate.
 * @return Non-zero if the click was inside the palette.
 */
short property_palette_handle_click(short x, short y);

/**
 * Handles keyboard input while editing a property value.
 *
 * @param key GEM key value returned by evnt_multi().
 * @return Non-zero if the palette consumed the key.
 */
short property_palette_handle_key(short key);

#endif
