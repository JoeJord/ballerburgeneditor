#include <gem.h>
#include <limits.h>
#include <stdint.h>
#include <osbind.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BALLERED.h"
#include "app_alerts.h"
#include "app_logger.h"
#include "app_resources.h"
#include "castle_data.h"
#include "castle_validator.h"
#include "document_window.h"
#include "file_open.h"
#include "property_palette.h"
#include "util/ui_utils.h"
#include "toolbar.h"

/** AES has seven application window handles; toolbar and palette reserve two. */
#define MAX_DOCUMENT_WINDOWS 5
/** Maximum formatted window-title length, including the terminating NUL. */
#define CASTLE_TITLE_BUFFER_SIZE 128
/** Bounds resource rendering for malformed or unusually large DAT values. */
#define MAX_RESOURCE_SPRITES_PER_STORE 8192
/** Width of the original game's wind-vane clearing rectangle. */
#define WIND_VANE_CLEAR_WIDTH 20
/** Height of the original game's wind-vane clearing rectangle. */
#define WIND_VANE_CLEAR_HEIGHT 15
/** Horizontal flag-tip offset produced by the fixed wind strength. */
#define WIND_VANE_FLAG_TIP_X_OFFSET 8
/** Vertical flag-tip offset produced by the fixed wind strength. */
#define WIND_VANE_FLAG_TIP_Y_OFFSET 8
/** Lower flag attachment offset from the vane baseline. */
#define WIND_VANE_FLAG_LOWER_Y_OFFSET 11
/** Extra pixels repainted around an edge marker to clear rasterization artifacts. */
#define EDGE_MARKER_REDRAW_PADDING 2
/** Gap in screen pixels between a selected object and its highlight frame. */
#define SELECTION_FRAME_PADDING 2
/** Screen-space margin around an oversized castle. */
#define CASTLE_SCROLL_MARGIN 40
/** Minimum screen-space gap between a dragged object and a work-area edge. */
#define DRAG_AUTO_SCROLL_EDGE 12
/** Scroll distance applied per drag timer tick. */
#define DRAG_AUTO_SCROLL_STEP 8
/** Resource-area resize handle hit radius in screen pixels. */
#define RESOURCE_CORNER_HIT_RADIUS 6
/** Size of a resource-area resize marker in screen pixels. */
#define RESOURCE_CORNER_MARKER_SIZE 6
/** Size of the resource-area marker currently being dragged. */
#define RESOURCE_CORNER_ACTIVE_MARKER_SIZE 8

enum
{
    RESOURCE_MONEY_UNIT_WIDTH = 7, /**< Horizontal slot size for one money sack. */
    RESOURCE_MONEY_UNIT_HEIGHT = 10, /**< Vertical slot size for one money sack. */
    RESOURCE_MONEY_PER_UNIT = 150, /**< Starting money represented by one sack. */
    RESOURCE_POWDER_UNIT_WIDTH = 9, /**< Horizontal slot size for one powder barrel. */
    RESOURCE_POWDER_UNIT_HEIGHT = 9, /**< Vertical slot size for one powder barrel. */
    RESOURCE_POWDER_PER_UNIT = 30, /**< Starting powder represented by one barrel. */
    RESOURCE_BALL_UNIT_WIDTH = 6, /**< Horizontal slot size for one cannonball. */
    RESOURCE_BALL_UNIT_HEIGHT = 6, /**< Vertical slot size for one cannonball. */
    RESOURCE_BALLS_PER_UNIT = 1 /**< Starting cannonballs represented by one sprite. */
};

enum
{
    RESOURCE_PLACEHOLDER_NONE = 0, /**< Draw occupied resource sprites normally. */
    RESOURCE_PLACEHOLDER_MONEY = 1, /**< Draw an empty sack as an outer contour. */
    RESOURCE_PLACEHOLDER_POWDER = 2, /**< Draw an empty barrel as sparse pixels. */
    RESOURCE_PLACEHOLDER_BALL = 3 /**< Draw an empty cannonball as a circle. */
};

/**
 * Types of selectable castle objects.
 */
enum
{
    CASTLE_OBJECT_NONE = 0, /**< No object selected. */
    CASTLE_OBJECT_THRONE = 1, /**< King's throne. */
    CASTLE_OBJECT_CANNON = 2, /**< Cannon position. */
    CASTLE_OBJECT_WIND_VANE = 3, /**< Wind vane. */
    CASTLE_OBJECT_MONEY = 4, /**< Money storage area. */
    CASTLE_OBJECT_POWDER = 5, /**< Powder storage area. */
    CASTLE_OBJECT_CANNONBALLS = 6, /**< Cannonball storage area. */
    CASTLE_OBJECT_WALL = 7, /**< Wall polygon. */
    CASTLE_OBJECT_ROOF = 8 /**< Roof polygon. */
};

enum
{
    CASTLE_FILL_STYLE_PATTERN = 2, /**< VDI pattern fill used by editor polygons. */
    CASTLE_FILL_INDEX_MASONRY = 9, /**< BALLER.DAT fill index for wall polygons. */
    CASTLE_FILL_INDEX_ROOF = 11 /**< BALLER.DAT fill index for roof polygons. */
};

enum
{
    ASCII_ENTER = 13, /**< ASCII code for Enter key. */
    ASCII_ESCAPE = 27 /**< ASCII code for Escape key. */
};

/** Original king sprite drawing stream from BALLER2.C. */
static const short king_sprite[] = {
    -2, 2, 2, 8, 3, 5, 12, 8, 12, 12, 16, 12, 17, 14, 15, 15, 15, 17,
    17, 17, 16, 21, 11, 24, 11, 21, 3, -9,
    -4, 3, 0, 5, 2, 24, 2, 26, 0, -9,
    19, 4, 18, 9, -9, 10, 4, 11, 9, -9, 14, 4, 15, 4, -9,
    8, 10, 11, 11, -9, 21, 10, 18, 11, -9, 14, 17, 15, 17, -9,
    13, 19, 13, 19, -9, 16, 19, 16, 19, -9,
    12, 22, 12, 21, 15, 21, 14, 22, 17, 21, 17, 22, -9,
    6, 13, 6, 17, 5, 16, 5, 17, 7, 17, 7, 16, -9, -1
};
/** Original cannon sprite drawing stream from BALLER2.C. */
static const short cannon_sprite[] = {
    -2, 1, 1, 1, 0, 3, 3, 5, 0, 3, 3, 3, 11, 2, 11, 2, 9, 4, 9, 4,
    11, 3, 11, 3, 8, 0, 5, 3, 8, 6, 5, 3, 8, 3, 3, -9,
    11, 0, 13, 2, 15, 0, 16, 0, 17, 1, 17, 2, 15, 4, 19, 8, 16, 11,
    8, 3, -9, -1
};
/** Original money sack sprite drawing stream from BALLER2.C. */
static const short money_sprite[] = {
    -4, 1, 1, 1, 4, 2, 5, 2, 0, 3, 0, 3, 8, 2, 8, 4, 8, 3, 8, 3,
    6, 4, 6, 4, 0, 5, 0, 5, 6, 6, 5, 6, 1, -9, -1
};
/** Original powder barrel sprite drawing stream from BALLER2.C. */
static const short powder_sprite[] = {
    -4, 2, 0, 6, 0, 8, 3, 8, 5, 6, 8, 2, 8, 0, 5, 0, 3, 2, 0, 3, 0,
    3, 3, 2, 4, 3, 5, 3, 8, 5, 8, 5, 5, 6, 4, 5, 3, 5, 1, -9, -1
};
/** Original cannonball sprite drawing stream from BALLER2.C. */
static const short cannonball_sprite[] = {
    -2, 1, 1, 1, 0, 0, 1, 0, 3, 1, 4, 3, 4, 4, 3, 4, 1, 3, 0, -9, -1
};

/** Open AES window handles; zero marks an unused slot. */
static short window_handles[MAX_DOCUMENT_WINDOWS];
/** Parsed castle data owned by each open document window. */
static CastleDataDocument window_documents[MAX_DOCUMENT_WINDOWS];
/** Whether a document was loaded from a castle data file. */
static short window_has_castle_document[MAX_DOCUMENT_WINDOWS];
/** Index of the castle currently shown in each document window. */
static size_t window_selected_castles[MAX_DOCUMENT_WINDOWS];
/** Revision counter incremented on each document change per window. */
static unsigned long window_castle_revisions[MAX_DOCUMENT_WINDOWS];
/** Stable, per-window title buffers passed to AES for WF_NAME. */
static char window_titles[MAX_DOCUMENT_WINDOWS][CASTLE_TITLE_BUFFER_SIZE];
/** Basename of the DAT file associated with each document window. */
static char window_file_names[MAX_DOCUMENT_WINDOWS][CASTLE_TITLE_BUFFER_SIZE];
/** Whether each document has an associated file path. */
static short window_has_file_path[MAX_DOCUMENT_WINDOWS];
/** Normal window bounds restored after unmaximizing each document window. */
static GRECT restore_bounds[MAX_DOCUMENT_WINDOWS];
/** Whether each document window is currently maximized. */
static short window_maximized[MAX_DOCUMENT_WINDOWS];
/** Whether each document has unsaved changes. */
static short window_modified[MAX_DOCUMENT_WINDOWS];
/** Type of selected object in each document window. */
static short window_selected_object_type[MAX_DOCUMENT_WINDOWS];
/** Index of selected object (for cannons, polygons, etc.) in each document window. */
static size_t window_selected_object_index[MAX_DOCUMENT_WINDOWS];
/** Polygon category being interactively created, or CASTLE_OBJECT_NONE. */
static short window_polygon_creation_type[MAX_DOCUMENT_WINDOWS];
/** Vertices entered for a polygon that has not yet been committed. */
static CastleDataPoint *window_polygon_creation_points[MAX_DOCUMENT_WINDOWS];
/** Number of vertices entered for each polygon in progress. */
static size_t window_polygon_creation_point_count[MAX_DOCUMENT_WINDOWS];
/** Allocated capacity of each polygon's in-progress vertex array. */
static size_t window_polygon_creation_point_capacity[MAX_DOCUMENT_WINDOWS];
/** Whether an object is currently being dragged in each document window. */
static short window_dragging[MAX_DOCUMENT_WINDOWS];
/** Active resource-area resize corner (bottom-left 0, bottom-right 1, top-left 2, top-right 3). */
static short window_drag_resource_corner[MAX_DOCUMENT_WINDOWS];
/** Original resource-area width captured when a corner resize starts. */
static int window_drag_original_width[MAX_DOCUMENT_WINDOWS];
/** Original resource-area height captured when a corner resize starts. */
static int window_drag_original_height[MAX_DOCUMENT_WINDOWS];
/** Previous resource-area position during drag (for clearing old position). */
static CastleDataPoint window_drag_prev_position[MAX_DOCUMENT_WINDOWS];
/** Previous resource-area size during drag (for clearing old position). */
static CastleDataSize window_drag_prev_size[MAX_DOCUMENT_WINDOWS];
/** Whether previous position/size has been initialized during drag. */
static short window_drag_prev_initialized[MAX_DOCUMENT_WINDOWS];
/** Horizontal scroll offset of the scaled castle content in pixels. */
static long long window_scroll_x[MAX_DOCUMENT_WINDOWS];
/** Vertical scroll offset of the scaled castle content in pixels. */
static long long window_scroll_y[MAX_DOCUMENT_WINDOWS];
/** Current zoom percentage for each document window; zero means default zoom. */
static short window_zoom_percent[MAX_DOCUMENT_WINDOWS];
/** Castle origin when the current drag started. */
static long long window_drag_start_origin_x[MAX_DOCUMENT_WINDOWS];
/** Castle baseline when the current drag started. */
static long long window_drag_start_baseline_y[MAX_DOCUMENT_WINDOWS];
/** Mouse X position where drag started in each document window. */
static short window_drag_start_x[MAX_DOCUMENT_WINDOWS];
/** Mouse Y position where drag started in each document window. */
static short window_drag_start_y[MAX_DOCUMENT_WINDOWS];
/** Original X coordinate of the dragged object in each document window. */
static int window_drag_original_x[MAX_DOCUMENT_WINDOWS];
/** Original Y coordinate of the dragged object in each document window. */
static int window_drag_original_y[MAX_DOCUMENT_WINDOWS];
/** Original polygon points for the currently dragged polygon (allocated dynamically). */
static CastleDataPoint *window_drag_original_polygon[MAX_DOCUMENT_WINDOWS];
/** Number of points in the currently dragged polygon. */
static size_t window_drag_polygon_point_count[MAX_DOCUMENT_WINDOWS];
/** Index of the vertex being dragged within the selected polygon, or -1 for whole-polygon drag. */
static short window_drag_vertex_index[MAX_DOCUMENT_WINDOWS];
/** Mouse X position for edge hover detection in each document window. */
static short window_edge_hover_x[MAX_DOCUMENT_WINDOWS];
/** Mouse Y position for edge hover detection in each document window. */
static short window_edge_hover_y[MAX_DOCUMENT_WINDOWS];
/** Edge index for hover (start vertex index of the edge), or -1 if not hovering over an edge. */
static short window_edge_hover_index[MAX_DOCUMENT_WINDOWS];
/** VDI virtual workstation used to clear document work areas. */
static VdiHdl vdi_handle;
/** Number used to cascade newly opened windows. */
static short window_sequence;
/** Most recently activated document window, excluding the toolbar window. */
static short active_document_handle;

typedef struct DocumentHistoryEntry
{
    CastleDataDocument document;
    size_t selected_castle;
    struct DocumentHistoryEntry *next;
} DocumentHistoryEntry;

/** Current document baseline used to record the preceding state of each edit. */
static DocumentHistoryEntry window_history_baselines[MAX_DOCUMENT_WINDOWS];
/** Whether a baseline has been initialized for each document window. */
static short window_history_initialized[MAX_DOCUMENT_WINDOWS];
/** Earlier document states available to undo, per window. */
static DocumentHistoryEntry *window_undo_history[MAX_DOCUMENT_WINDOWS];
/** Undone document states available to redo, per window. */
static DocumentHistoryEntry *window_redo_history[MAX_DOCUMENT_WINDOWS];
/** Whether a restored document needs a deferred full work-area redraw. */
static short window_redraw_pending[MAX_DOCUMENT_WINDOWS];

/**
 * Finds the slot associated with an AES window handle.
 *
 * @param handle AES window handle.
 * @return The matching slot index, or -1 if the window is not managed here.
 */
static short find_window_slot(short handle);
static short find_active_document(short *handle);
static short clone_castle_document(
    const CastleDataDocument *source,
    CastleDataDocument *destination
);
static short castle_documents_equal(
    const CastleDataDocument *left,
    const CastleDataDocument *right
);
static short reset_document_history(short slot);
static void record_document_change(short slot);
static short restore_document_history(short slot, short redo);
static void clear_document_history(short slot);
static void clear_polygon_creation_for_history(short slot);
static short active_zoom_percent(short slot);
static long long castle_scale_value(short slot, long long value);
static void draw_sprite(
    short slot,
    long long origin_x,
    long long baseline_y,
    const short *drawing,
    short outline_only,
    short close_outline
);
static void draw_resource_placeholder(
    short slot,
    short placeholder_type,
    long long origin_x,
    long long baseline_y
);
static void draw_white_rectangle(
    long long left,
    long long top,
    long long width,
    long long height
);
static void draw_wind_vane(
    short slot,
    CastleDataPoint position,
    long long origin_x,
    long long baseline_y
);
static void draw_castle_objects(
    short slot,
    const CastleDataCastle *castle,
    long long origin_x,
    long long baseline_y
);
static void redraw_window(short handle, const GRECT *redraw_area);
static short point_in_rectangle(
    long long point_x,
    long long point_y,
    long long rect_x,
    long long rect_y,
    long long rect_width,
    long long rect_height
);
static short point_in_polygon(
    short slot,
    long long point_x,
    long long point_y,
    const CastleDataPolygon *polygon,
    long long origin_x,
    long long baseline_y
);
static void handle_object_click(
    short slot,
    short mouse_x,
    short mouse_y,
    short work_x,
    short work_y,
    short work_width,
    short work_height
);
static void draw_selection_highlight(
    short slot,
    const CastleDataCastle *castle,
    long long origin_x,
    long long baseline_y
);
static short get_selection_redraw_rect(
    short slot,
    const CastleDataCastle *castle,
    long long origin_x,
    long long baseline_y,
    short selected_type,
    size_t selected_index,
    GRECT *redraw_rect
);
static short get_polygon_redraw_rect(
    short slot,
    const CastleDataPoint *points,
    size_t point_count,
    long long origin_x,
    long long baseline_y,
    GRECT *redraw_rect
);
static short update_object_position(
    short slot,
    short mouse_x,
    short mouse_y,
    short work_x,
    short work_y,
    short work_width,
    short work_height
);
static short find_selected_resource_corner(
    short slot,
    const CastleDataCastle *castle,
    long long origin_x,
    long long baseline_y,
    short mouse_x,
    short mouse_y
);
static void draw_resource_resize_handles(
    short slot,
    const CastleDataCastle *castle,
    long long origin_x,
    long long baseline_y
);
static short set_window_title(short handle, const char *title);
static short set_window_bounds(short handle, const GRECT *bounds);
static short set_window_top(short handle);
static short redraw_document_work_area(short slot);
static short redraw_resource_area(short slot, DocumentResourceKind resource);
static short redraw_resource_area_at_position(
    short slot,
    const CastleDataPoint *position,
    const CastleDataSize *storage
);
static short redraw_throne_at_position(
    short slot,
    const CastleDataPoint *position
);
static short redraw_cannon_at_position(
    short slot,
    const CastleDataPoint *position
);
static short redraw_wind_vane_at_position(
    short slot,
    const CastleDataPoint *position
);
static void refresh_modified_window_title(short slot);
static void closest_point_on_segment(
    long long query_x,
    long long query_y,
    long long x1,
    long long y1,
    long long x2,
    long long y2,
    long long *closest_x,
    long long *closest_y
);
static short get_edge_hover_marker_rect(
    short slot,
    const CastleDataCastle *castle,
    long long origin_x,
    long long baseline_y,
    GRECT *marker_rect
);
static short expand_edge_marker_redraw_rect(
    const GRECT *marker_rect,
    const GRECT *work_area,
    GRECT *redraw_rect
);
static short find_edge_index_for_hover(
    short slot,
    short mouse_x,
    short mouse_y,
    short work_x,
    short work_y,
    short work_width,
    short work_height
);
static short insert_polygon_vertex(short slot, short edge_index, int new_x, int new_y);
static void clear_polygon_creation(short slot);
static short append_polygon_creation_point(
    short slot,
    short mouse_x,
    short mouse_y,
    long long origin_x,
    long long baseline_y
);
static short commit_polygon_creation(short slot);
static void draw_polygon_creation(
    short slot,
    long long origin_x,
    long long baseline_y
);
short document_window_handle_mouse_move(short x, short y);

/**
 * Deep-copies a parsed castle document, including all polygon point arrays.
 *
 * @param source Document to copy.
 * @param destination Receives the owned copy.
 * @return Non-zero if the complete copy was created.
 */
static short clone_castle_document(
    const CastleDataDocument *source,
    CastleDataDocument *destination
)
{
    size_t castle_index;
    size_t drawing_index;

    destination->castles = 0;
    destination->castle_count = 0;
    if (source->castle_count == 0)
    {
        return 1;
    }

    destination->castles = (CastleDataCastle *)calloc(
        source->castle_count,
        sizeof(CastleDataCastle)
    );
    if (!destination->castles)
    {
        return 0;
    }
    destination->castle_count = source->castle_count;

    for (castle_index = 0; castle_index < source->castle_count; castle_index++)
    {
        const CastleDataCastle *source_castle =
            &source->castles[castle_index];
        CastleDataCastle *destination_castle =
            &destination->castles[castle_index];

        *destination_castle = *source_castle;
        destination_castle->drawing = 0;
        destination_castle->drawing_count = 0;
        destination_castle->analysis_problems = 0;

        if (source_castle->drawing_count > 0
            && source_castle->drawing_count
                > SIZE_MAX / sizeof(CastleDataDrawing))
        {
            castle_data_document_destroy(destination);
            return 0;
        }
        if (source_castle->drawing_count > 0)
        {
            destination_castle->drawing = (CastleDataDrawing *)malloc(
                source_castle->drawing_count * sizeof(CastleDataDrawing)
            );
            if (!destination_castle->drawing)
            {
                castle_data_document_destroy(destination);
                return 0;
            }
            memcpy(
                destination_castle->drawing,
                source_castle->drawing,
                source_castle->drawing_count * sizeof(CastleDataDrawing)
            );
            destination_castle->drawing_count =
                source_castle->drawing_count;
        }
        for (drawing_index = 0;
             drawing_index < source_castle->drawing_count;
             drawing_index++)
        {
            CastleDataDrawing *destination_drawing =
                &destination_castle->drawing[drawing_index];

            if (destination_drawing->type == CASTLE_DATA_DRAW_POLYGON)
            {
                destination_drawing->value.polygon.points = 0;
            }
        }
        for (drawing_index = 0;
             drawing_index < source_castle->drawing_count;
             drawing_index++)
        {
            const CastleDataDrawing *source_drawing =
                &source_castle->drawing[drawing_index];
            CastleDataDrawing *destination_drawing =
                &destination_castle->drawing[drawing_index];

            if (source_drawing->type == CASTLE_DATA_DRAW_POLYGON
                && source_drawing->value.polygon.point_count > 0)
            {
                if (source_drawing->value.polygon.point_count
                    > SIZE_MAX / sizeof(CastleDataPoint))
                {
                    castle_data_document_destroy(destination);
                    return 0;
                }
                destination_drawing->value.polygon.points =
                    (CastleDataPoint *)malloc(
                        source_drawing->value.polygon.point_count
                            * sizeof(CastleDataPoint)
                    );
                if (!destination_drawing->value.polygon.points)
                {
                    castle_data_document_destroy(destination);
                    return 0;
                }
                memcpy(
                    destination_drawing->value.polygon.points,
                    source_drawing->value.polygon.points,
                    source_drawing->value.polygon.point_count
                        * sizeof(CastleDataPoint)
                );
            }
        }
        if (source_castle->analysis_problem_count > 0)
        {
            if (source_castle->analysis_problem_count
                > SIZE_MAX / sizeof(CastleDataProblem))
            {
                castle_data_document_destroy(destination);
                return 0;
            }
            destination_castle->analysis_problems =
                (CastleDataProblem *)malloc(
                    source_castle->analysis_problem_count
                        * sizeof(CastleDataProblem)
                );
            if (!destination_castle->analysis_problems)
            {
                castle_data_document_destroy(destination);
                return 0;
            }
            memcpy(
                destination_castle->analysis_problems,
                source_castle->analysis_problems,
                source_castle->analysis_problem_count
                    * sizeof(CastleDataProblem)
            );
            destination_castle->analysis_problem_count =
                source_castle->analysis_problem_count;
        }
    }
    return 1;
}

/**
 * Compares two castle documents by their serialized model data.
 *
 * @param left First document.
 * @param right Second document.
 * @return Non-zero if their content is equal.
 */
static short castle_documents_equal(
    const CastleDataDocument *left,
    const CastleDataDocument *right
)
{
    size_t castle_index;
    size_t drawing_index;
    size_t point_index;

    if (left->castle_count != right->castle_count)
    {
        return 0;
    }
    for (castle_index = 0; castle_index < left->castle_count; castle_index++)
    {
        const CastleDataCastle *left_castle = &left->castles[castle_index];
        const CastleDataCastle *right_castle = &right->castles[castle_index];

        if (left_castle->width != right_castle->width
            || left_castle->cannon_count != right_castle->cannon_count
            || left_castle->throne.x != right_castle->throne.x
            || left_castle->throne.y != right_castle->throne.y
            || left_castle->wind_vane.x != right_castle->wind_vane.x
            || left_castle->wind_vane.y != right_castle->wind_vane.y
            || left_castle->money.x != right_castle->money.x
            || left_castle->money.y != right_castle->money.y
            || left_castle->powder.x != right_castle->powder.x
            || left_castle->powder.y != right_castle->powder.y
            || left_castle->cannonballs.x != right_castle->cannonballs.x
            || left_castle->cannonballs.y != right_castle->cannonballs.y
            || left_castle->money_storage.width != right_castle->money_storage.width
            || left_castle->money_storage.height != right_castle->money_storage.height
            || left_castle->powder_storage.width != right_castle->powder_storage.width
            || left_castle->powder_storage.height != right_castle->powder_storage.height
            || left_castle->cannonball_storage.width
                != right_castle->cannonball_storage.width
            || left_castle->cannonball_storage.height
                != right_castle->cannonball_storage.height
            || left_castle->resources.money != right_castle->resources.money
            || left_castle->resources.powder != right_castle->resources.powder
            || left_castle->resources.cannonballs
                != right_castle->resources.cannonballs
            || left_castle->resources.people != right_castle->resources.people
            || left_castle->drawing_count != right_castle->drawing_count)
        {
            return 0;
        }
        for (point_index = 0;
             point_index < CASTLE_DATA_CANNON_POSITION_COUNT;
             point_index++)
        {
            if (left_castle->cannons[point_index].x
                    != right_castle->cannons[point_index].x
                || left_castle->cannons[point_index].y
                    != right_castle->cannons[point_index].y)
            {
                return 0;
            }
        }
        for (point_index = 0;
             point_index < CASTLE_DATA_RESERVED_VALUE_COUNT;
             point_index++)
        {
            if (left_castle->reserved[point_index]
                != right_castle->reserved[point_index])
            {
                return 0;
            }
        }
        for (drawing_index = 0;
             drawing_index < left_castle->drawing_count;
             drawing_index++)
        {
            const CastleDataDrawing *left_drawing =
                &left_castle->drawing[drawing_index];
            const CastleDataDrawing *right_drawing =
                &right_castle->drawing[drawing_index];

            if (left_drawing->type != right_drawing->type)
            {
                return 0;
            }
            if (left_drawing->type == CASTLE_DATA_DRAW_POLYGON)
            {
                const CastleDataPolygon *left_polygon =
                    &left_drawing->value.polygon;
                const CastleDataPolygon *right_polygon =
                    &right_drawing->value.polygon;

                if (left_polygon->point_count != right_polygon->point_count)
                {
                    return 0;
                }
                for (point_index = 0;
                     point_index < left_polygon->point_count;
                     point_index++)
                {
                    if (left_polygon->points[point_index].x
                            != right_polygon->points[point_index].x
                        || left_polygon->points[point_index].y
                            != right_polygon->points[point_index].y)
                    {
                        return 0;
                    }
                }
            }
            else if (left_drawing->type == CASTLE_DATA_DRAW_FILL_STYLE
                && (left_drawing->value.fill_style.style
                        != right_drawing->value.fill_style.style
                    || left_drawing->value.fill_style.index
                        != right_drawing->value.fill_style.index))
            {
                return 0;
            }
        }
    }
    return 1;
}

/** Frees both history stacks and the current baseline for one window. */
static void clear_document_history(short slot)
{
    DocumentHistoryEntry *entry;
    DocumentHistoryEntry *next_entry;

    entry = window_undo_history[slot];
    while (entry)
    {
        next_entry = entry->next;
        castle_data_document_destroy(&entry->document);
        free(entry);
        entry = next_entry;
    }
    entry = window_redo_history[slot];
    while (entry)
    {
        next_entry = entry->next;
        castle_data_document_destroy(&entry->document);
        free(entry);
        entry = next_entry;
    }
    window_undo_history[slot] = 0;
    window_redo_history[slot] = 0;
    castle_data_document_destroy(
        &window_history_baselines[slot].document
    );
    window_history_baselines[slot].selected_castle = 0;
    window_history_baselines[slot].next = 0;
    window_history_initialized[slot] = 0;
}

/** Establishes a document's initial state as its history baseline. */
static short reset_document_history(short slot)
{
    CastleDataDocument *document;

    clear_document_history(slot);
    document = &window_documents[slot];
    if (!clone_castle_document(
        document,
        &window_history_baselines[slot].document
    ))
    {
        return 0;
    }
    window_history_baselines[slot].selected_castle =
        window_selected_castles[slot];
    window_history_initialized[slot] = 1;
    return 1;
}

/** Records the pre-edit baseline and establishes the current document state. */
static void record_document_change(short slot)
{
    CastleDataDocument current_document;
    DocumentHistoryEntry *entry;
    CastleDataCastle *castle;

    if (window_has_castle_document[slot]
        && window_selected_castles[slot]
            < window_documents[slot].castle_count)
    {
        castle = &window_documents[slot].castles[
            window_selected_castles[slot]
        ];
        castle->analysis_current = 0;
    }
    window_castle_revisions[slot]++;
    window_modified[slot] = 1;
    if (!window_history_initialized[slot])
    {
        if (clone_castle_document(
            &window_documents[slot],
            &current_document
        ))
        {
            window_history_baselines[slot].document = current_document;
            window_history_baselines[slot].selected_castle =
                window_selected_castles[slot];
            window_history_initialized[slot] = 1;
            refresh_modified_window_title(slot);
            return;
        }
        app_logger_write("Unable to initialize document undo history.");
        app_alerts_show(APP_ALERT_DAT_MEMORY_EXHAUSTED);
        return;
    }

    if (!clone_castle_document(
        &window_documents[slot],
        &current_document
    ))
    {
        clear_document_history(slot);
        app_logger_write("Unable to allocate document undo history.");
        app_alerts_show(APP_ALERT_DAT_MEMORY_EXHAUSTED);
        return;
    }

    if (castle_documents_equal(
        &window_history_baselines[slot].document,
        &current_document
    ))
    {
        castle_data_document_destroy(&current_document);
        window_history_baselines[slot].selected_castle =
            window_selected_castles[slot];
        refresh_modified_window_title(slot);
        return;
    }

    entry = (DocumentHistoryEntry *)malloc(sizeof(DocumentHistoryEntry));
    if (!entry)
    {
        clear_document_history(slot);
        window_history_baselines[slot].document = current_document;
        window_history_baselines[slot].selected_castle =
            window_selected_castles[slot];
        window_history_initialized[slot] = 1;
        app_logger_write("Unable to allocate document undo history entry.");
        app_alerts_show(APP_ALERT_DAT_MEMORY_EXHAUSTED);
        return;
    }
    *entry = window_history_baselines[slot];
    entry->selected_castle = window_selected_castles[slot];
    entry->next = window_undo_history[slot];
    window_undo_history[slot] = entry;
    window_history_baselines[slot].document = current_document;
    window_history_baselines[slot].selected_castle =
        window_selected_castles[slot];

    entry = window_redo_history[slot];
    while (entry)
    {
        DocumentHistoryEntry *next_entry = entry->next;

        castle_data_document_destroy(&entry->document);
        free(entry);
        entry = next_entry;
    }
    window_redo_history[slot] = 0;
    refresh_modified_window_title(slot);
}

/** Bounds of all castle geometry and positioned objects in castle coordinates. */
typedef struct
{
    long long minimum_x;
    long long minimum_y;
    long long maximum_x;
    long long maximum_y;
} CastleViewBounds;

/** Expands castle bounds to include one coordinate pair. */
static void include_castle_bounds(
    CastleViewBounds *bounds,
    long long minimum_x,
    long long minimum_y,
    long long maximum_x,
    long long maximum_y
)
{
    if (minimum_x < bounds->minimum_x)
    {
        bounds->minimum_x = minimum_x;
    }
    if (minimum_y < bounds->minimum_y)
    {
        bounds->minimum_y = minimum_y;
    }
    if (maximum_x > bounds->maximum_x)
    {
        bounds->maximum_x = maximum_x;
    }
    if (maximum_y > bounds->maximum_y)
    {
        bounds->maximum_y = maximum_y;
    }
}

/** Calculates castle-coordinate bounds, including geometry beyond the nominal width. */
static CastleViewBounds castle_view_bounds(const CastleDataCastle *castle)
{
    CastleViewBounds bounds;
    size_t index;
    size_t drawing_index;
    size_t point_index;

    bounds.minimum_x = 0;
    bounds.minimum_y = 0;
    bounds.maximum_x = castle->width > 0 ? castle->width : 1;
    bounds.maximum_y = 1;

    for (drawing_index = 0; drawing_index < castle->drawing_count; drawing_index++)
    {
        const CastleDataDrawing *drawing = &castle->drawing[drawing_index];
        if (drawing->type != CASTLE_DATA_DRAW_POLYGON)
        {
            continue;
        }
        for (point_index = 0;
             point_index < drawing->value.polygon.point_count;
             point_index++)
        {
            const CastleDataPoint *point = &drawing->value.polygon.points[point_index];
            include_castle_bounds(
                &bounds, point->x, point->y, point->x, point->y);
        }
    }

    if (castle_data_is_point_set(&castle->throne))
    {
        include_castle_bounds(
            &bounds,
            castle->throne.x,
            castle->throne.y,
            (long long)castle->throne.x + 30,
            (long long)castle->throne.y + 25
        );
    }
    for (index = 0; index < castle->cannon_count; index++)
    {
        if (castle_data_is_point_set(&castle->cannons[index]))
        {
            include_castle_bounds(
                &bounds,
                castle->cannons[index].x,
                castle->cannons[index].y,
                (long long)castle->cannons[index].x + 20,
                (long long)castle->cannons[index].y + 20
            );
        }
    }
    if (castle_data_is_point_set(&castle->wind_vane))
    {
        include_castle_bounds(
            &bounds,
            (long long)castle->wind_vane.x - WIND_VANE_CLEAR_WIDTH / 2,
            castle->wind_vane.y,
            (long long)castle->wind_vane.x + WIND_VANE_CLEAR_WIDTH / 2,
            (long long)castle->wind_vane.y + WIND_VANE_CLEAR_HEIGHT
        );
    }
    if (castle_data_is_point_set(&castle->money))
    {
        include_castle_bounds(
            &bounds,
            castle->money.x,
            castle->money.y,
            (long long)castle->money.x + castle->money_storage.width,
            (long long)castle->money.y + castle->money_storage.height
        );
    }
    if (castle_data_is_point_set(&castle->powder))
    {
        include_castle_bounds(
            &bounds,
            castle->powder.x,
            castle->powder.y,
            (long long)castle->powder.x + castle->powder_storage.width,
            (long long)castle->powder.y + castle->powder_storage.height
        );
    }
    if (castle_data_is_point_set(&castle->cannonballs))
    {
        include_castle_bounds(
            &bounds,
            castle->cannonballs.x,
            castle->cannonballs.y,
            (long long)castle->cannonballs.x + castle->cannonball_storage.width,
            (long long)castle->cannonballs.y + castle->cannonball_storage.height
        );
    }
    return bounds;
}

/** Returns the selected draggable object's bounds in castle coordinates. */
static short dragged_object_view_bounds(
    short slot,
    const CastleDataCastle *castle,
    CastleViewBounds *bounds
)
{
    size_t index;

    bounds->minimum_x = LLONG_MAX;
    bounds->minimum_y = LLONG_MAX;
    bounds->maximum_x = LLONG_MIN;
    bounds->maximum_y = LLONG_MIN;

    switch (window_selected_object_type[slot])
    {
        case CASTLE_OBJECT_THRONE:
            if (castle_data_is_point_set(&castle->throne))
            {
                include_castle_bounds(
                    bounds,
                    castle->throne.x,
                    castle->throne.y,
                    (long long)castle->throne.x + 30,
                    (long long)castle->throne.y + 25
                );
            }
            break;
        case CASTLE_OBJECT_CANNON:
            index = window_selected_object_index[slot];
            if (index < castle->cannon_count
                && castle_data_is_point_set(&castle->cannons[index]))
            {
                include_castle_bounds(
                    bounds,
                    castle->cannons[index].x,
                    castle->cannons[index].y,
                    (long long)castle->cannons[index].x + 20,
                    (long long)castle->cannons[index].y + 20
                );
            }
            break;
        case CASTLE_OBJECT_WIND_VANE:
            if (castle_data_is_point_set(&castle->wind_vane))
            {
                include_castle_bounds(
                    bounds,
                    (long long)castle->wind_vane.x
                        - WIND_VANE_CLEAR_WIDTH / 2,
                    castle->wind_vane.y,
                    (long long)castle->wind_vane.x
                        + WIND_VANE_CLEAR_WIDTH / 2,
                    (long long)castle->wind_vane.y
                        + WIND_VANE_CLEAR_HEIGHT
                );
            }
            break;
        case CASTLE_OBJECT_MONEY:
            if (castle_data_is_point_set(&castle->money))
            {
                include_castle_bounds(
                    bounds,
                    castle->money.x,
                    castle->money.y,
                    (long long)castle->money.x + castle->money_storage.width,
                    (long long)castle->money.y + castle->money_storage.height
                );
            }
            break;
        case CASTLE_OBJECT_POWDER:
            if (castle_data_is_point_set(&castle->powder))
            {
                include_castle_bounds(
                    bounds,
                    castle->powder.x,
                    castle->powder.y,
                    (long long)castle->powder.x + castle->powder_storage.width,
                    (long long)castle->powder.y + castle->powder_storage.height
                );
            }
            break;
        case CASTLE_OBJECT_CANNONBALLS:
            if (castle_data_is_point_set(&castle->cannonballs))
            {
                include_castle_bounds(
                    bounds,
                    castle->cannonballs.x,
                    castle->cannonballs.y,
                    (long long)castle->cannonballs.x
                        + castle->cannonball_storage.width,
                    (long long)castle->cannonballs.y
                        + castle->cannonball_storage.height
                );
            }
            break;
        case CASTLE_OBJECT_WALL:
        case CASTLE_OBJECT_ROOF:
        {
            size_t polygon_index = window_selected_object_index[slot];
            const CastleDataPolygon *polygon;

            if (polygon_index >= castle->drawing_count
                || castle->drawing[polygon_index].type
                    != CASTLE_DATA_DRAW_POLYGON)
            {
                break;
            }
            polygon = &castle->drawing[polygon_index].value.polygon;
            if (window_drag_vertex_index[slot] >= 0
                && (size_t)window_drag_vertex_index[slot]
                    < polygon->point_count)
            {
                const CastleDataPoint *point = &polygon->points[
                    window_drag_vertex_index[slot]
                ];
                include_castle_bounds(
                    bounds, point->x, point->y, point->x, point->y);
            }
            else
            {
                for (index = 0; index < polygon->point_count; index++)
                {
                    const CastleDataPoint *point = &polygon->points[index];
                    include_castle_bounds(
                        bounds, point->x, point->y, point->x, point->y);
                }
            }
            break;
        }
        default:
            break;
    }

    return bounds->minimum_x != LLONG_MAX;
}

/** Returns the zoom percentage for a window, using 100% before initialization. */
static short active_zoom_percent(short slot)
{
    return window_zoom_percent[slot] > 0 ? window_zoom_percent[slot] : 100;
}

/** Converts castle-space units to screen pixels at the window's current zoom. */
static long long castle_scale_value(short slot, long long value)
{
    long long scaled = value * active_zoom_percent(slot);

    return scaled >= 0
        ? (scaled + 50) / 100
        : -((-scaled + 50) / 100);
}

/** Returns the castle's scaled horizontal content extent including margins. */
static long long castle_content_width(
    short slot,
    const CastleDataCastle *castle
)
{
    CastleViewBounds bounds = castle_view_bounds(castle);
    return castle_scale_value(slot, bounds.maximum_x)
        - castle_scale_value(slot, bounds.minimum_x)
        + 2 * CASTLE_SCROLL_MARGIN;
}

/** Returns the castle's scaled vertical content extent including margins. */
static long long castle_content_height(
    short slot,
    const CastleDataCastle *castle
)
{
    CastleViewBounds bounds = castle_view_bounds(castle);
    return castle_scale_value(slot, bounds.maximum_y)
        - castle_scale_value(slot, bounds.minimum_y)
        + 2 * CASTLE_SCROLL_MARGIN;
}

/** Updates GEM scroll sliders and clamps offsets for the selected castle. */
static void update_castle_scroll_state(short slot)
{
    short work_x;
    short work_y;
    short work_width;
    short work_height;
    long long content_width;
    long long content_height;
    long long max_x;
    long long max_y;
    short slider_size;
    short slider_position;
    const CastleDataCastle *castle;

    if (slot < 0
        || slot >= MAX_DOCUMENT_WINDOWS
        || !window_handles[slot]
        || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return;
    }
    if (!wind_get(
        window_handles[slot],
        WF_WORKXYWH,
        &work_x,
        &work_y,
        &work_width,
        &work_height
    ))
    {
        return;
    }

    castle = &window_documents[slot].castles[
        window_selected_castles[slot]
    ];
    content_width = castle_content_width(slot, castle);
    content_height = castle_content_height(slot, castle);
    max_x = content_width > work_width ? content_width - work_width : 0;
    max_y = content_height > work_height ? content_height - work_height : 0;
    if (window_scroll_x[slot] < 0)
    {
        window_scroll_x[slot] = 0;
    }
    if (window_scroll_x[slot] > max_x)
    {
        window_scroll_x[slot] = max_x;
    }
    if (window_scroll_y[slot] < 0)
    {
        window_scroll_y[slot] = 0;
    }
    if (window_scroll_y[slot] > max_y)
    {
        window_scroll_y[slot] = max_y;
    }

    slider_size = max_x > 0
        ? (short)((long long)work_width * 1000 / content_width)
        : 1000;
    if (slider_size < 1)
    {
        slider_size = 1;
    }
    slider_position = max_x > 0
        ? (short)(window_scroll_x[slot] * 1000 / max_x)
        : 0;
    wind_set(window_handles[slot], WF_HSLSIZE, slider_size, 0, 0, 0);
    wind_set(window_handles[slot], WF_HSLIDE, slider_position, 0, 0, 0);

    slider_size = max_y > 0
        ? (short)((long long)work_height * 1000 / content_height)
        : 1000;
    if (slider_size < 1)
    {
        slider_size = 1;
    }
    slider_position = max_y > 0
        ? (short)(window_scroll_y[slot] * 1000 / max_y)
        : 0;
    wind_set(window_handles[slot], WF_VSLSIZE, slider_size, 0, 0, 0);
    wind_set(window_handles[slot], WF_VSLIDE, slider_position, 0, 0, 0);
}

/** Returns the horizontal origin of a castle with its current scroll offset. */
static long long calculate_castle_origin_x(
    short slot,
    short work_x,
    short work_width,
    const CastleDataCastle *castle
)
{
    CastleViewBounds bounds = castle_view_bounds(castle);
    long long content_width = castle_content_width(slot, castle);
    if (content_width <= work_width)
    {
        return (long long)work_x
            + ((long long)work_width - content_width) / 2
            + CASTLE_SCROLL_MARGIN
            - castle_scale_value(slot, bounds.minimum_x);
    }
    return (long long)work_x + CASTLE_SCROLL_MARGIN
        - castle_scale_value(slot, bounds.minimum_x) - window_scroll_x[slot];
}

/** Returns the vertical baseline of a castle with its current scroll offset. */
static long long calculate_castle_baseline_y(
    short slot,
    short work_y,
    short work_height,
    const CastleDataCastle *castle
)
{
    CastleViewBounds bounds = castle_view_bounds(castle);
    long long content_height = castle_content_height(slot, castle);
    if (content_height <= work_height)
    {
        return (long long)work_y + work_height - CASTLE_SCROLL_MARGIN
            - castle_scale_value(slot, bounds.minimum_y);
    }
    return (long long)work_y + CASTLE_SCROLL_MARGIN
        + castle_scale_value(slot, bounds.maximum_y) - window_scroll_y[slot];
}

/** Scrolls the viewport to keep the complete dragged object visible. */
static short auto_scroll_dragged_castle(
    short slot,
    short mouse_x,
    short mouse_y,
    short work_x,
    short work_y,
    short work_width,
    short work_height
)
{
    long long previous_x;
    long long previous_y;
    long long origin_x;
    long long baseline_y;
    long long object_left;
    long long object_right;
    long long object_top;
    long long object_bottom;
    long long work_left;
    long long work_right;
    long long work_top;
    long long work_bottom;
    CastleViewBounds bounds;
    const CastleDataCastle *castle;

    if (!window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    if (!dragged_object_view_bounds(slot, castle, &bounds))
    {
        return 0;
    }

    previous_x = window_scroll_x[slot];
    previous_y = window_scroll_y[slot];
    origin_x = calculate_castle_origin_x(slot, work_x, work_width, castle);
    baseline_y = calculate_castle_baseline_y(
        slot, work_y, work_height, castle);
    object_left = origin_x + castle_scale_value(slot, bounds.minimum_x);
    object_right = origin_x + castle_scale_value(slot, bounds.maximum_x);
    object_top = baseline_y - castle_scale_value(slot, bounds.maximum_y);
    object_bottom = baseline_y - castle_scale_value(slot, bounds.minimum_y);
    work_left = work_x + DRAG_AUTO_SCROLL_EDGE;
    work_right = work_x + work_width - DRAG_AUTO_SCROLL_EDGE;
    work_top = work_y + DRAG_AUTO_SCROLL_EDGE;
    work_bottom = work_y + work_height - DRAG_AUTO_SCROLL_EDGE;

    if (object_right - object_left > work_right - work_left)
    {
        if (mouse_x < work_left)
        {
            window_scroll_x[slot] -= DRAG_AUTO_SCROLL_STEP;
        }
        else if (mouse_x >= work_right)
        {
            window_scroll_x[slot] += DRAG_AUTO_SCROLL_STEP;
        }
    }
    else if (object_left < work_left)
    {
        window_scroll_x[slot] -= DRAG_AUTO_SCROLL_STEP;
    }
    else if (object_right > work_right)
    {
        window_scroll_x[slot] += DRAG_AUTO_SCROLL_STEP;
    }

    if (object_bottom - object_top > work_bottom - work_top)
    {
        if (mouse_y < work_top)
        {
            window_scroll_y[slot] -= DRAG_AUTO_SCROLL_STEP;
        }
        else if (mouse_y >= work_bottom)
        {
            window_scroll_y[slot] += DRAG_AUTO_SCROLL_STEP;
        }
    }
    else if (object_top < work_top)
    {
        window_scroll_y[slot] -= DRAG_AUTO_SCROLL_STEP;
    }
    else if (object_bottom > work_bottom)
    {
        window_scroll_y[slot] += DRAG_AUTO_SCROLL_STEP;
    }

    update_castle_scroll_state(slot);
    return previous_x != window_scroll_x[slot]
        || previous_y != window_scroll_y[slot];
}

/** Converts a castle coordinate to a scaled screen coordinate. */
static long long castle_screen_x(
    short slot,
    long long origin_x,
    long long castle_x
)
{
    return origin_x + castle_scale_value(slot, castle_x);
}

/** Converts a castle coordinate to a scaled screen coordinate on the Y axis. */
static long long castle_screen_y(
    short slot,
    long long baseline_y,
    long long castle_y
)
{
    return baseline_y - castle_scale_value(slot, castle_y);
}

/** Converts a screen delta to a castle coordinate delta. */
static int castle_delta_from_screen(short slot, long long screen_delta)
{
    long long scaled = screen_delta * 100;
    short zoom = active_zoom_percent(slot);

    return (int)(scaled >= 0
        ? (scaled + zoom / 2) / zoom
        : -((-scaled + zoom / 2) / zoom));
}

/**
 * Appends text to a bounded output buffer.
 *
 * @param output Destination buffer.
 * @param capacity Destination capacity including the terminating NUL.
 * @param length Current output length; updated on success.
 * @param text Text to append.
 * @return Non-zero if the complete text was appended.
 */
static short append_title_text(
    char *output,
    size_t capacity,
    size_t *length,
    const char *text
)
{
    size_t text_length;

    text_length = strlen(text);
    if (text_length >= capacity - *length)
    {
        return 0;
    }

    memcpy(output + *length, text, text_length);
    *length += text_length;
    output[*length] = '\0';
    return 1;
}

/**
 * Formats the castle title resource's positional placeholders.
 *
 * @param slot Window slot index, or -1 to skip the modification indicator.
 * @param file_name Basename of the DAT file.
 * @param castle_number One-based current castle number, or zero for no castles.
 * @param castle_count Number of castles in the document.
 * @param output Receives the formatted title.
 * @param output_capacity Capacity of the output buffer.
 * @return Non-zero if the resource string was available and fit in the buffer.
 */
static short format_castle_title(
    short slot,
    const char *file_name,
    size_t castle_number,
    size_t castle_count,
    char *output,
    size_t output_capacity
)
{
    const char *template_text;
    size_t output_length;
    char number[12];

    template_text = app_resources_get_string(MSG_CASTLE_NO);
    if (!template_text || output_capacity == 0)
    {
        return 0;
    }

    output[0] = '\0';
    output_length = 0;
    if (slot >= 0 && window_modified[slot])
    {
        if (!append_title_text(output, output_capacity, &output_length, "* "))
        {
            return 0;
        }
    }
    if (!append_title_text(output, output_capacity, &output_length, file_name)
        || !append_title_text(output, output_capacity, &output_length, " - "))
    {
        return 0;
    }

    while (*template_text)
    {
        if (strncmp(template_text, "%1$d", 4) == 0)
        {
            sprintf(number, "%lu", (unsigned long)castle_number);
            if (!append_title_text(output, output_capacity, &output_length, number))
            {
                return 0;
            }
            template_text += 4;
        }
        else if (strncmp(template_text, "%2$d", 4) == 0)
        {
            sprintf(number, "%lu", (unsigned long)castle_count);
            if (!append_title_text(output, output_capacity, &output_length, number))
            {
                return 0;
            }
            template_text += 4;
        }
        else
        {
            char character[2];

            character[0] = *template_text++;
            character[1] = '\0';
            if (!append_title_text(output, output_capacity, &output_length, character))
            {
                return 0;
            }
        }
    }

    if (slot >= 0)
    {
        char zoom_text[16];
        short zoom = active_zoom_percent(slot);
        sprintf(zoom_text, " (%d%%)", zoom);
        if (!append_title_text(output, output_capacity, &output_length, zoom_text))
        {
            return 0;
        }
    }

    return 1;
}

/**
 * Opens a VDI virtual workstation for document rendering.
 *
 * @return Non-zero if the workstation is ready.
 */
static short open_virtual_workstation(void)
{
    short physical_handle;
    short character_width;
    short character_height;
    short box_width;
    short box_height;
    short work_in[11];
    short work_out[57];
    short index;

    if (vdi_handle != 0)
    {
        return 1;
    }

    physical_handle = graf_handle(
        &character_width,
        &character_height,
        &box_width,
        &box_height
    );
    work_in[0] = physical_handle;
    for (index = 1; index < 10; index++)
    {
        work_in[index] = 1;
    }
    work_in[10] = 2;
    v_opnvwk(work_in, &vdi_handle, work_out);

    if (vdi_handle == 0)
    {
        app_alerts_show(APP_ALERT_VDI_OPEN_FAILED);
        return 0;
    }

    vsf_interior(vdi_handle, FIS_SOLID);
    vsf_color(vdi_handle, 0);
    vsl_color(vdi_handle, 1);
    vsl_type(vdi_handle, 1);
    return 1;
}

/**
 * Updates a window title without leaving the mouse's saved background stale.
 *
 * @param handle AES window handle.
 * @param title New window title.
 * @return Non-zero if the title was updated.
 */
static short set_window_title(short handle, const char *title)
{
    short result;

    if (!screen_update_begin())
    {
        app_logger_write("Unable to lock screen updates for a window title.");
        return 0;
    }

    result = wind_set_str(handle, WF_NAME, title);
    screen_update_end();
    return result;
}

/**
 * Refreshes the modified marker in a document window's title.
 *
 * @param slot Document window slot.
 */
static void refresh_modified_window_title(short slot)
{
    size_t castle_number;
    size_t castle_count;

    castle_number = window_has_castle_document[slot]
        ? window_selected_castles[slot] + 1
        : 0;
    castle_count = window_has_castle_document[slot]
        ? window_documents[slot].castle_count
        : 0;
    if (!format_castle_title(
        slot,
        window_file_names[slot],
        castle_number,
        castle_count,
        window_titles[slot],
        sizeof(window_titles[slot])
    ))
    {
        app_logger_write("Unable to format modified document window title.");
        return;
    }
    if (!set_window_title(window_handles[slot], window_titles[slot]))
    {
        app_logger_write("Unable to update modified document window title.");
    }
}

/**
 * Changes a window's screen bounds under the shared GEM update lock.
 *
 * @param handle AES window handle.
 * @param bounds New window bounds.
 * @return Non-zero if the bounds were updated.
 */
static short set_window_bounds(short handle, const GRECT *bounds)
{
    short result;

    if (!screen_update_begin())
    {
        app_logger_write("Unable to lock screen updates for window geometry.");
        return 0;
    }

    result = wind_set_grect(handle, WF_CURRXYWH, bounds);
    screen_update_end();
    return result;
}

/**
 * Raises a window under the shared GEM update lock.
 *
 * @param handle AES window handle.
 * @return Non-zero if the window was raised.
 */
static short set_window_top(short handle)
{
    short result;

    if (!screen_update_begin())
    {
        app_logger_write("Unable to lock screen updates to raise a window.");
        return 0;
    }

    result = wind_set(handle, WF_TOP, 0, 0, 0, 0);
    screen_update_end();
    return result;
}

/**
 * Finds the first unused document window slot.
 *
 * @return An available slot index, or -1 if all slots are occupied.
 */
static short find_free_window_slot(void)
{
    short index;

    for (index = 0; index < MAX_DOCUMENT_WINDOWS; index++)
    {
        if (window_handles[index] == 0)
        {
            return index;
        }
    }

    return -1;
}

/**
 * Finds the slot associated with an AES window handle.
 *
 * @param handle AES window handle.
 * @return The matching slot index, or -1 if the window is not managed here.
 */
static short find_window_slot(short handle)
{
    short index;

    for (index = 0; index < MAX_DOCUMENT_WINDOWS; index++)
    {
        if (window_handles[index] != 0 && window_handles[index] == handle)
        {
            return index;
        }
    }

    return -1;
}

/** Ordered supported zoom percentages, used by both level and step commands. */
static const short supported_zoom_levels[] = {
    25, 30, 50, 100, 200, 300, 400, 500, 600, 700, 800, 900
};

/**
 * Sets the active castle view's zoom and refreshes its scrollbars and drawing.
 *
 * @param zoom_percent Requested zoom percentage.
 * @return Non-zero if the active castle view was updated.
 */
short document_window_set_zoom(short zoom_percent)
{
    short active_handle;
    short slot;
    size_t index;
    short supported;

    supported = 0;
    for (index = 0;
         index < sizeof(supported_zoom_levels) / sizeof(supported_zoom_levels[0]);
         index++)
    {
        if (supported_zoom_levels[index] == zoom_percent)
        {
            supported = 1;
            break;
        }
    }
    if (!supported)
    {
        app_logger_write("Unsupported castle zoom percentage.");
        return 0;
    }

    slot = find_active_document(&active_handle);
    if (slot < 0)
    {
        app_logger_write("Zoom ignored without an active window.");
        return 0;
    }
    if (active_zoom_percent(slot) == zoom_percent)
    {
        return 1;
    }

    window_zoom_percent[slot] = zoom_percent;
    window_scroll_x[slot] = 0;
    window_scroll_y[slot] = 0;
    if (window_has_castle_document[slot])
    {
        update_castle_scroll_state(slot);
    }
    format_castle_title(
        slot,
        window_file_names[slot],
        window_has_castle_document[slot] ? window_selected_castles[slot] + 1 : 0,
        window_has_castle_document[slot] ? window_documents[slot].castle_count : 0,
        window_titles[slot],
        sizeof(window_titles[slot])
    );
    set_window_title(active_handle, window_titles[slot]);
    if (!redraw_document_work_area(slot))
    {
        return 0;
    }
    app_logger_write("Updated active castle zoom.");
    return 1;
}

/**
 * Moves the active castle view to the next supported zoom percentage.
 *
 * @param direction Negative for zoom out, positive for zoom in.
 * @return Non-zero if the active castle view was updated.
 */
short document_window_step_zoom(short direction)
{
    short active_handle;
    short slot;
    short current_zoom;
    size_t index;

    if (direction != -1 && direction != 1)
    {
        app_logger_write("Invalid zoom direction.");
        return 0;
    }
    slot = find_active_document(&active_handle);
    if (slot < 0)
    {
        app_logger_write("Zoom ignored without an active window.");
        return 0;
    }

    current_zoom = active_zoom_percent(slot);
    for (index = 0;
         index < sizeof(supported_zoom_levels) / sizeof(supported_zoom_levels[0]);
         index++)
    {
        if (supported_zoom_levels[index] == current_zoom)
        {
            if (direction < 0)
            {
                if (index == 0)
                {
                    return 1;
                }
                return document_window_set_zoom(
                    supported_zoom_levels[index - 1]);
            }
            if (index + 1
                == sizeof(supported_zoom_levels) / sizeof(supported_zoom_levels[0]))
            {
                return 1;
            }
            return document_window_set_zoom(supported_zoom_levels[index + 1]);
        }
    }

    app_logger_write("Active document has an unsupported zoom percentage.");
    return 0;
}

/**
 * Checks if zooming in is possible for the active document.
 *
 * @return Non-zero if zoom in is possible, zero otherwise.
 */
short document_window_can_zoom_in(void)
{
    short active_handle;
    short slot;
    short current_zoom;
    size_t index;

    slot = find_active_document(&active_handle);
    if (slot < 0)
    {
        return 0;
    }

    current_zoom = active_zoom_percent(slot);
    for (index = 0;
         index < sizeof(supported_zoom_levels) / sizeof(supported_zoom_levels[0]);
         index++)
    {
        if (supported_zoom_levels[index] == current_zoom)
        {
            /* Can zoom in if not at the maximum level */
            return (index + 1 < sizeof(supported_zoom_levels) / sizeof(supported_zoom_levels[0])) ? 1 : 0;
        }
    }

    return 0;
}

/**
 * Checks if zooming out is possible for the active document.
 *
 * @return Non-zero if zoom out is possible, zero otherwise.
 */
short document_window_can_zoom_out(void)
{
    short active_handle;
    short slot;
    short current_zoom;
    size_t index;

    slot = find_active_document(&active_handle);
    if (slot < 0)
    {
        return 0;
    }

    current_zoom = active_zoom_percent(slot);
    for (index = 0;
         index < sizeof(supported_zoom_levels) / sizeof(supported_zoom_levels[0]);
         index++)
    {
        if (supported_zoom_levels[index] == current_zoom)
        {
            /* Can zoom out if not at the minimum level */
            return (index > 0) ? 1 : 0;
        }
    }

    return 0;
}

/**
 * Draws one original-game sprite stream at the supplied local origin.
 *
 * @param origin_x Screen X coordinate of the sprite's local origin.
 * @param baseline_y Screen Y coordinate of its local baseline.
 * @param drawing Ordered sprite commands terminated by -1.
 * @param outline_only Whether to draw only the sprite outline.
 * @param close_outline Whether to connect the outline's last point to its first.
 */
static void draw_sprite(
    short slot,
    long long origin_x,
    long long baseline_y,
    const short *drawing,
    short outline_only,
    short close_outline
)
{
    short points[128];
    short fill_mode;
    short point_count;
    short local_x;
    short local_y;
    short valid_polygon;
    short *point;
    long long screen_x;
    long long screen_y;

    fill_mode = outline_only ? 0 : 1;
    vswr_mode(vdi_handle, MD_REPLACE);
    vsf_color(vdi_handle, 1);
    vsl_color(vdi_handle, 1);
    vsf_interior(vdi_handle, FIS_PATTERN);
    vsf_style(vdi_handle, 9);
    vsl_type(vdi_handle, 1);

    while (*drawing != CASTLE_DATA_RECORD_TERMINATOR)
    {
        if (*drawing == CASTLE_DATA_FILL_STYLE_MARKER)
        {
            short interior;
            short style;

            drawing++;
            interior = *drawing++;
            style = *drawing++;
            if (!outline_only)
            {
                vsf_interior(vdi_handle, interior);
                vsf_style(vdi_handle, style);
            }
            continue;
        }
        if (*drawing == CASTLE_DATA_DRAW_MODE_MARKER)
        {
            if (!outline_only)
            {
                fill_mode = !fill_mode;
            }
            drawing++;
            continue;
        }

        point_count = 0;
        valid_polygon = 1;
        point = points;
        while (*drawing != CASTLE_DATA_POLYGON_TERMINATOR
            && *drawing != CASTLE_DATA_RECORD_TERMINATOR)
        {
            if (*drawing < 0 || point_count >= 63)
            {
                valid_polygon = 0;
                break;
            }
            local_x = *drawing++;
            if (*drawing < 0)
            {
                valid_polygon = 0;
                break;
            }
            local_y = *drawing++;
            screen_x = origin_x + castle_scale_value(slot, local_x);
            screen_y = baseline_y - castle_scale_value(slot, local_y);
            if (screen_x < SHRT_MIN || screen_x > SHRT_MAX
                || screen_y < SHRT_MIN || screen_y > SHRT_MAX)
            {
                valid_polygon = 0;
            }
            *point++ = screen_x >= SHRT_MIN && screen_x <= SHRT_MAX
                ? (short)screen_x
                : 0;
            *point++ = screen_y >= SHRT_MIN && screen_y <= SHRT_MAX
                ? (short)screen_y
                : 0;
            point_count++;
        }

        if (*drawing == CASTLE_DATA_POLYGON_TERMINATOR)
        {
            drawing++;
        }
        else
        {
            valid_polygon = 0;
        }

        if (!valid_polygon || point_count < (fill_mode ? 3 : 2))
        {
            app_logger_write("Invalid original-game sprite polygon ignored.");
            if (*drawing == CASTLE_DATA_RECORD_TERMINATOR)
            {
                break;
            }
            continue;
        }

        if (fill_mode)
        {
            points[point_count * 2] = points[0];
            points[point_count * 2 + 1] = points[1];
            v_fillarea(vdi_handle, point_count + 1, points);
        }
        else
        {
            if (close_outline)
            {
                points[point_count * 2] = points[0];
                points[point_count * 2 + 1] = points[1];
                v_pline(vdi_handle, point_count + 1, points);
            }
            else
            {
                v_pline(vdi_handle, point_count, points);
            }
        }
    }

    vswr_mode(vdi_handle, MD_REPLACE);
    vsf_interior(vdi_handle, FIS_SOLID);
    vsf_color(vdi_handle, 0);
    vsl_type(vdi_handle, 1);
}

/**
 * Draws a resource-specific empty-slot symbol.
 *
 * @param placeholder_type Resource symbol to draw.
 * @param origin_x Screen X coordinate of the sprite's local origin.
 * @param baseline_y Screen Y coordinate of the sprite's local baseline.
 */
static void draw_resource_placeholder(
    short slot,
    short placeholder_type,
    long long origin_x,
    long long baseline_y
)
{
    static const short money_sack_outline[] = {
        2, 8, 4, 8, 4, 7, 5, 6, 6, 4, 6, 2, 5, 1, 4, 0,
        2, 0, 1, 1, 0, 2, 0, 4, 1, 6, 2, 7, 2, 8
    };
    static const char powder_barrel_pixels[9][10] = {
        "..#####..",
        ".#.....#.",
        "#.......#",
        "#.......#",
        "#.......#",
        "#.......#",
        "#.......#",
        ".#.....#.",
        "..#####.."
    };
    short points[30];
    short rectangle[4];
    short index;
    short row;
    short column;
    long long screen_x;
    long long screen_y;

    vswr_mode(vdi_handle, MD_REPLACE);
    vsf_color(vdi_handle, 1);
    vsl_color(vdi_handle, 1);
    vsl_type(vdi_handle, 1);

    if (placeholder_type == RESOURCE_PLACEHOLDER_MONEY)
    {
        for (index = 0; index < 15; index++)
        {
            screen_x = origin_x + castle_scale_value(
                slot, money_sack_outline[index * 2]);
            screen_y = baseline_y - castle_scale_value(
                slot, money_sack_outline[index * 2 + 1]);
            if (screen_x < SHRT_MIN || screen_x > SHRT_MAX
                || screen_y < SHRT_MIN || screen_y > SHRT_MAX)
            {
                vswr_mode(vdi_handle, MD_REPLACE);
                vsf_interior(vdi_handle, FIS_SOLID);
                vsf_color(vdi_handle, 0);
                return;
            }
            points[index * 2] = (short)screen_x;
            points[index * 2 + 1] = (short)screen_y;
        }
        v_pline(vdi_handle, 15, points);
        vswr_mode(vdi_handle, MD_REPLACE);
        vsf_interior(vdi_handle, FIS_SOLID);
        vsf_color(vdi_handle, 0);
        return;
    }

    if (placeholder_type == RESOURCE_PLACEHOLDER_POWDER)
    {
        for (row = 0; row < 9; row++)
        {
            for (column = 0; column < 9; column++)
            {
                if (powder_barrel_pixels[row][column] != '#')
                {
                    continue;
                }
                screen_x = origin_x + castle_scale_value(slot, column);
                screen_y = baseline_y - castle_scale_value(slot, row);
                if (screen_x < SHRT_MIN || screen_x > SHRT_MAX
                    || screen_y < SHRT_MIN || screen_y > SHRT_MAX)
                {
                    continue;
                }
                rectangle[0] = (short)screen_x;
                rectangle[1] = (short)screen_y;
                rectangle[2] = (short)screen_x;
                rectangle[3] = (short)screen_y;
                vr_recfl(vdi_handle, rectangle);
            }
        }
    }

    vswr_mode(vdi_handle, MD_REPLACE);
    vsf_interior(vdi_handle, FIS_SOLID);
    vsf_color(vdi_handle, 0);
}

/**
 * Paints a bounded white rectangle behind a castle object.
 *
 * @param left Screen X coordinate of the rectangle's left edge.
 * @param top Screen Y coordinate of its top edge.
 * @param width Rectangle width in pixels.
 * @param height Rectangle height in pixels.
 */
static void draw_white_rectangle(
    long long left,
    long long top,
    long long width,
    long long height
)
{
    long long right;
    long long bottom;
    short rectangle[4];

    if (width <= 0 || height <= 0)
    {
        return;
    }

    right = left + width - 1;
    bottom = top + height - 1;
    if (left < SHRT_MIN || left > SHRT_MAX
        || top < SHRT_MIN || top > SHRT_MAX
        || right < SHRT_MIN || right > SHRT_MAX
        || bottom < SHRT_MIN || bottom > SHRT_MAX)
    {
        return;
    }

    rectangle[0] = (short)left;
    rectangle[1] = (short)top;
    rectangle[2] = (short)right;
    rectangle[3] = (short)bottom;
    vswr_mode(vdi_handle, MD_REPLACE);
    vsf_interior(vdi_handle, FIS_SOLID);
    vsf_color(vdi_handle, 0);
    vr_recfl(vdi_handle, rectangle);
    vswr_mode(vdi_handle, MD_REPLACE);
    vsf_interior(vdi_handle, FIS_SOLID);
    vsf_color(vdi_handle, 0);
}

/**
 * Converts a resource amount to the number of sprites used by the game.
 *
 * @param amount Initial amount from the castle record.
 * @param units_per_sprite Resource units represented by one sprite.
 * @return Number of sprites, rounded up as in the original game.
 */
static unsigned long resource_sprite_count(int amount, unsigned long units_per_sprite)
{
    if (amount <= 0)
    {
        return 0;
    }

    return ((unsigned long)amount - 1) / units_per_sprite + 1;
}

/**
 * Draws an inventory stack using the castle's original storage grid.
 *
 * @param position Storage grid's lower-left origin.
 * @param storage Storage grid dimensions in pixels.
 * @param item_count Number of inventory sprites to draw.
 * @param step_x Horizontal spacing between sprites.
 * @param step_y Vertical spacing between sprite rows.
 * @param sprite Original-game sprite command stream.
 * @param origin_x Screen X coordinate of the castle origin.
 * @param baseline_y Screen Y coordinate of the castle baseline.
 * @param placeholder_type Empty-slot symbol to draw, or NONE for no placeholders.
 */
static void draw_resource_stack(
    short slot,
    CastleDataPoint position,
    CastleDataSize storage,
    unsigned long item_count,
    short step_x,
    short step_y,
    const short *sprite,
    long long origin_x,
    long long baseline_y,
    short placeholder_type
)
{
    unsigned long columns;
    unsigned long rows;
    unsigned long column;
    unsigned long row;
    unsigned long drawn;

    if (storage.width <= 0 || storage.height <= 0)
    {
        return;
    }

    draw_white_rectangle(
        castle_screen_x(slot, origin_x, position.x),
        castle_screen_y(slot, baseline_y, position.y + storage.height) + 1,
        castle_scale_value(slot, storage.width) + 1,
        castle_scale_value(slot, storage.height) + 1
    );

    columns = ((unsigned long)storage.width - 1) / (unsigned short)step_x + 1;
    rows = ((unsigned long)storage.height - 1) / (unsigned short)step_y + 1;
    if (item_count > MAX_RESOURCE_SPRITES_PER_STORE)
    {
        item_count = MAX_RESOURCE_SPRITES_PER_STORE;
    }

    drawn = 0;
    for (row = 0; row < rows && drawn < MAX_RESOURCE_SPRITES_PER_STORE; row++)
    {
        for (column = 0;
             column < columns && drawn < MAX_RESOURCE_SPRITES_PER_STORE;
             column++)
        {
            if (drawn < item_count)
            {
                draw_sprite(
                    slot,
                    castle_screen_x(slot, origin_x, position.x)
                        + castle_scale_value(slot, (long long)column * step_x),
                    castle_screen_y(slot, baseline_y, position.y)
                        - castle_scale_value(slot, (long long)row * step_y),
                    sprite,
                    0,
                    0
                );
            }
            else if (placeholder_type == RESOURCE_PLACEHOLDER_BALL)
            {
                draw_sprite(
                    slot,
                    castle_screen_x(slot, origin_x, position.x)
                        + castle_scale_value(slot, (long long)column * step_x),
                    castle_screen_y(slot, baseline_y, position.y)
                        - castle_scale_value(slot, (long long)row * step_y),
                    sprite,
                    1,
                    1
                );
            }
            else
            {
                draw_resource_placeholder(
                    slot,
                    placeholder_type,
                    castle_screen_x(slot, origin_x, position.x)
                        + castle_scale_value(slot, (long long)column * step_x),
                    castle_screen_y(slot, baseline_y, position.y)
                        - castle_scale_value(slot, (long long)row * step_y)
                );
            }
            drawn++;
        }
    }
}

/**
 * Draws the original game's wind vane using a fixed positive wind strength.
 *
 * @param position Wind-vane position from the castle data.
 * @param origin_x Screen X coordinate of the castle origin.
 * @param baseline_y Screen Y coordinate of the castle baseline.
 */
static void draw_wind_vane(
    short slot,
    CastleDataPoint position,
    long long origin_x,
    long long baseline_y
)
{
    long long vane_x;
    long long vane_y;
    short mast[4];
    short flag_top[4];
    short flag_bottom[4];

    if (!castle_data_is_point_set(&position))
    {
        return;
    }

    vane_x = castle_screen_x(slot, origin_x, position.x);
    vane_y = castle_screen_y(slot, baseline_y, position.y);
    if (vane_x < SHRT_MIN
        || vane_x + castle_scale_value(slot, WIND_VANE_FLAG_TIP_X_OFFSET) > SHRT_MAX
        || vane_y - castle_scale_value(slot, WIND_VANE_CLEAR_HEIGHT) < SHRT_MIN
        || vane_y > SHRT_MAX)
    {
        return;
    }

    draw_white_rectangle(
        vane_x - castle_scale_value(slot, WIND_VANE_CLEAR_WIDTH) / 2,
        vane_y - castle_scale_value(slot, WIND_VANE_CLEAR_HEIGHT),
        castle_scale_value(slot, WIND_VANE_CLEAR_WIDTH),
        castle_scale_value(slot, WIND_VANE_CLEAR_HEIGHT)
    );

    mast[0] = (short)vane_x;
    mast[1] = (short)vane_y;
    mast[2] = (short)vane_x;
    mast[3] = (short)(vane_y - castle_scale_value(slot, WIND_VANE_CLEAR_HEIGHT));
    flag_top[0] = (short)vane_x;
    flag_top[1] = mast[3];
    flag_top[2] = (short)(vane_x
        + castle_scale_value(slot, WIND_VANE_FLAG_TIP_X_OFFSET));
    flag_top[3] = (short)(vane_y
        - castle_scale_value(slot, WIND_VANE_FLAG_TIP_Y_OFFSET));
    flag_bottom[0] = (short)vane_x;
    flag_bottom[1] = (short)(vane_y
        - castle_scale_value(slot, WIND_VANE_FLAG_LOWER_Y_OFFSET));
    flag_bottom[2] = flag_top[2];
    flag_bottom[3] = flag_top[3];

    vswr_mode(vdi_handle, MD_REPLACE);
    vsl_color(vdi_handle, 1);
    vsl_type(vdi_handle, 1);
    v_pline(vdi_handle, 2, mast);
    v_pline(vdi_handle, 2, flag_top);
    v_pline(vdi_handle, 2, flag_bottom);
    vswr_mode(vdi_handle, MD_REPLACE);
    vsl_type(vdi_handle, 1);
}

/**
 * Draws the king, all configured cannons, and starting resource sprites.
 *
 * @param castle Castle whose objects are drawn.
 * @param origin_x Screen X coordinate of the castle origin.
 * @param baseline_y Screen Y coordinate of the castle baseline.
 */
static void draw_castle_objects(
    short slot,
    const CastleDataCastle *castle,
    long long origin_x,
    long long baseline_y
)
{
    size_t index;

    if (castle_data_is_point_set(&castle->throne))
    {
        draw_white_rectangle(
            castle_screen_x(slot, origin_x, castle->throne.x),
            castle_screen_y(slot, baseline_y, castle->throne.y)
                - castle_scale_value(slot, 25),
            castle_scale_value(slot, 30),
            castle_scale_value(slot, 25)
        );
        draw_sprite(
            slot,
            castle_screen_x(slot, origin_x, castle->throne.x),
            castle_screen_y(slot, baseline_y, castle->throne.y),
            king_sprite,
            0,
            0
        );
    }
    for (index = 0; index < castle->cannon_count; index++)
    {
        if (!castle_data_is_point_set(&castle->cannons[index]))
        {
            continue;
        }
        draw_sprite(
            slot,
            castle_screen_x(slot, origin_x, castle->cannons[index].x),
            castle_screen_y(slot, baseline_y, castle->cannons[index].y),
            cannon_sprite,
            0,
            0
        );
    }

    if (castle_data_is_point_set(&castle->money))
    {
        draw_resource_stack(
            slot,
            castle->money,
            castle->money_storage,
            resource_sprite_count(
                castle->resources.money, RESOURCE_MONEY_PER_UNIT),
            RESOURCE_MONEY_UNIT_WIDTH,
            RESOURCE_MONEY_UNIT_HEIGHT,
            money_sprite,
            origin_x,
            baseline_y,
            RESOURCE_PLACEHOLDER_MONEY
        );
    }
    if (castle_data_is_point_set(&castle->powder))
    {
        draw_resource_stack(
            slot,
            castle->powder,
            castle->powder_storage,
            resource_sprite_count(
                castle->resources.powder, RESOURCE_POWDER_PER_UNIT),
            RESOURCE_POWDER_UNIT_WIDTH,
            RESOURCE_POWDER_UNIT_HEIGHT,
            powder_sprite,
            origin_x,
            baseline_y,
            RESOURCE_PLACEHOLDER_POWDER
        );
    }
    if (castle_data_is_point_set(&castle->cannonballs))
    {
        draw_resource_stack(
            slot,
            castle->cannonballs,
            castle->cannonball_storage,
            resource_sprite_count(
                castle->resources.cannonballs, RESOURCE_BALLS_PER_UNIT),
            RESOURCE_BALL_UNIT_WIDTH,
            RESOURCE_BALL_UNIT_HEIGHT,
            cannonball_sprite,
            origin_x,
            baseline_y,
            RESOURCE_PLACEHOLDER_BALL
        );
    }
    draw_wind_vane(slot, castle->wind_vane, origin_x, baseline_y);
}

/**
 * Tests if a point lies within a rectangle.
 *
 * @param point_x Point X coordinate.
 * @param point_y Point Y coordinate.
 * @param rect_x Rectangle left X coordinate.
 * @param rect_y Rectangle top Y coordinate.
 * @param rect_width Rectangle width.
 * @param rect_height Rectangle height.
 * @return Non-zero if the point is inside the rectangle.
 */
static short point_in_rectangle(
    long long point_x,
    long long point_y,
    long long rect_x,
    long long rect_y,
    long long rect_width,
    long long rect_height
)
{
    if (rect_width <= 0 || rect_height <= 0)
    {
        return 0;
    }
    return point_x >= rect_x && point_x < rect_x + rect_width
        && point_y >= rect_y && point_y < rect_y + rect_height;
}

/**
 * Finds the selected resource area's resize handle under the pointer.
 *
 * @param slot Window slot index.
 * @param castle Castle containing the selected area.
 * @param origin_x Castle origin X coordinate.
 * @param baseline_y Castle baseline Y coordinate.
 * @param mouse_x Pointer X coordinate in screen space.
 * @param mouse_y Pointer Y coordinate in screen space.
 * @return Corner index, or -1 when no handle is hit.
 */
static short find_selected_resource_corner(
    short slot,
    const CastleDataCastle *castle,
    long long origin_x,
    long long baseline_y,
    short mouse_x,
    short mouse_y
)
{
    const CastleDataPoint *position;
    const CastleDataSize *size;
    long long left;
    long long top;
    long long right;
    long long bottom;
    long long corner_x[4];
    long long corner_y[4];
    size_t index;

    switch (window_selected_object_type[slot])
    {
        case CASTLE_OBJECT_MONEY:
            position = &castle->money;
            size = &castle->money_storage;
            break;
        case CASTLE_OBJECT_POWDER:
            position = &castle->powder;
            size = &castle->powder_storage;
            break;
        case CASTLE_OBJECT_CANNONBALLS:
            position = &castle->cannonballs;
            size = &castle->cannonball_storage;
            break;
        default:
            return -1;
    }

    if (!castle_data_is_point_set(position))
    {
        return -1;
    }

    left = castle_screen_x(slot, origin_x, position->x);
    top = castle_screen_y(
        slot, baseline_y, (long long)position->y + size->height);
    right = left + castle_scale_value(slot, size->width);
    bottom = top + castle_scale_value(slot, size->height);
    corner_x[0] = left;
    corner_y[0] = bottom;
    corner_x[1] = right;
    corner_y[1] = bottom;
    corner_x[2] = left;
    corner_y[2] = top;
    corner_x[3] = right;
    corner_y[3] = top;

    for (index = 0; index < 4; index++)
    {
        long long delta_x = (long long)mouse_x - corner_x[index];
        long long delta_y = (long long)mouse_y - corner_y[index];
        if (delta_x * delta_x + delta_y * delta_y
            <= RESOURCE_CORNER_HIT_RADIUS * RESOURCE_CORNER_HIT_RADIUS)
        {
            return (short)index;
        }
    }

    return -1;
}

/**
 * Draws the four resize markers for the selected resource area.
 *
 * @param slot Window slot index.
 * @param castle Castle containing the selected area.
 * @param origin_x Castle origin X coordinate.
 * @param baseline_y Castle baseline Y coordinate.
 */
static void draw_resource_resize_handles(
    short slot,
    const CastleDataCastle *castle,
    long long origin_x,
    long long baseline_y
)
{
    const CastleDataPoint *position;
    const CastleDataSize *size;
    long long left;
    long long top;
    long long right;
    long long bottom;
    long long corner_x[4];
    long long corner_y[4];
    size_t index;

    switch (window_selected_object_type[slot])
    {
        case CASTLE_OBJECT_MONEY:
            position = &castle->money;
            size = &castle->money_storage;
            break;
        case CASTLE_OBJECT_POWDER:
            position = &castle->powder;
            size = &castle->powder_storage;
            break;
        case CASTLE_OBJECT_CANNONBALLS:
            position = &castle->cannonballs;
            size = &castle->cannonball_storage;
            break;
        default:
            return;
    }

    if (!castle_data_is_point_set(position))
    {
        return;
    }

    left = castle_screen_x(slot, origin_x, position->x);
    top = castle_screen_y(
        slot, baseline_y, (long long)position->y + size->height);
    right = left + castle_scale_value(slot, size->width);
    bottom = top + castle_scale_value(slot, size->height);
    corner_x[0] = left;
    corner_y[0] = bottom;
    corner_x[1] = right;
    corner_y[1] = bottom;
    corner_x[2] = left;
    corner_y[2] = top;
    corner_x[3] = right;
    corner_y[3] = top;

    vswr_mode(vdi_handle, MD_REPLACE);
    vsf_interior(vdi_handle, FIS_SOLID);
    vsf_color(vdi_handle, 1);
    for (index = 0; index < 4; index++)
    {
        short marker_rect[4];
        long long marker_size = window_dragging[slot]
            && window_drag_resource_corner[slot] == (short)index
            ? RESOURCE_CORNER_ACTIVE_MARKER_SIZE
            : RESOURCE_CORNER_MARKER_SIZE;
        long long half_size = marker_size / 2;
        if (corner_x[index] - half_size < SHRT_MIN
            || corner_x[index] + half_size - 1 > SHRT_MAX
            || corner_y[index] - half_size < SHRT_MIN
            || corner_y[index] + half_size - 1 > SHRT_MAX)
        {
            continue;
        }
        marker_rect[0] = (short)(corner_x[index] - half_size);
        marker_rect[1] = (short)(corner_y[index] - half_size);
        marker_rect[2] = (short)(corner_x[index] + half_size - 1);
        marker_rect[3] = (short)(corner_y[index] + half_size - 1);
        vr_recfl(vdi_handle, marker_rect);
    }
    vswr_mode(vdi_handle, MD_XOR);
}

/**
 * Tests if a point lies within a polygon using ray casting.
 *
 * @param point_x Point X coordinate.
 * @param point_y Point Y coordinate.
 * @param polygon Polygon to test.
 * @param origin_x Castle origin X coordinate.
 * @param baseline_y Castle baseline Y coordinate.
 * @return Non-zero if the point is inside the polygon.
 */
static short point_in_polygon(
    short slot,
    long long point_x,
    long long point_y,
    const CastleDataPolygon *polygon,
    long long origin_x,
    long long baseline_y
)
{
    size_t i;
    size_t j;
    short inside;
    long long vi_x;
    long long vi_y;
    long long vj_x;
    long long vj_y;

    if (!polygon || polygon->point_count < 3)
    {
        return 0;
    }

    inside = 0;
    j = polygon->point_count - 1;
    for (i = 0; i < polygon->point_count; i++)
    {
        vi_x = castle_screen_x(slot, origin_x, polygon->points[i].x);
        vi_y = castle_screen_y(slot, baseline_y, polygon->points[i].y);
        vj_x = castle_screen_x(slot, origin_x, polygon->points[j].x);
        vj_y = castle_screen_y(slot, baseline_y, polygon->points[j].y);

        if (((vi_y > point_y) != (vj_y > point_y))
            && (point_x < (vj_x - vi_x) * (point_y - vi_y) / (vj_y - vi_y) + vi_x))
        {
            inside = !inside;
        }
        j = i;
    }

    return inside;
}

/**
 * Finds the closest point on a line segment to a query point.
 *
 * @param query_x Query point X coordinate.
 * @param query_y Query point Y coordinate.
 * @param x1 First segment endpoint X coordinate.
 * @param y1 First segment endpoint Y coordinate.
 * @param x2 Second segment endpoint X coordinate.
 * @param y2 Second segment endpoint Y coordinate.
 * @param closest_x Receives the closest point X coordinate.
 * @param closest_y Receives the closest point Y coordinate.
 */
static void closest_point_on_segment(
    long long query_x,
    long long query_y,
    long long x1,
    long long y1,
    long long x2,
    long long y2,
    long long *closest_x,
    long long *closest_y
)
{
    long long dx = x2 - x1;
    long long dy = y2 - y1;
    long double t;

    if (dx == 0 && dy == 0)
    {
        *closest_x = x1;
        *closest_y = y1;
        return;
    }

    /* Calculate projection parameter t */
    t = ((long double)(query_x - x1) * dx + (long double)(query_y - y1) * dy)
        / ((long double)dx * dx + (long double)dy * dy);

    /* Clamp t to [0, 1] to stay on the segment */
    if (t < 0.0)
    {
        t = 0.0;
    }
    else if (t > 1.0)
    {
        t = 1.0;
    }

    *closest_x = x1 + (long long)(t * dx);
    *closest_y = y1 + (long long)(t * dy);
}

/**
 * Gets the screen-space bounds of the current polygon edge-hover marker.
 *
 * @return Non-zero if a marker is currently visible for the selected polygon.
 */
static short get_edge_hover_marker_rect(
    short slot,
    const CastleDataCastle *castle,
    long long origin_x,
    long long baseline_y,
    GRECT *marker_rect
)
{
    const CastleDataPolygon *polygon;
    size_t drawing_index;
    size_t edge_start;
    size_t edge_end;
    long long closest_x;
    long long closest_y;
    long long left;
    long long top;
    long long right;
    long long bottom;
    /** Width and height of the edge-hover marker. */
    short marker_size = 8;

    if (!castle
        || (window_selected_object_type[slot] != CASTLE_OBJECT_WALL
            && window_selected_object_type[slot] != CASTLE_OBJECT_ROOF)
        || window_edge_hover_index[slot] < 0)
    {
        return 0;
    }

    drawing_index = window_selected_object_index[slot];
    if (drawing_index >= castle->drawing_count
        || castle->drawing[drawing_index].type != CASTLE_DATA_DRAW_POLYGON)
    {
        return 0;
    }

    polygon = &castle->drawing[drawing_index].value.polygon;
    edge_start = (size_t)window_edge_hover_index[slot];
    if (polygon->point_count < 2 || edge_start >= polygon->point_count)
    {
        return 0;
    }

    edge_end = (edge_start + 1) % polygon->point_count;
    closest_point_on_segment(
        window_edge_hover_x[slot],
        window_edge_hover_y[slot],
        castle_screen_x(slot, origin_x, polygon->points[edge_start].x),
        castle_screen_y(slot, baseline_y, polygon->points[edge_start].y),
        castle_screen_x(slot, origin_x, polygon->points[edge_end].x),
        castle_screen_y(slot, baseline_y, polygon->points[edge_end].y),
        &closest_x,
        &closest_y
    );

    left = closest_x - marker_size / 2;
    top = closest_y - marker_size / 2;
    right = left + marker_size - 1;
    bottom = top + marker_size - 1;
    if (left < SHRT_MIN || top < SHRT_MIN
        || right > SHRT_MAX || bottom > SHRT_MAX)
    {
        return 0;
    }

    marker_rect->g_x = (short)left;
    marker_rect->g_y = (short)top;
    marker_rect->g_w = marker_size;
    marker_rect->g_h = marker_size;
    return 1;
}

/**
 * Expands the marker bounds to repaint a small surrounding area.
 *
 * @return Non-zero if the resulting rectangle has positive dimensions.
 */
static short expand_edge_marker_redraw_rect(
    const GRECT *marker_rect,
    const GRECT *work_area,
    GRECT *redraw_rect
)
{
    long long left;
    long long top;
    long long right;
    long long bottom;
    long long work_right;
    long long work_bottom;

    left = (long long)marker_rect->g_x - EDGE_MARKER_REDRAW_PADDING;
    top = (long long)marker_rect->g_y - EDGE_MARKER_REDRAW_PADDING;
    right = (long long)marker_rect->g_x + marker_rect->g_w - 1
        + EDGE_MARKER_REDRAW_PADDING;
    bottom = (long long)marker_rect->g_y + marker_rect->g_h - 1
        + EDGE_MARKER_REDRAW_PADDING;
    work_right = (long long)work_area->g_x + work_area->g_w - 1;
    work_bottom = (long long)work_area->g_y + work_area->g_h - 1;

    if (left < work_area->g_x)
    {
        left = work_area->g_x;
    }
    if (top < work_area->g_y)
    {
        top = work_area->g_y;
    }
    if (right > work_right)
    {
        right = work_right;
    }
    if (bottom > work_bottom)
    {
        bottom = work_bottom;
    }
    if (left < SHRT_MIN)
    {
        left = SHRT_MIN;
    }
    if (top < SHRT_MIN)
    {
        top = SHRT_MIN;
    }
    if (right > SHRT_MAX)
    {
        right = SHRT_MAX;
    }
    if (bottom > SHRT_MAX)
    {
        bottom = SHRT_MAX;
    }
    if (right < left || bottom < top)
    {
        return 0;
    }

    redraw_rect->g_x = (short)left;
    redraw_rect->g_y = (short)top;
    redraw_rect->g_w = (short)(right - left + 1);
    redraw_rect->g_h = (short)(bottom - top + 1);
    return 1;
}

/**
 * Finds the edge index for the hover position on a selected polygon.
 *
 * @param slot Window slot index.
 * @param mouse_x Mouse X coordinate in screen space.
 * @param mouse_y Mouse Y coordinate in screen space.
 * @param work_x Work-area left coordinate.
 * @param work_y Work-area top coordinate.
 * @param work_width Work-area width.
 * @param work_height Work-area height.
 * @return Edge index (start vertex index), or -1 if not near an edge.
 */
static short find_edge_index_for_hover(
    short slot,
    short mouse_x,
    short mouse_y,
    short work_x,
    short work_y,
    short work_width,
    short work_height
)
{
    const CastleDataCastle *castle;
    long long origin_x;
    long long baseline_y;
    size_t polygon_index;
    const CastleDataPolygon *polygon;
    size_t i;
    /** Maximum pointer distance from an edge to show the marker. */
    short edge_threshold = 8;
    /** Minimum pointer distance from an existing polygon vertex. */
    short point_threshold = 10;
    long long min_distance;
    short best_edge_index;

    if (!window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return -1;
    }

    if (window_selected_object_type[slot] != CASTLE_OBJECT_WALL
        && window_selected_object_type[slot] != CASTLE_OBJECT_ROOF)
    {
        return -1;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    polygon_index = window_selected_object_index[slot];

    if (polygon_index >= castle->drawing_count
        || castle->drawing[polygon_index].type != CASTLE_DATA_DRAW_POLYGON)
    {
        return -1;
    }

    polygon = &castle->drawing[polygon_index].value.polygon;
    origin_x = calculate_castle_origin_x(slot, work_x, work_width, castle);
    baseline_y = calculate_castle_baseline_y(
        slot,
        work_y,
        work_height,
        castle
    );

    min_distance = LLONG_MAX;
    best_edge_index = -1;

    for (i = 0; i < polygon->point_count; i++)
    {
        size_t next_i = (i + 1) % polygon->point_count;
        CastleDataPoint p1 = polygon->points[i];
        CastleDataPoint p2 = polygon->points[next_i];
        long long screen_x1 = castle_screen_x(slot, origin_x, p1.x);
        long long screen_y1 = castle_screen_y(slot, baseline_y, p1.y);
        long long screen_x2 = castle_screen_x(slot, origin_x, p2.x);
        long long screen_y2 = castle_screen_y(slot, baseline_y, p2.y);
        long long dist_to_p1;
        long long dist_to_p2;
        long long closest_x;
        long long closest_y;
        long long distance;

        /* Calculate distance to endpoints */
        dist_to_p1 = (mouse_x - screen_x1) * (mouse_x - screen_x1)
                   + (mouse_y - screen_y1) * (mouse_y - screen_y1);
        dist_to_p2 = (mouse_x - screen_x2) * (mouse_x - screen_x2)
                   + (mouse_y - screen_y2) * (mouse_y - screen_y2);

        /* Skip if too close to existing vertices */
        if (dist_to_p1 < point_threshold * point_threshold
            || dist_to_p2 < point_threshold * point_threshold)
        {
            continue;
        }

        /* Find closest point on this segment */
        closest_point_on_segment(mouse_x, mouse_y, screen_x1, screen_y1,
                                  screen_x2, screen_y2, &closest_x, &closest_y);

        /* Calculate distance to closest point on segment */
        distance = (mouse_x - closest_x) * (mouse_x - closest_x)
                 + (mouse_y - closest_y) * (mouse_y - closest_y);

        if (distance < edge_threshold * edge_threshold && distance < min_distance)
        {
            min_distance = distance;
            best_edge_index = (short)i;
        }
    }

    return best_edge_index;
}

/**
 * Inserts a new vertex into a polygon at the specified edge index.
 *
 * @param slot Window slot index.
 * @param edge_index Edge index (start vertex index where to insert).
 * @param new_x New vertex X coordinate in castle space.
 * @param new_y New vertex Y coordinate in castle space.
 * @return Non-zero if the vertex was inserted successfully.
 */
static short insert_polygon_vertex(short slot, short edge_index, int new_x, int new_y)
{
    CastleDataCastle *castle;
    size_t polygon_index;
    CastleDataPolygon *polygon;
    CastleDataPoint *new_points;
    size_t insert_pos;
    size_t i;
    char title_buffer[CASTLE_TITLE_BUFFER_SIZE];

    if (!window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    if (window_selected_object_type[slot] != CASTLE_OBJECT_WALL
        && window_selected_object_type[slot] != CASTLE_OBJECT_ROOF)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    polygon_index = window_selected_object_index[slot];

    if (polygon_index >= castle->drawing_count
        || castle->drawing[polygon_index].type != CASTLE_DATA_DRAW_POLYGON)
    {
        return 0;
    }

    polygon = &castle->drawing[polygon_index].value.polygon;

    /* Insert after the edge start vertex (edge_index + 1) */
    insert_pos = (size_t)edge_index + 1;
    if (insert_pos > polygon->point_count)
    {
        insert_pos = polygon->point_count;
    }

    /* Allocate new point array */
    new_points = (CastleDataPoint *)malloc(
        (polygon->point_count + 1) * sizeof(CastleDataPoint)
    );
    if (!new_points)
    {
        return 0;
    }

    /* Copy points before insertion position */
    for (i = 0; i < insert_pos; i++)
    {
        new_points[i] = polygon->points[i];
    }

    /* Insert new point */
    new_points[insert_pos].x = new_x;
    new_points[insert_pos].y = new_y;

    /* Copy points after insertion position */
    for (i = insert_pos; i < polygon->point_count; i++)
    {
        new_points[i + 1] = polygon->points[i];
    }

    /* Free old points and assign new array */
    free(polygon->points);
    polygon->points = new_points;
    polygon->point_count++;
    update_castle_scroll_state(slot);

    /* Mark document as modified */
    record_document_change(slot);
    if (!format_castle_title(
            slot,
            window_file_names[slot],
            window_selected_castles[slot] + 1,
            window_documents[slot].castle_count,
            title_buffer,
            CASTLE_TITLE_BUFFER_SIZE)
        || !wind_set_str(window_handles[slot], WF_NAME, title_buffer))
    {
        app_logger_write("Unable to update document title after inserting polygon vertex.");
    }

    return 1;
}

/**
 * Handles mouse movement to update edge-hover state for selected polygons.
 * Redraws only the old and new marker rectangles.
 *
 * @param x Mouse X coordinate in screen space.
 * @param y Mouse Y coordinate in screen space.
 * @return Non-zero if the mouse movement was handled by a document window.
 */
short document_window_handle_mouse_move(short x, short y)
{
    short index;
    short handle;
    short new_edge_index;
    short redraw_needed;
    short old_marker_visible;
    short new_marker_visible;
    short handled;
    GRECT work_area;
    GRECT old_marker_rect;
    GRECT new_marker_rect;
    const CastleDataCastle *castle;

    handled = 0;
    for (index = 0; index < MAX_DOCUMENT_WINDOWS; index++)
    {
        handle = window_handles[index];
        if (handle == 0
            || !wind_get(handle, WF_WORKXYWH, &work_area.g_x, &work_area.g_y,
                         &work_area.g_w, &work_area.g_h))
        {
            continue;
        }

        if (point_in_rectangle(x, y, work_area.g_x, work_area.g_y,
                               work_area.g_w, work_area.g_h))
        {
            handled = 1;
        }

        castle = window_has_castle_document[index]
            && window_documents[index].castle_count > 0
                ? &window_documents[index].castles[window_selected_castles[index]]
                : 0;
        if (castle)
        {
            long long origin_x = calculate_castle_origin_x(
                index, work_area.g_x, work_area.g_w, castle);
            long long baseline_y = calculate_castle_baseline_y(
                index, work_area.g_y, work_area.g_h, castle);

            old_marker_visible = get_edge_hover_marker_rect(
                index, castle, origin_x, baseline_y, &old_marker_rect);
        }
        else
        {
            old_marker_visible = 0;
        }
        new_edge_index = -1;

        if (handle == active_document_handle
            && !window_dragging[index]
            && (window_selected_object_type[index] == CASTLE_OBJECT_WALL
                || window_selected_object_type[index] == CASTLE_OBJECT_ROOF)
            && point_in_rectangle(x, y, work_area.g_x, work_area.g_y,
                                  work_area.g_w, work_area.g_h))
        {
            new_edge_index = find_edge_index_for_hover(
                index, x, y, work_area.g_x, work_area.g_y,
                work_area.g_w, work_area.g_h
            );
        }

        window_edge_hover_index[index] = new_edge_index;
        if (new_edge_index >= 0)
        {
            window_edge_hover_x[index] = x;
            window_edge_hover_y[index] = y;
        }

        if (castle)
        {
            long long origin_x = calculate_castle_origin_x(
                index, work_area.g_x, work_area.g_w, castle);
            long long baseline_y = calculate_castle_baseline_y(
                index, work_area.g_y, work_area.g_h, castle);

            new_marker_visible = get_edge_hover_marker_rect(
                index, castle, origin_x, baseline_y, &new_marker_rect);
            redraw_needed = old_marker_visible != new_marker_visible
                || (old_marker_visible && new_marker_visible
                    && (old_marker_rect.g_x != new_marker_rect.g_x
                        || old_marker_rect.g_y != new_marker_rect.g_y));
            if (redraw_needed)
            {
                GRECT redraw_rect;

                if (old_marker_visible
                    && expand_edge_marker_redraw_rect(
                        &old_marker_rect, &work_area, &redraw_rect))
                {
                    redraw_window(handle, &redraw_rect);
                }
                if (new_marker_visible
                    && expand_edge_marker_redraw_rect(
                        &new_marker_rect, &work_area, &redraw_rect))
                {
                    redraw_window(handle, &redraw_rect);
                }
            }
        }
        else
        {
            redraw_needed = old_marker_visible;
            if (redraw_needed)
            {
                redraw_window(handle, &work_area);
            }
        }
    }

    return handled;
}

/**
 * Handles a mouse click in the document work area to select castle objects.
 *
 * @param slot Window slot index.
 * @param mouse_x Mouse X coordinate in screen space.
 * @param mouse_y Mouse Y coordinate in screen space.
 * @param work_x Work-area left coordinate.
 * @param work_y Work-area top coordinate.
 * @param work_width Work-area width.
 * @param work_height Work-area height.
 */
static void handle_object_click(
    short slot,
    short mouse_x,
    short mouse_y,
    short work_x,
    short work_y,
    short work_width,
    short work_height
)
{
    const CastleDataCastle *castle;
    long long origin_x;
    long long baseline_y;
    size_t index;
    size_t drawing_index;
    short found;
    short inserted_vertex;
    short resource_corner;
    short previous_selected_object_type;
    size_t previous_selected_object_index;
    GRECT edge_marker_rect;

    if (!window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return;
    }

    previous_selected_object_type = window_selected_object_type[slot];
    previous_selected_object_index = window_selected_object_index[slot];
    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    origin_x = calculate_castle_origin_x(slot, work_x, work_width, castle);
    baseline_y = calculate_castle_baseline_y(
        slot,
        work_y,
        work_height,
        castle
    );
    found = 0;
    inserted_vertex = 0;
    window_drag_resource_corner[slot] = -1;

    if (window_polygon_creation_type[slot] != CASTLE_OBJECT_NONE)
    {
        if (!append_polygon_creation_point(
                slot, mouse_x, mouse_y, origin_x, baseline_y))
        {
            app_logger_write("Unable to add polygon vertex.");
            app_alerts_show(APP_ALERT_DAT_MEMORY_EXHAUSTED);
        }
        return;
    }

    resource_corner = find_selected_resource_corner(
        slot, castle, origin_x, baseline_y, mouse_x, mouse_y);
    if (resource_corner >= 0)
    {
        window_drag_resource_corner[slot] = resource_corner;
        found = 1;
    }

    /*
     * The hover state is refreshed before click handling. If its edge marker
     * is visible, the click belongs to that marker, even when the pointer is
     * inside or outside the polygon fill.
     */
    if (!found
        && (window_selected_object_type[slot] == CASTLE_OBJECT_WALL
            || window_selected_object_type[slot] == CASTLE_OBJECT_ROOF)
        && window_edge_hover_index[slot] >= 0
        && get_edge_hover_marker_rect(
            slot, castle, origin_x, baseline_y, &edge_marker_rect))
    {
        long long marker_x = (long long)edge_marker_rect.g_x
            + edge_marker_rect.g_w / 2;
        long long marker_y = (long long)edge_marker_rect.g_y
            + edge_marker_rect.g_h / 2;
        int new_x = castle_delta_from_screen(slot, marker_x - origin_x);
        int new_y = castle_delta_from_screen(slot, baseline_y - marker_y);

        if (!insert_polygon_vertex(
                slot, window_edge_hover_index[slot], new_x, new_y))
        {
            app_logger_write("Unable to insert polygon vertex at edge marker.");
        }
        found = 1;
        inserted_vertex = 1;
    }

    /* Check wind vane (drawn last, so check first for hit detection) */
    if (!found && castle_data_is_point_set(&castle->wind_vane))
    {
        long long vane_x = castle_screen_x(
            slot, origin_x, castle->wind_vane.x)
            - castle_scale_value(slot, WIND_VANE_CLEAR_WIDTH) / 2;
        long long vane_y = castle_screen_y(
            slot, baseline_y, castle->wind_vane.y)
            - castle_scale_value(slot, WIND_VANE_CLEAR_HEIGHT);
        if (point_in_rectangle(
            mouse_x, mouse_y,
            vane_x, vane_y,
            castle_scale_value(slot, WIND_VANE_CLEAR_WIDTH),
            castle_scale_value(slot, WIND_VANE_CLEAR_HEIGHT)
        ))
        {
            window_selected_object_type[slot] = CASTLE_OBJECT_WIND_VANE;
            window_selected_object_index[slot] = 0;
            found = 1;
        }
    }

    /* Check cannonball storage area */
    if (!found && castle_data_is_point_set(&castle->cannonballs))
    {
        long long storage_x = castle_screen_x(
            slot, origin_x, castle->cannonballs.x);
        long long storage_y = castle_screen_y(
            slot, baseline_y,
            castle->cannonballs.y + castle->cannonball_storage.height
        ) + 1;
        if (point_in_rectangle(
            mouse_x, mouse_y,
            storage_x, storage_y,
            castle_scale_value(slot, castle->cannonball_storage.width) + 1,
            castle_scale_value(slot, castle->cannonball_storage.height) + 1
        ))
        {
            window_selected_object_type[slot] = CASTLE_OBJECT_CANNONBALLS;
            window_selected_object_index[slot] = 0;
            found = 1;
        }
    }

    /* Check powder storage area */
    if (!found && castle_data_is_point_set(&castle->powder))
    {
        long long storage_x = castle_screen_x(slot, origin_x, castle->powder.x);
        long long storage_y = castle_screen_y(
            slot, baseline_y,
            castle->powder.y + castle->powder_storage.height
        ) + 1;
        if (point_in_rectangle(
            mouse_x, mouse_y,
            storage_x, storage_y,
            castle_scale_value(slot, castle->powder_storage.width) + 1,
            castle_scale_value(slot, castle->powder_storage.height) + 1
        ))
        {
            window_selected_object_type[slot] = CASTLE_OBJECT_POWDER;
            window_selected_object_index[slot] = 0;
            found = 1;
        }
    }

    /* Check money storage area */
    if (!found && castle_data_is_point_set(&castle->money))
    {
        long long storage_x = castle_screen_x(slot, origin_x, castle->money.x);
        long long storage_y = castle_screen_y(
            slot, baseline_y,
            castle->money.y + castle->money_storage.height
        ) + 1;
        if (point_in_rectangle(
            mouse_x, mouse_y,
            storage_x, storage_y,
            castle_scale_value(slot, castle->money_storage.width) + 1,
            castle_scale_value(slot, castle->money_storage.height) + 1
        ))
        {
            window_selected_object_type[slot] = CASTLE_OBJECT_MONEY;
            window_selected_object_index[slot] = 0;
            found = 1;
        }
    }

    /* Check cannons */
    if (!found)
    {
        for (index = 0; index < castle->cannon_count; index++)
        {
            if (castle_data_is_point_set(&castle->cannons[index]))
            {
                /* Cannon coordinate is the lower-left corner of the sprite */
                long long cannon_x = castle_screen_x(
                    slot, origin_x, castle->cannons[index].x);
                long long cannon_y = castle_screen_y(
                    slot, baseline_y, castle->cannons[index].y)
                    - castle_scale_value(slot, 19);
                if (point_in_rectangle(
                    mouse_x, mouse_y, cannon_x, cannon_y,
                    castle_scale_value(slot, 20),
                    castle_scale_value(slot, 20)))
                {
                    window_selected_object_type[slot] = CASTLE_OBJECT_CANNON;
                    window_selected_object_index[slot] = index;
                    found = 1;
                    break;
                }
            }
        }
    }

    /* Check throne (king) */
    if (!found && castle_data_is_point_set(&castle->throne))
    {
        long long throne_x = castle_screen_x(slot, origin_x, castle->throne.x);
        long long throne_y = castle_screen_y(slot, baseline_y, castle->throne.y)
            - castle_scale_value(slot, 25);
        if (point_in_rectangle(
            mouse_x, mouse_y, throne_x, throne_y,
            castle_scale_value(slot, 30),
            castle_scale_value(slot, 25)))
        {
            window_selected_object_type[slot] = CASTLE_OBJECT_THRONE;
            window_selected_object_index[slot] = 0;
            found = 1;
        }
    }

    /* Check drawing polygons (walls and roofs) */
    if (!found)
    {
        int fill_index = CASTLE_FILL_INDEX_MASONRY;

        for (drawing_index = 0; drawing_index < castle->drawing_count; drawing_index++)
        {
            const CastleDataDrawing *drawing = &castle->drawing[drawing_index];
            if (drawing->type == CASTLE_DATA_DRAW_FILL_STYLE)
            {
                fill_index = drawing->value.fill_style.index;
                continue;
            }
            if (drawing->type == CASTLE_DATA_DRAW_POLYGON)
            {
                if (point_in_polygon(
                    slot,
                    mouse_x, mouse_y,
                    &drawing->value.polygon,
                    origin_x,
                    baseline_y
                ))
                {
                    window_selected_object_type[slot] =
                        fill_index == CASTLE_FILL_INDEX_ROOF
                            ? CASTLE_OBJECT_ROOF
                            : CASTLE_OBJECT_WALL;
                    window_selected_object_index[slot] = drawing_index;
                    app_logger_write("Polygon selected");
                    found = 1;
                    break;
                }
            }
        }
    }

    /* If a polygon is already selected, check if click is on a vertex marker or near an edge */
    if (!found
        && (window_selected_object_type[slot] == CASTLE_OBJECT_WALL
            || window_selected_object_type[slot] == CASTLE_OBJECT_ROOF))
    {
        size_t polygon_index = window_selected_object_index[slot];
        if (polygon_index < castle->drawing_count
            && castle->drawing[polygon_index].type == CASTLE_DATA_DRAW_POLYGON)
        {
            const CastleDataPolygon *polygon = &castle->drawing[polygon_index].value.polygon;
            short marker_size = 4; /* Must match draw_selection_highlight() */
            size_t i;

            /* First check if clicking on a vertex marker */
            for (i = 0; i < polygon->point_count; i++)
            {
                long long screen_x = castle_screen_x(
                    slot, origin_x, polygon->points[i].x);
                long long screen_y = castle_screen_y(
                    slot, baseline_y, polygon->points[i].y);

                if (point_in_rectangle(
                    mouse_x, mouse_y,
                    screen_x - marker_size / 2,
                    screen_y - marker_size / 2,
                    marker_size,
                    marker_size
                ))
                {
                    /* Vertex marker clicked - keep polygon selected but mark vertex for drag */
                    window_drag_vertex_index[slot] = (short)i;
                    found = 1;
                    break;
                }
            }

            /* If not on a vertex, check if clicking near an edge to insert a new vertex */
            if (!found)
            {
                short edge_index = find_edge_index_for_hover(slot, mouse_x, mouse_y,
                                                              work_x, work_y, work_width, work_height);
                if (edge_index >= 0)
                {
                    /* Convert screen coordinates to castle coordinates */
                    int new_x = castle_delta_from_screen(
                        slot, mouse_x - origin_x);
                    int new_y = castle_delta_from_screen(
                        slot, baseline_y - mouse_y);

                    /* Insert the new vertex */
                    if (insert_polygon_vertex(slot, edge_index, new_x, new_y))
                    {
                        /* Keep polygon selected, don't start drag */
                        found = 1;
                        inserted_vertex = 1;
                        window_dragging[slot] = 0;
                        window_drag_vertex_index[slot] = -1;
                    }
                }
            }
        }
    }

    /* If no object was clicked, clear selection */
    if (!found)
    {
        window_selected_object_type[slot] = CASTLE_OBJECT_NONE;
        window_selected_object_index[slot] = 0;
        window_dragging[slot] = 0;
        window_drag_vertex_index[slot] = -1;
    }
    else
    {
        if (inserted_vertex)
        {
            window_dragging[slot] = 0;
            window_drag_vertex_index[slot] = -1;
        }
        else
        {
            /* Initialize drag state when an object is selected */
            window_dragging[slot] = 1;
            window_drag_start_x[slot] = mouse_x;
            window_drag_start_y[slot] = mouse_y;
            window_drag_start_origin_x[slot] = origin_x;
            window_drag_start_baseline_y[slot] = baseline_y;
            window_drag_prev_initialized[slot] = 0;

            /* Reset vertex index if not dragging a vertex */
            if (window_selected_object_type[slot] != CASTLE_OBJECT_WALL
                && window_selected_object_type[slot] != CASTLE_OBJECT_ROOF)
            {
                window_drag_vertex_index[slot] = -1;
            }

            /* Store original position based on object type */
            const CastleDataCastle *castle = &window_documents[slot].castles[window_selected_castles[slot]];
            switch (window_selected_object_type[slot])
            {
                case CASTLE_OBJECT_THRONE:
                    window_drag_original_x[slot] = castle->throne.x;
                    window_drag_original_y[slot] = castle->throne.y;
                    break;
                case CASTLE_OBJECT_CANNON:
                {
                    size_t cannon_index = window_selected_object_index[slot];
                    if (cannon_index < castle->cannon_count)
                    {
                        window_drag_original_x[slot] = castle->cannons[cannon_index].x;
                        window_drag_original_y[slot] = castle->cannons[cannon_index].y;
                    }
                    break;
                }
                case CASTLE_OBJECT_WIND_VANE:
                    window_drag_original_x[slot] = castle->wind_vane.x;
                window_drag_original_y[slot] = castle->wind_vane.y;
                break;
            case CASTLE_OBJECT_MONEY:
                window_drag_original_x[slot] = castle->money.x;
                window_drag_original_y[slot] = castle->money.y;
                window_drag_original_width[slot] = castle->money_storage.width;
                window_drag_original_height[slot] = castle->money_storage.height;
                break;
            case CASTLE_OBJECT_POWDER:
                window_drag_original_x[slot] = castle->powder.x;
                window_drag_original_y[slot] = castle->powder.y;
                window_drag_original_width[slot] = castle->powder_storage.width;
                window_drag_original_height[slot] = castle->powder_storage.height;
                break;
            case CASTLE_OBJECT_CANNONBALLS:
                window_drag_original_x[slot] = castle->cannonballs.x;
                window_drag_original_y[slot] = castle->cannonballs.y;
                window_drag_original_width[slot] = castle->cannonball_storage.width;
                window_drag_original_height[slot] = castle->cannonball_storage.height;
                break;
            case CASTLE_OBJECT_WALL:
            case CASTLE_OBJECT_ROOF:
            {
                /* Store original polygon points for dragging */
                size_t polygon_index = window_selected_object_index[slot];
                if (polygon_index < castle->drawing_count
                    && castle->drawing[polygon_index].type == CASTLE_DATA_DRAW_POLYGON)
                {
                    const CastleDataPolygon *polygon = &castle->drawing[polygon_index].value.polygon;
                    window_drag_polygon_point_count[slot] = polygon->point_count;
                    window_drag_original_polygon[slot] = (CastleDataPoint *)malloc(
                        polygon->point_count * sizeof(CastleDataPoint)
                    );
                    if (window_drag_original_polygon[slot])
                    {
                        size_t i;
                        for (i = 0; i < polygon->point_count; i++)
                        {
                            window_drag_original_polygon[slot][i] = polygon->points[i];
                        }
                        /* Initialize vertex index to -1 for whole-polygon drag */
                        if (window_drag_vertex_index[slot] < 0)
                        {
                            window_drag_vertex_index[slot] = -1;
                        }
                    }
                    else
                    {
                        window_dragging[slot] = 0;
                    }
                }
                else
                {
                    window_dragging[slot] = 0;
                }
                break;
            }
            default:
                window_dragging[slot] = 0;
                break;
        }

        /* Poll mouse position while button is held down for drag */
        if (window_dragging[slot])
        {
            short current_mouse_x;
            short current_mouse_y;
            short current_button;
            short current_key_state;
            short object_moved = 0;

            graf_mouse(FLAT_HAND, NULL);
            while (window_dragging[slot])
            {
                /* Get current mouse state */
                graf_mkstate(&current_mouse_x, &current_mouse_y, &current_button, &current_key_state);

                /* Check if button is released */
                if ((current_button & 1) == 0)
                {
                    window_dragging[slot] = 0;
                    window_drag_resource_corner[slot] = -1;
                    window_drag_vertex_index[slot] = -1;
                    /* Free polygon memory if allocated */
                    if (window_drag_original_polygon[slot])
                    {
                        free(window_drag_original_polygon[slot]);
                        window_drag_original_polygon[slot] = NULL;
                        window_drag_polygon_point_count[slot] = 0;
                    }
                    /* Mark document as modified only if object was actually moved */
                    if (object_moved)
                    {
                        record_document_change(slot);
                        /* Update window title to show modification */
                        {
                            char title_buffer[CASTLE_TITLE_BUFFER_SIZE];
                            format_castle_title(
                                slot,
                                window_file_names[slot],
                                window_selected_castles[slot] + 1,
                                window_documents[slot].castle_count,
                                title_buffer,
                                CASTLE_TITLE_BUFFER_SIZE
                            );
                            set_window_title(window_handles[slot], title_buffer);
                        }
                        /* Repaint the complete castle after a completed move or resize. */
                        {
                            GRECT redraw_area;
                            redraw_area.g_x = work_x;
                            redraw_area.g_y = work_y;
                            redraw_area.g_w = work_width;
                            redraw_area.g_h = work_height;
                            redraw_window(window_handles[slot], &redraw_area);
                        }
                    }
                    break;
                }

                /* Keep the complete dragged object inside the work area. */
                {
                    short position_updated = 0;
                    short scrolled;

                    if (current_mouse_x != mouse_x
                        || current_mouse_y != mouse_y)
                    {
                        position_updated = update_object_position(
                            slot,
                            current_mouse_x,
                            current_mouse_y,
                            work_x,
                            work_y,
                            work_width,
                            work_height
                        );
                    }

                    scrolled = auto_scroll_dragged_castle(
                            slot,
                            current_mouse_x,
                            current_mouse_y,
                            work_x,
                            work_y,
                            work_width,
                            work_height);
                    if (scrolled)
                    {
                        position_updated = update_object_position(
                            slot,
                            current_mouse_x,
                            current_mouse_y,
                            work_x,
                            work_y,
                            work_width,
                            work_height
                        );
                    }

                    mouse_x = current_mouse_x;
                    mouse_y = current_mouse_y;
                    if (position_updated || scrolled)
                    {
                        object_moved = 1;
                    }
                }

                /* Small delay to prevent excessive CPU usage */
                evnt_timer(50);
            }
            graf_mouse(ARROW, NULL);
        }
        }
    }

    window_edge_hover_index[slot] = -1;

    /* Repaint only the previous and new selection areas. */
    if (previous_selected_object_type != CASTLE_OBJECT_NONE
        && (previous_selected_object_type != window_selected_object_type[slot]
            || previous_selected_object_index != window_selected_object_index[slot]))
    {
        GRECT previous_redraw_rect;

        if (get_selection_redraw_rect(
                slot,
                castle,
                origin_x,
                baseline_y,
                previous_selected_object_type,
                previous_selected_object_index,
                &previous_redraw_rect))
        {
            redraw_window(window_handles[slot], &previous_redraw_rect);
        }
    }
    if (window_selected_object_type[slot] != CASTLE_OBJECT_NONE)
    {
        GRECT current_redraw_rect;

        if (get_selection_redraw_rect(
                slot,
                castle,
                origin_x,
                baseline_y,
                window_selected_object_type[slot],
                window_selected_object_index[slot],
                &current_redraw_rect))
        {
            redraw_window(window_handles[slot], &current_redraw_rect);
        }
    }
}

/**
 * Gets the work-area rectangle needed to repaint one selected object.
 *
 * @param slot Window slot index.
 * @param castle Castle being displayed.
 * @param origin_x Castle origin X coordinate.
 * @param baseline_y Castle baseline Y coordinate.
 * @param selected_type Selected object type.
 * @param selected_index Selected object or polygon index.
 * @param redraw_rect Receives the clipped redraw rectangle.
 * @return Non-zero if the selected object has a positive visible rectangle.
 */
static short get_selection_redraw_rect(
    short slot,
    const CastleDataCastle *castle,
    long long origin_x,
    long long baseline_y,
    short selected_type,
    size_t selected_index,
    GRECT *redraw_rect
)
{
    short work_x;
    short work_y;
    short work_width;
    short work_height;
    long long left = 0;
    long long top = 0;
    long long right = -1;
    long long bottom = -1;
    long long rect_x = 0;
    long long rect_y = 0;
    long long rect_width = 0;
    long long rect_height = 0;
    short should_draw = 0;
    size_t index;

    if (!castle
        || !redraw_rect
        || !wind_get(
            window_handles[slot],
            WF_WORKXYWH,
            &work_x,
            &work_y,
            &work_width,
            &work_height))
    {
        return 0;
    }

    switch (selected_type)
    {
        case CASTLE_OBJECT_THRONE:
            if (castle_data_is_point_set(&castle->throne))
            {
                rect_x = castle_screen_x(slot, origin_x, castle->throne.x);
                rect_y = castle_screen_y(slot, baseline_y, castle->throne.y)
                    - castle_scale_value(slot, 25);
                rect_width = castle_scale_value(slot, 30);
                rect_height = castle_scale_value(slot, 25);
                should_draw = 1;
            }
            break;

        case CASTLE_OBJECT_CANNON:
            if (selected_index < castle->cannon_count
                && castle_data_is_point_set(&castle->cannons[selected_index]))
            {
                rect_x = castle_screen_x(
                    slot, origin_x, castle->cannons[selected_index].x);
                rect_y = castle_screen_y(
                    slot, baseline_y, castle->cannons[selected_index].y)
                    - castle_scale_value(slot, 11);
                rect_width = castle_scale_value(slot, 19) + 1;
                rect_height = castle_scale_value(slot, 11) + 1;
                should_draw = 1;
            }
            break;

        case CASTLE_OBJECT_WIND_VANE:
            if (castle_data_is_point_set(&castle->wind_vane))
            {
                rect_x = castle_screen_x(slot, origin_x, castle->wind_vane.x)
                    - castle_scale_value(slot, WIND_VANE_CLEAR_WIDTH) / 2;
                rect_y = castle_screen_y(slot, baseline_y, castle->wind_vane.y)
                    - castle_scale_value(slot, WIND_VANE_CLEAR_HEIGHT);
                rect_width = castle_scale_value(slot, WIND_VANE_CLEAR_WIDTH);
                rect_height = castle_scale_value(slot, WIND_VANE_CLEAR_HEIGHT);
                should_draw = 1;
            }
            break;

        case CASTLE_OBJECT_MONEY:
            if (castle_data_is_point_set(&castle->money))
            {
                rect_x = castle_screen_x(slot, origin_x, castle->money.x);
                rect_y = castle_screen_y(
                    slot, baseline_y,
                    castle->money.y + castle->money_storage.height) + 1;
                rect_width = castle_scale_value(
                    slot, castle->money_storage.width) + 1;
                rect_height = castle_scale_value(
                    slot, castle->money_storage.height) + 1;
                should_draw = 1;
            }
            break;

        case CASTLE_OBJECT_POWDER:
            if (castle_data_is_point_set(&castle->powder))
            {
                rect_x = castle_screen_x(slot, origin_x, castle->powder.x);
                rect_y = castle_screen_y(
                    slot, baseline_y,
                    castle->powder.y + castle->powder_storage.height) + 1;
                rect_width = castle_scale_value(
                    slot, castle->powder_storage.width) + 1;
                rect_height = castle_scale_value(
                    slot, castle->powder_storage.height) + 1;
                should_draw = 1;
            }
            break;

        case CASTLE_OBJECT_CANNONBALLS:
            if (castle_data_is_point_set(&castle->cannonballs))
            {
                rect_x = castle_screen_x(slot, origin_x, castle->cannonballs.x);
                rect_y = castle_screen_y(
                    slot, baseline_y,
                    castle->cannonballs.y + castle->cannonball_storage.height) + 1;
                rect_width = castle_scale_value(
                    slot, castle->cannonball_storage.width) + 1;
                rect_height = castle_scale_value(
                    slot, castle->cannonball_storage.height) + 1;
                should_draw = 1;
            }
            break;

        case CASTLE_OBJECT_WALL:
        case CASTLE_OBJECT_ROOF:
            if (selected_index < castle->drawing_count
                && castle->drawing[selected_index].type
                    == CASTLE_DATA_DRAW_POLYGON)
            {
                const CastleDataPolygon *polygon =
                    &castle->drawing[selected_index].value.polygon;

                if (polygon->point_count > 0)
                {
                    left = castle_screen_x(
                        slot, origin_x, polygon->points[0].x);
                    top = castle_screen_y(
                        slot, baseline_y, polygon->points[0].y);
                    right = left;
                    bottom = top;
                    for (index = 1; index < polygon->point_count; index++)
                    {
                        long long screen_x = castle_screen_x(
                            slot, origin_x, polygon->points[index].x);
                        long long screen_y = castle_screen_y(
                            slot, baseline_y, polygon->points[index].y);
                        if (screen_x < left)
                        {
                            left = screen_x;
                        }
                        if (screen_x > right)
                        {
                            right = screen_x;
                        }
                        if (screen_y < top)
                        {
                            top = screen_y;
                        }
                        if (screen_y > bottom)
                        {
                            bottom = screen_y;
                        }
                    }
                    left -= 6;
                    top -= 6;
                    right += 6;
                    bottom += 6;
                    should_draw = 1;
                }
            }
            break;

        default:
            break;
    }

    if (!should_draw)
    {
        return 0;
    }

    if (selected_type != CASTLE_OBJECT_WALL
        && selected_type != CASTLE_OBJECT_ROOF)
    {
        rect_x -= SELECTION_FRAME_PADDING;
        rect_y -= SELECTION_FRAME_PADDING;
        rect_width += 2 * SELECTION_FRAME_PADDING;
        rect_height += 2 * SELECTION_FRAME_PADDING;
        left = rect_x;
        top = rect_y;
        right = rect_x + rect_width - 1;
        bottom = rect_y + rect_height - 1;
    }

    if (left < work_x)
    {
        left = work_x;
    }
    if (top < work_y)
    {
        top = work_y;
    }
    if (right >= work_x + work_width)
    {
        right = work_x + work_width - 1;
    }
    if (bottom >= work_y + work_height)
    {
        bottom = work_y + work_height - 1;
    }
    if (left > SHRT_MAX || top > SHRT_MAX
        || right < SHRT_MIN || bottom < SHRT_MIN
        || right < left || bottom < top)
    {
        return 0;
    }

    if (left < SHRT_MIN)
    {
        left = SHRT_MIN;
    }
    if (top < SHRT_MIN)
    {
        top = SHRT_MIN;
    }
    if (right > SHRT_MAX)
    {
        right = SHRT_MAX;
    }
    if (bottom > SHRT_MAX)
    {
        bottom = SHRT_MAX;
    }

    redraw_rect->g_x = (short)left;
    redraw_rect->g_y = (short)top;
    redraw_rect->g_w = (short)(right - left + 1);
    redraw_rect->g_h = (short)(bottom - top + 1);
    return redraw_rect->g_w > 0 && redraw_rect->g_h > 0;
}

/**
 * Gets the clipped redraw rectangle for a polygon point array.
 */
static short get_polygon_redraw_rect(
    short slot,
    const CastleDataPoint *points,
    size_t point_count,
    long long origin_x,
    long long baseline_y,
    GRECT *redraw_rect
)
{
    short work_x;
    short work_y;
    short work_width;
    short work_height;
    long long left;
    long long top;
    long long right;
    long long bottom;
    size_t index;

    if (!points
        || point_count == 0
        || !redraw_rect
        || !wind_get(
            window_handles[slot],
            WF_WORKXYWH,
            &work_x,
            &work_y,
            &work_width,
            &work_height))
    {
        return 0;
    }

    left = castle_screen_x(slot, origin_x, points[0].x);
    top = castle_screen_y(slot, baseline_y, points[0].y);
    right = left;
    bottom = top;
    for (index = 1; index < point_count; index++)
    {
        long long screen_x = castle_screen_x(
            slot, origin_x, points[index].x);
        long long screen_y = castle_screen_y(
            slot, baseline_y, points[index].y);
        if (screen_x < left)
        {
            left = screen_x;
        }
        if (screen_x > right)
        {
            right = screen_x;
        }
        if (screen_y < top)
        {
            top = screen_y;
        }
        if (screen_y > bottom)
        {
            bottom = screen_y;
        }
    }

    left -= 6;
    top -= 6;
    right += 6;
    bottom += 6;
    if (left < work_x)
    {
        left = work_x;
    }
    if (top < work_y)
    {
        top = work_y;
    }
    if (right >= work_x + work_width)
    {
        right = work_x + work_width - 1;
    }
    if (bottom >= work_y + work_height)
    {
        bottom = work_y + work_height - 1;
    }
    if (left > SHRT_MAX || top > SHRT_MAX
        || right < SHRT_MIN || bottom < SHRT_MIN
        || right < left || bottom < top)
    {
        return 0;
    }

    redraw_rect->g_x = (short)left;
    redraw_rect->g_y = (short)top;
    redraw_rect->g_w = (short)(right - left + 1);
    redraw_rect->g_h = (short)(bottom - top + 1);
    return redraw_rect->g_w > 0 && redraw_rect->g_h > 0;
}

/**
 * Draws a highlight rectangle around the selected castle object.
 *
 * @param slot Window slot index.
 * @param castle Castle being displayed.
 * @param origin_x Castle origin X coordinate.
 * @param baseline_y Castle baseline Y coordinate.
 */
static void draw_selection_highlight(
    short slot,
    const CastleDataCastle *castle,
    long long origin_x,
    long long baseline_y
)
{
    short highlight_rect[4];
    long long rect_x;
    long long rect_y;
    long long rect_width;
    long long rect_height;
    size_t index;
    short should_draw;

    if (window_selected_object_type[slot] == CASTLE_OBJECT_NONE)
    {
        return;
    }

    vswr_mode(vdi_handle, MD_XOR);
    vsl_color(vdi_handle, 1);
    vsl_type(vdi_handle, 7); /* Dotted line */
    vsl_width(vdi_handle, 1);

    should_draw = 0;

    switch (window_selected_object_type[slot])
    {
        case CASTLE_OBJECT_THRONE:
            if (castle_data_is_point_set(&castle->throne))
            {
                rect_x = castle_screen_x(slot, origin_x, castle->throne.x);
                rect_y = castle_screen_y(slot, baseline_y, castle->throne.y)
                    - castle_scale_value(slot, 25);
                rect_width = castle_scale_value(slot, 30);
                rect_height = castle_scale_value(slot, 25);
                should_draw = 1;
            }
            break;

        case CASTLE_OBJECT_CANNON:
            index = window_selected_object_index[slot];
            if (index < castle->cannon_count
                && castle_data_is_point_set(&castle->cannons[index]))
            {
                rect_x = castle_screen_x(
                    slot, origin_x, castle->cannons[index].x);
                rect_y = castle_screen_y(
                    slot, baseline_y, castle->cannons[index].y)
                    - castle_scale_value(slot, 11);
                rect_width = castle_scale_value(slot, 19) + 1;
                rect_height = castle_scale_value(slot, 11) + 1;
                should_draw = 1;
            }
            break;

        case CASTLE_OBJECT_WIND_VANE:
            if (castle_data_is_point_set(&castle->wind_vane))
            {
                rect_x = castle_screen_x(slot, origin_x, castle->wind_vane.x)
                    - castle_scale_value(slot, WIND_VANE_CLEAR_WIDTH) / 2;
                rect_y = castle_screen_y(slot, baseline_y, castle->wind_vane.y)
                    - castle_scale_value(slot, WIND_VANE_CLEAR_HEIGHT);
                rect_width = castle_scale_value(slot, WIND_VANE_CLEAR_WIDTH);
                rect_height = castle_scale_value(slot, WIND_VANE_CLEAR_HEIGHT);
                should_draw = 1;
            }
            break;

        case CASTLE_OBJECT_MONEY:
            if (castle_data_is_point_set(&castle->money))
            {
                rect_x = castle_screen_x(slot, origin_x, castle->money.x);
                rect_y = castle_screen_y(
                    slot, baseline_y,
                    castle->money.y + castle->money_storage.height
                ) + 1;
                rect_width = castle_scale_value(
                    slot, castle->money_storage.width) + 1;
                rect_height = castle_scale_value(
                    slot, castle->money_storage.height) + 1;
                should_draw = 1;
            }
            break;

        case CASTLE_OBJECT_POWDER:
            if (castle_data_is_point_set(&castle->powder))
            {
                rect_x = castle_screen_x(slot, origin_x, castle->powder.x);
                rect_y = castle_screen_y(
                    slot, baseline_y,
                    castle->powder.y + castle->powder_storage.height
                ) + 1;
                rect_width = castle_scale_value(
                    slot, castle->powder_storage.width) + 1;
                rect_height = castle_scale_value(
                    slot, castle->powder_storage.height) + 1;
                should_draw = 1;
            }
            break;

        case CASTLE_OBJECT_CANNONBALLS:
            if (castle_data_is_point_set(&castle->cannonballs))
            {
                rect_x = castle_screen_x(slot, origin_x, castle->cannonballs.x);
                rect_y = castle_screen_y(
                    slot, baseline_y,
                    castle->cannonballs.y + castle->cannonball_storage.height
                ) + 1;
                rect_width = castle_scale_value(
                    slot, castle->cannonball_storage.width) + 1;
                rect_height = castle_scale_value(
                    slot, castle->cannonball_storage.height) + 1;
                should_draw = 1;
            }
            break;

        case CASTLE_OBJECT_WALL:
        case CASTLE_OBJECT_ROOF:
            index = window_selected_object_index[slot];
            if (index < castle->drawing_count
                && castle->drawing[index].type == CASTLE_DATA_DRAW_POLYGON)
            {
                /* For polygons, draw small squares at each vertex */
                const CastleDataPolygon *polygon = &castle->drawing[index].value.polygon;
                size_t i;
                short marker_size = 4; /* Size of corner marker squares */
                GRECT edge_marker_rect;

                vswr_mode(vdi_handle, MD_REPLACE);
                vsf_interior(vdi_handle, FIS_SOLID);
                vsf_color(vdi_handle, 1);
                for (i = 0; i < polygon->point_count; i++)
                {
                    long long screen_x = castle_screen_x(
                        slot, origin_x, polygon->points[i].x);
                    long long screen_y = castle_screen_y(
                        slot, baseline_y, polygon->points[i].y);
                    short marker_rect[4];

                    if (screen_x < SHRT_MIN || screen_x > SHRT_MAX
                        || screen_y < SHRT_MIN || screen_y > SHRT_MAX)
                    {
                        continue;
                    }

                    marker_rect[0] = (short)(screen_x - marker_size / 2);
                    marker_rect[1] = (short)(screen_y - marker_size / 2);
                    marker_rect[2] = (short)(screen_x + marker_size / 2);
                    marker_rect[3] = (short)(screen_y + marker_size / 2);

                    vr_recfl(vdi_handle, marker_rect);
                }

                if (get_edge_hover_marker_rect(
                        slot, castle, origin_x, baseline_y, &edge_marker_rect))
                {
                    short marker_rect[4];
                    marker_rect[0] = edge_marker_rect.g_x;
                    marker_rect[1] = edge_marker_rect.g_y;
                    marker_rect[2] = edge_marker_rect.g_x
                        + edge_marker_rect.g_w - 1;
                    marker_rect[3] = edge_marker_rect.g_y
                        + edge_marker_rect.g_h - 1;
                    vr_recfl(vdi_handle, marker_rect);
                }

                vswr_mode(vdi_handle, MD_XOR);
            }
            break;

        default:
            break;
    }

    /* Draw the highlight rectangle for non-polygon objects */
    if (should_draw)
    {
        rect_x -= SELECTION_FRAME_PADDING;
        rect_y -= SELECTION_FRAME_PADDING;
        rect_width += 2 * SELECTION_FRAME_PADDING;
        rect_height += 2 * SELECTION_FRAME_PADDING;

        /* Clamp to short range for VDI */
        if (rect_x < SHRT_MIN || rect_x > SHRT_MAX
            || rect_y < SHRT_MIN || rect_y > SHRT_MAX
            || rect_width <= 0 || rect_height <= 0
            || rect_x + rect_width > SHRT_MAX
            || rect_y + rect_height > SHRT_MAX)
        {
            should_draw = 0;
        }
        else
        {
            highlight_rect[0] = (short)rect_x;
            highlight_rect[1] = (short)rect_y;
            highlight_rect[2] = (short)(rect_x + rect_width - 1);
            highlight_rect[3] = (short)(rect_y + rect_height - 1);

            /* Draw the highlight rectangle */
            {
                short points[10];
                points[0] = highlight_rect[0];
                points[1] = highlight_rect[1];
                points[2] = highlight_rect[2];
                points[3] = highlight_rect[1];
                points[4] = highlight_rect[2];
                points[5] = highlight_rect[3];
                points[6] = highlight_rect[0];
                points[7] = highlight_rect[3];
                points[8] = highlight_rect[0];
                points[9] = highlight_rect[1];
                v_pline(vdi_handle, 5, points);
            }
        }
    }

    if (window_selected_object_type[slot] == CASTLE_OBJECT_MONEY
        || window_selected_object_type[slot] == CASTLE_OBJECT_POWDER
        || window_selected_object_type[slot] == CASTLE_OBJECT_CANNONBALLS)
    {
        draw_resource_resize_handles(slot, castle, origin_x, baseline_y);
    }

    /* Always restore VDI state before returning */
    vswr_mode(vdi_handle, MD_REPLACE);
    vsf_interior(vdi_handle, FIS_SOLID);
    vsf_color(vdi_handle, 0);
    vsl_type(vdi_handle, 1);
}

/**
 * Rounds a castle-coordinate delta to the nearest resource-slot multiple.
 *
 * @param delta Unrounded drag delta.
 * @param step Slot size on this axis.
 * @return Rounded delta, saturated to the integer coordinate range.
 */
static int round_resource_delta(int delta, int step)
{
    long long numerator = 2LL * delta + step;
    long long denominator = 2LL * step;
    long long steps = numerator / denominator;
    long long rounded;

    if (numerator < 0 && numerator % denominator != 0)
    {
        steps--;
    }
    rounded = steps * step;
    if (rounded > INT_MAX)
    {
        return INT_MAX;
    }
    if (rounded < INT_MIN)
    {
        return INT_MIN;
    }
    return (int)rounded;
}

/**
 * Resizes the selected resource area in slot increments while retaining capacity.
 *
 * @param slot Window slot index.
 * @param castle Castle whose selected resource area is resized.
 * @param delta_x Horizontal pointer movement in castle coordinates.
 * @param delta_y Vertical pointer movement in castle coordinates.
 * @return Non-zero if the area's position or dimensions changed.
 */
static short resize_selected_resource_area(
    short slot,
    CastleDataCastle *castle,
    int delta_x,
    int delta_y
)
{
    CastleDataPoint *position;
    CastleDataSize *size;
    int quantity;
    int step_x;
    int step_y;
    int per_unit;
    int corner;
    long long resource_count;
    long long resized_width;
    long long resized_height;
    long long width;
    long long height;
    long long max_width;
    long long max_height;
    long long columns;
    long long rows;
    long long candidate_width[2];
    long long candidate_height[2];
    long long candidate_diff[2];
    long long new_x;
    long long new_y;
    short candidate_valid[2];
    short changed;

    corner = window_drag_resource_corner[slot];
    if (corner < 0 || corner > 3)
    {
        return 0;
    }

    switch (window_selected_object_type[slot])
    {
        case CASTLE_OBJECT_MONEY:
            position = &castle->money;
            size = &castle->money_storage;
            quantity = castle->resources.money;
            step_x = RESOURCE_MONEY_UNIT_WIDTH;
            step_y = RESOURCE_MONEY_UNIT_HEIGHT;
            per_unit = RESOURCE_MONEY_PER_UNIT;
            break;
        case CASTLE_OBJECT_POWDER:
            position = &castle->powder;
            size = &castle->powder_storage;
            quantity = castle->resources.powder;
            step_x = RESOURCE_POWDER_UNIT_WIDTH;
            step_y = RESOURCE_POWDER_UNIT_HEIGHT;
            per_unit = RESOURCE_POWDER_PER_UNIT;
            break;
        case CASTLE_OBJECT_CANNONBALLS:
            position = &castle->cannonballs;
            size = &castle->cannonball_storage;
            quantity = castle->resources.cannonballs;
            step_x = RESOURCE_BALL_UNIT_WIDTH;
            step_y = RESOURCE_BALL_UNIT_HEIGHT;
            per_unit = RESOURCE_BALLS_PER_UNIT;
            break;
        default:
            return 0;
    }

    if (!castle_data_is_point_set(position))
    {
        return 0;
    }

    resource_count = quantity <= 0 ? 0
        : ((long long)quantity + per_unit - 1) / per_unit;
    delta_x = round_resource_delta(delta_x, step_x);
    delta_y = round_resource_delta(delta_y, step_y);
    switch (corner)
    {
        case 0:
            resized_width = (long long)window_drag_original_width[slot] - delta_x;
            resized_height = (long long)window_drag_original_height[slot] - delta_y;
            break;
        case 1:
            resized_width = (long long)window_drag_original_width[slot] + delta_x;
            resized_height = (long long)window_drag_original_height[slot] - delta_y;
            break;
        case 2:
            resized_width = (long long)window_drag_original_width[slot] - delta_x;
            resized_height = (long long)window_drag_original_height[slot] + delta_y;
            break;
        default:
            resized_width = (long long)window_drag_original_width[slot] + delta_x;
            resized_height = (long long)window_drag_original_height[slot] + delta_y;
            break;
    }

    max_width = INT_MAX - INT_MAX % step_x;
    max_height = INT_MAX - INT_MAX % step_y;
    width = resized_width < step_x ? step_x : resized_width;
    height = resized_height < step_y ? step_y : resized_height;
    width = (width / step_x) * step_x;
    height = (height / step_y) * step_y;
    if (width > max_width)
    {
        width = max_width;
    }
    if (height > max_height)
    {
        height = max_height;
    }

    columns = width / step_x;
    rows = height / step_y;
    if (resource_count > 0 && columns * rows < resource_count)
    {
        candidate_width[0] = columns * step_x;
        candidate_height[0] = ((resource_count + columns - 1) / columns) * step_y;
        candidate_width[1] = ((resource_count + rows - 1) / rows) * step_x;
        candidate_height[1] = rows * step_y;
        candidate_valid[0] = candidate_height[0] <= max_height;
        candidate_valid[1] = candidate_width[1] <= max_width;
        candidate_diff[0] = candidate_valid[0]
            ? llabs(candidate_width[0] - width) + llabs(candidate_height[0] - height)
            : LLONG_MAX;
        candidate_diff[1] = candidate_valid[1]
            ? llabs(candidate_width[1] - width) + llabs(candidate_height[1] - height)
            : LLONG_MAX;

        if (!candidate_valid[0] && !candidate_valid[1])
        {
            long long balanced_columns = 1;
            while (balanced_columns < resource_count / balanced_columns)
            {
                balanced_columns++;
            }
            rows = (resource_count + balanced_columns - 1) / balanced_columns;
            width = balanced_columns * step_x;
            height = rows * step_y;
        }
        else if (candidate_diff[0] <= candidate_diff[1])
        {
            width = candidate_width[0];
            height = candidate_height[0];
        }
        else
        {
            width = candidate_width[1];
            height = candidate_height[1];
        }
    }

    switch (corner)
    {
        case 0:
            new_x = (long long)window_drag_original_x[slot]
                + window_drag_original_width[slot] - width;
            new_y = (long long)window_drag_original_y[slot]
                + window_drag_original_height[slot] - height;
            break;
        case 1:
            new_x = window_drag_original_x[slot];
            new_y = (long long)window_drag_original_y[slot]
                + window_drag_original_height[slot] - height;
            break;
        case 2:
            new_x = (long long)window_drag_original_x[slot]
                + window_drag_original_width[slot] - width;
            new_y = window_drag_original_y[slot];
            break;
        default:
            new_x = window_drag_original_x[slot];
            new_y = window_drag_original_y[slot];
            break;
    }

    if (new_x < INT_MIN)
    {
        new_x = INT_MIN;
    }
    else if (new_x > INT_MAX)
    {
        new_x = INT_MAX;
    }
    if (new_y < INT_MIN)
    {
        new_y = INT_MIN;
    }
    else if (new_y > INT_MAX)
    {
        new_y = INT_MAX;
    }

    changed = size->width != (int)width || size->height != (int)height
        || position->x != (int)new_x || position->y != (int)new_y;
    position->x = (int)new_x;
    position->y = (int)new_y;
    size->width = (int)width;
    size->height = (int)height;
    return changed;
}

/**
 * Updates the position of the selected object based on mouse movement during drag.
 *
 * @param slot Window slot index.
 * @param mouse_x Current mouse X coordinate in screen space.
 * @param mouse_y Current mouse Y coordinate in screen space.
 * @param work_x Work-area left coordinate.
 * @param work_y Work-area top coordinate.
 * @param work_width Work-area width.
 * @param work_height Work-area height.
 * @return Non-zero if the object position was updated.
 */
static short update_object_position(
    short slot,
    short mouse_x,
    short mouse_y,
    short work_x,
    short work_y,
    short work_width,
    short work_height
)
{
    CastleDataCastle *castle;
    int delta_x;
    int delta_y;
    short updated;

    if (!window_dragging[slot]
        || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];

    /*
     * Include origin changes from scrolling and changing castle bounds so the
     * dragged point remains under the pointer.
     */
    delta_x = castle_delta_from_screen(slot,
        mouse_x - window_drag_start_x[slot]
        + window_drag_start_origin_x[slot]
        - calculate_castle_origin_x(slot, work_x, work_width, castle)
    );
    delta_y = castle_delta_from_screen(slot,
        calculate_castle_baseline_y(slot, work_y, work_height, castle)
        - window_drag_start_baseline_y[slot]
        - (mouse_y - window_drag_start_y[slot])
    );

    updated = 0;

    switch (window_selected_object_type[slot])
    {
        case CASTLE_OBJECT_THRONE:
            if (castle_data_is_point_set(&castle->throne))
            {
                castle->throne.x = window_drag_original_x[slot] + delta_x;
                castle->throne.y = window_drag_original_y[slot] + delta_y;
                updated = 1;
            }
            break;

        case CASTLE_OBJECT_CANNON:
        {
            size_t cannon_index = window_selected_object_index[slot];
            if (cannon_index < castle->cannon_count
                && castle_data_is_point_set(&castle->cannons[cannon_index]))
            {
                castle->cannons[cannon_index].x = window_drag_original_x[slot] + delta_x;
                castle->cannons[cannon_index].y = window_drag_original_y[slot] + delta_y;
                updated = 1;
            }
            break;
        }

        case CASTLE_OBJECT_WIND_VANE:
            if (castle_data_is_point_set(&castle->wind_vane))
            {
                castle->wind_vane.x = window_drag_original_x[slot] + delta_x;
                castle->wind_vane.y = window_drag_original_y[slot] + delta_y;
                updated = 1;
            }
            break;

        case CASTLE_OBJECT_MONEY:
        case CASTLE_OBJECT_POWDER:
        case CASTLE_OBJECT_CANNONBALLS:
            if (window_drag_resource_corner[slot] >= 0)
            {
                updated = resize_selected_resource_area(
                    slot, castle, delta_x, delta_y);
            }
            else
            {
                CastleDataPoint *position = NULL;
                if (window_selected_object_type[slot] == CASTLE_OBJECT_MONEY)
                {
                    position = &castle->money;
                }
                else if (window_selected_object_type[slot] == CASTLE_OBJECT_POWDER)
                {
                    position = &castle->powder;
                }
                else
                {
                    position = &castle->cannonballs;
                }
                if (castle_data_is_point_set(position))
                {
                    position->x = window_drag_original_x[slot] + delta_x;
                    position->y = window_drag_original_y[slot] + delta_y;
                    updated = 1;
                }
            }
            break;

        case CASTLE_OBJECT_WALL:
        case CASTLE_OBJECT_ROOF:
        {
            size_t polygon_index = window_selected_object_index[slot];
            if (polygon_index < castle->drawing_count
                && castle->drawing[polygon_index].type == CASTLE_DATA_DRAW_POLYGON
                && window_drag_original_polygon[slot])
            {
                CastleDataPolygon *polygon = &castle->drawing[polygon_index].value.polygon;

                /* Check if dragging a single vertex or the whole polygon */
                if (window_drag_vertex_index[slot] >= 0
                    && (size_t)window_drag_vertex_index[slot] < polygon->point_count)
                {
                    /* Drag only the selected vertex */
                    size_t vertex_idx = (size_t)window_drag_vertex_index[slot];
                    polygon->points[vertex_idx].x = window_drag_original_polygon[slot][vertex_idx].x + delta_x;
                    polygon->points[vertex_idx].y = window_drag_original_polygon[slot][vertex_idx].y + delta_y;
                }
                else
                {
                    /* Drag the whole polygon */
                    size_t i;
                    for (i = 0; i < polygon->point_count; i++)
                    {
                        polygon->points[i].x = window_drag_original_polygon[slot][i].x + delta_x;
                        polygon->points[i].y = window_drag_original_polygon[slot][i].y + delta_y;
                    }
                }
                updated = 1;
            }
            break;
        }
        default:
            /* Other objects are not draggable */
            break;
    }

    if (updated)
    {
        update_castle_scroll_state(slot);
        /* Redraw only the affected area for resource objects and throne */
        if (window_drag_resource_corner[slot] >= 0
            || window_selected_object_type[slot] == CASTLE_OBJECT_MONEY
            || window_selected_object_type[slot] == CASTLE_OBJECT_POWDER
            || window_selected_object_type[slot] == CASTLE_OBJECT_CANNONBALLS)
        {
            CastleDataPoint *position = NULL;
            CastleDataSize *storage = NULL;

            /* Get current position and size */
            switch (window_selected_object_type[slot])
            {
                case CASTLE_OBJECT_MONEY:
                    position = &castle->money;
                    storage = &castle->money_storage;
                    break;
                case CASTLE_OBJECT_POWDER:
                    position = &castle->powder;
                    storage = &castle->powder_storage;
                    break;
                case CASTLE_OBJECT_CANNONBALLS:
                    position = &castle->cannonballs;
                    storage = &castle->cannonball_storage;
                    break;
                default:
                    break;
            }

            if (position && storage && castle_data_is_point_set(position))
            {
                /* Clear previous position if initialized */
                if (window_drag_prev_initialized[slot])
                {
                    redraw_resource_area_at_position(
                        slot,
                        &window_drag_prev_position[slot],
                        &window_drag_prev_size[slot]
                    );
                }

                /* Draw new position */
                redraw_resource_area_at_position(slot, position, storage);

                /* Store current position for next frame */
                window_drag_prev_position[slot] = *position;
                window_drag_prev_size[slot] = *storage;
                window_drag_prev_initialized[slot] = 1;
            }
        }
        else if (window_selected_object_type[slot] == CASTLE_OBJECT_THRONE)
        {
            CastleDataPoint *position = &castle->throne;

            if (castle_data_is_point_set(position))
            {
                /* Clear previous position if initialized */
                if (window_drag_prev_initialized[slot])
                {
                    redraw_throne_at_position(slot, &window_drag_prev_position[slot]);
                }

                /* Draw new position */
                redraw_throne_at_position(slot, position);

                /* Store current position for next frame */
                window_drag_prev_position[slot] = *position;
                window_drag_prev_initialized[slot] = 1;
            }
        }
        else if (window_selected_object_type[slot] == CASTLE_OBJECT_CANNON)
        {
            size_t cannon_index = window_selected_object_index[slot];
            if (cannon_index < castle->cannon_count
                && castle_data_is_point_set(&castle->cannons[cannon_index]))
            {
                CastleDataPoint *position = &castle->cannons[cannon_index];

                /* Clear previous position if initialized */
                if (window_drag_prev_initialized[slot])
                {
                    redraw_cannon_at_position(slot, &window_drag_prev_position[slot]);
                }

                /* Draw new position */
                redraw_cannon_at_position(slot, position);

                /* Store current position for next frame */
                window_drag_prev_position[slot] = *position;
                window_drag_prev_initialized[slot] = 1;
            }
        }
        else if (window_selected_object_type[slot] == CASTLE_OBJECT_WIND_VANE)
        {
            CastleDataPoint *position = &castle->wind_vane;

            if (castle_data_is_point_set(position))
            {
                /* Clear previous position if initialized */
                if (window_drag_prev_initialized[slot])
                {
                    redraw_wind_vane_at_position(slot, &window_drag_prev_position[slot]);
                }

                /* Draw new position */
                redraw_wind_vane_at_position(slot, position);

                /* Store current position for next frame */
                window_drag_prev_position[slot] = *position;
                window_drag_prev_initialized[slot] = 1;
            }
        }
        else
        {
            if (window_selected_object_type[slot] == CASTLE_OBJECT_WALL
                || window_selected_object_type[slot] == CASTLE_OBJECT_ROOF)
            {
                size_t polygon_index = window_selected_object_index[slot];

                if (polygon_index < castle->drawing_count
                    && castle->drawing[polygon_index].type
                        == CASTLE_DATA_DRAW_POLYGON)
                {
                    const CastleDataPolygon *polygon =
                        &castle->drawing[polygon_index].value.polygon;
                    GRECT original_rect;
                    GRECT current_rect;
                    GRECT redraw_rect;
                    short work_x;
                    short work_y;
                    short work_width;
                    short work_height;

                    if (window_drag_original_polygon[slot]
                        && window_drag_polygon_point_count[slot] > 0
                        && wind_get(
                            window_handles[slot],
                            WF_WORKXYWH,
                            &work_x,
                            &work_y,
                            &work_width,
                            &work_height))
                    {
                        long long origin_x =
                            calculate_castle_origin_x(slot, work_x, work_width, castle);
                        long long baseline_y =
                            calculate_castle_baseline_y(slot, work_y, work_height, castle);

                        if (get_polygon_redraw_rect(
                                slot,
                                window_drag_original_polygon[slot],
                                window_drag_polygon_point_count[slot],
                                origin_x,
                                baseline_y,
                                &original_rect)
                            && get_polygon_redraw_rect(
                                slot,
                                polygon->points,
                                polygon->point_count,
                                origin_x,
                                baseline_y,
                                &current_rect))
                        {
                            redraw_rect.g_x = original_rect.g_x < current_rect.g_x
                                ? original_rect.g_x : current_rect.g_x;
                            redraw_rect.g_y = original_rect.g_y < current_rect.g_y
                                ? original_rect.g_y : current_rect.g_y;
                            {
                                short original_right = (short)(
                                    original_rect.g_x + original_rect.g_w - 1);
                                short current_right = (short)(
                                    current_rect.g_x + current_rect.g_w - 1);
                                short original_bottom = (short)(
                                    original_rect.g_y + original_rect.g_h - 1);
                                short current_bottom = (short)(
                                    current_rect.g_y + current_rect.g_h - 1);
                                short right = original_right > current_right
                                    ? original_right : current_right;
                                short bottom = original_bottom > current_bottom
                                    ? original_bottom : current_bottom;
                                redraw_rect.g_w =
                                    (short)(right - redraw_rect.g_x + 1);
                                redraw_rect.g_h =
                                    (short)(bottom - redraw_rect.g_y + 1);
                            }
                            redraw_window(window_handles[slot], &redraw_rect);
                        }
                    }
                }
            }
        }
    }

    return updated;
}

/**
 * Draws a castle's ordered VDI drawing commands at the fixed display scale.
 *
 * @param castle Castle geometry to draw.
 * @param work_x Work-area left coordinate.
 * @param work_y Work-area top coordinate.
 * @param work_width Work-area width.
 * @param work_height Work-area height.
 */
static void draw_castle(
    short slot,
    const CastleDataCastle *castle,
    short work_x,
    short work_y,
    short work_width,
    short work_height
)
{
    size_t index;
    size_t point_index;
    size_t point_count;
    long long origin_x;
    long long baseline_y;
    long long screen_x;
    long long screen_y;
    short fill_mode;
    short *points;
    short vdi_point_count;

    if (!castle || castle->drawing_count == 0)
    {
        return;
    }

    origin_x = calculate_castle_origin_x(slot, work_x, work_width, castle);
    baseline_y = calculate_castle_baseline_y(
        slot,
        work_y,
        work_height,
        castle
    );
    fill_mode = 1;
    vswr_mode(vdi_handle, MD_ERASE);
    vsf_color(vdi_handle, 1);
    vsl_color(vdi_handle, 1);
    vsf_interior(vdi_handle, FIS_PATTERN);
    vsf_style(vdi_handle, 9);

    for (index = 0; index < castle->drawing_count; index++)
    {
        const CastleDataDrawing *drawing;

        drawing = &castle->drawing[index];
        if (drawing->type == CASTLE_DATA_DRAW_FILL_STYLE)
        {
            if (drawing->value.fill_style.style < SHRT_MIN
                || drawing->value.fill_style.style > SHRT_MAX
                || drawing->value.fill_style.index < SHRT_MIN
                || drawing->value.fill_style.index > SHRT_MAX)
            {
                app_logger_write("Castle fill style exceeds VDI limits.");
                continue;
            }
            vsf_interior(vdi_handle, (short)drawing->value.fill_style.style);
            vsf_style(vdi_handle, (short)drawing->value.fill_style.index);
            continue;
        }
        if (drawing->type == CASTLE_DATA_DRAW_TOGGLE_MODE)
        {
            fill_mode = !fill_mode;
            continue;
        }
        if (drawing->type != CASTLE_DATA_DRAW_POLYGON)
        {
            app_logger_write("Unsupported castle drawing command ignored.");
            continue;
        }

        point_count = drawing->value.polygon.point_count;
        if (point_count < (fill_mode ? 3U : 2U)
            || point_count >= (size_t)SHRT_MAX
            || point_count > ((size_t)-1 / sizeof(*points)) / 2 - 1)
        {
            app_logger_write("Castle polygon exceeds VDI drawing limits.");
            continue;
        }

        points = (short *)malloc((point_count + 1) * 2 * sizeof(*points));
        if (!points)
        {
            app_logger_write("Unable to allocate VDI polygon coordinates.");
            break;
        }
        for (point_index = 0; point_index < point_count; point_index++)
        {
            screen_x = castle_screen_x(
                slot,
                origin_x,
                drawing->value.polygon.points[point_index].x
            );
            screen_y = castle_screen_y(
                slot,
                baseline_y,
                drawing->value.polygon.points[point_index].y
            );
            if (screen_x < SHRT_MIN || screen_x > SHRT_MAX
                || screen_y < SHRT_MIN || screen_y > SHRT_MAX)
            {
                break;
            }
            points[point_index * 2] = (short)screen_x;
            points[point_index * 2 + 1] = (short)screen_y;
        }
        if (point_index != point_count)
        {
            free(points);
            app_logger_write("Castle polygon coordinates exceed VDI limits.");
            continue;
        }

        points[point_count * 2] = points[0];
        points[point_count * 2 + 1] = points[1];
        vdi_point_count = (short)(point_count + 1);
        if (fill_mode)
        {
            v_fillarea(vdi_handle, vdi_point_count, points);
        }
        else
        {
            v_pline(vdi_handle, vdi_point_count, points);
        }
        free(points);
    }

    vswr_mode(vdi_handle, MD_REPLACE);
    vsf_interior(vdi_handle, FIS_SOLID);
    vsf_color(vdi_handle, 0);
}

/**
 * Releases the uncommitted polygon state for one document window.
 *
 * @param slot Document-window slot.
 */
static void clear_polygon_creation(short slot)
{
    short was_active;

    was_active = window_polygon_creation_type[slot] != CASTLE_OBJECT_NONE;
    free(window_polygon_creation_points[slot]);
    window_polygon_creation_points[slot] = 0;
    window_polygon_creation_point_count[slot] = 0;
    window_polygon_creation_point_capacity[slot] = 0;
    window_polygon_creation_type[slot] = CASTLE_OBJECT_NONE;
    if (was_active)
    {
        graf_mouse(ARROW, NULL);
        redraw_document_work_area(slot);
    }
}

/** Cancels polygon creation without drawing before a deferred history redraw. */
static void clear_polygon_creation_for_history(short slot)
{
    free(window_polygon_creation_points[slot]);
    window_polygon_creation_points[slot] = 0;
    window_polygon_creation_point_count[slot] = 0;
    window_polygon_creation_point_capacity[slot] = 0;
    window_polygon_creation_type[slot] = CASTLE_OBJECT_NONE;
    graf_mouse(ARROW, NULL);
}

/**
 * Cancels any active polygon creation in all document windows.
 */
void document_window_cancel_polygon_creation(void)
{
    short index;

    for (index = 0; index < MAX_DOCUMENT_WINDOWS; index++)
    {
        if (window_polygon_creation_type[index] != CASTLE_OBJECT_NONE)
        {
            clear_polygon_creation(index);
            app_logger_write("Polygon creation cancelled.");
        }
    }
}

/**
 * Appends the clicked canvas position to the active polygon preview.
 *
 * @param slot Document-window slot.
 * @param mouse_x Click X coordinate in screen space.
 * @param mouse_y Click Y coordinate in screen space.
 * @param origin_x Castle origin in screen space.
 * @param baseline_y Castle baseline in screen space.
 * @return Non-zero if the point was added.
 */
static short append_polygon_creation_point(
    short slot,
    short mouse_x,
    short mouse_y,
    long long origin_x,
    long long baseline_y
)
{
    size_t capacity;
    CastleDataPoint *points;

    if (window_polygon_creation_point_count[slot] >= (size_t)SHRT_MAX - 1)
    {
        app_logger_write("Polygon creation reached the maximum supported vertex count.");
        return 1;
    }

    if (window_polygon_creation_point_count[slot]
        == window_polygon_creation_point_capacity[slot])
    {
        capacity = window_polygon_creation_point_capacity[slot]
            ? window_polygon_creation_point_capacity[slot] * 2
            : 8;
        if (capacity > (size_t)SHRT_MAX - 1)
        {
            capacity = (size_t)SHRT_MAX - 1;
        }
        if (capacity < window_polygon_creation_point_capacity[slot]
            || capacity > ((size_t)-1) / sizeof(*points))
        {
            app_logger_write("Polygon creation vertex storage size overflow.");
            return 0;
        }
        points = (CastleDataPoint *)realloc(
            window_polygon_creation_points[slot],
            capacity * sizeof(*points)
        );
        if (!points)
        {
            return 0;
        }
        window_polygon_creation_points[slot] = points;
        window_polygon_creation_point_capacity[slot] = capacity;
    }

    points = window_polygon_creation_points[slot];
    points[window_polygon_creation_point_count[slot]].x =
        castle_delta_from_screen(slot, (long long)mouse_x - origin_x);
    points[window_polygon_creation_point_count[slot]].y =
        castle_delta_from_screen(slot, baseline_y - mouse_y);
    window_polygon_creation_point_count[slot]++;

    if (!redraw_document_work_area(slot))
    {
        app_logger_write("Unable to redraw polygon creation preview.");
    }
    return 1;
}

/**
 * Returns the BALLER.DAT fill index used for a newly created polygon.
 *
 * @param polygon_type Wall or roof object type.
 * @return Masonry or roof fill index.
 */
static int polygon_fill_index(short polygon_type)
{
    return polygon_type == CASTLE_OBJECT_ROOF
        ? CASTLE_FILL_INDEX_ROOF
        : CASTLE_FILL_INDEX_MASONRY;
}

/**
 * Appends a polygon using its requested fill while preserving the previous
 * drawing mode for following commands.
 *
 * @param castle Castle receiving the polygon.
 * @param polygon_type Wall or roof object type.
 * @param points Polygon vertices transferred to the castle on success.
 * @param point_count Number of polygon vertices.
 * @param polygon_index Receives the drawing-command index of the polygon.
 * @return Non-zero if the drawing commands were appended.
 */
static short append_created_polygon(
    CastleDataCastle *castle,
    short polygon_type,
    CastleDataPoint *points,
    size_t point_count,
    size_t *polygon_index
)
{
    size_t index;
    size_t new_count;
    size_t command_index;
    short fill_mode;
    CastleDataDrawing *drawing;
    CastleDataDrawing *new_drawing;

    fill_mode = 1;
    for (index = 0; index < castle->drawing_count; index++)
    {
        if (castle->drawing[index].type == CASTLE_DATA_DRAW_TOGGLE_MODE)
        {
            fill_mode = !fill_mode;
        }
    }

    new_count = castle->drawing_count + (fill_mode ? 2 : 4);
    if (new_count < castle->drawing_count
        || new_count > ((size_t)-1) / sizeof(*new_drawing))
    {
        return 0;
    }
    new_drawing = (CastleDataDrawing *)malloc(
        new_count * sizeof(*new_drawing)
    );
    if (!new_drawing)
    {
        return 0;
    }
    if (castle->drawing_count > 0)
    {
        memcpy(
            new_drawing,
            castle->drawing,
            castle->drawing_count * sizeof(*new_drawing)
        );
    }

    command_index = castle->drawing_count;
    if (!fill_mode)
    {
        new_drawing[command_index].type = CASTLE_DATA_DRAW_TOGGLE_MODE;
        command_index++;
    }
    new_drawing[command_index].type = CASTLE_DATA_DRAW_FILL_STYLE;
    new_drawing[command_index].value.fill_style.style = CASTLE_FILL_STYLE_PATTERN;
    new_drawing[command_index].value.fill_style.index =
        polygon_fill_index(polygon_type);
    command_index++;
    *polygon_index = command_index;
    new_drawing[command_index].type = CASTLE_DATA_DRAW_POLYGON;
    new_drawing[command_index].value.polygon.points = points;
    new_drawing[command_index].value.polygon.point_count = point_count;
    command_index++;
    if (!fill_mode)
    {
        new_drawing[command_index].type = CASTLE_DATA_DRAW_TOGGLE_MODE;
        command_index++;
    }

    drawing = castle->drawing;
    castle->drawing = new_drawing;
    castle->drawing_count = command_index;
    free(drawing);
    return 1;
}

/**
 * Commits the in-progress polygon if it has enough vertices.
 *
 * @param slot Document-window slot.
 * @return Non-zero if creation was completed or handled.
 */
static short commit_polygon_creation(short slot)
{
    CastleDataCastle *castle;
    size_t polygon_index;

    if (window_polygon_creation_point_count[slot] < 3)
    {
        app_logger_write("Polygon creation needs at least three vertices.");
        return 1;
    }

    if (!window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        clear_polygon_creation(slot);
        return 1;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    if (!append_created_polygon(
            castle,
            window_polygon_creation_type[slot],
            window_polygon_creation_points[slot],
            window_polygon_creation_point_count[slot],
            &polygon_index))
    {
        app_logger_write("Unable to append the created polygon to castle data.");
        app_alerts_show(APP_ALERT_DAT_MEMORY_EXHAUSTED);
        return 1;
    }

    window_polygon_creation_points[slot] = 0;
    window_polygon_creation_point_count[slot] = 0;
    window_polygon_creation_point_capacity[slot] = 0;
    window_selected_object_type[slot] = window_polygon_creation_type[slot];
    window_selected_object_index[slot] = polygon_index;
    window_polygon_creation_type[slot] = CASTLE_OBJECT_NONE;
    record_document_change(slot);
    update_castle_scroll_state(slot);
    refresh_modified_window_title(slot);
    graf_mouse(ARROW, NULL);
    if (!redraw_document_work_area(slot))
    {
        app_logger_write("Unable to redraw castle after adding polygon.");
    }
    app_logger_write("Polygon added to castle.");
    return 1;
}

/**
 * Draws the in-progress polygon outline and vertex markers.
 *
 * @param slot Document-window slot.
 * @param origin_x Castle origin in screen space.
 * @param baseline_y Castle baseline in screen space.
 */
static void draw_polygon_creation(
    short slot,
    long long origin_x,
    long long baseline_y
)
{
    size_t index;
    size_t point_count;
    CastleDataPoint *points;
    short segment[4];
    short marker[4];
    long long screen_x;
    long long screen_y;

    if (window_polygon_creation_type[slot] == CASTLE_OBJECT_NONE)
    {
        return;
    }

    point_count = window_polygon_creation_point_count[slot];
    points = window_polygon_creation_points[slot];
    vswr_mode(vdi_handle, MD_ERASE);
    vsf_interior(vdi_handle, CASTLE_FILL_STYLE_PATTERN);
    vsf_color(vdi_handle, 1);
    vsf_style(vdi_handle, (short)polygon_fill_index(
        window_polygon_creation_type[slot]));

    if (point_count >= 3)
    {
        short *polygon_points;
        size_t point_index;
        
        polygon_points = (short *)malloc(point_count * 2 * sizeof(short));
        if (polygon_points != NULL)
        {
            for (point_index = 0; point_index < point_count; point_index++)
            {
                screen_x = castle_screen_x(slot, origin_x, points[point_index].x);
                screen_y = castle_screen_y(slot, baseline_y, points[point_index].y);
                if (screen_x >= SHRT_MIN && screen_x <= SHRT_MAX
                    && screen_y >= SHRT_MIN && screen_y <= SHRT_MAX)
                {
                    polygon_points[point_index * 2] = (short)screen_x;
                    polygon_points[point_index * 2 + 1] = (short)screen_y;
                }
                else
                {
                    polygon_points[point_index * 2] = 0;
                    polygon_points[point_index * 2 + 1] = 0;
                }
            }
            v_fillarea(vdi_handle, (short)point_count, polygon_points);
            free(polygon_points);
        }
    }
    
    for (index = 0; index < point_count; index++)
    {
        screen_x = castle_screen_x(slot, origin_x, points[index].x);
        screen_y = castle_screen_y(slot, baseline_y, points[index].y);
        if (screen_x < SHRT_MIN || screen_x > SHRT_MAX
            || screen_y < SHRT_MIN || screen_y > SHRT_MAX)
        {
            continue;
        }
        if (index > 0)
        {
            long long previous_x = castle_screen_x(
                slot, origin_x, points[index - 1].x);
            long long previous_y = castle_screen_y(
                slot, baseline_y, points[index - 1].y);
            if (previous_x >= SHRT_MIN && previous_x <= SHRT_MAX
                && previous_y >= SHRT_MIN && previous_y <= SHRT_MAX)
            {
                segment[0] = (short)previous_x;
                segment[1] = (short)previous_y;
                segment[2] = (short)screen_x;
                segment[3] = (short)screen_y;
                v_pline(vdi_handle, 2, segment);
            }
        }
        marker[0] = (short)screen_x - 2;
        marker[1] = (short)screen_y - 2;
        marker[2] = (short)screen_x + 2;
        marker[3] = (short)screen_y + 2;
        vr_recfl(vdi_handle, marker);
    }
    vswr_mode(vdi_handle, MD_REPLACE);
    vsf_interior(vdi_handle, FIS_SOLID);
    vsf_color(vdi_handle, 0);
    vsl_type(vdi_handle, 1);
}

/**
 * Draws a document work area and its selected castle, if one is loaded.
 *
 * @param handle AES window handle.
 * @param redraw_area Area requested by the AES redraw message.
 */
static void redraw_window(short handle, const GRECT *redraw_area)
{
    short slot;
    short work_x;
    short work_y;
    short work_width;
    short work_height;
    short visible_x;
    short visible_y;
    short visible_width;
    short visible_height;
    short left;
    short top;
    short right;
    short bottom;
    short clip[4];
    short fill[4];
    long long castle_origin_x;
    long long castle_baseline_y;
    const CastleDataCastle *castle;

    slot = find_window_slot(handle);

    if (!screen_update_begin())
    {
        app_logger_write("Document redraw could not lock screen updates.");
        return;
    }

    if (wind_get(handle, WF_WORKXYWH, &work_x, &work_y, &work_width, &work_height)
        && wind_get(
            handle,
            WF_FIRSTXYWH,
            &visible_x,
            &visible_y,
            &visible_width,
            &visible_height
        ))
    {
        while (visible_width > 0 && visible_height > 0)
        {
            left = visible_x > redraw_area->g_x ? visible_x : redraw_area->g_x;
            top = visible_y > redraw_area->g_y ? visible_y : redraw_area->g_y;
            right = visible_x + visible_width - 1;
            if (right > redraw_area->g_x + redraw_area->g_w - 1)
            {
                right = redraw_area->g_x + redraw_area->g_w - 1;
            }
            if (right > work_x + work_width - 1)
            {
                right = work_x + work_width - 1;
            }
            bottom = visible_y + visible_height - 1;
            if (bottom > redraw_area->g_y + redraw_area->g_h - 1)
            {
                bottom = redraw_area->g_y + redraw_area->g_h - 1;
            }
            if (bottom > work_y + work_height - 1)
            {
                bottom = work_y + work_height - 1;
            }

            if (right >= left && bottom >= top)
            {
                clip[0] = left;
                clip[1] = top;
                clip[2] = right;
                clip[3] = bottom;
                fill[0] = work_x;
                fill[1] = work_y;
                fill[2] = work_x + work_width - 1;
                fill[3] = work_y + work_height - 1;
                vs_clip(vdi_handle, 1, clip);
                vr_recfl(vdi_handle, fill);
                if (slot >= 0 && window_has_castle_document[slot])
                {
                    if (window_documents[slot].castle_count > 0)
                    {
                        castle = &window_documents[slot].castles[
                            window_selected_castles[slot]
                        ];
                        castle_origin_x = calculate_castle_origin_x(
                            slot,
                            work_x,
                            work_width,
                            castle
                        );
                        castle_baseline_y = calculate_castle_baseline_y(
                            slot,
                            work_y,
                            work_height,
                            castle
                        );
                        draw_castle(
                            slot,
                            castle,
                            work_x,
                            work_y,
                            work_width,
                            work_height
                        );
                        draw_castle_objects(
                            slot,
                            castle,
                            castle_origin_x,
                            castle_baseline_y
                        );
                        draw_selection_highlight(
                            slot,
                            castle,
                            castle_origin_x,
                            castle_baseline_y
                        );
                        draw_polygon_creation(
                            slot,
                            castle_origin_x,
                            castle_baseline_y
                        );
                    }
                    else
                    {
                        app_logger_write("Unable to allocate polygon preview coordinates.");
                    }
                }
            }

            vswr_mode(vdi_handle, MD_REPLACE);
            vsl_color(vdi_handle, 1);
            vsl_type(vdi_handle, 7);

            if (!wind_get(
                handle,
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
        vs_clip_off(vdi_handle);
    }

    screen_update_end();
}

/**
 * Handles a mouse click in a document window's work area.
 *
 * @param x Mouse X coordinate in screen space.
 * @param y Mouse Y coordinate in screen space.
 * @return Non-zero if the click was handled by a document window.
 */
short document_window_handle_click(short x, short y)
{
    short index;
    short handle;
    short work_x;
    short work_y;
    short work_width;
    short work_height;

    document_window_handle_mouse_move(x, y);

    for (index = 0; index < MAX_DOCUMENT_WINDOWS; index++)
    {
        handle = window_handles[index];
        if (handle == 0)
        {
            continue;
        }

        if (wind_get(handle, WF_WORKXYWH, &work_x, &work_y, &work_width, &work_height))
        {
            if (x >= work_x && x < work_x + work_width
                && y >= work_y && y < work_y + work_height)
            {
                handle_object_click(index, x, y, work_x, work_y, work_width, work_height);
                return 1;
            }
        }
    }

    return 0;
}

/**
 * Finds the active managed document, preferring AES's top window.
 *
 * @param handle Receives the active AES window handle when found.
 * @return The matching document slot, or -1 if no document is active.
 */
static short find_active_document(short *handle)
{
    short top_handle;
    short unused_1;
    short unused_2;
    short unused_3;
    short slot;
    short i;
    char log_msg[64];

    app_logger_write("find_active_document called");

    slot = -1;
    if (wind_get(0, WF_TOP, &top_handle, &unused_1, &unused_2, &unused_3))
    {
        sprintf(log_msg, "Top handle: %d", top_handle);
        app_logger_write(log_msg);
        slot = find_window_slot(top_handle);
        sprintf(log_msg, "Slot from top: %d", slot);
        app_logger_write(log_msg);
    }
    if (slot < 0)
    {
        sprintf(log_msg, "Active doc handle: %d", active_document_handle);
        app_logger_write(log_msg);
        top_handle = active_document_handle;
        slot = find_window_slot(top_handle);
        sprintf(log_msg, "Slot from active: %d", slot);
        app_logger_write(log_msg);
    }
    /* If still not found, search for any open document window */
    if (slot < 0)
    {
        app_logger_write("Searching for any open document window");
        for (i = 0; i < MAX_DOCUMENT_WINDOWS; i++)
        {
            sprintf(log_msg, "Slot %d: handle=%d, has_doc=%d", i, window_handles[i], window_has_castle_document[i]);
            app_logger_write(log_msg);
            if (window_handles[i] != 0 && window_has_castle_document[i])
            {
                slot = i;
                sprintf(log_msg, "Found document at slot %d", slot);
                app_logger_write(log_msg);
                break;
            }
        }
    }
    if (slot >= 0)
    {
        *handle = window_handles[slot];
        sprintf(log_msg, "Returning slot %d with handle %d", slot, *handle);
        app_logger_write(log_msg);
    }
    else
    {
        app_logger_write("No document found, returning -1");
    }

    return slot;
}

/**
 * Checks if a window slot can be closed, prompting to save if needed.
 *
 * @param slot Window handle slot.
 * @return Non-zero if the window should be closed, zero if cancelled.
 */
static short confirm_close(short slot)
{
    short alert_result;

    if (!window_modified[slot])
    {
        return 1;
    }

    alert_result = app_alerts_show(APP_ALERT_UNSAVED_CHANGES);
    if (alert_result == 3/*Save*/)
    {
        short active_handle;
        short original_slot;

        active_handle = window_handles[slot];
        original_slot = find_active_document(&active_handle);
        if (original_slot == slot)
        {
            if (!document_window_save(0))
            {
                return 0;
            }
        }
        else
        {
            active_document_handle = active_handle;
            if (!document_window_save(0))
            {
                return 0;
            }
        }
    }
    else if (alert_result == 1/*Cancel*/)
    {
        return 0;
    }

    return 1;
}

/**
 * Closes and deletes a managed window.
 *
 * @param slot Window handle slot.
 */
static short close_window(short slot)
{
    short handle;

    handle = window_handles[slot];
    if (!screen_update_begin())
    {
        app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_CLOSE_FAILED);
        return 0;
    }
    if (!wind_close(handle))
    {
        screen_update_end();
        app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_CLOSE_FAILED);
        return 0;
    }
    if (!wind_delete(handle))
    {
        screen_update_end();
        app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_DELETE_FAILED);
        return 0;
    }
    screen_update_end();

    window_handles[slot] = 0;
    window_redraw_pending[slot] = 0;
    clear_document_history(slot);
    window_titles[slot][0] = '\0';
    window_file_names[slot][0] = '\0';
    if (active_document_handle == handle)
    {
        active_document_handle = 0;
    }
    castle_data_document_destroy(&window_documents[slot]);
    window_has_castle_document[slot] = 0;
    window_selected_castles[slot] = 0;
    window_has_file_path[slot] = 0;
    window_modified[slot] = 0;
    window_maximized[slot] = 0;
    window_selected_object_type[slot] = CASTLE_OBJECT_NONE;
    window_selected_object_index[slot] = 0;
    clear_polygon_creation(slot);
    window_edge_hover_index[slot] = -1;
    window_zoom_percent[slot] = 0;
    app_logger_write("Document window closed.");
    return 1;
}

/**
 * Creates a document window with a stable, per-window title.
 *
 * @param title Title for a new, untitled document.
 * @param file_name DAT basename for a castle document.
 * @param document Castle data to transfer to the window, or null for a new
 *                 document.
 * @return Non-zero if the window was created and opened successfully.
 */
static short create_document_window(
    const char *title,
    const char *file_name,
    CastleDataDocument *document
)
{
    short slot;
    short desktop_x;
    short desktop_y;
    short desktop_width;
    short desktop_height;
    short x;
    short y;
    short width;
    short height;
    short handle;
    size_t title_length;
    const char *window_title;

    slot = find_free_window_slot();
    if (slot < 0)
    {
        app_logger_write("Document window limit reached; request ignored.");
        return 0;
    }
    if (!open_virtual_workstation())
    {
        return 0;
    }
    window_title = title;
    if (document)
    {
        if (!file_name)
        {
            app_logger_write("Missing filename for castle document title.");
            app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_TITLE_MISSING);
            return 0;
        }
        window_file_names[slot][0] = '\0';
        title_length = 0;
        if (!append_title_text(
            window_file_names[slot],
            sizeof(window_file_names[slot]),
            &title_length,
            file_name
        )
            || !format_castle_title(
            slot,
            window_file_names[slot],
            document->castle_count > 0 ? 1 : 0,
            document->castle_count,
            window_titles[slot],
            sizeof(window_titles[slot])
        ))
        {
            app_logger_write("Unable to format the castle window title.");
            app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_TITLE_MISSING);
            return 0;
        }
        window_title = window_titles[slot];
    }
    else
    {
        window_file_names[slot][0] = '\0';
        title_length = 0;
        if (!title || !append_title_text(
            window_file_names[slot],
            sizeof(window_file_names[slot]),
            &title_length,
            title
        ))
        {
            app_logger_write("Unable to store the document window title.");
            app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_TITLE_MISSING);
            return 0;
        }
        if (!format_castle_title(
            slot,
            title,
            0,
            0,
            window_titles[slot],
            sizeof(window_titles[slot])
        ))
        {
            app_logger_write("Unable to format the castle window title.");
            app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_TITLE_MISSING);
            return 0;
        }
        window_title = window_titles[slot];
    }

    if (!wind_get(0, WF_WORKXYWH, &desktop_x, &desktop_y, &desktop_width, &desktop_height))
    {
        app_alerts_show(APP_ALERT_DESKTOP_SIZE_FAILED);
        return 0;
    }

    desktop_y += toolbar_get_height();
    desktop_height -= toolbar_get_height();
    desktop_width -= property_palette_get_width();
    if (desktop_height <= 0)
    {
        app_alerts_show(APP_ALERT_DESKTOP_SIZE_FAILED);
        return 0;
    }
    if (desktop_width <= 0)
    {
        app_alerts_show(APP_ALERT_DESKTOP_SIZE_FAILED);
        return 0;
    }

    width = desktop_width * 3 / 4;
    height = desktop_height * 3 / 4;
    x = desktop_x + (window_sequence % 5) * 20;
    y = desktop_y + (window_sequence % 5) * 20;
    window_sequence++;
    if (x + width > desktop_x + desktop_width)
    {
        x = desktop_x;
    }
    if (y + height > desktop_y + desktop_height)
    {
        y = desktop_y;
    }

    handle = wind_create(
        NAME | CLOSER | FULLER | MOVER | SIZER
            | UPARROW | DNARROW | VSLIDE
            | LFARROW | RTARROW | HSLIDE,
        desktop_x,
        desktop_y,
        desktop_width,
        desktop_height
    );
    if (handle <= 0)
    {
        app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_CREATE_FAILED);
        return 0;
    }

    if (!wind_set_str(handle, WF_NAME, window_title))
    {
        wind_delete(handle);
        app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_TITLE_FAILED);
        return 0;
    }
    if (!screen_update_begin())
    {
        wind_delete(handle);
        app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_OPEN_FAILED);
        return 0;
    }
    if (!wind_open(handle, x, y, width, height))
    {
        screen_update_end();
        wind_delete(handle);
        app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_OPEN_FAILED);
        return 0;
    }
    screen_update_end();

    window_handles[slot] = handle;
    active_document_handle = handle;
    window_scroll_x[slot] = 0;
    window_scroll_y[slot] = 0;
    window_zoom_percent[slot] = 100;
    if (document)
    {
        window_documents[slot] = *document;
        document->castles = 0;
        document->castle_count = 0;
        window_has_castle_document[slot] = 1;
        window_selected_castles[slot] = 0;
        window_has_file_path[slot] = 0;
        window_modified[slot] = 0;
    }
    else
    {
        window_has_castle_document[slot] = 0;
        window_selected_castles[slot] = 0;
        window_has_file_path[slot] = 0;
        window_modified[slot] = 0;
    }
    window_castle_revisions[slot]++;
    restore_bounds[slot].g_x = x;
    restore_bounds[slot].g_y = y;
    restore_bounds[slot].g_w = width;
    restore_bounds[slot].g_h = height;
    window_maximized[slot] = 0;
    window_selected_object_type[slot] = CASTLE_OBJECT_NONE;
    window_selected_object_index[slot] = 0;
    window_edge_hover_index[slot] = -1;
    update_castle_scroll_state(slot);
    if (!reset_document_history(slot))
    {
        app_logger_write("Unable to initialize document undo history.");
        app_alerts_show(APP_ALERT_DAT_MEMORY_EXHAUSTED);
    }
    app_logger_write("Document window created.");
    return 1;
}

/**
 * Creates and opens a new blank document window.
 *
 * @return Non-zero if the window was created and opened successfully.
 */
short document_window_create(void)
{
    const char *title;
    CastleDataDocument document;

    app_logger_write("Creating an untitled document window.");
    title = app_resources_get_string(MSG_DOC_UNTITLED);
    if (!title)
    {
        app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_TITLE_MISSING);
        return 0;
    }

    document.castles = 0;
    document.castle_count = 0;
    if (!castle_data_add_castle(&document))
    {
        app_logger_write("Failed to add empty castle to new document.");
        app_alerts_show(APP_ALERT_DAT_MEMORY_EXHAUSTED);
        return 0;
    }

    if (!create_document_window(title, title, &document))
    {
        castle_data_document_destroy(&document);
        return 0;
    }

    return 1;
}

/**
 * Parses a DAT file and opens its castle collection in a document window.
 *
 * @param path Full path to the selected file.
 * @return Non-zero if the document window was created successfully.
 */
short document_window_open_file(const char *path)
{
    CastleDataDocument document;
    CastleDataReadResult read_result;
    size_t error_token;
    const char *file_name;
    char log_message[96];
    short slot;

    if (!document_window_has_capacity())
    {
        app_logger_write("Document window limit reached; open request ignored.");
        return 0;
    }

    app_logger_write("Opening selected DAT file.");
    if (!path)
    {
        app_logger_write("Selected DAT file path is null.");
        app_alerts_show(APP_ALERT_SELECTED_PATH_INVALID);
        return 0;
    }

    document.castles = 0;
    document.castle_count = 0;
    error_token = 0;
    read_result = castle_data_read(path, &document, &error_token);
    if (read_result != CASTLE_DATA_READ_OK)
    {
        if (read_result == CASTLE_DATA_READ_FORMAT_ERROR)
        {
            sprintf(
                log_message,
                "Invalid castle data at numeric value %lu.",
                (unsigned long)error_token
            );
            app_logger_write(log_message);
            app_alerts_show(APP_ALERT_DAT_FORMAT_INVALID);
        }
        else if (read_result == CASTLE_DATA_READ_OUT_OF_MEMORY)
        {
            app_logger_write("Not enough memory to load castle data.");
            app_alerts_show(APP_ALERT_DAT_MEMORY_EXHAUSTED);
        }
        else
        {
            app_logger_write("Unable to read the selected castle data file.");
            app_alerts_show(APP_ALERT_SELECTED_FILE_OPEN_FAILED);
        }
        return 0;
    }

    sprintf(
        log_message,
        "Loaded %lu castles from the selected DAT file.",
        (unsigned long)document.castle_count
    );
    app_logger_write(log_message);
    file_name = strrchr(path, '\\');
    if (!file_name)
    {
        file_name = strrchr(path, '/');
    }
    file_name = file_name ? file_name + 1 : path;
    if (!create_document_window(0, file_name, &document))
    {
        castle_data_document_destroy(&document);
        return 0;
    }

    slot = find_window_slot(active_document_handle);
    if (slot >= 0)
    {
        window_has_file_path[slot] = 1;
    }

    return 1;
}

/**
 * Closes the topmost document window.
 *
 * @return Non-zero if a document window was closed.
 */
short document_window_close_top(void)
{
    short top_handle;
    short unused_1;
    short unused_2;
    short unused_3;
    short slot;

    if (!wind_get(
        0,
        WF_TOP,
        &top_handle,
        &unused_1,
        &unused_2,
        &unused_3
    ))
    {
        app_alerts_show(APP_ALERT_TOP_DOCUMENT_WINDOW_MISSING);
        return 0;
    }

    slot = find_window_slot(top_handle);
    if (slot < 0)
    {
        return 0;
    }

    if (!confirm_close(slot))
    {
        return 0;
    }

    return close_window(slot);
}

/**
 * Selects an adjacent castle in the active document and redraws its work area.
 *
 * @param direction Previous or next castle.
 * @return Non-zero if a different castle was selected.
 */
short document_window_navigate_castles(DocumentCastleNavigation direction)
{
    short active_handle;
    short work_x;
    short work_y;
    short work_width;
    short work_height;
    short slot;
    size_t selected_castle;
    GRECT redraw_area;

    if (direction != DOCUMENT_CASTLE_PREVIOUS
        && direction != DOCUMENT_CASTLE_NEXT)
    {
        app_logger_write("Invalid castle navigation direction.");
        return 0;
    }

    slot = find_active_document(&active_handle);
    if (slot < 0)
    {
        app_logger_write("Castle navigation ignored without an active document window.");
        return 0;
    }

    if (!window_has_castle_document[slot])
    {
        app_logger_write("Castle navigation ignored without an active DAT document.");
        return 0;
    }

    if (!wind_get(
        active_handle,
        WF_WORKXYWH,
        &work_x,
        &work_y,
        &work_width,
        &work_height
    ))
    {
        app_alerts_show(APP_ALERT_DESKTOP_SIZE_FAILED);
        return 0;
    }

    if (direction == DOCUMENT_CASTLE_PREVIOUS)
    {
        if (window_selected_castles[slot] == 0)
        {
            return 0;
        }
        selected_castle = window_selected_castles[slot] - 1;
    }
    else
    {
        if (window_selected_castles[slot] + 1
            >= window_documents[slot].castle_count)
        {
            return 0;
        }
        selected_castle = window_selected_castles[slot] + 1;
    }

    if (!format_castle_title(
        slot,
        window_file_names[slot],
        selected_castle + 1,
        window_documents[slot].castle_count,
        window_titles[slot],
        sizeof(window_titles[slot])
    ))
    {
        app_logger_write("Unable to format the castle window title.");
        app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_TITLE_MISSING);
        return 0;
    }
    if (!set_window_title(active_handle, window_titles[slot]))
    {
        app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_TITLE_FAILED);
        return 0;
    }

    window_selected_castles[slot] = selected_castle;
    clear_polygon_creation(slot);
    window_scroll_x[slot] = 0;
    window_scroll_y[slot] = 0;
    window_selected_object_type[slot] = CASTLE_OBJECT_NONE;
    window_selected_object_index[slot] = 0;
    update_castle_scroll_state(slot);
    redraw_area.g_x = work_x;
    redraw_area.g_y = work_y;
    redraw_area.g_w = work_width;
    redraw_area.g_h = work_height;
    redraw_window(active_handle, &redraw_area);
    app_logger_write(
        direction == DOCUMENT_CASTLE_PREVIOUS
            ? "Selected previous castle."
            : "Selected next castle."
    );
    return 1;
}

/**
 * Checks whether the active document has a castle adjacent in the given direction.
 *
 * @param direction Previous or next castle.
 * @return Non-zero if navigation in that direction is possible.
 */
short document_window_can_navigate_castles(DocumentCastleNavigation direction)
{
    short active_handle;
    short slot;

    if (direction != DOCUMENT_CASTLE_PREVIOUS
        && direction != DOCUMENT_CASTLE_NEXT)
    {
        return 0;
    }

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        return 0;
    }

    if (direction == DOCUMENT_CASTLE_PREVIOUS)
    {
        return window_selected_castles[slot] > 0;
    }

    return window_selected_castles[slot] + 1
        < window_documents[slot].castle_count;
}

/**
 * Checks whether the active document has a change available to undo.
 *
 * @return Non-zero if Undo is available.
 */
short document_window_can_undo(void)
{
    short active_handle;
    short slot;

    slot = find_active_document(&active_handle);
    return slot >= 0 && window_undo_history[slot] != 0;
}

/**
 * Checks whether the active document has a change available to redo.
 *
 * @return Non-zero if Redo is available.
 */
short document_window_can_redo(void)
{
    short active_handle;
    short slot;

    slot = find_active_document(&active_handle);
    return slot >= 0 && window_redo_history[slot] != 0;
}

/**
 * Restores the newest undo or redo state for a document window.
 *
 * @param slot Document-window slot.
 * @param redo Non-zero to restore the redo stack; zero to restore undo.
 * @return Non-zero if a snapshot was restored.
 */
static short restore_document_history(short slot, short redo)
{
    DocumentHistoryEntry **source_history;
    DocumentHistoryEntry **destination_history;
    DocumentHistoryEntry *target;
    DocumentHistoryEntry *inverse;
    DocumentHistoryEntry new_baseline;
    CastleDataDocument *destination_document;
    CastleDataCastle *castle;
    CastleDataProblem *preserved_analysis_problems;
    size_t preserved_analysis_problem_count;

    preserved_analysis_problems = 0;
    preserved_analysis_problem_count = 0;
    source_history = redo
        ? &window_redo_history[slot]
        : &window_undo_history[slot];
    destination_history = redo
        ? &window_undo_history[slot]
        : &window_redo_history[slot];
    target = *source_history;
    if (!target)
    {
        return 0;
    }

    inverse = (DocumentHistoryEntry *)malloc(sizeof(DocumentHistoryEntry));
    if (!inverse
        || !clone_castle_document(
            &target->document,
            &new_baseline.document
        ))
    {
        free(inverse);
        app_logger_write("Unable to allocate document history restoration.");
        app_alerts_show(APP_ALERT_DAT_MEMORY_EXHAUSTED);
        return 0;
    }

    destination_document = &window_documents[slot];
    inverse->document = *destination_document;
    inverse->selected_castle = window_selected_castles[slot];
    inverse->next = *destination_history;
    *destination_history = inverse;
    if (inverse->selected_castle < inverse->document.castle_count)
    {
        castle = &inverse->document.castles[inverse->selected_castle];
        preserved_analysis_problems = castle->analysis_problems;
        preserved_analysis_problem_count = castle->analysis_problem_count;
        castle->analysis_current = 0;
        castle->analysis_problems = 0;
        castle->analysis_problem_count = 0;
    }

    new_baseline.selected_castle = target->selected_castle;
    new_baseline.next = 0;
    castle_data_document_destroy(&window_history_baselines[slot].document);
    window_history_baselines[slot] = new_baseline;

    *destination_document = target->document;
    target->document.castles = 0;
    target->document.castle_count = 0;
    window_castle_revisions[slot]++;
    *source_history = target->next;
    free(target);

    window_selected_castles[slot] = new_baseline.selected_castle;
    if (window_selected_castles[slot]
        >= window_documents[slot].castle_count)
    {
        window_selected_castles[slot] =
            window_documents[slot].castle_count > 0
                ? window_documents[slot].castle_count - 1
                : 0;
    }
    if (window_documents[slot].castle_count > 0)
    {
        castle = &window_documents[slot].castles[
            window_selected_castles[slot]
        ];
        free(castle->analysis_problems);
        castle->analysis_problems = preserved_analysis_problems;
        castle->analysis_problem_count = preserved_analysis_problem_count;
        castle->analysis_current = 0;
    }
    else
    {
        free(preserved_analysis_problems);
    }
    window_scroll_x[slot] = 0;
    window_scroll_y[slot] = 0;
    window_selected_object_type[slot] = CASTLE_OBJECT_NONE;
    window_selected_object_index[slot] = 0;
    window_edge_hover_index[slot] = -1;
    clear_polygon_creation_for_history(slot);
    window_modified[slot] = 1;
    update_castle_scroll_state(slot);
    refresh_modified_window_title(slot);
    window_redraw_pending[slot] = 1;
    app_logger_write(redo ? "Redid document change." : "Undid document change.");
    return 1;
}

/**
 * Restores the active document's previous content snapshot.
 *
 * @return Non-zero if a snapshot was restored.
 */
short document_window_undo(void)
{
    short active_handle;
    short slot;

    slot = find_active_document(&active_handle);
    if (slot < 0)
    {
        return 0;
    }
    return restore_document_history(slot, 0);
}

/**
 * Restores the active document's next content snapshot.
 *
 * @return Non-zero if a snapshot was restored.
 */
short document_window_redo(void)
{
    short active_handle;
    short slot;

    slot = find_active_document(&active_handle);
    if (slot < 0)
    {
        return 0;
    }
    return restore_document_history(slot, 1);
}

/**
 * Draws restored documents after the event loop has updated menus and palette.
 */
void document_window_flush_pending_redraws(void)
{
    short slot;

    for (slot = 0; slot < MAX_DOCUMENT_WINDOWS; slot++)
    {
        if (window_redraw_pending[slot] && window_handles[slot] != 0)
        {
            if (redraw_document_work_area(slot))
            {
                window_redraw_pending[slot] = 0;
            }
            else
            {
                app_logger_write(
                    "Unable to redraw document after undo or redo."
                );
            }
        }
    }
}

/**
 * Checks whether at least one document window is open.
 *
 * @return Non-zero if a document window is open.
 */
short document_window_has_open_windows(void)
{
    short index;

    for (index = 0; index < MAX_DOCUMENT_WINDOWS; index++)
    {
        if (window_handles[index] != 0)
        {
            return 1;
        }
    }

    return 0;
}

/**
 * Checks whether another document window can be opened.
 *
 * @return Non-zero if at least one document-window slot is available.
 */
short document_window_has_capacity(void)
{
    return find_free_window_slot() >= 0;
}

/**
 * Checks whether the active document has at least one castle.
 *
 * @return Non-zero if the active document window has a castle.
 */
short document_window_has_castle(void)
{
    short active_handle;
    short slot;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        return 0;
    }

    return window_documents[slot].castle_count > 0;
}

/**
 * Calculates the maximum resource quantity that fits in a storage area.
 *
 * @param storage Storage-area dimensions.
 * @param unit_width Width of one resource slot.
 * @param unit_height Height of one resource slot.
 * @param value_per_slot Resource quantity represented by one slot.
 * @return The capacity, saturated at INT_MAX.
 */
static int resource_storage_capacity(
    const CastleDataSize *storage,
    int unit_width,
    int unit_height,
    int value_per_slot
)
{
    long long slots;

    if (storage->width <= 0 || storage->height <= 0)
    {
        return 0;
    }

    slots = (long long)(storage->width / unit_width)
        * (storage->height / unit_height);
    if (slots > INT_MAX / value_per_slot)
    {
        return INT_MAX;
    }

    return (int)(slots * value_per_slot);
}

/**
 * Reads the starting resource values of the active castle.
 *
 * @param money Receives the starting money.
 * @param powder Receives the starting powder.
 * @param cannonballs Receives the starting cannonballs.
 * @param people Receives the starting people.
 * @return Non-zero if an active castle was available.
 */
short document_window_get_resources(
    int *money,
    int *powder,
    int *cannonballs,
    int *people
)
{
    short active_handle;
    short slot;
    const CastleDataCastle *castle;

    if (!money || !powder || !cannonballs || !people)
    {
        app_logger_write("Resource query received a null output pointer.");
        return 0;
    }

    *money = 0;
    *powder = 0;
    *cannonballs = 0;
    *people = 0;
    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    *money = castle->resources.money;
    *powder = castle->resources.powder;
    *cannonballs = castle->resources.cannonballs;
    *people = castle->resources.people;
    return 1;
}

/**
 * Returns the maximum values for the active castle's storage-backed resources.
 *
 * @param money_max Receives the maximum money capacity.
 * @param powder_max Receives the maximum powder capacity.
 * @param cannonballs_max Receives the maximum cannonball capacity.
 * @param people_max Receives the maximum people value (always INT_MAX).
 * @return Non-zero if an active castle was available.
 */
short document_window_get_resource_maximums(
    int *money_max,
    int *powder_max,
    int *cannonballs_max,
    int *people_max
)
{
    short active_handle;
    short slot;
    const CastleDataCastle *castle;

    if (!money_max || !powder_max || !cannonballs_max || !people_max)
    {
        app_logger_write("Resource maximum query received a null output pointer.");
        return 0;
    }

    *money_max = 0;
    *powder_max = 0;
    *cannonballs_max = 0;
    *people_max = 0;
    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    *money_max = resource_storage_capacity(
        &castle->money_storage,
        RESOURCE_MONEY_UNIT_WIDTH,
        RESOURCE_MONEY_UNIT_HEIGHT,
        RESOURCE_MONEY_PER_UNIT
    );
    *powder_max = resource_storage_capacity(
        &castle->powder_storage,
        RESOURCE_POWDER_UNIT_WIDTH,
        RESOURCE_POWDER_UNIT_HEIGHT,
        RESOURCE_POWDER_PER_UNIT
    );
    *cannonballs_max = resource_storage_capacity(
        &castle->cannonball_storage,
        RESOURCE_BALL_UNIT_WIDTH,
        RESOURCE_BALL_UNIT_HEIGHT,
        RESOURCE_BALLS_PER_UNIT
    );
    *people_max = INT_MAX;
    return 1;
}

/**
 * Returns the active document's selected castle for read-only inspection.
 *
 * @return Active castle, or null when no castle is selected.
 */
const CastleDataCastle *document_window_get_active_castle(void)
{
    short active_handle;
    short slot;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    return &window_documents[slot].castles[window_selected_castles[slot]];
}

/**
 * Analyzes the active castle and stores findings on that castle.
 *
 * @return Non-zero if analysis completed successfully.
 */
short document_window_analyze_active_castle(void)
{
    CastleDataCastle *castle;
    CastleProblemList problems = { 0, 0, 0 };
    short active_handle;
    short slot;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    if (castle->analysis_current)
    {
        return 1;
    }
    if (!castle_validator_validate(castle, &problems))
    {
        app_logger_write("Unable to allocate castle validation findings.");
        app_alerts_show(APP_ALERT_DAT_MEMORY_EXHAUSTED);
        castle_validator_destroy(&problems);
        return 0;
    }

    free(castle->analysis_problems);
    castle->analysis_problems = problems.items;
    castle->analysis_problem_count = problems.count;
    castle->analysis_current = 1;
    return 1;
}

/**
 * Checks whether any castle in the active document needs analysis.
 *
 * @return Non-zero if at least one castle has stale analysis.
 */
short document_window_has_stale_analysis(void)
{
    short active_handle;
    short slot;
    size_t castle_index;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    for (castle_index = 0; castle_index < window_documents[slot].castle_count;
         castle_index++)
    {
        if (!window_documents[slot].castles[castle_index].analysis_current)
        {
            return 1;
        }
    }
    return 0;
}

/**
 * Analyzes all castles in the active document that have stale analysis.
 *
 * @return Non-zero if all analyses completed successfully.
 */
short document_window_analyze_all_stale_castles(void)
{
    short active_handle;
    short slot;
    size_t castle_index;
    CastleDataCastle *castle;
    CastleProblemList problems = { 0, 0, 0 };
    short success;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    graf_mouse(BUSY_BEE, 0);
    success = 1;
    for (castle_index = 0; castle_index < window_documents[slot].castle_count;
         castle_index++)
    {
        castle = &window_documents[slot].castles[castle_index];
        if (castle->analysis_current)
        {
            continue;
        }
        problems.count = 0;
        problems.items = 0;
        problems.capacity = 0;
        if (!castle_validator_validate(castle, &problems))
        {
            app_logger_write("Unable to allocate castle validation findings.");
            graf_mouse(ARROW, 0);
            app_alerts_show(APP_ALERT_DAT_MEMORY_EXHAUSTED);
            graf_mouse(BUSY_BEE, 0);
            castle_validator_destroy(&problems);
            success = 0;
            continue;
        }

        free(castle->analysis_problems);
        castle->analysis_problems = problems.items;
        castle->analysis_problem_count = problems.count;
        castle->analysis_current = 1;
    }
    graf_mouse(ARROW, 0);
    return success;
}

/**
 * Checks whether any castle in the active document has validation problems.
 *
 * @return Non-zero if at least one castle has problems.
 */
short document_window_has_problems(void)
{
    short active_handle;
    short slot;
    size_t castle_index;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    for (castle_index = 0; castle_index < window_documents[slot].castle_count;
         castle_index++)
    {
        if (window_documents[slot].castles[castle_index].analysis_problem_count > 0)
        {
            return 1;
        }
    }
    return 0;
}

/**
 * Returns the active document's castle-content revision.
 *
 * @return Revision that changes after edits or history restoration.
 */
unsigned long document_window_get_active_castle_revision(void)
{
    short active_handle;
    short slot;

    slot = find_active_document(&active_handle);
    return slot < 0 ? 0 : window_castle_revisions[slot];
}

/**
 * Increments or decrements one active-castle resource value by one.
 *
 * @param resource Resource value to change.
 * @param increase Non-zero to increment; zero to decrement.
 * @return Non-zero if the resource value changed.
 */
short document_window_adjust_resource(
    DocumentResourceKind resource,
    short increase
)
{
    short active_handle;
    short slot;
    CastleDataCastle *castle;
    int *value;
    int maximum;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    switch (resource)
    {
        case DOCUMENT_RESOURCE_MONEY:
            value = &castle->resources.money;
            maximum = resource_storage_capacity(
                &castle->money_storage,
                RESOURCE_MONEY_UNIT_WIDTH,
                RESOURCE_MONEY_UNIT_HEIGHT,
                RESOURCE_MONEY_PER_UNIT
            );
            break;
        case DOCUMENT_RESOURCE_POWDER:
            value = &castle->resources.powder;
            maximum = resource_storage_capacity(
                &castle->powder_storage,
                RESOURCE_POWDER_UNIT_WIDTH,
                RESOURCE_POWDER_UNIT_HEIGHT,
                RESOURCE_POWDER_PER_UNIT
            );
            break;
        case DOCUMENT_RESOURCE_CANNONBALLS:
            value = &castle->resources.cannonballs;
            maximum = resource_storage_capacity(
                &castle->cannonball_storage,
                RESOURCE_BALL_UNIT_WIDTH,
                RESOURCE_BALL_UNIT_HEIGHT,
                RESOURCE_BALLS_PER_UNIT
            );
            break;
        case DOCUMENT_RESOURCE_PEOPLE:
            value = &castle->resources.people;
            maximum = INT_MAX;
            break;
        default:
            app_logger_write("Invalid resource requested from property palette.");
            return 0;
    }

    if (increase)
    {
        if (*value < 0 || *value >= maximum)
        {
            return 0;
        }
        (*value)++;
    }
    else
    {
        if (*value <= 0)
        {
            return 0;
        }
        (*value)--;
    }

    record_document_change(slot);
    refresh_modified_window_title(slot);
    property_palette_refresh();
    if (resource != DOCUMENT_RESOURCE_PEOPLE
        && !redraw_resource_area(slot, resource))
    {
        app_logger_write("Unable to redraw resource storage after changing its value.");
    }
    return 1;
}

/**
 * Sets one active-castle resource value, redrawing its storage when needed.
 *
 * @param resource Resource value to change.
 * @param value New resource value.
 * @return Non-zero if the value was valid and applied.
 */
short document_window_set_resource(
    DocumentResourceKind resource,
    int value
)
{
    short active_handle;
    short slot;
    CastleDataCastle *castle;
    int *current_value;
    int maximum;

    if (value < 0)
    {
        return 0;
    }

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    switch (resource)
    {
        case DOCUMENT_RESOURCE_MONEY:
            current_value = &castle->resources.money;
            maximum = resource_storage_capacity(
                &castle->money_storage,
                RESOURCE_MONEY_UNIT_WIDTH,
                RESOURCE_MONEY_UNIT_HEIGHT,
                RESOURCE_MONEY_PER_UNIT
            );
            break;
        case DOCUMENT_RESOURCE_POWDER:
            current_value = &castle->resources.powder;
            maximum = resource_storage_capacity(
                &castle->powder_storage,
                RESOURCE_POWDER_UNIT_WIDTH,
                RESOURCE_POWDER_UNIT_HEIGHT,
                RESOURCE_POWDER_PER_UNIT
            );
            break;
        case DOCUMENT_RESOURCE_CANNONBALLS:
            current_value = &castle->resources.cannonballs;
            maximum = resource_storage_capacity(
                &castle->cannonball_storage,
                RESOURCE_BALL_UNIT_WIDTH,
                RESOURCE_BALL_UNIT_HEIGHT,
                RESOURCE_BALLS_PER_UNIT
            );
            break;
        case DOCUMENT_RESOURCE_PEOPLE:
            current_value = &castle->resources.people;
            maximum = INT_MAX;
            break;
        default:
            app_logger_write("Invalid resource requested from property palette.");
            return 0;
    }

    if (value > maximum)
    {
        return 0;
    }
    if (*current_value == value)
    {
        return 1;
    }

    *current_value = value;
    record_document_change(slot);
    refresh_modified_window_title(slot);
    property_palette_refresh();
    if (resource != DOCUMENT_RESOURCE_PEOPLE
        && !redraw_resource_area(slot, resource))
    {
        app_logger_write("Unable to redraw resource storage after setting its value.");
    }
    return 1;
}

/**
 * Checks whether the active castle has a throne.
 *
 * @return Non-zero if the active castle has a throne set.
 */
short document_window_has_throne(void)
{
    short active_handle;
    short slot;
    const CastleDataCastle *castle;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        return 0;
    }

    if (window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    return castle_data_is_point_set(&castle->throne);
}

/**
 * Checks whether the active castle has a wind vane.
 *
 * @return Non-zero if the active castle has a wind vane set.
 */
short document_window_has_wind_vane(void)
{
    short active_handle;
    short slot;
    const CastleDataCastle *castle;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        return 0;
    }

    if (window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    return castle_data_is_point_set(&castle->wind_vane);
}

/**
 * Checks whether the active castle has money storage.
 *
 * @return Non-zero if the active castle has money storage set.
 */
short document_window_has_money(void)
{
    short active_handle;
    short slot;
    const CastleDataCastle *castle;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        return 0;
    }

    if (window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    return castle_data_is_point_set(&castle->money);
}

/**
 * Checks whether the active castle has powder storage.
 *
 * @return Non-zero if the active castle has powder storage set.
 */
short document_window_has_powder(void)
{
    short active_handle;
    short slot;
    const CastleDataCastle *castle;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        return 0;
    }

    if (window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    return castle_data_is_point_set(&castle->powder);
}

/**
 * Checks whether the active castle has cannonball storage.
 *
 * @return Non-zero if the active castle has cannonball storage set.
 */
short document_window_has_cannonballs(void)
{
    short active_handle;
    short slot;
    const CastleDataCastle *castle;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        return 0;
    }

    if (window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    return castle_data_is_point_set(&castle->cannonballs);
}

/**
 * Adds money storage to the active castle at position (0, 0) with resource unit size.
 *
 * @return Non-zero if the money storage was added successfully.
 */
short document_window_add_money_storage(void)
{
    short active_handle;
    short slot;
    CastleDataCastle *castle;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        return 0;
    }

    if (window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];

    /* Only add if money storage is not already set */
    if (castle_data_is_point_set(&castle->money))
    {
        return 0;
    }

    /* Set money at position (0, 0) with resource unit size */
    castle->money.x = 0;
    castle->money.y = 0;
    castle->money_storage.width = RESOURCE_MONEY_UNIT_WIDTH;
    castle->money_storage.height = RESOURCE_MONEY_UNIT_HEIGHT;
    update_castle_scroll_state(slot);

    /* Mark document as modified */
    record_document_change(slot);

    /* Update window title to show modification */
    {
        char title_buffer[CASTLE_TITLE_BUFFER_SIZE];
        format_castle_title(
            slot,
            window_file_names[slot],
            window_selected_castles[slot] + 1,
            window_documents[slot].castle_count,
            title_buffer,
            CASTLE_TITLE_BUFFER_SIZE
        );
        set_window_title(window_handles[slot], title_buffer);
    }

    /* Redraw the window */
    {
        short work_x;
        short work_y;
        short work_width;
        short work_height;
        GRECT redraw_area;

        if (wind_get(window_handles[slot], WF_WORKXYWH, &work_x, &work_y, &work_width, &work_height))
        {
            redraw_area.g_x = work_x;
            redraw_area.g_y = work_y;
            redraw_area.g_w = work_width;
            redraw_area.g_h = work_height;
            redraw_window(window_handles[slot], &redraw_area);
        }
    }

    return 1;
}

/**
 * Adds powder storage to the active castle at position (0, 0) with resource unit size.
 *
 * @return Non-zero if the powder storage was added successfully.
 */
short document_window_add_powder_storage(void)
{
    short active_handle;
    short slot;
    CastleDataCastle *castle;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        return 0;
    }

    if (window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];

    /* Only add if powder storage is not already set */
    if (castle_data_is_point_set(&castle->powder))
    {
        return 0;
    }

    /* Set powder at position (0, 0) with resource unit size */
    castle->powder.x = 0;
    castle->powder.y = 0;
    castle->powder_storage.width = RESOURCE_POWDER_UNIT_WIDTH;
    castle->powder_storage.height = RESOURCE_POWDER_UNIT_HEIGHT;
    update_castle_scroll_state(slot);

    /* Mark document as modified */
    record_document_change(slot);

    /* Update window title to show modification */
    {
        char title_buffer[CASTLE_TITLE_BUFFER_SIZE];
        format_castle_title(
            slot,
            window_file_names[slot],
            window_selected_castles[slot] + 1,
            window_documents[slot].castle_count,
            title_buffer,
            CASTLE_TITLE_BUFFER_SIZE
        );
        set_window_title(window_handles[slot], title_buffer);
    }

    /* Redraw the window */
    {
        short work_x;
        short work_y;
        short work_width;
        short work_height;
        GRECT redraw_area;

        if (wind_get(window_handles[slot], WF_WORKXYWH, &work_x, &work_y, &work_width, &work_height))
        {
            redraw_area.g_x = work_x;
            redraw_area.g_y = work_y;
            redraw_area.g_w = work_width;
            redraw_area.g_h = work_height;
            redraw_window(window_handles[slot], &redraw_area);
        }
    }

    return 1;
}

/**
 * Adds cannonball storage to the active castle at position (0, 0) with resource unit size.
 *
 * @return Non-zero if the cannonball storage was added successfully.
 */
short document_window_add_cannonball_storage(void)
{
    short active_handle;
    short slot;
    CastleDataCastle *castle;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        return 0;
    }

    if (window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];

    /* Only add if cannonball storage is not already set */
    if (castle_data_is_point_set(&castle->cannonballs))
    {
        return 0;
    }

    /* Set cannonballs at position (0, 0) with resource unit size */
    castle->cannonballs.x = 0;
    castle->cannonballs.y = 0;
    castle->cannonball_storage.width = RESOURCE_BALL_UNIT_WIDTH;
    castle->cannonball_storage.height = RESOURCE_BALL_UNIT_HEIGHT;
    update_castle_scroll_state(slot);

    /* Mark document as modified */
    record_document_change(slot);

    /* Update window title to show modification */
    {
        char title_buffer[CASTLE_TITLE_BUFFER_SIZE];
        format_castle_title(
            slot,
            window_file_names[slot],
            window_selected_castles[slot] + 1,
            window_documents[slot].castle_count,
            title_buffer,
            CASTLE_TITLE_BUFFER_SIZE
        );
        set_window_title(window_handles[slot], title_buffer);
    }

    /* Redraw the window */
    {
        short work_x;
        short work_y;
        short work_width;
        short work_height;
        GRECT redraw_area;

        if (wind_get(window_handles[slot], WF_WORKXYWH, &work_x, &work_y, &work_width, &work_height))
        {
            redraw_area.g_x = work_x;
            redraw_area.g_y = work_y;
            redraw_area.g_w = work_width;
            redraw_area.g_h = work_height;
            redraw_window(window_handles[slot], &redraw_area);
        }
    }

    return 1;
}

/**
 * Returns the cannon count of the active castle.
 *
 * @return The cannon count, or zero if no castle is active.
 */
size_t document_window_get_cannon_count(void)
{
    short active_handle;
    short slot;
    const CastleDataCastle *castle;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        return 0;
    }

    if (window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    return castle->cannon_count;
}

/**
 * Adds a throne to the active castle at position (0, 0).
 *
 * @return Non-zero if the throne was added successfully.
 */
short document_window_add_throne(void)
{
    short active_handle;
    short slot;
    CastleDataCastle *castle;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        return 0;
    }

    if (window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];

    /* Only add if throne is not already set */
    if (castle_data_is_point_set(&castle->throne))
    {
        return 0;
    }

    /* Set throne at position (0, 0) */
    castle->throne.x = 0;
    castle->throne.y = 0;
    update_castle_scroll_state(slot);

    /* Mark document as modified */
    record_document_change(slot);

    /* Update window title to show modification */
    {
        char title_buffer[CASTLE_TITLE_BUFFER_SIZE];
        format_castle_title(
            slot,
            window_file_names[slot],
            window_selected_castles[slot] + 1,
            window_documents[slot].castle_count,
            title_buffer,
            CASTLE_TITLE_BUFFER_SIZE
        );
        set_window_title(window_handles[slot], title_buffer);
    }

    /* Redraw the window */
    {
        short work_x;
        short work_y;
        short work_width;
        short work_height;
        GRECT redraw_area;

        if (wind_get(window_handles[slot], WF_WORKXYWH, &work_x, &work_y, &work_width, &work_height))
        {
            redraw_area.g_x = work_x;
            redraw_area.g_y = work_y;
            redraw_area.g_w = work_width;
            redraw_area.g_h = work_height;
            redraw_window(window_handles[slot], &redraw_area);
        }
    }

    return 1;
}

/**
 * Adds a wind vane to the active castle at position (0, 0).
 *
 * @return Non-zero if the wind vane was added successfully.
 */
short document_window_add_wind_vane(void)
{
    short active_handle;
    short slot;
    CastleDataCastle *castle;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        return 0;
    }

    if (window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];

    /* Only add if wind vane is not already set */
    if (castle_data_is_point_set(&castle->wind_vane))
    {
        return 0;
    }

    /* Set wind vane at position (0, 0) */
    castle->wind_vane.x = 0;
    castle->wind_vane.y = 0;
    update_castle_scroll_state(slot);

    /* Mark document as modified */
    record_document_change(slot);

    /* Update window title to show modification */
    {
        char title_buffer[CASTLE_TITLE_BUFFER_SIZE];
        format_castle_title(
            slot,
            window_file_names[slot],
            window_selected_castles[slot] + 1,
            window_documents[slot].castle_count,
            title_buffer,
            CASTLE_TITLE_BUFFER_SIZE
        );
        set_window_title(window_handles[slot], title_buffer);
    }

    /* Redraw the window */
    {
        short work_x;
        short work_y;
        short work_width;
        short work_height;
        GRECT redraw_area;

        if (wind_get(window_handles[slot], WF_WORKXYWH, &work_x, &work_y, &work_width, &work_height))
        {
            redraw_area.g_x = work_x;
            redraw_area.g_y = work_y;
            redraw_area.g_w = work_width;
            redraw_area.g_h = work_height;
            redraw_window(window_handles[slot], &redraw_area);
        }
    }

    return 1;
}

/**
 * Adds a cannon to the active castle at position (0, 0).
 *
 * @return Non-zero if the cannon was added successfully.
 */
short document_window_add_cannon(void)
{
    short active_handle;
    short slot;
    CastleDataCastle *castle;
    size_t index;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        return 0;
    }

    if (window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];

    /* Check if cannon limit has been reached */
    if (castle->cannon_count >= CASTLE_DATA_CANNON_POSITION_COUNT)
    {
        return 0;
    }

    /* Find the first unset cannon position */
    for (index = 0; index < CASTLE_DATA_CANNON_POSITION_COUNT; index++)
    {
        if (!castle_data_is_point_set(&castle->cannons[index]))
        {
            /* Set cannon at position (0, 0) */
            castle->cannons[index].x = 0;
            castle->cannons[index].y = 0;
            castle->cannon_count++;
            update_castle_scroll_state(slot);

            /* Mark document as modified */
            record_document_change(slot);

            /* Update window title to show modification */
            {
                char title_buffer[CASTLE_TITLE_BUFFER_SIZE];
                format_castle_title(
                    slot,
                    window_file_names[slot],
                    window_selected_castles[slot] + 1,
                    window_documents[slot].castle_count,
                    title_buffer,
                    CASTLE_TITLE_BUFFER_SIZE
                );
                set_window_title(window_handles[slot], title_buffer);
            }

            /* Redraw the window */
            {
                short work_x;
                short work_y;
                short work_width;
                short work_height;
                GRECT redraw_area;

                if (wind_get(window_handles[slot], WF_WORKXYWH, &work_x, &work_y, &work_width, &work_height))
                {
                    redraw_area.g_x = work_x;
                    redraw_area.g_y = work_y;
                    redraw_area.g_w = work_width;
                    redraw_area.g_h = work_height;
                    redraw_window(window_handles[slot], &redraw_area);
                }
            }

            return 1;
        }
    }

    return 0;
}

/**
 * Starts interactive polygon creation in the active castle.
 *
 * @param polygon_type Wall or roof object type.
 * @return Non-zero if creation was started.
 */
static short start_polygon_creation(short polygon_type)
{
    short active_handle;
    short slot;

    slot = find_active_document(&active_handle);
    if (slot < 0
        || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        app_logger_write("Polygon creation ignored without an active castle.");
        return 0;
    }

    clear_polygon_creation(slot);
    window_polygon_creation_type[slot] = polygon_type;
    window_selected_object_type[slot] = CASTLE_OBJECT_NONE;
    window_selected_object_index[slot] = 0;
    window_drag_vertex_index[slot] = -1;
    window_edge_hover_index[slot] = -1;
    graf_mouse(THIN_CROSS, NULL);
    if (!redraw_document_work_area(slot))
    {
        app_logger_write("Unable to redraw canvas after starting polygon creation.");
    }
    app_logger_write(
        polygon_type == CASTLE_OBJECT_ROOF
            ? "Started roof polygon creation."
            : "Started wall polygon creation."
    );
    return 1;
}

/**
 * Starts creating a wall polygon in the active castle.
 *
 * @return Non-zero if polygon creation was started.
 */
short document_window_start_wall_creation(void)
{
    return start_polygon_creation(CASTLE_OBJECT_WALL);
}

/**
 * Starts creating a roof polygon in the active castle.
 *
 * @return Non-zero if polygon creation was started.
 */
short document_window_start_roof_creation(void)
{
    return start_polygon_creation(CASTLE_OBJECT_ROOF);
}

/**
 * Handles Enter and Escape while a polygon is being created.
 *
 * @param key GEM keyboard code returned by evnt_multi().
 * @return Non-zero if the key completed or cancelled polygon creation.
 */
short document_window_handle_key(short key)
{
    short active_handle;
    short slot;
    short ascii_code;
    short index;

    for (index = 0; index < MAX_DOCUMENT_WINDOWS; index++)
    {
        if (window_polygon_creation_type[index] != CASTLE_OBJECT_NONE)
        {
            break;
        }
    }
    if (index == MAX_DOCUMENT_WINDOWS)
    {
        return 0;
    }
    slot = find_active_document(&active_handle);
    if (slot < 0
        || window_polygon_creation_type[slot] == CASTLE_OBJECT_NONE)
    {
        return 0;
    }

    ascii_code = (short)((unsigned short)key & 0x00ff);
    if (ascii_code == ASCII_ENTER)
    {
        return commit_polygon_creation(slot);
    }
    if (ascii_code == ASCII_ESCAPE)
    {
        clear_polygon_creation(slot);
        graf_mouse(ARROW, NULL);
        if (!redraw_document_work_area(slot))
        {
            app_logger_write("Unable to redraw canvas after cancelling polygon creation.");
        }
        app_logger_write("Polygon creation cancelled.");
        return 1;
    }
    return 0;
}

/**
 * Checks whether the active document has unsaved changes.
 *
 * @return Non-zero if the active document has been modified.
 */
short document_window_is_modified(void)
{
    short active_handle;
    short slot;

    slot = find_active_document(&active_handle);
    if (slot < 0)
    {
        return 0;
    }

    return window_modified[slot];
}

/**
 * Checks whether any document has unsaved changes.
 *
 * @return Non-zero if any document has been modified.
 */
short document_window_has_unsaved_changes(void)
{
    short index;

    for (index = 0; index < MAX_DOCUMENT_WINDOWS; index++)
    {
        if (window_handles[index] != 0 && window_modified[index])
        {
            return 1;
        }
    }

    return 0;
}

/**
 * Checks whether the active document has a selected object.
 *
 * @return Non-zero if an object is selected in the active document.
 */
short document_window_has_selected_object(void)
{
    short active_handle;
    short slot;

    slot = find_active_document(&active_handle);
    if (slot < 0)
    {
        return 0;
    }

    return window_selected_object_type[slot] != CASTLE_OBJECT_NONE;
}

/**
 * Removes the currently selected object from the active document.
 *
 * @return Non-zero if an object was removed successfully.
 */
short document_window_remove_selected_object(void)
{
    short active_handle;
    short slot;
    CastleDataCastle *castle;
    GRECT redraw_area;
    size_t index;
    size_t drawing_index;
    short removed;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        app_logger_write("Object removal ignored without an active DAT document.");
        return 0;
    }

    if (window_documents[slot].castle_count == 0)
    {
        app_logger_write("Object removal ignored: document has no castles.");
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    removed = 0;

    switch (window_selected_object_type[slot])
    {
        case CASTLE_OBJECT_THRONE:
            castle->throne.x = CASTLE_DATA_UNSET_COORDINATE;
            castle->throne.y = CASTLE_DATA_UNSET_COORDINATE;
            removed = 1;
            break;

        case CASTLE_OBJECT_CANNON:
            index = window_selected_object_index[slot];
            if (index < castle->cannon_count)
            {
                /* Shift subsequent cannons forward */
                for (size_t i = index; i < castle->cannon_count - 1; i++)
                {
                    castle->cannons[i] = castle->cannons[i + 1];
                }
                /* Initialize freed position */
                castle->cannons[castle->cannon_count - 1].x = CASTLE_DATA_UNSET_COORDINATE;
                castle->cannons[castle->cannon_count - 1].y = CASTLE_DATA_UNSET_COORDINATE;
                castle->cannon_count--;
                removed = 1;
            }
            break;

        case CASTLE_OBJECT_WIND_VANE:
            castle->wind_vane.x = CASTLE_DATA_UNSET_COORDINATE;
            castle->wind_vane.y = CASTLE_DATA_UNSET_COORDINATE;
            removed = 1;
            break;

        case CASTLE_OBJECT_MONEY:
            castle->money.x = CASTLE_DATA_UNSET_COORDINATE;
            castle->money.y = CASTLE_DATA_UNSET_COORDINATE;
            removed = 1;
            break;

        case CASTLE_OBJECT_POWDER:
            castle->powder.x = CASTLE_DATA_UNSET_COORDINATE;
            castle->powder.y = CASTLE_DATA_UNSET_COORDINATE;
            removed = 1;
            break;

        case CASTLE_OBJECT_CANNONBALLS:
            castle->cannonballs.x = CASTLE_DATA_UNSET_COORDINATE;
            castle->cannonballs.y = CASTLE_DATA_UNSET_COORDINATE;
            removed = 1;
            break;

        case CASTLE_OBJECT_WALL:
        case CASTLE_OBJECT_ROOF:
            drawing_index = window_selected_object_index[slot];
            if (drawing_index < castle->drawing_count)
            {
                /* Remove the drawing by shifting remaining drawings */
                for (index = drawing_index; index < castle->drawing_count - 1; index++)
                {
                    castle->drawing[index] = castle->drawing[index + 1];
                }
                castle->drawing_count--;
                removed = 1;
            }
            break;

        default:
            app_logger_write("No object selected for removal.");
            return 0;
    }

    if (removed)
    {
        window_selected_object_type[slot] = CASTLE_OBJECT_NONE;
        window_selected_object_index[slot] = 0;
        update_castle_scroll_state(slot);
        record_document_change(slot);
        app_logger_write("Selected object removed from castle.");

        /* Redraw the work area */
        redraw_area.g_x = 0;
        redraw_area.g_y = 0;
        redraw_area.g_w = 0;
        redraw_area.g_h = 0;
        wind_get_grect(window_handles[slot], WF_WORKXYWH, &redraw_area);
        redraw_window(window_handles[slot], &redraw_area);

        /* Update window title to show modification */
        format_castle_title(
            slot,
            window_file_names[slot],
            window_selected_castles[slot] + 1,
            window_documents[slot].castle_count,
            window_titles[slot],
            CASTLE_TITLE_BUFFER_SIZE
        );
        set_window_title(window_handles[slot], window_titles[slot]);

        return 1;
    }

    return 0;
}

/**
 * Closes all document windows, prompting to save each unsaved document.
 *
 * @return Non-zero if all documents were closed successfully.
 */
short document_window_close_all(void)
{
    short index;
    short handle;
    short slot;

    for (index = 0; index < MAX_DOCUMENT_WINDOWS; index++)
    {
        if (window_handles[index] == 0)
        {
            continue;
        }

        handle = window_handles[index];
        slot = find_window_slot(handle);
        if (slot < 0)
        {
            continue;
        }

        if (!confirm_close(slot))
        {
            return 0;
        }

        if (!close_window(slot))
        {
            return 0;
        }
    }

    return 1;
}

/**
 * Saves the active document.
 *
 * If the document has no associated file, the save-as dialog is shown.
 * On success, the modification flag is cleared and the window title is updated.
 *
 * @param force_dialog Non-zero to always show the save-as dialog.
 * @return Non-zero if the document was saved successfully.
 */
short document_window_save(short force_dialog)
{
    short active_handle;
    short slot;
    const char *save_path;
    const char *file_name;
    short selection_result;
    CastleDataWriteResult write_result;
    size_t title_length;
    short handle;
    char full_path[256];
    char directory[128];
    short drive;

    slot = find_active_document(&active_handle);
    if (slot < 0)
    {
        app_logger_write("Save failed: no active document.");
        return 0;
    }

    if (force_dialog || !window_has_file_path[slot])
    {
        app_logger_write("Showing save-as dialog.");
        selection_result = file_save_select(&save_path);
        if (selection_result <= 0)
        {
            app_logger_write((selection_result == 0) ? "Save-as cancelled." : "Save-as dialog failed.");
            return 0;
        }

        handle = window_handles[slot];
        window_file_names[slot][0] = '\0';
        title_length = 0;
        file_name = strrchr(save_path, '\\');
        if (file_name)
        {
            file_name++;
        }
        else
        {
            file_name = save_path;
        }
        if (!append_title_text(
            window_file_names[slot],
            sizeof(window_file_names[slot]),
            &title_length,
            file_name
        ))
        {
            app_logger_write("Unable to store the document file name.");
            return 0;
        }

        if (!format_castle_title(
            slot,
            window_file_names[slot],
            window_documents[slot].castle_count > 0
                ? window_selected_castles[slot] + 1
                : 0,
            window_documents[slot].castle_count,
            window_titles[slot],
            sizeof(window_titles[slot])
        ))
        {
            app_logger_write("Unable to format window title after save-as.");
        }
        else if (!set_window_title(handle, window_titles[slot]))
        {
            app_logger_write("Unable to update window title after save-as.");
        }

        window_has_file_path[slot] = 1;
    }
    else
    {
        drive = Dgetdrv();
        if (Dgetpath(directory, drive + 1) < 0)
        {
            app_logger_write("Unable to get current directory for save.");
            return 0;
        }
        sprintf(full_path, "%c:\\%s\\%s", 'A' + drive, directory, window_file_names[slot]);
        save_path = full_path;
    }

    if (document_window_has_stale_analysis())
    {
        short alert_result;

        alert_result = app_alerts_show(APP_ALERT_ANALYZE_PROB);
        if (alert_result == 2)
        {
            app_logger_write("User requested analysis before save.");
            document_window_analyze_all_stale_castles();
        }
        else
        {
            app_logger_write("User declined analysis.");
        }
    }

    if (document_window_has_problems())
    {
        short prob_alert_result;

        prob_alert_result = app_alerts_show(APP_ALERT_PROB_EXISTS);
        if (prob_alert_result == 1)
        {
            app_logger_write("User cancelled save due to problems.");
            return 0;
        }
        app_logger_write("User chose to save despite problems.");
    }

    write_result = castle_data_write(save_path, &window_documents[slot]);
    if (write_result != CASTLE_DATA_WRITE_OK)
    {
        app_logger_write("Save failed: unable to write document.");
        return 0;
    }

    window_modified[slot] = 0;
    app_logger_write("Document saved successfully.");

    if (!format_castle_title(
        slot,
        window_file_names[slot],
        window_documents[slot].castle_count > 0
            ? window_selected_castles[slot] + 1
            : 0,
        window_documents[slot].castle_count,
        window_titles[slot],
        sizeof(window_titles[slot])
    ))
    {
        app_logger_write("Unable to format window title after save.");
    }
    else if (!set_window_title(active_handle, window_titles[slot]))
    {
        app_logger_write("Unable to update window title after save.");
    }

    return 1;
}

/**
 * Removes the currently selected castle from the active document.
 *
 * @return Non-zero if a castle was removed successfully.
 */
short document_window_remove_castle(void)
{
    short active_handle;
    short slot;
    short work_x;
    short work_y;
    short work_width;
    short work_height;
    GRECT redraw_area;
    size_t selected_castle;

    slot = find_active_document(&active_handle);
    if (slot < 0 || !window_has_castle_document[slot])
    {
        app_logger_write("Castle removal ignored without an active DAT document.");
        return 0;
    }

    if (window_documents[slot].castle_count == 0)
    {
        app_logger_write("Castle removal ignored: document has no castles.");
        return 0;
    }

    selected_castle = window_selected_castles[slot];
    if (!castle_data_remove_castle(&window_documents[slot], selected_castle))
    {
        app_logger_write("Castle removal failed.");
        return 0;
    }
    clear_polygon_creation(slot);
    record_document_change(slot);

    if (window_documents[slot].castle_count == 0)
    {
        window_selected_castles[slot] = 0;
    }
    else if (selected_castle >= window_documents[slot].castle_count)
    {
        window_selected_castles[slot] = window_documents[slot].castle_count - 1;
    }
    window_scroll_x[slot] = 0;
    window_scroll_y[slot] = 0;
    update_castle_scroll_state(slot);

    if (!format_castle_title(
        slot,
        window_file_names[slot],
        window_documents[slot].castle_count > 0
            ? window_selected_castles[slot] + 1
            : 0,
        window_documents[slot].castle_count,
        window_titles[slot],
        sizeof(window_titles[slot])
    ))
    {
        app_logger_write("Unable to format window title after castle removal.");
    }
    else if (!set_window_title(active_handle, window_titles[slot]))
    {
        app_logger_write("Unable to update window title after castle removal.");
    }

    if (!wind_get(
        active_handle,
        WF_WORKXYWH,
        &work_x,
        &work_y,
        &work_width,
        &work_height
    ))
    {
        app_logger_write("Unable to get window work area for redraw.");
        return 1;
    }

    redraw_area.g_x = work_x;
    redraw_area.g_y = work_y;
    redraw_area.g_w = work_width;
    redraw_area.g_h = work_height;
    redraw_window(active_handle, &redraw_area);

    app_logger_write("Castle removed successfully.");
    return 1;
}

/**
 * Adds a new castle to the active document and selects it.
 *
 * @return Non-zero if a castle was added successfully.
 */
short document_window_add_castle(void)
{
    short active_handle;
    short slot;
    short work_x;
    short work_y;
    short work_width;
    short work_height;
    GRECT redraw_area;
    size_t insert_index;

    slot = find_active_document(&active_handle);
    if (slot < 0)
    {
        app_logger_write("Castle addition ignored without an active document window.");
        return 0;
    }

    if (window_documents[slot].castle_count == 0)
    {
        window_documents[slot].castles = 0;
        window_documents[slot].castle_count = 0;
        window_has_castle_document[slot] = 1;
        window_selected_castles[slot] = 0;
        insert_index = 0;
    }
    else
    {
        insert_index = window_selected_castles[slot] + 1;
    }

    if (!castle_data_insert_castle(&window_documents[slot], insert_index))
    {
        app_logger_write("Castle addition failed.");
        return 0;
    }

    clear_polygon_creation(slot);
    window_selected_castles[slot] = insert_index;
    window_scroll_x[slot] = 0;
    window_scroll_y[slot] = 0;
    update_castle_scroll_state(slot);
    record_document_change(slot);

    if (!format_castle_title(
        slot,
        window_file_names[slot],
        window_selected_castles[slot] + 1,
        window_documents[slot].castle_count,
        window_titles[slot],
        sizeof(window_titles[slot])
    ))
    {
        app_logger_write("Unable to format window title after castle addition.");
    }
    else if (!set_window_title(active_handle, window_titles[slot]))
    {
        app_logger_write("Unable to update window title after castle addition.");
    }

    if (!wind_get(
        active_handle,
        WF_WORKXYWH,
        &work_x,
        &work_y,
        &work_width,
        &work_height
    ))
    {
        app_logger_write("Unable to get window work area for redraw.");
        return 1;
    }

    redraw_area.g_x = work_x;
    redraw_area.g_y = work_y;
    redraw_area.g_w = work_width;
    redraw_area.g_h = work_height;
    redraw_window(active_handle, &redraw_area);

    app_logger_write("Castle added successfully.");
    return 1;
}

/** Redraws a document's complete current work area. */
static short redraw_document_work_area(short slot)
{
    GRECT redraw_area;

    if (!wind_get(
        window_handles[slot],
        WF_WORKXYWH,
        &redraw_area.g_x,
        &redraw_area.g_y,
        &redraw_area.g_w,
        &redraw_area.g_h
    ))
    {
        app_logger_write("Unable to get document work area for redraw.");
        return 0;
    }

    redraw_window(window_handles[slot], &redraw_area);
    return 1;
}

/**
 * Redraws only the active resource store after its displayed quantity changes.
 *
 * The normal castle renderer is clipped to the storage bounds, so overlapping
 * castle geometry and other objects are restored without repainting the full
 * document work area.
 *
 * @param slot Document window slot.
 * @param resource Resource store that changed.
 * @return Non-zero if the affected area was redrawn or no longer visible.
 */
static short redraw_resource_area(short slot, DocumentResourceKind resource)
{
    short work_x;
    short work_y;
    short work_width;
    short work_height;
    short padding;
    long long left;
    long long top;
    long long right;
    long long bottom;
    long long work_right;
    long long work_bottom;
    long long origin_x;
    long long baseline_y;
    CastleDataPoint *position;
    CastleDataSize *storage;
    CastleDataCastle *castle;
    GRECT redraw_area;

    if (slot < 0 || slot >= MAX_DOCUMENT_WINDOWS
        || !window_handles[slot]
        || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];
    switch (resource)
    {
        case DOCUMENT_RESOURCE_MONEY:
            position = &castle->money;
            storage = &castle->money_storage;
            break;
        case DOCUMENT_RESOURCE_POWDER:
            position = &castle->powder;
            storage = &castle->powder_storage;
            break;
        case DOCUMENT_RESOURCE_CANNONBALLS:
            position = &castle->cannonballs;
            storage = &castle->cannonball_storage;
            break;
        default:
            app_logger_write("Invalid resource store requested for redraw.");
            return 0;
    }

    if (!castle_data_is_point_set(position)
        || storage->width <= 0 || storage->height <= 0)
    {
        return 1;
    }
    if (!wind_get(
        window_handles[slot],
        WF_WORKXYWH,
        &work_x,
        &work_y,
        &work_width,
        &work_height
    ))
    {
        app_logger_write("Unable to get document work area for resource redraw.");
        return 0;
    }

    origin_x = calculate_castle_origin_x(
        slot, work_x, work_width, castle);
    baseline_y = calculate_castle_baseline_y(
        slot, work_y, work_height, castle);
    left = castle_screen_x(slot, origin_x, position->x);
    top = castle_screen_y(
        slot,
        baseline_y,
        (long long)position->y + storage->height
    ) + 1;
    right = left + castle_scale_value(slot, storage->width);
    bottom = top + castle_scale_value(slot, storage->height);
    padding = RESOURCE_CORNER_MARKER_SIZE / 2 + 1;
    left -= padding;
    top -= padding;
    right += padding;
    bottom += padding;

    work_right = (long long)work_x + work_width - 1;
    work_bottom = (long long)work_y + work_height - 1;
    if (left < work_x)
    {
        left = work_x;
    }
    if (top < work_y)
    {
        top = work_y;
    }
    if (right > work_right)
    {
        right = work_right;
    }
    if (bottom > work_bottom)
    {
        bottom = work_bottom;
    }
    if (left > right || top > bottom)
    {
        return 1;
    }

    redraw_area.g_x = (short)left;
    redraw_area.g_y = (short)top;
    redraw_area.g_w = (short)(right - left + 1);
    redraw_area.g_h = (short)(bottom - top + 1);
    redraw_window(window_handles[slot], &redraw_area);
    return 1;
}

/**
 * Redraws a resource area at a specific position and size.
 *
 * This is used during drag operations to clear the old position and draw
 * the new position of a resource area without redrawing the entire castle.
 *
 * @param slot Document window slot.
 * @param position Position of the resource area in castle coordinates.
 * @param storage Size of the resource area.
 * @return Non-zero if the affected area was redrawn.
 */
static short redraw_resource_area_at_position(
    short slot,
    const CastleDataPoint *position,
    const CastleDataSize *storage
)
{
    short work_x;
    short work_y;
    short work_width;
    short work_height;
    short padding;
    long long left;
    long long top;
    long long right;
    long long bottom;
    long long work_right;
    long long work_bottom;
    long long origin_x;
    long long baseline_y;
    CastleDataCastle *castle;
    GRECT redraw_area;

    if (slot < 0 || slot >= MAX_DOCUMENT_WINDOWS
        || !window_handles[slot]
        || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];

    if (!castle_data_is_point_set(position)
        || storage->width <= 0 || storage->height <= 0)
    {
        return 1;
    }
    if (!wind_get(
        window_handles[slot],
        WF_WORKXYWH,
        &work_x,
        &work_y,
        &work_width,
        &work_height
    ))
    {
        app_logger_write("Unable to get document work area for resource redraw.");
        return 0;
    }

    origin_x = calculate_castle_origin_x(
        slot, work_x, work_width, castle);
    baseline_y = calculate_castle_baseline_y(
        slot, work_y, work_height, castle);
    left = castle_screen_x(slot, origin_x, position->x);
    top = castle_screen_y(
        slot,
        baseline_y,
        (long long)position->y + storage->height
    ) + 1;
    right = left + castle_scale_value(slot, storage->width);
    bottom = top + castle_scale_value(slot, storage->height);
    padding = RESOURCE_CORNER_MARKER_SIZE / 2 + 1;
    left -= padding;
    top -= padding;
    right += padding;
    bottom += padding;

    work_right = (long long)work_x + work_width - 1;
    work_bottom = (long long)work_y + work_height - 1;
    if (left < work_x)
    {
        left = work_x;
    }
    if (top < work_y)
    {
        top = work_y;
    }
    if (right > work_right)
    {
        right = work_right;
    }
    if (bottom > work_bottom)
    {
        bottom = work_bottom;
    }
    if (left > right || top > bottom)
    {
        return 1;
    }

    redraw_area.g_x = (short)left;
    redraw_area.g_y = (short)top;
    redraw_area.g_w = (short)(right - left + 1);
    redraw_area.g_h = (short)(bottom - top + 1);
    redraw_window(window_handles[slot], &redraw_area);
    return 1;
}

/**
 * Redraws the throne at a specific position.
 *
 * This is used during drag operations to clear the old position and draw
 * the new position of the throne without redrawing the entire castle.
 *
 * @param slot Document window slot.
 * @param position Position of the throne in castle coordinates.
 * @return Non-zero if the affected area was redrawn.
 */
static short redraw_throne_at_position(
    short slot,
    const CastleDataPoint *position
)
{
    short work_x;
    short work_y;
    short work_width;
    short work_height;
    short padding;
    long long left;
    long long top;
    long long right;
    long long bottom;
    long long work_right;
    long long work_bottom;
    long long origin_x;
    long long baseline_y;
    CastleDataCastle *castle;
    GRECT redraw_area;
    long long throne_width;
    long long throne_height;

    if (slot < 0 || slot >= MAX_DOCUMENT_WINDOWS
        || !window_handles[slot]
        || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];

    if (!castle_data_is_point_set(position))
    {
        return 1;
    }
    if (!wind_get(
        window_handles[slot],
        WF_WORKXYWH,
        &work_x,
        &work_y,
        &work_width,
        &work_height
    ))
    {
        app_logger_write("Unable to get document work area for throne redraw.");
        return 0;
    }

    origin_x = calculate_castle_origin_x(
        slot, work_x, work_width, castle);
    baseline_y = calculate_castle_baseline_y(
        slot, work_y, work_height, castle);
    throne_width = castle_scale_value(slot, 30);
    throne_height = castle_scale_value(slot, 25);
    left = castle_screen_x(slot, origin_x, position->x);
    top = castle_screen_y(slot, baseline_y, position->y) - throne_height;
    right = left + throne_width;
    bottom = top + throne_height;
    padding = 2;
    left -= padding;
    top -= padding;
    right += padding;
    bottom += padding;

    work_right = (long long)work_x + work_width - 1;
    work_bottom = (long long)work_y + work_height - 1;
    if (left < work_x)
    {
        left = work_x;
    }
    if (top < work_y)
    {
        top = work_y;
    }
    if (right > work_right)
    {
        right = work_right;
    }
    if (bottom > work_bottom)
    {
        bottom = work_bottom;
    }
    if (left > right || top > bottom)
    {
        return 1;
    }

    redraw_area.g_x = (short)left;
    redraw_area.g_y = (short)top;
    redraw_area.g_w = (short)(right - left + 1);
    redraw_area.g_h = (short)(bottom - top + 1);
    redraw_window(window_handles[slot], &redraw_area);
    return 1;
}

/**
 * Redraws a cannon at a specific position.
 *
 * This is used during drag operations to clear the old position and draw
 * the new position of a cannon without redrawing the entire castle.
 *
 * @param slot Document window slot.
 * @param position Position of the cannon in castle coordinates.
 * @return Non-zero if the affected area was redrawn.
 */
static short redraw_cannon_at_position(
    short slot,
    const CastleDataPoint *position
)
{
    short work_x;
    short work_y;
    short work_width;
    short work_height;
    short padding;
    long long left;
    long long top;
    long long right;
    long long bottom;
    long long work_right;
    long long work_bottom;
    long long origin_x;
    long long baseline_y;
    long long cannon_width;
    long long cannon_height;
    CastleDataCastle *castle;
    GRECT redraw_area;

    if (slot < 0 || slot >= MAX_DOCUMENT_WINDOWS
        || !window_handles[slot]
        || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];

    if (!castle_data_is_point_set(position))
    {
        return 1;
    }
    if (!wind_get(
        window_handles[slot],
        WF_WORKXYWH,
        &work_x,
        &work_y,
        &work_width,
        &work_height
    ))
    {
        app_logger_write("Unable to get document work area for cannon redraw.");
        return 0;
    }

    origin_x = calculate_castle_origin_x(slot, work_x, work_width, castle);
    baseline_y = calculate_castle_baseline_y(slot, work_y, work_height, castle);
    cannon_width = castle_scale_value(slot, 19) + 1;
    cannon_height = castle_scale_value(slot, 11) + 1;
    left = castle_screen_x(slot, origin_x, position->x);
    top = castle_screen_y(slot, baseline_y, position->y) - cannon_height;
    right = left + cannon_width;
    bottom = top + cannon_height;
    padding = 2;
    left -= padding;
    top -= padding;
    right += padding;
    bottom += padding;

    work_right = (long long)work_x + work_width - 1;
    work_bottom = (long long)work_y + work_height - 1;
    if (left < work_x)
    {
        left = work_x;
    }
    if (top < work_y)
    {
        top = work_y;
    }
    if (right > work_right)
    {
        right = work_right;
    }
    if (bottom > work_bottom)
    {
        bottom = work_bottom;
    }
    if (left > right || top > bottom)
    {
        return 1;
    }

    redraw_area.g_x = (short)left;
    redraw_area.g_y = (short)top;
    redraw_area.g_w = (short)(right - left + 1);
    redraw_area.g_h = (short)(bottom - top + 1);
    redraw_window(window_handles[slot], &redraw_area);
    return 1;
}

/**
 * Redraws the wind vane at a specific position.
 *
 * This is used during drag operations to clear the old position and draw
 * the new position of the wind vane without redrawing the entire castle.
 *
 * @param slot Document window slot.
 * @param position Position of the wind vane in castle coordinates.
 * @return Non-zero if the affected area was redrawn.
 */
static short redraw_wind_vane_at_position(
    short slot,
    const CastleDataPoint *position
)
{
    short work_x;
    short work_y;
    short work_width;
    short work_height;
    short padding;
    long long left;
    long long top;
    long long right;
    long long bottom;
    long long work_right;
    long long work_bottom;
    long long origin_x;
    long long baseline_y;
    long long vane_width;
    long long vane_height;
    CastleDataCastle *castle;
    GRECT redraw_area;

    if (slot < 0 || slot >= MAX_DOCUMENT_WINDOWS
        || !window_handles[slot]
        || !window_has_castle_document[slot]
        || window_documents[slot].castle_count == 0)
    {
        return 0;
    }

    castle = &window_documents[slot].castles[window_selected_castles[slot]];

    if (!castle_data_is_point_set(position))
    {
        return 1;
    }
    if (!wind_get(
        window_handles[slot],
        WF_WORKXYWH,
        &work_x,
        &work_y,
        &work_width,
        &work_height
    ))
    {
        app_logger_write("Unable to get document work area for wind vane redraw.");
        return 0;
    }

    origin_x = calculate_castle_origin_x(slot, work_x, work_width, castle);
    baseline_y = calculate_castle_baseline_y(slot, work_y, work_height, castle);
    vane_width = castle_scale_value(slot, WIND_VANE_CLEAR_WIDTH);
    vane_height = castle_scale_value(slot, WIND_VANE_CLEAR_HEIGHT);
    left = castle_screen_x(slot, origin_x, position->x) - vane_width / 2;
    top = castle_screen_y(slot, baseline_y, position->y) - vane_height;
    right = left + vane_width;
    bottom = top + vane_height;
    padding = 2;
    left -= padding;
    top -= padding;
    right += padding;
    bottom += padding;

    work_right = (long long)work_x + work_width - 1;
    work_bottom = (long long)work_y + work_height - 1;
    if (left < work_x)
    {
        left = work_x;
    }
    if (top < work_y)
    {
        top = work_y;
    }
    if (right > work_right)
    {
        right = work_right;
    }
    if (bottom > work_bottom)
    {
        bottom = work_bottom;
    }
    if (left > right || top > bottom)
    {
        return 1;
    }

    redraw_area.g_x = (short)left;
    redraw_area.g_y = (short)top;
    redraw_area.g_w = (short)(right - left + 1);
    redraw_area.g_h = (short)(bottom - top + 1);
    redraw_window(window_handles[slot], &redraw_area);
    return 1;
}

/**
 * Handles window-related messages from the AES event loop.
 *
 * @param message Eight-word AES message buffer.
 */
void document_window_handle_message(const short message[8])
{
    short slot;
    GRECT redraw_area;
    GRECT requested_bounds;

    slot = find_window_slot(message[3]);
    if (slot < 0)
    {
        return;
    }

    switch (message[0])
    {
        case WM_ARROWED:
        {
            short work_x;
            short work_y;
            short work_width;
            short work_height;
            const CastleDataCastle *castle;
            long long max_x;
            long long max_y;
            long long step_x;
            long long step_y;

            if (!wind_get(
                window_handles[slot],
                WF_WORKXYWH,
                &work_x,
                &work_y,
                &work_width,
                &work_height
            )
                || !window_has_castle_document[slot]
                || window_documents[slot].castle_count == 0)
            {
                break;
            }
            castle = &window_documents[slot].castles[
                window_selected_castles[slot]
            ];
            max_x = castle_content_width(slot, castle);
            max_x = max_x > work_width ? max_x - work_width : 0;
            max_y = castle_content_height(slot, castle);
            max_y = max_y > work_height ? max_y - work_height : 0;
            step_x = castle_scale_value(slot, 4);
            step_y = castle_scale_value(slot, 4);
            if (step_x < 1)
            {
                step_x = 1;
            }
            if (step_y < 1)
            {
                step_y = 1;
            }

            switch (message[4])
            {
                case WA_UPPAGE:
                    window_scroll_y[slot] -= work_height;
                    break;
                case WA_DNPAGE:
                    window_scroll_y[slot] += work_height;
                    break;
                case WA_UPLINE:
                    window_scroll_y[slot] -= step_y;
                    break;
                case WA_DNLINE:
                    window_scroll_y[slot] += step_y;
                    break;
                case WA_LFPAGE:
                    window_scroll_x[slot] -= work_width;
                    break;
                case WA_RTPAGE:
                    window_scroll_x[slot] += work_width;
                    break;
                case WA_LFLINE:
                    window_scroll_x[slot] -= step_x;
                    break;
                case WA_RTLINE:
                    window_scroll_x[slot] += step_x;
                    break;
            }
            if (window_scroll_x[slot] < 0)
            {
                window_scroll_x[slot] = 0;
            }
            if (window_scroll_x[slot] > max_x)
            {
                window_scroll_x[slot] = max_x;
            }
            if (window_scroll_y[slot] < 0)
            {
                window_scroll_y[slot] = 0;
            }
            if (window_scroll_y[slot] > max_y)
            {
                window_scroll_y[slot] = max_y;
            }
            update_castle_scroll_state(slot);
            redraw_area.g_x = work_x;
            redraw_area.g_y = work_y;
            redraw_area.g_w = work_width;
            redraw_area.g_h = work_height;
            redraw_window(window_handles[slot], &redraw_area);
            break;
        }

        case WM_HSLID:
        {
            short work_width;
            short work_height;
            short work_x;
            short work_y;
            const CastleDataCastle *castle;
            long long max_x;

            if (message[4] < 0 || message[4] > 1000
                || !wind_get(
                    window_handles[slot],
                    WF_WORKXYWH,
                    &work_x,
                    &work_y,
                    &work_width,
                    &work_height
                )
                || !window_has_castle_document[slot]
                || window_documents[slot].castle_count == 0)
            {
                break;
            }
            castle = &window_documents[slot].castles[
                window_selected_castles[slot]
            ];
            max_x = castle_content_width(slot, castle);
            max_x = max_x > work_width ? max_x - work_width : 0;
            window_scroll_x[slot] = max_x > 0
                ? (long long)message[4] * max_x / 1000
                : 0;
            update_castle_scroll_state(slot);
            redraw_area.g_x = work_x;
            redraw_area.g_y = work_y;
            redraw_area.g_w = work_width;
            redraw_area.g_h = work_height;
            redraw_window(window_handles[slot], &redraw_area);
            break;
        }

        case WM_VSLID:
        {
            short work_width;
            short work_height;
            short work_x;
            short work_y;
            const CastleDataCastle *castle;
            long long max_y;

            if (message[4] < 0 || message[4] > 1000
                || !wind_get(
                    window_handles[slot],
                    WF_WORKXYWH,
                    &work_x,
                    &work_y,
                    &work_width,
                    &work_height
                )
                || !window_has_castle_document[slot]
                || window_documents[slot].castle_count == 0)
            {
                break;
            }
            castle = &window_documents[slot].castles[
                window_selected_castles[slot]
            ];
            max_y = castle_content_height(slot, castle);
            max_y = max_y > work_height ? max_y - work_height : 0;
            window_scroll_y[slot] = max_y > 0
                ? (long long)message[4] * max_y / 1000
                : 0;
            update_castle_scroll_state(slot);
            redraw_area.g_x = work_x;
            redraw_area.g_y = work_y;
            redraw_area.g_w = work_width;
            redraw_area.g_h = work_height;
            redraw_window(window_handles[slot], &redraw_area);
            break;
        }

        case WM_REDRAW:
            redraw_area.g_x = message[4];
            redraw_area.g_y = message[5];
            redraw_area.g_w = message[6];
            redraw_area.g_h = message[7];
            redraw_window(window_handles[slot], &redraw_area);
            break;

        case WM_CLOSED:
            if (confirm_close(slot))
            {
                close_window(slot);
            }
            break;

        case WM_TOPPED:
            set_window_top(window_handles[slot]);
            active_document_handle = window_handles[slot];
            set_window_title(window_handles[slot], window_titles[slot]);
            app_logger_write("Document window brought to front.");
            break;

        case WM_FULLED:
            if (window_maximized[slot])
            {
                if (!set_window_bounds(
                    window_handles[slot],
                    &restore_bounds[slot]
                ))
                {
                    app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_RESTORE_FAILED);
                }
                else
                {
                    window_maximized[slot] = 0;
                    update_castle_scroll_state(slot);
                    redraw_document_work_area(slot);
                    app_logger_write("Document window restored.");
                }
            }
            else
            {
                GRECT current_bounds;
                GRECT full_bounds;

                if (!wind_get_grect(
                    window_handles[slot],
                    WF_CURRXYWH,
                    &current_bounds
                )
                    || !wind_get_grect(
                        window_handles[slot],
                        WF_FULLXYWH,
                        &full_bounds
                    ))
                {
                    app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_MAXIMIZE_FAILED);
                }
                else if (!set_window_bounds(window_handles[slot], &full_bounds))
                {
                    app_alerts_show(APP_ALERT_DOCUMENT_WINDOW_MAXIMIZE_FAILED);
                }
                else
                {
                    restore_bounds[slot] = current_bounds;
                    window_maximized[slot] = 1;
                    update_castle_scroll_state(slot);
                    redraw_document_work_area(slot);
                    app_logger_write("Document window maximized.");
                }
            }
            break;

        case WM_SIZED:
        case WM_MOVED:
        {
            short bounds_updated;

            requested_bounds.g_x = message[4];
            requested_bounds.g_y = message[5];
            requested_bounds.g_w = message[6];
            requested_bounds.g_h = message[7];
            bounds_updated = set_window_bounds(
                window_handles[slot],
                &requested_bounds
            );
            if (bounds_updated && !window_maximized[slot])
            {
                restore_bounds[slot].g_x = message[4];
                restore_bounds[slot].g_y = message[5];
                restore_bounds[slot].g_w = message[6];
                restore_bounds[slot].g_h = message[7];
                app_logger_write(
                    message[0] == WM_SIZED
                        ? "Document window resized."
                        : "Document window moved."
                );
            }
            if (bounds_updated && message[0] == WM_SIZED)
            {
                update_castle_scroll_state(slot);
                redraw_document_work_area(slot);
            }
            break;
        }
    }
}

/**
 * Closes all document windows and releases the virtual workstation.
 */
void document_window_shutdown(void)
{
    short index;

    for (index = 0; index < MAX_DOCUMENT_WINDOWS; index++)
    {
        if (window_handles[index] != 0)
        {
            close_window(index);
        }
        clear_polygon_creation(index);
        clear_document_history(index);
        castle_data_document_destroy(&window_documents[index]);
        window_has_castle_document[index] = 0;
        window_modified[index] = 0;
    }

    if (vdi_handle != 0)
    {
        v_clsvwk(vdi_handle);
        vdi_handle = 0;
    }
}
