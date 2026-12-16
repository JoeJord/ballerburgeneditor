#include <limits.h>
#include <stdint.h>
#include <stdlib.h>

#include "BALLERED.h"
#include "castle_validator.h"

/** Maximum permitted horizontal span of positioned castle elements. */
#define CASTLE_VALIDATOR_MAX_ELEMENT_WIDTH 200

/** Original-game throne rectangle width. */
#define CASTLE_VALIDATOR_THRONE_WIDTH 30
/** Original-game throne rectangle height. */
#define CASTLE_VALIDATOR_THRONE_HEIGHT 25
/** Original-game cannon rectangle width. */
#define CASTLE_VALIDATOR_CANNON_WIDTH 20
/** Original-game cannon rectangle height. */
#define CASTLE_VALIDATOR_CANNON_HEIGHT 12
/** Original-game wind-vane rectangle width. */
#define CASTLE_VALIDATOR_VANE_WIDTH 11
/** Original-game wind-vane rectangle height. */
#define CASTLE_VALIDATOR_VANE_HEIGHT 13
/** Fill style used by the Java editor to identify masonry polygons. */
#define CASTLE_VALIDATOR_PATTERN_FILL_STYLE 2
/** Fill index used by the Java editor to identify masonry polygons. */
#define CASTLE_VALIDATOR_MASONRY_FILL_INDEX 9

/**
 * Axis-aligned bounds in castle-coordinate pixels.
 */
typedef struct
{
    long long left;
    long long top;
    long long right;
    long long bottom;
} CastleValidatorRectangle;

/**
 * Wide-coordinate point used for rectangle corners and polygon tests.
 */
typedef struct
{
    long long x;
    long long y;
} CastleValidatorPoint;

/**
 * A polygon together with its wall/roof classification.
 */
typedef struct
{
    const CastleDataPolygon *polygon;
    CastleValidatorRectangle bounds;
    short is_roof;
} CastleValidatorPolygon;

/**
 * Appends a resource-backed finding to the temporary output list.
 *
 * @param problems List being built by the current validation pass.
 * @param message_id Description resource ID.
 * @param is_warning Non-zero for warnings.
 * @return Non-zero if the finding was appended.
 */
static short append_problem(
    CastleProblemList *problems,
    short message_id,
    short is_warning
)
{
    CastleProblem *items;
    size_t capacity;

    if (problems->count == problems->capacity)
    {
        if (problems->capacity == 0)
        {
            capacity = 8;
        }
        else if (problems->capacity > SIZE_MAX / 2)
        {
            return 0;
        }
        else
        {
            capacity = problems->capacity * 2;
        }
        if (capacity > SIZE_MAX / sizeof(*problems->items))
        {
            return 0;
        }
        items = (CastleProblem *)realloc(
            problems->items,
            capacity * sizeof(*problems->items)
        );
        if (!items)
        {
            return 0;
        }

        problems->items = items;
        problems->capacity = capacity;
    }

    problems->items[problems->count].message_id = message_id;
    problems->items[problems->count].is_warning = is_warning;
    problems->count++;
    return 1;
}

/**
 * Creates the rectangle covered by an object and its dimensions.
 *
 * @param point Object's lower-left model coordinate.
 * @param width Object width.
 * @param height Object height.
 * @return Bounds with inclusive left/top and exclusive right/bottom edges.
 */
static CastleValidatorRectangle object_rectangle(
    const CastleDataPoint *point,
    int width,
    int height
)
{
    CastleValidatorRectangle rectangle;

    rectangle.left = point->x;
    rectangle.top = point->y;
    rectangle.right = (long long)point->x + width;
    rectangle.bottom = (long long)point->y + height;
    return rectangle;
}

/**
 * Creates bounds for the wind-vane sprite in castle coordinates.
 *
 * @param point Wind-vane model coordinate.
 * @return Bounds with inclusive left/top and exclusive right/bottom edges.
 */
static CastleValidatorRectangle wind_vane_rectangle(
    const CastleDataPoint *point
)
{
    return object_rectangle(
        point,
        CASTLE_VALIDATOR_VANE_WIDTH,
        CASTLE_VALIDATOR_VANE_HEIGHT
    );
}

/**
 * Includes an element's horizontal bounds in the current castle span.
 *
 * @param x Element's left coordinate.
 * @param width Element width.
 * @param minimum_x Lowest bound found so far.
 * @param maximum_x Highest bound found so far.
 */
static void update_horizontal_span(
    int x,
    int width,
    long long *minimum_x,
    long long *maximum_x
)
{
    long long right = (long long)x + width;

    if (x < *minimum_x)
    {
        *minimum_x = x;
    }
    if (right > *maximum_x)
    {
        *maximum_x = right;
    }
}

/**
 * Matches the Java validator's horizontal span check across positioned items.
 *
 * @param castle Castle whose element bounds are measured.
 * @return Non-zero if no positioned items exist or their span is within limit.
 */
static short has_element_width(const CastleDataCastle *castle)
{
    long long minimum_x = LLONG_MAX;
    long long maximum_x = LLONG_MIN;
    size_t drawing_index;
    size_t cannon_index;

    for (drawing_index = 0; drawing_index < castle->drawing_count;
         drawing_index++)
    {
        const CastleDataDrawing *drawing = &castle->drawing[drawing_index];
        size_t point_index;

        if (drawing->type != CASTLE_DATA_DRAW_POLYGON)
        {
            continue;
        }
        for (point_index = 0;
             point_index < drawing->value.polygon.point_count;
             point_index++)
        {
            update_horizontal_span(
                drawing->value.polygon.points[point_index].x,
                0,
                &minimum_x,
                &maximum_x
            );
        }
    }

    if (castle_data_is_point_set(&castle->throne))
    {
        update_horizontal_span(
            castle->throne.x,
            CASTLE_VALIDATOR_THRONE_WIDTH,
            &minimum_x,
            &maximum_x
        );
    }
    if (castle_data_is_point_set(&castle->money))
    {
        update_horizontal_span(
            castle->money.x,
            castle->money_storage.width,
            &minimum_x,
            &maximum_x
        );
    }
    if (castle_data_is_point_set(&castle->powder))
    {
        update_horizontal_span(
            castle->powder.x,
            castle->powder_storage.width,
            &minimum_x,
            &maximum_x
        );
    }
    if (castle_data_is_point_set(&castle->cannonballs))
    {
        update_horizontal_span(
            castle->cannonballs.x,
            castle->cannonball_storage.width,
            &minimum_x,
            &maximum_x
        );
    }
    if (castle_data_is_point_set(&castle->wind_vane))
    {
        update_horizontal_span(
            castle->wind_vane.x,
            CASTLE_VALIDATOR_VANE_WIDTH,
            &minimum_x,
            &maximum_x
        );
    }
    for (cannon_index = 0; cannon_index < castle->cannon_count;
         cannon_index++)
    {
        if (castle_data_is_point_set(&castle->cannons[cannon_index]))
        {
            update_horizontal_span(
                castle->cannons[cannon_index].x,
                CASTLE_VALIDATOR_CANNON_WIDTH,
                &minimum_x,
                &maximum_x
            );
        }
    }

    return minimum_x == LLONG_MAX
        || maximum_x - minimum_x <= CASTLE_VALIDATOR_MAX_ELEMENT_WIDTH;
}

/**
 * Tests whether two non-empty rectangles have an area in common.
 *
 * @param left First rectangle.
 * @param right Second rectangle.
 * @return Non-zero if their interiors overlap.
 */
static short rectangles_overlap(
    const CastleValidatorRectangle *left,
    const CastleValidatorRectangle *right
)
{
    return left->left < right->right && left->right > right->left
        && left->top < right->bottom && left->bottom > right->top;
}

/**
 * Calculates the orientation of three points without overflowing integer
 * coordinate differences.
 *
 * @param a First point.
 * @param b Second point.
 * @param c Third point.
 * @return Positive, negative, or zero according to the turn direction.
 */
static long double orientation(
    const CastleValidatorPoint *a,
    const CastleValidatorPoint *b,
    const CastleValidatorPoint *c
)
{
    return ((long double)b->x - a->x) * ((long double)c->y - a->y)
        - ((long double)b->y - a->y) * ((long double)c->x - a->x);
}

/**
 * Checks whether a point lies on a closed segment.
 *
 * @param point Point being tested.
 * @param start First segment endpoint.
 * @param end Second segment endpoint.
 * @return Non-zero when point is on the segment.
 */
static short point_on_segment(
    const CastleValidatorPoint *point,
    const CastleValidatorPoint *start,
    const CastleValidatorPoint *end
)
{
    return orientation(start, end, point) == 0
        && point->x >= (start->x < end->x ? start->x : end->x)
        && point->x <= (start->x > end->x ? start->x : end->x)
        && point->y >= (start->y < end->y ? start->y : end->y)
        && point->y <= (start->y > end->y ? start->y : end->y);
}

/**
 * Tests whether two closed line segments intersect.
 *
 * @param a First segment start.
 * @param b First segment end.
 * @param c Second segment start.
 * @param d Second segment end.
 * @return Non-zero if the segments intersect or touch.
 */
static short segments_intersect(
    const CastleValidatorPoint *a,
    const CastleValidatorPoint *b,
    const CastleValidatorPoint *c,
    const CastleValidatorPoint *d
)
{
    long double ab_c = orientation(a, b, c);
    long double ab_d = orientation(a, b, d);
    long double cd_a = orientation(c, d, a);
    long double cd_b = orientation(c, d, b);

    if (((ab_c > 0 && ab_d < 0) || (ab_c < 0 && ab_d > 0))
        && ((cd_a > 0 && cd_b < 0) || (cd_a < 0 && cd_b > 0)))
    {
        return 1;
    }
    return (ab_c == 0 && point_on_segment(c, a, b))
        || (ab_d == 0 && point_on_segment(d, a, b))
        || (cd_a == 0 && point_on_segment(a, c, d))
        || (cd_b == 0 && point_on_segment(b, c, d));
}

/**
 * Tests whether a point lies in or on a polygon.
 *
 * @param x Point X coordinate.
 * @param y Point Y coordinate.
 * @param polygon Polygon being tested.
 * @return Non-zero if the point lies inside or on the polygon.
 */
static short point_in_polygon(
    long long x,
    long long y,
    const CastleDataPolygon *polygon
)
{
    size_t index;
    size_t previous;
    short inside;

    if (!polygon || polygon->point_count < 3)
    {
        return 0;
    }

    inside = 0;
    previous = polygon->point_count - 1;
    for (index = 0; index < polygon->point_count; index++)
    {
        CastleValidatorPoint start;
        CastleValidatorPoint end;
        CastleValidatorPoint point;

        start.x = polygon->points[previous].x;
        start.y = polygon->points[previous].y;
        end.x = polygon->points[index].x;
        end.y = polygon->points[index].y;
        point.x = x;
        point.y = y;
        if (point_on_segment(&point, &start, &end))
        {
            return 1;
        }

        if ((start.y > y) != (end.y > y))
        {
            long double crossing_x = start.x
                + ((long double)y - start.y)
                    * ((long double)end.x - start.x)
                    / ((long double)end.y - start.y);
            if ((long double)x < crossing_x)
            {
                inside = !inside;
            }
        }
        previous = index;
    }
    return inside;
}

/**
 * Tests whether a point lies strictly inside a polygon, excluding its boundary.
 *
 * @param x Point X coordinate.
 * @param y Point Y coordinate.
 * @param polygon Polygon being tested.
 * @return Non-zero if the point lies in the polygon interior.
 */
static short point_strictly_in_polygon(
    long double x,
    long double y,
    const CastleDataPolygon *polygon
)
{
    size_t index;
    size_t previous;
    short inside = 0;

    if (!polygon || polygon->point_count < 3)
    {
        return 0;
    }

    previous = polygon->point_count - 1;
    for (index = 0; index < polygon->point_count; index++)
    {
        long double start_x = polygon->points[previous].x;
        long double start_y = polygon->points[previous].y;
        long double end_x = polygon->points[index].x;
        long double end_y = polygon->points[index].y;
        long double side = (end_x - start_x) * (y - start_y)
            - (end_y - start_y) * (x - start_x);

        if (side == 0
            && x >= (start_x < end_x ? start_x : end_x)
            && x <= (start_x > end_x ? start_x : end_x)
            && y >= (start_y < end_y ? start_y : end_y)
            && y <= (start_y > end_y ? start_y : end_y))
        {
            return 0;
        }
        if ((start_y > y) != (end_y > y)
            && x < start_x + (y - start_y) * (end_x - start_x)
                / (end_y - start_y))
        {
            inside = !inside;
        }
        previous = index;
    }
    return inside;
}

/**
 * Tests whether two segments cross through their interiors, not merely touch.
 *
 * @param a First segment start.
 * @param b First segment end.
 * @param c Second segment start.
 * @param d Second segment end.
 * @return Non-zero if the segments cross properly.
 */
static short segments_cross_interiors(
    const CastleValidatorPoint *a,
    const CastleValidatorPoint *b,
    const CastleValidatorPoint *c,
    const CastleValidatorPoint *d
)
{
    long double ab_c = orientation(a, b, c);
    long double ab_d = orientation(a, b, d);
    long double cd_a = orientation(c, d, a);
    long double cd_b = orientation(c, d, b);

    return ((ab_c > 0 && ab_d < 0) || (ab_c < 0 && ab_d > 0))
        && ((cd_a > 0 && cd_b < 0) || (cd_a < 0 && cd_b > 0));
}

/**
 * Matches Path2D.intersects by requiring polygon and rectangle interiors to meet.
 *
 * @param polygon Polygon to test.
 * @param rectangle Rectangle to test.
 * @return Non-zero if their interiors overlap.
 */
static short polygon_intersects_rectangle(
    const CastleValidatorPolygon *polygon_entry,
    const CastleValidatorRectangle *rectangle
)
{
    const CastleDataPolygon *polygon;
    size_t index;
    CastleValidatorPoint corners[4];
    long double center_x;
    long double center_y;

    if (!polygon_entry)
    {
        return 0;
    }
    polygon = polygon_entry->polygon;
    if (!polygon || polygon->point_count < 3
        || rectangle->left >= rectangle->right
        || rectangle->top >= rectangle->bottom)
    {
        return 0;
    }
    if (polygon_entry->bounds.right < rectangle->left
        || polygon_entry->bounds.left > rectangle->right
        || polygon_entry->bounds.bottom < rectangle->top
        || polygon_entry->bounds.top > rectangle->bottom)
    {
        return 0;
    }

    corners[0].x = rectangle->left;
    corners[0].y = rectangle->top;
    corners[1].x = rectangle->right;
    corners[1].y = rectangle->top;
    corners[2].x = rectangle->right;
    corners[2].y = rectangle->bottom;
    corners[3].x = rectangle->left;
    corners[3].y = rectangle->bottom;
    center_x = ((long double)rectangle->left + rectangle->right) / 2;
    center_y = ((long double)rectangle->top + rectangle->bottom) / 2;

    for (index = 0; index < polygon->point_count; index++)
    {
        CastleValidatorPoint start;
        CastleValidatorPoint end;
        CastleValidatorPoint rectangle_start;
        CastleValidatorPoint rectangle_end;
        short edge;

        start.x = polygon->points[index].x;
        start.y = polygon->points[index].y;
        end.x = polygon->points[
            (index + 1) % polygon->point_count
        ].x;
        end.y = polygon->points[
            (index + 1) % polygon->point_count
        ].y;
        if (start.x > rectangle->left && start.x < rectangle->right
            && start.y > rectangle->top && start.y < rectangle->bottom)
        {
            return 1;
        }

        if (start.x > rectangle->left && start.x < rectangle->right
            && start.y > rectangle->top && start.y < rectangle->bottom)
        {
            return 1;
        }

        if ((start.x < end.x ? start.x : end.x) >= rectangle->right
            || (start.x > end.x ? start.x : end.x) <= rectangle->left
            || (start.y < end.y ? start.y : end.y) >= rectangle->bottom
            || (start.y > end.y ? start.y : end.y) <= rectangle->top)
        {
            continue;
        }

        for (edge = 0; edge < 4; edge++)
        {
            rectangle_start = corners[edge];
            rectangle_end = corners[(edge + 1) % 4];
            if (segments_cross_interiors(
                &start,
                &end,
                &rectangle_start,
                &rectangle_end
            ))
            {
                return 1;
            }
        }
    }
    for (index = 0; index < 4; index++)
    {
        if (point_strictly_in_polygon(
            corners[index].x,
            corners[index].y,
            polygon
        ))
        {
            return 1;
        }
    }
    return point_strictly_in_polygon(center_x, center_y, polygon);
}

/**
 * Tests whether a rectangle is fully contained by a polygon.
 *
 * @param rectangle Object rectangle.
 * @param polygon Candidate enclosing wall polygon.
 * @return Non-zero if the full rectangle is within the polygon.
 */
static short polygon_contains_rectangle(
    const CastleValidatorRectangle *rectangle,
    const CastleDataPolygon *polygon
)
{
    CastleValidatorPoint corners[4];
    size_t index;

    if (!polygon || polygon->point_count < 3
        || rectangle->left >= rectangle->right
        || rectangle->top >= rectangle->bottom
        || rectangle->left < INT_MIN || rectangle->right > INT_MAX
        || rectangle->top < INT_MIN || rectangle->bottom > INT_MAX)
    {
        return 0;
    }

    corners[0].x = rectangle->left;
    corners[0].y = rectangle->top;
    corners[1].x = rectangle->right;
    corners[1].y = rectangle->top;
    corners[2].x = rectangle->right;
    corners[2].y = rectangle->bottom;
    corners[3].x = rectangle->left;
    corners[3].y = rectangle->bottom;

    for (index = 0; index < 4; index++)
    {
        if (!point_in_polygon(
            corners[index].x,
            corners[index].y,
            polygon
        ))
        {
            return 0;
        }
    }

    for (index = 0; index < polygon->point_count; index++)
    {
        CastleValidatorPoint wall_start;
        CastleValidatorPoint wall_end;
        wall_start.x = polygon->points[index].x;
        wall_start.y = polygon->points[index].y;
        wall_end.x = polygon->points[
            (index + 1) % polygon->point_count
        ].x;
        wall_end.y = polygon->points[
            (index + 1) % polygon->point_count
        ].y;
        short edge;

        for (edge = 0; edge < 4; edge++)
        {
            if (segments_intersect(
                &wall_start,
                &wall_end,
                &corners[edge],
                &corners[(edge + 1) % 4]
            ))
            {
                return 0;
            }
        }
    }
    return 1;
}

/**
 * Checks whether any wall polygon fully contains an object rectangle.
 *
 * @param rectangle Object rectangle.
 * @param polygons Classified wall and roof polygons.
 * @param polygon_count Number of polygons.
 * @return Non-zero if one wall polygon contains the rectangle.
 */
static short is_inside_wall(
    const CastleValidatorRectangle *rectangle,
    const CastleValidatorPolygon *polygons,
    size_t polygon_count
)
{
    size_t index;

    for (index = 0; index < polygon_count; index++)
    {
        if (!polygons[index].is_roof
            && polygon_contains_rectangle(rectangle, polygons[index].polygon))
        {
            return 1;
        }
    }
    return 0;
}

/**
 * Releases validation-list storage and resets its fields.
 *
 * @param problems List to release.
 */
void castle_validator_destroy(CastleProblemList *problems)
{
    if (!problems)
    {
        return;
    }
    free(problems->items);
    problems->items = 0;
    problems->count = 0;
    problems->capacity = 0;
}

/**
 * Validates castle geometry and starting resource values.
 *
 * @param castle Castle to validate, or null when none is active.
 * @param problems Receives the complete list of findings.
 * @return Non-zero on success; zero if allocation failed.
 */
short castle_validator_validate(
    const CastleDataCastle *castle,
    CastleProblemList *problems
)
{
    CastleProblemList result = { 0, 0, 0 };
    CastleValidatorPolygon *polygons = 0;
    size_t polygon_count = 0;
    size_t drawing_index;
    size_t cannon_index;
    size_t other_cannon_index;
    size_t polygon_index;
    int fill_style = CASTLE_VALIDATOR_PATTERN_FILL_STYLE;
    int fill_index = CASTLE_VALIDATOR_MASONRY_FILL_INDEX;
    short has_throne;
    short has_vane;
    short has_money;
    short has_powder;
    short has_balls;
    short has_wall;
    CastleValidatorRectangle throne;
    CastleValidatorRectangle money;
    CastleValidatorRectangle powder;
    CastleValidatorRectangle balls;
    CastleValidatorRectangle cannon;
    CastleValidatorRectangle vane;

    if (!problems)
    {
        return 0;
    }

    if (castle)
    {
        has_wall = 0;
        if (castle->drawing_count > SIZE_MAX / sizeof(*polygons))
        {
            return 0;
        }
        if (castle->drawing_count > 0)
        {
            polygons = (CastleValidatorPolygon *)malloc(
                castle->drawing_count * sizeof(*polygons)
            );
            if (!polygons)
            {
                return 0;
            }
        }
        for (drawing_index = 0;
             drawing_index < castle->drawing_count;
             drawing_index++)
        {
            const CastleDataDrawing *drawing = &castle->drawing[drawing_index];

            if (drawing->type == CASTLE_DATA_DRAW_FILL_STYLE)
            {
                fill_style = drawing->value.fill_style.style;
                fill_index = drawing->value.fill_style.index;
            }
            else if (drawing->type == CASTLE_DATA_DRAW_POLYGON)
            {
                size_t point_index;
                const CastleDataPolygon *polygon = &drawing->value.polygon;

                polygons[polygon_count].polygon = &drawing->value.polygon;
                polygons[polygon_count].bounds.left = LLONG_MAX;
                polygons[polygon_count].bounds.top = LLONG_MAX;
                polygons[polygon_count].bounds.right = LLONG_MIN;
                polygons[polygon_count].bounds.bottom = LLONG_MIN;
                for (point_index = 0;
                     point_index < polygon->point_count;
                     point_index++)
                {
                    const CastleDataPoint *point = &polygon->points[point_index];

                    if (point->x < polygons[polygon_count].bounds.left)
                    {
                        polygons[polygon_count].bounds.left = point->x;
                    }
                    if (point->y < polygons[polygon_count].bounds.top)
                    {
                        polygons[polygon_count].bounds.top = point->y;
                    }
                    if (point->x > polygons[polygon_count].bounds.right)
                    {
                        polygons[polygon_count].bounds.right = point->x;
                    }
                    if (point->y > polygons[polygon_count].bounds.bottom)
                    {
                        polygons[polygon_count].bounds.bottom = point->y;
                    }
                }
                polygons[polygon_count].is_roof =
                    fill_style != CASTLE_VALIDATOR_PATTERN_FILL_STYLE
                    || fill_index != CASTLE_VALIDATOR_MASONRY_FILL_INDEX;
                if (!polygons[polygon_count].is_roof)
                {
                    has_wall = 1;
                }
                polygon_count++;
            }
        }

        has_throne = castle_data_is_point_set(&castle->throne);
        has_vane = castle_data_is_point_set(&castle->wind_vane);
        has_money = castle_data_is_point_set(&castle->money);
        has_powder = castle_data_is_point_set(&castle->powder);
        has_balls = castle_data_is_point_set(&castle->cannonballs);

        if (!has_throne
            && !append_problem(&result, MSG_MISS_THRONE, 0))
        {
            goto allocation_failure;
        }
        if (!has_money
            && !append_problem(&result, MSG_MISS_MONEY, 0))
        {
            goto allocation_failure;
        }
        if (!has_balls
            && !append_problem(&result, MSG_MISS_BALLS, 0))
        {
            goto allocation_failure;
        }
        if (!has_powder
            && !append_problem(&result, MSG_MISS_POWDER, 0))
        {
            goto allocation_failure;
        }
        if (!has_vane
            && !append_problem(&result, MSG_MISS_VANE, 0))
        {
            goto allocation_failure;
        }
        if (!has_wall
            && !append_problem(&result, MSG_MISS_WALL, 0))
        {
            goto allocation_failure;
        }
        if (!has_element_width(castle)
            && !append_problem(&result, MSG_CASTLE_WIDE, 0))
        {
            goto allocation_failure;
        }
        if (has_wall)
        {
            if (has_throne)
            {
                throne = object_rectangle(
                    &castle->throne,
                    CASTLE_VALIDATOR_THRONE_WIDTH,
                    CASTLE_VALIDATOR_THRONE_HEIGHT
                );
                if (!is_inside_wall(&throne, polygons, polygon_count)
                    && !append_problem(&result, MSG_OUT_THRONE, 0))
                {
                    goto allocation_failure;
                }
            }
            if (has_money)
            {
                money = object_rectangle(
                    &castle->money,
                    castle->money_storage.width,
                    castle->money_storage.height
                );
                if (!is_inside_wall(&money, polygons, polygon_count)
                    && !append_problem(&result, MSG_OUT_MONEY, 0))
                {
                    goto allocation_failure;
                }
            }
            if (has_balls)
            {
                balls = object_rectangle(
                    &castle->cannonballs,
                    castle->cannonball_storage.width,
                    castle->cannonball_storage.height
                );
                if (!is_inside_wall(&balls, polygons, polygon_count)
                    && !append_problem(&result, MSG_OUT_BALLS, 0))
                {
                    goto allocation_failure;
                }
            }
            if (has_powder)
            {
                powder = object_rectangle(
                    &castle->powder,
                    castle->powder_storage.width,
                    castle->powder_storage.height
                );
                if (!is_inside_wall(&powder, polygons, polygon_count)
                    && !append_problem(&result, MSG_OUT_POWDER, 0))
                {
                    goto allocation_failure;
                }
            }
        }

        if (has_throne)
        {
            throne = object_rectangle(
                &castle->throne,
                CASTLE_VALIDATOR_THRONE_WIDTH,
                CASTLE_VALIDATOR_THRONE_HEIGHT
            );
        }
        if (has_money)
        {
            money = object_rectangle(
                &castle->money,
                castle->money_storage.width,
                castle->money_storage.height
            );
        }
        if (has_powder)
        {
            powder = object_rectangle(
                &castle->powder,
                castle->powder_storage.width,
                castle->powder_storage.height
            );
        }
        if (has_balls)
        {
            balls = object_rectangle(
                &castle->cannonballs,
                castle->cannonball_storage.width,
                castle->cannonball_storage.height
            );
        }
        if (has_vane)
        {
            vane = wind_vane_rectangle(&castle->wind_vane);
        }

#define APPEND_RECTANGLE_OVERLAP(condition, message) \
        do \
        { \
            if ((condition) && !append_problem(&result, message, 0)) \
            { \
                goto allocation_failure; \
            } \
        } while (0)
        APPEND_RECTANGLE_OVERLAP(
            has_throne && has_money && rectangles_overlap(&throne, &money),
            MSG_OVER_THR_MON
        );
        APPEND_RECTANGLE_OVERLAP(
            has_throne && has_balls && rectangles_overlap(&throne, &balls),
            MSG_OVER_THR_BAL
        );
        APPEND_RECTANGLE_OVERLAP(
            has_throne && has_powder && rectangles_overlap(&throne, &powder),
            MSG_OVER_THR_POW
        );
        APPEND_RECTANGLE_OVERLAP(
            has_money && has_balls && rectangles_overlap(&money, &balls),
            MSG_OVER_MON_BAL
        );
        APPEND_RECTANGLE_OVERLAP(
            has_money && has_powder && rectangles_overlap(&money, &powder),
            MSG_OVER_MON_POW
        );
        APPEND_RECTANGLE_OVERLAP(
            has_balls && has_powder && rectangles_overlap(&balls, &powder),
            MSG_OVER_BAL_POW
        );
#undef APPEND_RECTANGLE_OVERLAP

        for (cannon_index = 0; cannon_index < castle->cannon_count;
             cannon_index++)
        {
            const CastleDataPoint *cannon_position =
                &castle->cannons[cannon_index];

            if (!castle_data_is_point_set(cannon_position))
            {
                continue;
            }
            cannon = object_rectangle(
                cannon_position,
                CASTLE_VALIDATOR_CANNON_WIDTH,
                CASTLE_VALIDATOR_CANNON_HEIGHT
            );
#define APPEND_CANNON_OVERLAP(condition, message) \
            do \
            { \
                if ((condition) && !append_problem(&result, message, 0)) \
                { \
                    goto allocation_failure; \
                } \
            } while (0)
            APPEND_CANNON_OVERLAP(
                has_throne && rectangles_overlap(&cannon, &throne),
                MSG_OVER_CAN_THR
            );
            APPEND_CANNON_OVERLAP(
                has_money && rectangles_overlap(&cannon, &money),
                MSG_OVER_CAN_MON
            );
            APPEND_CANNON_OVERLAP(
                has_balls && rectangles_overlap(&cannon, &balls),
                MSG_OVER_CAN_BAL
            );
            APPEND_CANNON_OVERLAP(
                has_powder && rectangles_overlap(&cannon, &powder),
                MSG_OVER_CAN_POW
            );
            for (polygon_index = 0; polygon_index < polygon_count;
                 polygon_index++)
            {
                if (polygon_intersects_rectangle(
                    &polygons[polygon_index],
                    &cannon
                ))
                {
                    short message_id = polygons[polygon_index].is_roof
                        ? MSG_OVER_CAN_ROF
                        : MSG_OVER_CAN_WAL;
                    if (!append_problem(&result, message_id, 0))
                    {
                        goto allocation_failure;
                    }
                }
            }
            for (other_cannon_index = cannon_index + 1;
                 other_cannon_index < castle->cannon_count;
                 other_cannon_index++)
            {
                if (castle_data_is_point_set(
                        &castle->cannons[other_cannon_index])
                    && rectangles_overlap(
                        &cannon,
                        &(CastleValidatorRectangle){
                            castle->cannons[other_cannon_index].x,
                            castle->cannons[other_cannon_index].y,
                            (long long)castle->cannons[other_cannon_index].x
                                + CASTLE_VALIDATOR_CANNON_WIDTH,
                            (long long)castle->cannons[other_cannon_index].y
                                + CASTLE_VALIDATOR_CANNON_HEIGHT
                        })
                    && !append_problem(&result, MSG_OVER_CAN_CAN, 0))
                {
                    goto allocation_failure;
                }
            }
#undef APPEND_CANNON_OVERLAP
        }

        if (has_vane)
        {
            if (has_throne && rectangles_overlap(&vane, &throne)
                && !append_problem(&result, MSG_OVER_VAN_THR, 0))
            {
                goto allocation_failure;
            }
            if (has_money && rectangles_overlap(&vane, &money)
                && !append_problem(&result, MSG_OVER_VAN_MON, 0))
            {
                goto allocation_failure;
            }
            if (has_balls && rectangles_overlap(&vane, &balls)
                && !append_problem(&result, MSG_OVER_VAN_BAL, 0))
            {
                goto allocation_failure;
            }
            if (has_powder && rectangles_overlap(&vane, &powder)
                && !append_problem(&result, MSG_OVER_VAN_POW, 0))
            {
                goto allocation_failure;
            }
        }

        if (has_vane)
        {
            for (cannon_index = 0; cannon_index < castle->cannon_count;
                 cannon_index++)
            {
                if (castle_data_is_point_set(&castle->cannons[cannon_index]))
                {
                    cannon = object_rectangle(
                        &castle->cannons[cannon_index],
                        CASTLE_VALIDATOR_CANNON_WIDTH,
                        CASTLE_VALIDATOR_CANNON_HEIGHT
                    );
                    if (rectangles_overlap(&vane, &cannon)
                        && !append_problem(&result, MSG_OVER_VAN_CAN, 0))
                    {
                        goto allocation_failure;
                    }
                }
            }
            for (polygon_index = 0; polygon_index < polygon_count;
                 polygon_index++)
            {
                if (polygon_intersects_rectangle(
                    &polygons[polygon_index],
                    &vane
                ))
                {
                    short message_id = polygons[polygon_index].is_roof
                        ? MSG_OVER_VAN_ROF
                        : MSG_OVER_VAN_WAL;
                    if (!append_problem(&result, message_id, 0))
                    {
                        goto allocation_failure;
                    }
                }
            }
        }

        if (has_money && castle->resources.money == 0
            && !append_problem(&result, MSG_ZERO_MONEY, 1))
        {
            goto allocation_failure;
        }
        if (has_powder && castle->resources.powder == 0
            && !append_problem(&result, MSG_ZERO_POWDER, 1))
        {
            goto allocation_failure;
        }
        if (has_balls && castle->resources.cannonballs == 0
            && !append_problem(&result, MSG_ZERO_BALLS, 1))
        {
            goto allocation_failure;
        }
        if (castle->resources.people >= 0
            && castle->resources.people == 0
            && !append_problem(&result, MSG_ZERO_PEOPLE, 1))
        {
            goto allocation_failure;
        }
        if (castle->cannon_count == 0
            && !append_problem(&result, MSG_NO_CANNONS, 1))
        {
            goto allocation_failure;
        }
    }

    free(polygons);
    castle_validator_destroy(problems);
    *problems = result;
    return 1;

allocation_failure:
    free(polygons);
    castle_validator_destroy(&result);
    return 0;
}
