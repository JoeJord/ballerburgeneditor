#include <gem.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BALLERED.h"
#include "app_alerts.h"
#include "app_logger.h"
#include "app_resources.h"
#include "castle_validator.h"
#include "document_window.h"
#include "property_palette.h"
#include "toolbar.h"
#include "util/ui_utils.h"

/** Width of the fixed property palette in pixels. */
#define PROPERTY_PALETTE_WIDTH 200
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
/** Y offset of the problems section from the palette top. */
#define PROPERTY_PALETTE_PROBLEMS_TOP 106
/** Height reserved for the problems section title. */
#define PROPERTY_PALETTE_PROBLEMS_TITLE_HEIGHT 23
/** Height of the problems table's column-header row. */
#define PROPERTY_PALETTE_PROBLEMS_HEADER_HEIGHT 23
/** Width of the type column in the problems table. */
#define PROPERTY_PALETTE_PROBLEMS_TYPE_WIDTH 37
/** Width reserved for the problems table's vertical scrollbar. */
#define PROPERTY_PALETTE_PROBLEMS_SCROLLBAR_WIDTH 16
/** Height reserved for the problems table's horizontal scrollbar. */
#define PROPERTY_PALETTE_PROBLEMS_HSCROLL_HEIGHT 16
/** Length of each scrollbar's square arrow button along its track. */
#define PROPERTY_PALETTE_PROBLEMS_SCROLLBAR_ARROW_SIZE 16
/** Height of each visible validation-finding row. */
#define PROPERTY_PALETTE_PROBLEM_ROW_HEIGHT 18
/** Minimum height of the problems table's scrollbar thumb. */
#define PROPERTY_PALETTE_SCROLLBAR_MIN_THUMB 8
/** Left offset of the analyze button within the problems title row. */
#define PROPERTY_PALETTE_ANALYZE_X 96
/** Width of the analyze button. */
#define PROPERTY_PALETTE_ANALYZE_WIDTH 99
/** Height of the analyze button. */
#define PROPERTY_PALETTE_ANALYZE_HEIGHT 18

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
/** Maximum values for each resource based on storage capacity. */
static int displayed_maximums[4];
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
/** Resource-backed problems title and column labels. */
static char *problems_title;
/** Resource-backed label for the manual validation button. */
static char *analyze_label;
/** Resource-backed column labels for the problems table (type and description). */
static char *problem_column_labels[2];
/** Current validation findings for the active castle. */
static CastleProblemList displayed_problems;
/** Castle and content revision used for the cached validation findings. */
static const CastleDataCastle *validated_castle;
/** Revision counter of the castle used for the cached validation findings. */
static unsigned long validated_castle_revision;
/** Whether the validation cache contains results for the current model. */
static short validation_cache_valid;
/** Whether the findings currently shown belong to an analyzed castle. */
static short displayed_analysis_current;
/** Whether the active castle currently needs analysis. */
static short displayed_analysis_available;
/** Index of the first validation finding shown in the table. */
static size_t first_visible_problem;
/** Horizontal pixel offset of problem descriptions. */
static size_t problem_description_scroll;
/** Error icon for problem type column. */
static BITBLK *error_icon;
/** Warning icon for problem type column. */
static BITBLK *warning_icon;

/**
 * Returns the number of complete problem rows that fit in the table.
 *
 * @return Visible table-row count, never less than one.
 */
static size_t visible_problem_row_count(void)
{
    short table_top = palette_bounds.g_y + PROPERTY_PALETTE_PROBLEMS_TOP
        + PROPERTY_PALETTE_PROBLEMS_TITLE_HEIGHT
        + PROPERTY_PALETTE_PROBLEMS_HEADER_HEIGHT;
    short table_bottom = palette_bounds.g_y + palette_bounds.g_h - 1;
    short horizontal_scrollbar_top = table_bottom
        - PROPERTY_PALETTE_PROBLEMS_HSCROLL_HEIGHT + 1;
    short body_height = horizontal_scrollbar_top - table_top - 1;

    if (body_height < PROPERTY_PALETTE_PROBLEM_ROW_HEIGHT)
    {
        return 1;
    }
    return (size_t)(body_height / PROPERTY_PALETTE_PROBLEM_ROW_HEIGHT);
}

/**
 * Returns the greatest valid first-row index for the current table contents.
 *
 * @return Last row index that can be used as the table's scroll position.
 */
static size_t maximum_first_visible_problem(void)
{
    size_t visible_rows = visible_problem_row_count();

    return displayed_problems.count > visible_rows
        ? displayed_problems.count - visible_rows
        : 0;
}

/**
 * Clamps the table's scroll position after its contents or bounds change.
 */
static void clamp_first_visible_problem(void)
{
    size_t maximum = maximum_first_visible_problem();

    if (first_visible_problem > maximum)
    {
        first_visible_problem = maximum;
    }
}

/**
 * Returns the greatest horizontal offset that still exposes the full text.
 *
 * @return Maximum scroll offset in pixels.
 */
static size_t maximum_problem_description_scroll(void)
{
    short table_right = palette_bounds.g_x + palette_bounds.g_w
        - PROPERTY_PALETTE_PROBLEMS_SCROLLBAR_WIDTH - 1;
    short column_divider = palette_bounds.g_x
        + PROPERTY_PALETTE_PROBLEMS_TYPE_WIDTH;
    size_t viewport_width = (size_t)(table_right - column_divider - 3);
    size_t content_width = 0;
    size_t problem_index;

    for (problem_index = 0;
         problem_index < displayed_problems.count;
         problem_index++)
    {
        char *description = app_resources_get_string(
            displayed_problems.items[problem_index].message_id
        );
        size_t text_width;

        if (!description)
        {
            continue;
        }
        text_width = strlen(description) * (size_t)palette_character_width;
        if (text_width > content_width)
        {
            content_width = text_width;
        }
    }

    return content_width > viewport_width
        ? content_width - viewport_width
        : 0;
}

/**
 * Keeps the description scroll offset valid after text or bounds change.
 */
static void clamp_problem_description_scroll(void)
{
    size_t maximum = maximum_problem_description_scroll();

    if (problem_description_scroll > maximum)
    {
        problem_description_scroll = maximum;
    }
}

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
 * Draws the dotted channel used by the classic GEM scrollbars.
 *
 * @param left Left edge of the channel.
 * @param top Top edge of the channel.
 * @param right Right edge of the channel.
 * @param bottom Bottom edge of the channel.
 */
static void draw_scrollbar_channel(short left, short top, short right, short bottom)
{
    short point[4];
    short x;
    short y;

    for (y = top + 1; y < bottom; y += 2)
    {
        for (x = left + 1; x < right; x += 2)
        {
            point[0] = x;
            point[1] = y;
            point[2] = x;
            point[3] = y;
            v_pline(palette_vdi_handle, 2, point);
        }
    }

    point[0] = left;
    point[1] = top;
    point[2] = right;
    point[3] = top;
    v_pline(palette_vdi_handle, 2, point);
    point[0] = right;
    point[1] = top;
    point[2] = right;
    point[3] = bottom;
    v_pline(palette_vdi_handle, 2, point);
    point[0] = right;
    point[1] = bottom;
    point[2] = left;
    point[3] = bottom;
    v_pline(palette_vdi_handle, 2, point);
    point[0] = left;
    point[1] = bottom;
    point[2] = left;
    point[3] = top;
    v_pline(palette_vdi_handle, 2, point);
}

/**
 * Draws an outlined GEM arrow button and its outlined directional arrow.
 *
 * @param left Left edge of the button.
 * @param top Top edge of the button.
 * @param right Right edge of the button.
 * @param bottom Bottom edge of the button.
 * @param direction 0 for up, 1 for down, 2 for left, or 3 for right.
 */
static void draw_scrollbar_button(
    short left,
    short top,
    short right,
    short bottom,
    short direction
)
{
    short points[10];
    short center_x = (left + right) / 2;
    short center_y = (top + bottom) / 2;

    points[0] = left;
    points[1] = top;
    points[2] = right;
    points[3] = top;
    points[4] = right;
    points[5] = bottom;
    points[6] = left;
    points[7] = bottom;
    points[8] = left;
    points[9] = top;
    v_pline(palette_vdi_handle, 5, points);

    if (direction == 0)
    {
        points[0] = center_x;
        points[1] = center_y - 2;
        points[2] = center_x - 3;
        points[3] = center_y + 2;
        points[4] = center_x;
        points[5] = center_y;
        points[6] = center_x + 3;
        points[7] = center_y + 2;
        points[8] = center_x;
        points[9] = center_y - 2;
    }
    else if (direction == 1)
    {
        points[0] = center_x;
        points[1] = center_y + 2;
        points[2] = center_x - 3;
        points[3] = center_y - 2;
        points[4] = center_x;
        points[5] = center_y;
        points[6] = center_x + 3;
        points[7] = center_y - 2;
        points[8] = center_x;
        points[9] = center_y + 2;
    }
    else if (direction == 2)
    {
        points[0] = center_x - 2;
        points[1] = center_y;
        points[2] = center_x + 2;
        points[3] = center_y - 3;
        points[4] = center_x;
        points[5] = center_y;
        points[6] = center_x + 2;
        points[7] = center_y + 3;
        points[8] = center_x - 2;
        points[9] = center_y;
    }
    else
    {
        points[0] = center_x + 2;
        points[1] = center_y;
        points[2] = center_x - 2;
        points[3] = center_y - 3;
        points[4] = center_x;
        points[5] = center_y;
        points[6] = center_x - 2;
        points[7] = center_y + 3;
        points[8] = center_x + 2;
        points[9] = center_y;
    }
    v_pline(palette_vdi_handle, 5, points);
}

/**
 * Draws a white scrollbar slider with a black frame.
 *
 * @param left Left edge of the slider.
 * @param top Top edge of the slider.
 * @param right Right edge of the slider.
 * @param bottom Bottom edge of the slider.
 */
static void draw_scrollbar_thumb(short left, short top, short right, short bottom)
{
    short rectangle[4];
    short outline[10];

    rectangle[0] = left;
    rectangle[1] = top;
    rectangle[2] = right;
    rectangle[3] = bottom;
    vsf_color(palette_vdi_handle, 0);
    vsf_interior(palette_vdi_handle, FIS_SOLID);
    vr_recfl(palette_vdi_handle, rectangle);

    outline[0] = left;
    outline[1] = top;
    outline[2] = right;
    outline[3] = top;
    outline[4] = right;
    outline[5] = bottom;
    outline[6] = left;
    outline[7] = bottom;
    outline[8] = left;
    outline[9] = top;
    v_pline(palette_vdi_handle, 5, outline);
}

/**
 * Draws one outlined adjustment button, using a dotted outline while disabled.
 *
 * @param x Button's left coordinate.
 * @param y Button's top coordinate.
 * @param label Button label.
 * @param enabled Non-zero when the button should be enabled.
 */
static void draw_button(short x, short y, const char *label, short enabled)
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
    vsl_color(palette_vdi_handle, 1);
    vsl_type(palette_vdi_handle, enabled ? 1 : 7);
    v_pline(palette_vdi_handle, 5, points);
    vsl_type(palette_vdi_handle, 1);
    vst_effects(
        palette_vdi_handle,
        enabled ? TXT_NORMAL : TXT_LIGHT
    );
    text_width = (short)(strlen(label) * palette_character_width);
    draw_text(
        x + (PROPERTY_PALETTE_BUTTON_SIZE - text_width) / 2,
        y + PROPERTY_PALETTE_BUTTON_SIZE - 4,
        label
    );
    vst_effects(palette_vdi_handle, TXT_NORMAL);
}

/**
 * Draws the analysis button, using a dotted outline while it is disabled.
 *
 * @param enabled Non-zero when the active castle needs analysis.
 */
static void draw_analyze_button(short enabled)
{
    short button[4];
    short outline[10];
    short left = palette_bounds.g_x + PROPERTY_PALETTE_ANALYZE_X;
    short top = palette_bounds.g_y + PROPERTY_PALETTE_PROBLEMS_TOP + 2;
    short right = left + PROPERTY_PALETTE_ANALYZE_WIDTH - 1;
    short bottom = top + PROPERTY_PALETTE_ANALYZE_HEIGHT - 1;
    short text_width = (short)(
        strlen(analyze_label) * (size_t)palette_character_width
    );

    button[0] = left;
    button[1] = top;
    button[2] = right;
    button[3] = bottom;
    vsf_color(palette_vdi_handle, 0);
    vsf_interior(palette_vdi_handle, FIS_SOLID);
    vr_recfl(palette_vdi_handle, button);

    vsl_color(palette_vdi_handle, 1);
    vsl_type(palette_vdi_handle, enabled ? 1 : 7);
    outline[0] = left;
    outline[1] = top;
    outline[2] = right;
    outline[3] = top;
    outline[4] = right;
    outline[5] = bottom;
    outline[6] = left;
    outline[7] = bottom;
    outline[8] = left;
    outline[9] = top;
    v_pline(palette_vdi_handle, 5, outline);
    vsl_type(palette_vdi_handle, 1);
    vst_effects(
        palette_vdi_handle,
        enabled ? TXT_NORMAL : TXT_LIGHT
    );
    draw_text(
        left + (PROPERTY_PALETTE_ANALYZE_WIDTH - text_width) / 2,
        top + PROPERTY_PALETTE_ANALYZE_HEIGHT - 4,
        analyze_label
    );
    vst_effects(palette_vdi_handle, TXT_NORMAL);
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
    short problems_top;
    short table_top;
    short table_bottom;
    short table_right;
    short column_divider;
    short scrollbar_left;
    short scrollbar_top;
    short scrollbar_bottom;
    short vertical_track_top;
    short vertical_track_bottom;
    short vertical_track_left;
    short vertical_track_right;
    short horizontal_scrollbar_left;
    short horizontal_scrollbar_right;
    short horizontal_scrollbar_top;
    short horizontal_track_left;
    short horizontal_track_right;
    short horizontal_thumb_left;
    short horizontal_thumb_right;
    short problem_clip[4];
    short description_clip[4];
    short problem_body_top;
    short thumb_height;
    short thumb_top;
    short track_height;
    size_t vertical_track_height;
    size_t horizontal_track_width;
    size_t horizontal_thumb_width;
    size_t horizontal_scroll_maximum;
    size_t visible_rows;
    size_t visible_problem_end;
    size_t problem_index;
    char *problem_description;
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
                short decrement_enabled;
                short increment_enabled;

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
                decrement_enabled = displayed_castle_enabled && values[row] > 0;
                increment_enabled = displayed_castle_enabled
                    && values[row] < displayed_maximums[row];
                draw_button(
                    palette_bounds.g_x + PROPERTY_PALETTE_DECREMENT_X,
                    button_y,
                    palette_button_labels[0],
                    decrement_enabled
                );
                draw_button(
                    palette_bounds.g_x + PROPERTY_PALETTE_INCREMENT_X,
                    button_y,
                    palette_button_labels[1],
                    increment_enabled
                );
            }

            problems_top = palette_bounds.g_y
                + PROPERTY_PALETTE_PROBLEMS_TOP;
            table_top = problems_top
                + PROPERTY_PALETTE_PROBLEMS_TITLE_HEIGHT;
            problem_body_top = table_top
                + PROPERTY_PALETTE_PROBLEMS_HEADER_HEIGHT;
            table_bottom = palette_bounds.g_y + palette_bounds.g_h - 1;
            scrollbar_left = palette_bounds.g_x + palette_bounds.g_w
                - PROPERTY_PALETTE_PROBLEMS_SCROLLBAR_WIDTH;
            table_right = palette_bounds.g_x + palette_bounds.g_w - 1;
            column_divider = palette_bounds.g_x
                + PROPERTY_PALETTE_PROBLEMS_TYPE_WIDTH;
            scrollbar_top = problem_body_top;
            horizontal_scrollbar_top = table_bottom
                - PROPERTY_PALETTE_PROBLEMS_HSCROLL_HEIGHT + 1;
            scrollbar_bottom = horizontal_scrollbar_top - 1;
            vertical_track_left = scrollbar_left + 2;
            vertical_track_right = palette_bounds.g_x
                + palette_bounds.g_w - 3;
            vertical_track_top = scrollbar_top
                + PROPERTY_PALETTE_PROBLEMS_SCROLLBAR_ARROW_SIZE;
            vertical_track_bottom = scrollbar_bottom
                - PROPERTY_PALETTE_PROBLEMS_SCROLLBAR_ARROW_SIZE;
            horizontal_scrollbar_left = column_divider + 1;
            horizontal_scrollbar_right = table_right - 1;
            horizontal_track_left = horizontal_scrollbar_left
                + PROPERTY_PALETTE_PROBLEMS_SCROLLBAR_ARROW_SIZE;
            horizontal_track_right = horizontal_scrollbar_right
                - PROPERTY_PALETTE_PROBLEMS_SCROLLBAR_ARROW_SIZE;

            outline[0] = palette_bounds.g_x + 1;
            outline[1] = problems_top;
            outline[2] = palette_bounds.g_x + palette_bounds.g_w - 2;
            outline[3] = problems_top;
            v_pline(palette_vdi_handle, 2, outline);
            draw_text(
                palette_bounds.g_x + PROPERTY_PALETTE_LABEL_X,
                problems_top + 15,
                problems_title
            );
            draw_analyze_button(displayed_analysis_available);

            outline[0] = palette_bounds.g_x;
            outline[1] = table_top;
            outline[2] = table_right;
            outline[3] = table_top;
            outline[4] = table_right;
            outline[5] = table_bottom;
            outline[6] = palette_bounds.g_x;
            outline[7] = table_bottom;
            outline[8] = palette_bounds.g_x;
            outline[9] = table_top;
            v_pline(palette_vdi_handle, 5, outline);

            outline[0] = column_divider;
            outline[1] = table_top;
            outline[2] = column_divider;
            outline[3] = table_bottom;
            v_pline(palette_vdi_handle, 2, outline);
            outline[0] = palette_bounds.g_x;
            outline[1] = table_top + PROPERTY_PALETTE_PROBLEMS_HEADER_HEIGHT - 1;
            outline[2] = table_right;
            outline[3] = outline[1];
            v_pline(palette_vdi_handle, 2, outline);

            draw_text(
                palette_bounds.g_x + PROPERTY_PALETTE_LABEL_X,
                table_top + 15,
                problem_column_labels[0]
            );
            draw_text(
                column_divider + 3,
                table_top + 15,
                problem_column_labels[1]
            );

            vertical_track_height = (size_t)(
                vertical_track_bottom - vertical_track_top - 1
            );
            draw_scrollbar_button(
                scrollbar_left + 1,
                scrollbar_top,
                palette_bounds.g_x + palette_bounds.g_w - 2,
                vertical_track_top - 1,
                0
            );
            draw_scrollbar_channel(
                vertical_track_left,
                vertical_track_top,
                vertical_track_right,
                vertical_track_bottom
            );
            draw_scrollbar_button(
                scrollbar_left + 1,
                vertical_track_bottom + 1,
                palette_bounds.g_x + palette_bounds.g_w - 2,
                scrollbar_bottom,
                1
            );

            track_height = (short)vertical_track_height;
            visible_rows = visible_problem_row_count();
            if (displayed_problems.count <= visible_rows
                || displayed_problems.count == 0)
            {
                thumb_height = track_height;
                thumb_top = vertical_track_top + 1;
            }
            else
            {
                thumb_height = (short)(
                    (long)vertical_track_height * visible_rows
                    / displayed_problems.count
                );
                if (thumb_height < PROPERTY_PALETTE_SCROLLBAR_MIN_THUMB)
                {
                    thumb_height = PROPERTY_PALETTE_SCROLLBAR_MIN_THUMB;
                }
                if ((size_t)thumb_height > vertical_track_height)
                {
                    thumb_height = (short)vertical_track_height;
                }
                thumb_top = vertical_track_top + 1 + (short)(
                    (long)(vertical_track_height - thumb_height)
                    * first_visible_problem
                    / maximum_first_visible_problem()
                );
            }
            draw_scrollbar_button(
                horizontal_scrollbar_left,
                horizontal_scrollbar_top,
                horizontal_track_left - 1,
                table_bottom - 1,
                2
            );
            draw_scrollbar_channel(
                horizontal_track_left,
                horizontal_scrollbar_top,
                horizontal_track_right,
                table_bottom - 1
            );
            draw_scrollbar_button(
                horizontal_track_right + 1,
                horizontal_scrollbar_top,
                horizontal_scrollbar_right,
                table_bottom - 1,
                3
            );

            horizontal_track_width = (size_t)(
                horizontal_track_right - horizontal_track_left - 1
            );
            horizontal_scroll_maximum =
                maximum_problem_description_scroll();
            if (horizontal_scroll_maximum == 0)
            {
                horizontal_thumb_width = horizontal_track_width;
            }
            else
            {
                size_t viewport_width = (size_t)(
                    table_right - column_divider - 3
                );
                size_t content_width = viewport_width
                    + horizontal_scroll_maximum;

                horizontal_thumb_width = horizontal_track_width
                    * viewport_width / content_width;
                if (horizontal_thumb_width
                    < PROPERTY_PALETTE_SCROLLBAR_MIN_THUMB)
                {
                    horizontal_thumb_width =
                        PROPERTY_PALETTE_SCROLLBAR_MIN_THUMB;
                }
                if (horizontal_thumb_width > horizontal_track_width)
                {
                    horizontal_thumb_width = horizontal_track_width;
                }
            }
            horizontal_thumb_left = horizontal_track_left + 1;
            if (horizontal_scroll_maximum > 0
                && horizontal_track_width > horizontal_thumb_width)
            {
                horizontal_thumb_left += (short)(
                    (horizontal_track_width - horizontal_thumb_width)
                    * problem_description_scroll
                    / horizontal_scroll_maximum
                );
            }
            horizontal_thumb_right = horizontal_thumb_left
                + (short)horizontal_thumb_width - 1;
            draw_scrollbar_thumb(
                horizontal_thumb_left - 1,
                horizontal_scrollbar_top,
                horizontal_thumb_right + 1,
                table_bottom - 1
            );
            draw_scrollbar_thumb(
                vertical_track_left - 1,
                thumb_top - 1,
                vertical_track_right + 2,
                thumb_top + (short)thumb_height
            );

            problem_clip[0] = left > palette_bounds.g_x
                ? left
                : palette_bounds.g_x;
            problem_clip[1] = top > problem_body_top
                ? top
                : problem_body_top;
            problem_clip[2] = right < table_right
                ? right
                : table_right;
            problem_clip[3] = bottom < horizontal_scrollbar_top - 1
                ? bottom
                : horizontal_scrollbar_top - 1;
            if (problem_clip[2] >= problem_clip[0]
                && problem_clip[3] >= problem_clip[1])
            {
                vs_clip(palette_vdi_handle, 1, problem_clip);
                visible_problem_end = first_visible_problem + visible_rows;
                if (visible_problem_end > displayed_problems.count)
                {
                    visible_problem_end = displayed_problems.count;
                }
                for (problem_index = first_visible_problem;
                     problem_index < visible_problem_end;
                     problem_index++)
                {
                    short row_baseline = problem_body_top
                        + (short)(problem_index - first_visible_problem)
                            * PROPERTY_PALETTE_PROBLEM_ROW_HEIGHT
                        + 13;
                    BITBLK *icon = displayed_problems.items[problem_index]
                        .is_warning
                        ? warning_icon
                        : error_icon;
                    OBJECT icon_object;
                    short icon_x;
                    short icon_y;
                    short icon_width;

                    problem_description = app_resources_get_string(
                        displayed_problems.items[problem_index].message_id
                    );
                    if (!problem_description)
                    {
                        app_logger_write(
                            "A castle problem description is missing from BALLERED.RSC."
                        );
                        continue;
                    }

                    icon_width = icon->bi_wb * 8;
                    icon_x = palette_bounds.g_x
                        + (PROPERTY_PALETTE_PROBLEMS_TYPE_WIDTH - icon_width) / 2;
                    icon_y = row_baseline - icon->bi_hl / 2 - 3;

                    icon_object.ob_next = -1;
                    icon_object.ob_head = -1;
                    icon_object.ob_tail = -1;
                    icon_object.ob_type = G_IMAGE;
                    icon_object.ob_flags = 0;
                    icon_object.ob_state = 0;
                    icon_object.ob_spec.bitblk = icon;
                    icon_object.ob_x = icon_x;
                    icon_object.ob_y = icon_y;
                    icon_object.ob_width = icon_width;
                    icon_object.ob_height = icon->bi_hl;
                    objc_draw(
                        &icon_object,
                        0,
                        MAX_DEPTH,
                        problem_clip[0],
                        problem_clip[1],
                        problem_clip[2] - problem_clip[0] + 1,
                        problem_clip[3] - problem_clip[1] + 1
                    );

                    description_clip[0] = left > column_divider + 1
                        ? left
                        : column_divider + 1;
                    description_clip[1] = problem_clip[1];
                    description_clip[2] = right < table_right - 1
                        ? right
                        : table_right - 1;
                    description_clip[3] = problem_clip[3];
                    if (description_clip[2] >= description_clip[0])
                    {
                        vs_clip(palette_vdi_handle, 1, description_clip);
                        draw_text(
                            column_divider + 3
                                - (short)problem_description_scroll,
                            row_baseline,
                            problem_description
                        );
                        vs_clip(palette_vdi_handle, 1, problem_clip);
                    }
                }
                vs_clip(palette_vdi_handle, 1, clip);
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
    short string_index;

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
    problems_title = app_resources_get_string(MSG_PROB_TITLE);
    analyze_label = app_resources_get_string(MSG_ANALYZE);
    problem_column_labels[0] = app_resources_get_string(MSG_PROB_TYPE);
    problem_column_labels[1] = app_resources_get_string(MSG_PROB_DESC);
    if (!palette_title || !palette_labels[0] || !palette_labels[1]
        || !palette_labels[2] || !palette_labels[3]
        || !palette_button_labels[0] || !palette_button_labels[1]
        || !problems_title || !analyze_label
        || !problem_column_labels[0]
        || !problem_column_labels[1])
    {
        app_logger_write(
            "Property palette or problems text is missing from BALLERED.RSC."
        );
        return 0;
    }
    for (string_index = MSG_MISS_THRONE;
         string_index <= MSG_OVER_WAL_ROF;
         string_index++)
    {
        if (!app_resources_get_string(string_index))
        {
            app_logger_write(
                "A castle problem description is missing from BALLERED.RSC."
            );
            return 0;
        }
    }

    error_icon = app_resources_get_free_image(IC_ERROR);
    warning_icon = app_resources_get_free_image(IC_WARNING);
    if (!error_icon || !warning_icon)
    {
        app_logger_write(
            "Problem type icons are missing from BALLERED.RSC."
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
    palette_bounds.g_h = desktop_y + desktop_height - palette_bounds.g_y;
    if (palette_bounds.g_x < desktop_x
        || palette_bounds.g_h <= PROPERTY_PALETTE_PROBLEMS_TOP
            + PROPERTY_PALETTE_PROBLEMS_TITLE_HEIGHT
            + PROPERTY_PALETTE_PROBLEMS_HEADER_HEIGHT)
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
    castle_validator_destroy(&displayed_problems);
    validated_castle = 0;
    validated_castle_revision = 0;
    validation_cache_valid = 0;
    first_visible_problem = 0;
    problem_description_scroll = 0;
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
    int maximums[4];
    short castle_enabled;
    short values_changed;
    short problems_changed;
    short analysis_current;
    short analysis_available;
    short analysis_status_changed;
    short index;
    size_t problem_index;
    unsigned long castle_revision;
    const CastleDataCastle *castle;
    CastleProblemList new_problems = { 0, 0, 0 };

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
    document_window_get_resource_maximums(
        &maximums[0],
        &maximums[1],
        &maximums[2],
        &maximums[3]
    );
    castle = document_window_get_active_castle();
    castle_revision = document_window_get_active_castle_revision();
    analysis_current = castle && castle->analysis_current;
    analysis_available = castle && !analysis_current;
    analysis_status_changed =
        displayed_analysis_current != analysis_current;
    problems_changed = 0;
    if (!validation_cache_valid
        || validated_castle != castle
        || validated_castle_revision != castle_revision
        || displayed_analysis_current != analysis_current)
    {
        if (castle && castle->analysis_problem_count > 0)
        {
            if (castle->analysis_problem_count
                > (size_t)-1 / sizeof(CastleProblem))
            {
                app_logger_write("Castle validation findings are too large.");
                app_alerts_show(APP_ALERT_DAT_MEMORY_EXHAUSTED);
                validation_cache_valid = 1;
                display_cache_valid = 0;
                castle_validator_destroy(&displayed_problems);
            }
            else
            {
                new_problems.items = (CastleProblem *)malloc(
                    castle->analysis_problem_count * sizeof(CastleProblem)
                );
                if (!new_problems.items)
                {
                    app_logger_write(
                        "Unable to display castle validation findings."
                    );
                    app_alerts_show(APP_ALERT_DAT_MEMORY_EXHAUSTED);
                    validation_cache_valid = 1;
                    display_cache_valid = 0;
                    castle_validator_destroy(&displayed_problems);
                }
                else
                {
                    memcpy(
                        new_problems.items,
                        castle->analysis_problems,
                        castle->analysis_problem_count
                            * sizeof(CastleProblem)
                    );
                    new_problems.count = castle->analysis_problem_count;
                    new_problems.capacity = castle->analysis_problem_count;
                }
            }
        }

        if (!castle || castle->analysis_problem_count == 0
            || new_problems.items)
        {
            problems_changed = new_problems.count != displayed_problems.count;
            if (!problems_changed)
            {
                for (problem_index = 0;
                     problem_index < new_problems.count;
                     problem_index++)
                {
                    if (new_problems.items[problem_index].message_id
                            != displayed_problems.items[problem_index].message_id
                        || new_problems.items[problem_index].is_warning
                            != displayed_problems.items[problem_index].is_warning)
                    {
                        problems_changed = 1;
                        break;
                    }
                }
            }
            if (problems_changed)
            {
                castle_validator_destroy(&displayed_problems);
                displayed_problems = new_problems;
                new_problems.items = 0;
                new_problems.count = 0;
                new_problems.capacity = 0;
                first_visible_problem = 0;
                problem_description_scroll = 0;
                clamp_first_visible_problem();
                clamp_problem_description_scroll();
            }
            castle_validator_destroy(&new_problems);
            validation_cache_valid = 1;
        }

        validated_castle = castle;
        validated_castle_revision = castle_revision;
        displayed_analysis_current = analysis_current;
        displayed_analysis_available = analysis_available;
    }
    values_changed = !display_cache_valid
        || castle_enabled != displayed_castle_enabled
        || analysis_status_changed;
    for (index = 0; index < 4; index++)
    {
        if (!display_cache_valid || resources[index] != displayed_resources[index])
        {
            values_changed = 1;
        }
        displayed_resources[index] = resources[index];
        displayed_maximums[index] = maximums[index];
    }
    displayed_castle_enabled = castle_enabled;
    if (values_changed || problems_changed)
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
    short table_top;
    short table_bottom;
    short scrollbar_left;
    short scrollbar_top;
    short scrollbar_bottom;
    short vertical_track_top;
    short vertical_track_bottom;
    short horizontal_scrollbar_left;
    short horizontal_scrollbar_right;
    short horizontal_scrollbar_top;
    short horizontal_track_left;
    short horizontal_track_right;
    short horizontal_thumb_left;
    short horizontal_thumb_right;
    short table_right;
    short column_divider;
    size_t visible_rows;
    size_t maximum_first;
    size_t thumb_height;
    size_t thumb_top;
    size_t track_height;
    size_t horizontal_scroll_maximum;
    size_t horizontal_track_width;
    size_t horizontal_thumb_width;
    size_t viewport_width;

    if (palette_handle == 0
        || x < palette_bounds.g_x
        || x >= palette_bounds.g_x + palette_bounds.g_w
        || y < palette_bounds.g_y
        || y >= palette_bounds.g_y + palette_bounds.g_h)
    {
        return 0;
    }

    if (x >= palette_bounds.g_x + PROPERTY_PALETTE_ANALYZE_X
        && x < palette_bounds.g_x + PROPERTY_PALETTE_ANALYZE_X
            + PROPERTY_PALETTE_ANALYZE_WIDTH
        && y >= palette_bounds.g_y + PROPERTY_PALETTE_PROBLEMS_TOP + 2
        && y < palette_bounds.g_y + PROPERTY_PALETTE_PROBLEMS_TOP + 2
            + PROPERTY_PALETTE_ANALYZE_HEIGHT)
    {
        const CastleDataCastle *castle = document_window_get_active_castle();

        if (castle && !castle->analysis_current)
        {
            graf_mouse(BUSY_BEE, 0);
            document_window_analyze_active_castle();
            graf_mouse(ARROW, 0);
            display_cache_valid = 0;
            property_palette_refresh();
        }
        return 1;
    }

    table_top = palette_bounds.g_y + PROPERTY_PALETTE_PROBLEMS_TOP
        + PROPERTY_PALETTE_PROBLEMS_TITLE_HEIGHT;
    table_bottom = palette_bounds.g_y + palette_bounds.g_h - 1;
    scrollbar_left = palette_bounds.g_x + palette_bounds.g_w
        - PROPERTY_PALETTE_PROBLEMS_SCROLLBAR_WIDTH;
    table_right = palette_bounds.g_x + palette_bounds.g_w - 1;
    column_divider = palette_bounds.g_x
        + PROPERTY_PALETTE_PROBLEMS_TYPE_WIDTH;
    horizontal_scrollbar_top = table_bottom
        - PROPERTY_PALETTE_PROBLEMS_HSCROLL_HEIGHT + 1;
    scrollbar_top = table_top + PROPERTY_PALETTE_PROBLEMS_HEADER_HEIGHT;
    scrollbar_bottom = horizontal_scrollbar_top - 1;
    vertical_track_top = scrollbar_top
        + PROPERTY_PALETTE_PROBLEMS_SCROLLBAR_ARROW_SIZE;
    vertical_track_bottom = scrollbar_bottom
        - PROPERTY_PALETTE_PROBLEMS_SCROLLBAR_ARROW_SIZE;
    horizontal_scrollbar_left = column_divider + 1;
    horizontal_scrollbar_right = table_right - 1;
    horizontal_track_left = horizontal_scrollbar_left
        + PROPERTY_PALETTE_PROBLEMS_SCROLLBAR_ARROW_SIZE;
    horizontal_track_right = horizontal_scrollbar_right
        - PROPERTY_PALETTE_PROBLEMS_SCROLLBAR_ARROW_SIZE;
    if (y >= horizontal_scrollbar_top && y < table_bottom
        && x >= horizontal_scrollbar_left
        && x <= horizontal_scrollbar_right)
    {
        horizontal_scroll_maximum =
            maximum_problem_description_scroll();
        viewport_width = (size_t)(table_right - column_divider - 3);
        horizontal_track_width = (size_t)(
            horizontal_track_right - horizontal_track_left - 1
        );
        if (horizontal_scroll_maximum > 0
            && horizontal_track_width > 0)
        {
            size_t content_width = viewport_width
                + horizontal_scroll_maximum;

            horizontal_thumb_width = horizontal_track_width
                * viewport_width / content_width;
            if (horizontal_thumb_width
                < PROPERTY_PALETTE_SCROLLBAR_MIN_THUMB)
            {
                horizontal_thumb_width =
                    PROPERTY_PALETTE_SCROLLBAR_MIN_THUMB;
            }
            if (horizontal_thumb_width > horizontal_track_width)
            {
                horizontal_thumb_width = horizontal_track_width;
            }
            horizontal_thumb_left = horizontal_track_left + 1;
            if (horizontal_track_width > horizontal_thumb_width)
            {
                horizontal_thumb_left += (short)(
                    (horizontal_track_width - horizontal_thumb_width)
                    * problem_description_scroll
                    / horizontal_scroll_maximum
                );
            }
            horizontal_thumb_right = horizontal_thumb_left
                + (short)horizontal_thumb_width - 1;
            if (x < horizontal_track_left)
            {
                problem_description_scroll =
                    problem_description_scroll
                        > (size_t)palette_character_width
                    ? problem_description_scroll
                        - (size_t)palette_character_width
                    : 0;
            }
            else if (x > horizontal_track_right)
            {
                problem_description_scroll +=
                    (size_t)palette_character_width;
                clamp_problem_description_scroll();
            }
            else if (x < horizontal_thumb_left)
            {
                problem_description_scroll =
                    problem_description_scroll > viewport_width
                    ? problem_description_scroll - viewport_width
                    : 0;
            }
            else if (x > horizontal_thumb_right)
            {
                problem_description_scroll += viewport_width;
                clamp_problem_description_scroll();
            }
            redraw_palette(0);
        }
        return 1;
    }

    if (y >= table_top + PROPERTY_PALETTE_PROBLEMS_HEADER_HEIGHT
        && y < horizontal_scrollbar_top)
    {
        if (x >= scrollbar_left)
        {
            visible_rows = visible_problem_row_count();
            maximum_first = maximum_first_visible_problem();
            track_height = (size_t)(
                vertical_track_bottom - vertical_track_top - 1
            );
            if (displayed_problems.count > visible_rows
                && maximum_first > 0)
            {
                thumb_height = track_height * visible_rows
                    / displayed_problems.count;
                if (thumb_height < PROPERTY_PALETTE_SCROLLBAR_MIN_THUMB)
                {
                    thumb_height = PROPERTY_PALETTE_SCROLLBAR_MIN_THUMB;
                }
                if (thumb_height > track_height)
                {
                    thumb_height = track_height;
                }
                thumb_top = (size_t)(vertical_track_top + 1)
                    + (track_height - thumb_height)
                        * first_visible_problem / maximum_first;
                if (y <= scrollbar_top
                    + PROPERTY_PALETTE_PROBLEMS_SCROLLBAR_ARROW_SIZE)
                {
                    if (first_visible_problem > 0)
                    {
                        first_visible_problem--;
                    }
                }
                else if (y >= scrollbar_bottom
                    - PROPERTY_PALETTE_PROBLEMS_SCROLLBAR_ARROW_SIZE)
                {
                    if (first_visible_problem < maximum_first)
                    {
                        first_visible_problem++;
                    }
                }
                else if ((size_t)y < thumb_top)
                {
                    first_visible_problem = first_visible_problem > visible_rows
                        ? first_visible_problem - visible_rows
                        : 0;
                }
                else if ((size_t)y >= thumb_top + thumb_height)
                {
                    first_visible_problem += visible_rows;
                    clamp_first_visible_problem();
                }
                redraw_palette(0);
            }
        }
        return 1;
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
