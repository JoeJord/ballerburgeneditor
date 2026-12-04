#include <gem.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "BALLERED.h"
#include "app_logger.h"
#include "app_resources.h"
#include "document_window.h"
#include "property_palette.h"
#include "toolbar.h"
#include "util/ui_utils.h"

/** Width of the fixed property palette in pixels. */
#define PROPERTY_PALETTE_WIDTH 200
/** Height of the fixed property palette in pixels. */
#define PROPERTY_PALETTE_HEIGHT 106
/** Height of each resource row in pixels. */
#define PROPERTY_PALETTE_ROW_HEIGHT 20
/** Y offset of the first resource row from the palette top. */
#define PROPERTY_PALETTE_FIRST_ROW_Y 20
/** Width and height of each resource adjustment button. */
#define PROPERTY_PALETTE_BUTTON_SIZE 18
/** X offset of the decrement button from the palette left. */
#define PROPERTY_PALETTE_DECREMENT_X 145
/** X offset of the increment button from the palette left. */
#define PROPERTY_PALETTE_INCREMENT_X 171
/** X offset of the right edge of the displayed resource value. */
#define PROPERTY_PALETTE_VALUE_RIGHT 138
/** X offset where resource labels are drawn. */
#define PROPERTY_PALETTE_LABEL_X 5
/** Top padding above the palette title. */
#define PROPERTY_PALETTE_TITLE_TOP_PADDING 2
/** X offset of the editable resource value field. */
#define PROPERTY_PALETTE_FIELD_X 56
/** Width of the editable resource value field. */
#define PROPERTY_PALETTE_FIELD_WIDTH 87
/** Maximum digits needed to enter any non-negative int. */
#define PROPERTY_PALETTE_INPUT_CAPACITY 10

/** Fixed AES window handle, or zero when the palette is not open. */
static short palette_handle;
/** VDI workstation used to draw palette contents. */
static VdiHdl palette_vdi_handle;
/** Palette's fixed screen bounds. */
static GRECT palette_bounds;
/** Character width used to align displayed values. */
static short palette_character_width;
/** Most recently displayed resource values, for avoiding redundant redraws. */
static int displayed_resources[4];
/** Whether the displayed values currently represent an active castle. */
static short displayed_castle_enabled;
/** Whether a successful palette draw has populated the display cache. */
static short display_cache_valid;
/** Resource row currently being edited, or -1 when input has no focus. */
static short editing_row = -1;
/** Typed digits for the focused property value. */
static char edit_buffer[PROPERTY_PALETTE_INPUT_CAPACITY + 1];
/** Number of digits currently in the edit buffer. */
static short edit_length;
/** Whether the next digit should replace the displayed value. */
static short replace_value_on_input;
/** Resource-backed property palette title. */
static char *palette_title;
/** Resource-backed labels for the four property rows. */
static char *palette_labels[4];
/** Resource-backed decrement and increment button labels. */
static char *palette_button_labels[2];

/**
 * Draws a text string at the specified screen position.
 *
 * @param x Text's left coordinate.
 * @param baseline Text baseline coordinate.
 * @param text Text to draw.
 */
static void draw_text(short x, short baseline, const char *text)
{
    v_gtext(palette_vdi_handle, x, baseline, text);
}

/**
 * Draws one outlined adjustment button.
 *
 * @param x Button's left coordinate.
 * @param y Button's top coordinate.
 * @param label Button label.
 */
static void draw_button(short x, short y, const char *label)
{
    short points[10];
    short text_width;

    points[0] = x;
    points[1] = y;
    points[2] = x + PROPERTY_PALETTE_BUTTON_SIZE - 1;
    points[3] = y;
    points[4] = points[2];
    points[5] = y + PROPERTY_PALETTE_BUTTON_SIZE - 1;
    points[6] = x;
    points[7] = points[5];
    points[8] = x;
    points[9] = y;
    v_pline(palette_vdi_handle, 5, points);
    text_width = (short)(strlen(label) * palette_character_width);
    draw_text(
        x + (PROPERTY_PALETTE_BUTTON_SIZE - text_width) / 2,
        y + PROPERTY_PALETTE_BUTTON_SIZE - 4,
        label
    );
}

/**
 * Draws a bordered value field, showing typed input while it is being edited.
 *
 * @param row Resource row index.
 * @param y Field top coordinate.
 * @param value Current stored value.
 * @param text_buffer Buffer used to format the current value.
 */
static void draw_value_field(
    short row,
    short y,
    int value,
    char *text_buffer
)
{
    short field[4];
    short outline[10];
    const char *text;

    field[0] = palette_bounds.g_x + PROPERTY_PALETTE_FIELD_X;
    field[1] = y;
    field[2] = field[0] + PROPERTY_PALETTE_FIELD_WIDTH - 1;
    field[3] = y + PROPERTY_PALETTE_BUTTON_SIZE - 1;
    vsf_color(palette_vdi_handle, 0);
    vsf_interior(palette_vdi_handle, FIS_SOLID);
    vr_recfl(palette_vdi_handle, field);

    vsl_color(palette_vdi_handle, 1);
    outline[0] = field[0];
    outline[1] = field[1];
    outline[2] = field[2];
    outline[3] = field[1];
    outline[4] = field[2];
    outline[5] = field[3];
    outline[6] = field[0];
    outline[7] = field[3];
    outline[8] = field[0];
    outline[9] = field[1];
    v_pline(palette_vdi_handle, 5, outline);

    if (row == editing_row)
    {
        text = edit_buffer;
        if (edit_length < PROPERTY_PALETTE_INPUT_CAPACITY)
        {
            edit_buffer[edit_length] = '_';
            edit_buffer[edit_length + 1] = '\0';
            text = edit_buffer;
        }
    }
    else
    {
        sprintf(text_buffer, "%d", value);
        text = text_buffer;
    }

    draw_text(
        field[0] + 3,
        y + PROPERTY_PALETTE_BUTTON_SIZE - 4,
        text
    );
    if (row == editing_row && edit_length < PROPERTY_PALETTE_INPUT_CAPACITY)
    {
        edit_buffer[edit_length] = '\0';
    }
}

/**
 * Draws the palette in each visible portion requested by AES.
 *
 * @param redraw_area Area from a WM_REDRAW message, or null for a full redraw.
 */
static short redraw_palette(const GRECT *redraw_area)
{
    short visible_x;
    short visible_y;
    short visible_width;
    short visible_height;
    short clip[4];
    short background[4];
    short outline[10];
    short left;
    short top;
    short right;
    short bottom;
    short row;
    short baseline;
    short button_y;
    char value_text[16];
    int values[4];

    clip[0] = 0;
    clip[1] = 0;
    clip[2] = 0;
    clip[3] = 0;
    if (!screen_update_begin())
    {
        app_logger_write("Property palette redraw could not lock window updates.");
        return 0;
    }

    if (!wind_get(
        palette_handle,
        WF_FIRSTXYWH,
        &visible_x,
        &visible_y,
        &visible_width,
        &visible_height
    ))
    {
        screen_update_end();
        app_logger_write("Unable to get property palette visible area.");
        return 0;
    }

    values[0] = displayed_resources[0];
    values[1] = displayed_resources[1];
    values[2] = displayed_resources[2];
    values[3] = displayed_resources[3];

    while (visible_width > 0 && visible_height > 0)
    {
        left = visible_x > (redraw_area ? redraw_area->g_x : palette_bounds.g_x)
            ? visible_x
            : (redraw_area ? redraw_area->g_x : palette_bounds.g_x);
        top = visible_y > (redraw_area ? redraw_area->g_y : palette_bounds.g_y)
            ? visible_y
            : (redraw_area ? redraw_area->g_y : palette_bounds.g_y);
        right = visible_x + visible_width - 1;
        if (redraw_area && right > redraw_area->g_x + redraw_area->g_w - 1)
        {
            right = redraw_area->g_x + redraw_area->g_w - 1;
        }
        else if (!redraw_area
            && right > palette_bounds.g_x + palette_bounds.g_w - 1)
        {
            right = palette_bounds.g_x + palette_bounds.g_w - 1;
        }
        bottom = visible_y + visible_height - 1;
        if (redraw_area && bottom > redraw_area->g_y + redraw_area->g_h - 1)
        {
            bottom = redraw_area->g_y + redraw_area->g_h - 1;
        }
        else if (!redraw_area
            && bottom > palette_bounds.g_y + palette_bounds.g_h - 1)
        {
            bottom = palette_bounds.g_y + palette_bounds.g_h - 1;
        }

        if (right >= left && bottom >= top)
        {
            clip[0] = left;
            clip[1] = top;
            clip[2] = right;
            clip[3] = bottom;
            vs_clip(palette_vdi_handle, 1, clip);

            background[0] = palette_bounds.g_x;
            background[1] = palette_bounds.g_y;
            background[2] = palette_bounds.g_x + palette_bounds.g_w - 1;
            background[3] = palette_bounds.g_y + palette_bounds.g_h - 1;
            vsf_color(palette_vdi_handle, 0);
            vsf_interior(palette_vdi_handle, FIS_SOLID);
            vr_recfl(palette_vdi_handle, background);

            vsl_color(palette_vdi_handle, 1);
            vsl_type(palette_vdi_handle, 1);
            outline[0] = palette_bounds.g_x;
            outline[1] = palette_bounds.g_y;
            outline[2] = palette_bounds.g_x + palette_bounds.g_w - 1;
            outline[3] = palette_bounds.g_y;
            outline[4] = outline[2];
            outline[5] = palette_bounds.g_y + palette_bounds.g_h - 1;
            outline[6] = palette_bounds.g_x;
            outline[7] = outline[5];
            outline[8] = palette_bounds.g_x;
            outline[9] = palette_bounds.g_y;
            v_pline(palette_vdi_handle, 5, outline);
            draw_text(
                palette_bounds.g_x + PROPERTY_PALETTE_LABEL_X,
                palette_bounds.g_y + PROPERTY_PALETTE_TITLE_TOP_PADDING + 12,
                palette_title
            );
            outline[0] = palette_bounds.g_x + 1;
            outline[1] = palette_bounds.g_y
                + PROPERTY_PALETTE_TITLE_TOP_PADDING + 16;
            outline[2] = palette_bounds.g_x + palette_bounds.g_w - 2;
            outline[3] = outline[1];
            v_pline(palette_vdi_handle, 2, outline);

            for (row = 0; row < 4; row++)
            {
                baseline = palette_bounds.g_y + PROPERTY_PALETTE_FIRST_ROW_Y
                    + row * PROPERTY_PALETTE_ROW_HEIGHT + 13;
                draw_text(
                    palette_bounds.g_x + PROPERTY_PALETTE_LABEL_X,
                    baseline,
                    palette_labels[row]
                );
                button_y = palette_bounds.g_y + PROPERTY_PALETTE_FIRST_ROW_Y
                    + row * PROPERTY_PALETTE_ROW_HEIGHT;
                draw_value_field(row, button_y, values[row], value_text);
                draw_button(
                    palette_bounds.g_x + PROPERTY_PALETTE_DECREMENT_X,
                    button_y,
                    palette_button_labels[0]
                );
                draw_button(
                    palette_bounds.g_x + PROPERTY_PALETTE_INCREMENT_X,
                    button_y,
                    palette_button_labels[1]
                );
            }
        }

        if (!wind_get(
            palette_handle,
            WF_NEXTXYWH,
            &visible_x,
            &visible_y,
            &visible_width,
            &visible_height
        ))
        {
            break;
        }
    }

    vs_clip(palette_vdi_handle, 0, clip);
    screen_update_end();
    return 1;
}

/**
 * Creates and displays the fixed property palette beside document windows.
 *
 * @return Non-zero if the palette was created and opened successfully.
 */
short property_palette_show(void)
{
    short physical_handle;
    short box_width;
    short box_height;
    short work_in[11];
    short work_out[57];
    short index;
    short desktop_x;
    short desktop_y;
    short desktop_width;
    short desktop_height;

    if (palette_handle != 0)
    {
        return 1;
    }

    palette_title = app_resources_get_string(MSG_PROP_TITLE);
    palette_labels[0] = app_resources_get_string(MSG_PROP_MONEY);
    palette_labels[1] = app_resources_get_string(MSG_PROP_POWDER);
    palette_labels[2] = app_resources_get_string(MSG_PROP_BALLS);
    palette_labels[3] = app_resources_get_string(MSG_PROP_PEOPLE);
    palette_button_labels[0] = app_resources_get_string(MSG_PROP_DEC);
    palette_button_labels[1] = app_resources_get_string(MSG_PROP_INC);
    if (!palette_title || !palette_labels[0] || !palette_labels[1]
        || !palette_labels[2] || !palette_labels[3]
        || !palette_button_labels[0] || !palette_button_labels[1])
    {
        app_logger_write(
            "Property palette text is missing from BALLERED.RSC strings 4-10."
        );
        return 0;
    }

    physical_handle = graf_handle(
        &palette_character_width,
        &index,
        &box_width,
        &box_height
    );
    work_in[0] = physical_handle;
    for (index = 1; index < 10; index++)
    {
        work_in[index] = 1;
    }
    work_in[10] = 2;
    v_opnvwk(work_in, &palette_vdi_handle, work_out);
    if (palette_vdi_handle == 0)
    {
        app_logger_write("Property palette VDI workstation could not be opened.");
        return 0;
    }

    if (!wind_get(
        0,
        WF_WORKXYWH,
        &desktop_x,
        &desktop_y,
        &desktop_width,
        &desktop_height
    ))
    {
        app_logger_write("Unable to get desktop area for property palette.");
        v_clsvwk(palette_vdi_handle);
        palette_vdi_handle = 0;
        return 0;
    }

    palette_bounds.g_x = desktop_x + desktop_width - PROPERTY_PALETTE_WIDTH;
    palette_bounds.g_y = desktop_y + toolbar_get_height();
    palette_bounds.g_w = PROPERTY_PALETTE_WIDTH;
    palette_bounds.g_h = PROPERTY_PALETTE_HEIGHT;
    if (palette_bounds.g_x < desktop_x
        || palette_bounds.g_y + palette_bounds.g_h
            > desktop_y + desktop_height)
    {
        app_logger_write("Desktop is too small for the property palette.");
        v_clsvwk(palette_vdi_handle);
        palette_vdi_handle = 0;
        return 0;
    }

    palette_handle = wind_create(
        0,
        desktop_x,
        desktop_y + toolbar_get_height(),
        desktop_width,
        desktop_height - toolbar_get_height()
    );
    if (palette_handle <= 0)
    {
        palette_handle = 0;
        app_logger_write("Property palette window could not be created.");
        v_clsvwk(palette_vdi_handle);
        palette_vdi_handle = 0;
        return 0;
    }
    if (!screen_update_begin())
    {
        wind_delete(palette_handle);
        palette_handle = 0;
        v_clsvwk(palette_vdi_handle);
        palette_vdi_handle = 0;
        app_logger_write("Property palette window could not be opened.");
        return 0;
    }
    if (!wind_open(
        palette_handle,
        palette_bounds.g_x,
        palette_bounds.g_y,
        palette_bounds.g_w,
        palette_bounds.g_h
    ))
    {
        screen_update_end();
        wind_delete(palette_handle);
        palette_handle = 0;
        v_clsvwk(palette_vdi_handle);
        palette_vdi_handle = 0;
        app_logger_write("Property palette window could not be opened.");
        return 0;
    }
    screen_update_end();

    display_cache_valid = 0;
    property_palette_refresh();
    app_logger_write("Fixed property palette opened.");
    return 1;
}

/**
 * Closes the property palette and releases its VDI workstation.
 */
void property_palette_hide(void)
{
    if (palette_handle != 0)
    {
        if (!screen_update_begin())
        {
            app_logger_write("Property palette close could not lock window updates.");
            return;
        }
        if (!wind_close(palette_handle))
        {
            screen_update_end();
            app_logger_write("Property palette window could not be closed.");
            return;
        }
        if (!wind_delete(palette_handle))
        {
            screen_update_end();
            app_logger_write("Property palette window could not be deleted.");
            return;
        }
        screen_update_end();
        palette_handle = 0;
    }
    if (palette_vdi_handle != 0)
    {
        v_clsvwk(palette_vdi_handle);
        palette_vdi_handle = 0;
    }
}

/**
 * Returns the horizontal screen area reserved for the property palette.
 *
 * @return Palette width in pixels.
 */
short property_palette_get_width(void)
{
    return PROPERTY_PALETTE_WIDTH;
}

/**
 * Redraws the palette when the active castle or its values have changed.
 */
void property_palette_refresh(void)
{
    int resources[4];
    short castle_enabled;
    short values_changed;
    short index;

    if (palette_handle == 0)
    {
        return;
    }

    castle_enabled = document_window_get_resources(
        &resources[0],
        &resources[1],
        &resources[2],
        &resources[3]
    );
    values_changed = !display_cache_valid
        || castle_enabled != displayed_castle_enabled;
    for (index = 0; index < 4; index++)
    {
        if (!display_cache_valid || resources[index] != displayed_resources[index])
        {
            values_changed = 1;
        }
        displayed_resources[index] = resources[index];
    }
    displayed_castle_enabled = castle_enabled;
    if (values_changed)
    {
        display_cache_valid = 0;
        if (redraw_palette(0))
        {
            display_cache_valid = 1;
        }
    }
}

/**
 * Handles palette redraw messages.
 *
 * @param message Eight-word AES message buffer.
 */
void property_palette_handle_message(const short message[8])
{
    GRECT redraw_area;

    if (palette_handle == 0 || message[0] != WM_REDRAW
        || message[3] != palette_handle)
    {
        return;
    }

    redraw_area.g_x = message[4];
    redraw_area.g_y = message[5];
    redraw_area.g_w = message[6];
    redraw_area.g_h = message[7];
    if (redraw_palette(&redraw_area))
    {
        display_cache_valid = 1;
    }
}

/**
 * Handles clicks on the palette's resource adjustment buttons.
 *
 * @param x Mouse X coordinate.
 * @param y Mouse Y coordinate.
 * @return Non-zero if the click was inside the palette.
 */
short property_palette_handle_click(short x, short y)
{
    short row;
    short button_y;

    if (palette_handle == 0
        || x < palette_bounds.g_x
        || x >= palette_bounds.g_x + palette_bounds.g_w
        || y < palette_bounds.g_y
        || y >= palette_bounds.g_y + palette_bounds.g_h)
    {
        return 0;
    }

    if (!displayed_castle_enabled
        || y < palette_bounds.g_y + PROPERTY_PALETTE_FIRST_ROW_Y)
    {
        return 1;
    }

    row = (y - palette_bounds.g_y - PROPERTY_PALETTE_FIRST_ROW_Y)
        / PROPERTY_PALETTE_ROW_HEIGHT;
    if (row < 0 || row >= 4)
    {
        return 1;
    }
    button_y = palette_bounds.g_y + PROPERTY_PALETTE_FIRST_ROW_Y
        + row * PROPERTY_PALETTE_ROW_HEIGHT;
    if (y < button_y
        || y >= button_y + PROPERTY_PALETTE_BUTTON_SIZE)
    {
        return 1;
    }

    if (x >= palette_bounds.g_x + PROPERTY_PALETTE_FIELD_X
        && x < palette_bounds.g_x + PROPERTY_PALETTE_FIELD_X
            + PROPERTY_PALETTE_FIELD_WIDTH)
    {
        editing_row = row;
        edit_length = (short)sprintf(edit_buffer, "%d", displayed_resources[row]);
        replace_value_on_input = 1;
        redraw_palette(0);
        return 1;
    }

    if (x >= palette_bounds.g_x + PROPERTY_PALETTE_DECREMENT_X
        && x < palette_bounds.g_x + PROPERTY_PALETTE_DECREMENT_X
            + PROPERTY_PALETTE_BUTTON_SIZE)
    {
        document_window_adjust_resource((DocumentResourceKind)row, 0);
    }
    else if (x >= palette_bounds.g_x + PROPERTY_PALETTE_INCREMENT_X
        && x < palette_bounds.g_x + PROPERTY_PALETTE_INCREMENT_X
            + PROPERTY_PALETTE_BUTTON_SIZE)
    {
        document_window_adjust_resource((DocumentResourceKind)row, 1);
    }

    return 1;
}

/**
 * Handles keyboard input while editing a property value.
 *
 * @param key GEM key value returned by evnt_multi().
 * @return Non-zero if the palette consumed the key.
 */
short property_palette_handle_key(short key)
{
    short character;
    short row;
    short index;
    int value;

    if (editing_row < 0 || editing_row >= 4)
    {
        return 0;
    }

    character = key & 0xff;
    if (character == 27)
    {
        editing_row = -1;
        edit_length = 0;
        edit_buffer[0] = '\0';
        replace_value_on_input = 0;
        display_cache_valid = 0;
        property_palette_refresh();
        return 1;
    }
    if (character == 8 || character == 127)
    {
        if (edit_length > 0)
        {
            edit_buffer[--edit_length] = '\0';
            replace_value_on_input = 0;
            redraw_palette(0);
        }
        return 1;
    }
    if (character == 13)
    {
        if (edit_length == 0)
        {
            return 1;
        }

        value = 0;
        for (index = 0; index < edit_length; index++)
        {
            if (value > (INT_MAX - (edit_buffer[index] - '0')) / 10)
            {
                return 1;
            }
            value = value * 10 + edit_buffer[index] - '0';
        }

        row = editing_row;
        if (!document_window_set_resource(
            (DocumentResourceKind)row,
            value
        ))
        {
            return 1;
        }
        editing_row = -1;
        edit_length = 0;
        edit_buffer[0] = '\0';
        replace_value_on_input = 0;
        display_cache_valid = 0;
        property_palette_refresh();
        return 1;
    }
    if (character >= '0' && character <= '9')
    {
        if (replace_value_on_input)
        {
            edit_length = 0;
            edit_buffer[0] = '\0';
            replace_value_on_input = 0;
        }
        if (edit_length >= PROPERTY_PALETTE_INPUT_CAPACITY)
        {
            return 1;
        }
        edit_buffer[edit_length++] = (char)character;
        edit_buffer[edit_length] = '\0';
        redraw_palette(0);
    }
    return 1;
}
