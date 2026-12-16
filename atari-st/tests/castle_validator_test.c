#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "BALLERED.h"
#include "castle_validator.h"

/**
 * Marks every object position as unset in a castle fixture.
 *
 * @param castle Castle fixture to initialize.
 */
static void unset_castle_objects(CastleDataCastle *castle)
{
    size_t index;

    castle->throne.x = CASTLE_DATA_UNSET_COORDINATE;
    castle->throne.y = CASTLE_DATA_UNSET_COORDINATE;
    castle->wind_vane.x = CASTLE_DATA_UNSET_COORDINATE;
    castle->wind_vane.y = CASTLE_DATA_UNSET_COORDINATE;
    castle->money.x = CASTLE_DATA_UNSET_COORDINATE;
    castle->money.y = CASTLE_DATA_UNSET_COORDINATE;
    castle->powder.x = CASTLE_DATA_UNSET_COORDINATE;
    castle->powder.y = CASTLE_DATA_UNSET_COORDINATE;
    castle->cannonballs.x = CASTLE_DATA_UNSET_COORDINATE;
    castle->cannonballs.y = CASTLE_DATA_UNSET_COORDINATE;
    for (index = 0; index < CASTLE_DATA_CANNON_POSITION_COUNT; index++)
    {
        castle->cannons[index].x = CASTLE_DATA_UNSET_COORDINATE;
        castle->cannons[index].y = CASTLE_DATA_UNSET_COORDINATE;
    }
}

/**
 * Checks whether a validation result contains a resource-backed finding.
 *
 * @param problems Result to inspect.
 * @param message_id Resource ID being searched for.
 * @return Non-zero if a matching finding exists.
 */
static short contains_problem(
    const CastleProblemList *problems,
    short message_id
)
{
    size_t index;

    for (index = 0; index < problems->count; index++)
    {
        if (problems->items[index].message_id == message_id)
        {
            return 1;
        }
    }
    return 0;
}

/**
 * Exercises missing, warning, overlap, and empty-document validation cases.
 *
 * @return Zero when all checks pass.
 */
int main(void)
{
    CastleDataCastle castle;
    CastleProblemList problems = { 0, 0, 0 };
    CastleDataPoint wall_points[] = {
        { 0, 0 },
        { 100, 0 },
        { 100, 100 },
        { 0, 100 }
    };
    CastleDataPoint roof_points[] = {
        { 50, 50 },
        { 150, 50 },
        { 150, 150 },
        { 50, 150 }
    };
    CastleDataPoint wide_points[] = {
        { 0, 0 },
        { 201, 0 },
        { 201, 100 },
        { 0, 100 }
    };
    CastleDataDrawing drawings[3];

    memset(&castle, 0, sizeof(castle));
    unset_castle_objects(&castle);
    castle.width = 641;
    assert(castle_validator_validate(&castle, &problems));
    assert(contains_problem(&problems, MSG_MISS_THRONE));
    assert(contains_problem(&problems, MSG_MISS_MONEY));
    assert(contains_problem(&problems, MSG_MISS_BALLS));
    assert(contains_problem(&problems, MSG_MISS_POWDER));
    assert(contains_problem(&problems, MSG_MISS_VANE));
    assert(contains_problem(&problems, MSG_MISS_WALL));
    assert(!contains_problem(&problems, MSG_CASTLE_WIDE));
    assert(!contains_problem(&problems, MSG_ZERO_MONEY));
    assert(!contains_problem(&problems, MSG_ZERO_POWDER));
    assert(!contains_problem(&problems, MSG_ZERO_BALLS));
    assert(contains_problem(&problems, MSG_ZERO_PEOPLE));
    assert(contains_problem(&problems, MSG_NO_CANNONS));
    assert(problems.count == 8);
    assert(contains_problem(&problems, MSG_NO_CANNONS));
    {
        size_t index;
        for (index = 0; index < problems.count; index++)
        {
            if (problems.items[index].message_id == MSG_NO_CANNONS
                || problems.items[index].message_id == MSG_ZERO_MONEY
                || problems.items[index].message_id == MSG_ZERO_PEOPLE)
            {
                assert(problems.items[index].is_warning);
            }
        }
    }

    castle_validator_destroy(&problems);
    castle.width = 641;
    castle.throne.x = 0;
    castle.throne.y = 0;
    castle.money.x = 181;
    castle.money.y = 0;
    castle.money_storage.width = 20;
    assert(castle_validator_validate(&castle, &problems));
    assert(contains_problem(&problems, MSG_CASTLE_WIDE));
    castle_validator_destroy(&problems);

    castle.width = 320;
    castle.throne.x = 10;
    castle.throne.y = 10;
    castle.money.x = 20;
    castle.money.y = 15;
    castle.money_storage.width = 20;
    castle.money_storage.height = 20;
    castle.cannonballs.x = 80;
    castle.cannonballs.y = 20;
    castle.cannonball_storage.width = 10;
    castle.cannonball_storage.height = 10;
    castle.powder.x = 140;
    castle.powder.y = 20;
    castle.powder_storage.width = 10;
    castle.powder_storage.height = 10;
    castle.wind_vane.x = 180;
    castle.wind_vane.y = 100;
    castle.resources.money = 1;
    castle.resources.powder = 1;
    castle.resources.cannonballs = 1;
    castle.resources.people = 1;
    castle.resources.money = 0;
    assert(castle_validator_validate(&castle, &problems));
    assert(contains_problem(&problems, MSG_OVER_THR_MON));
    assert(contains_problem(&problems, MSG_ZERO_MONEY));
    assert(!contains_problem(&problems, MSG_CASTLE_WIDE));
    castle_validator_destroy(&problems);

    assert(castle_validator_validate(0, &problems));
    assert(problems.count == 0);
    castle_validator_destroy(&problems);

    memset(&castle, 0, sizeof(castle));
    unset_castle_objects(&castle);
    castle.width = 200;
    castle.resources.money = 1;
    castle.resources.powder = 1;
    castle.resources.cannonballs = 1;
    castle.resources.people = 1;
    memset(drawings, 0, sizeof(drawings));
    drawings[0].type = CASTLE_DATA_DRAW_POLYGON;
    drawings[0].value.polygon.points = wall_points;
    drawings[0].value.polygon.point_count = 4;
    drawings[1].type = CASTLE_DATA_DRAW_FILL_STYLE;
    drawings[1].value.fill_style.index = 11;
    drawings[2].type = CASTLE_DATA_DRAW_POLYGON;
    drawings[2].value.polygon.points = roof_points;
    drawings[2].value.polygon.point_count = 4;
    castle.drawing = drawings;
    castle.drawing_count = 3;
    assert(castle_validator_validate(&castle, &problems));
    assert(!contains_problem(&problems, MSG_OVER_WAL_ROF));
    assert(!contains_problem(&problems, MSG_MISS_WALL));
    castle_validator_destroy(&problems);

    drawings[0].type = CASTLE_DATA_DRAW_FILL_STYLE;
    drawings[0].value.fill_style.style = 1;
    drawings[0].value.fill_style.index = 9;
    drawings[1].type = CASTLE_DATA_DRAW_POLYGON;
    drawings[1].value.polygon.points = wall_points;
    drawings[1].value.polygon.point_count = 4;
    castle.drawing_count = 2;
    assert(castle_validator_validate(&castle, &problems));
    assert(contains_problem(&problems, MSG_MISS_WALL));
    castle_validator_destroy(&problems);

    castle.drawing = drawings;
    drawings[0].type = CASTLE_DATA_DRAW_POLYGON;
    drawings[0].value.polygon.points = wide_points;
    drawings[0].value.polygon.point_count = 4;
    castle.drawing_count = 1;
    assert(castle_validator_validate(&castle, &problems));
    assert(contains_problem(&problems, MSG_CASTLE_WIDE));
    castle_validator_destroy(&problems);

    memset(&castle, 0, sizeof(castle));
    unset_castle_objects(&castle);
    castle.width = 200;
    castle.resources.money = 1;
    castle.resources.powder = 1;
    castle.resources.cannonballs = 1;
    castle.resources.people = 1;
    castle.throne.x = 120;
    castle.throne.y = 20;
    drawings[0].type = CASTLE_DATA_DRAW_POLYGON;
    drawings[0].value.polygon.points = wall_points;
    drawings[0].value.polygon.point_count = 4;
    castle.drawing = drawings;
    castle.drawing_count = 1;
    assert(castle_validator_validate(&castle, &problems));
    assert(contains_problem(&problems, MSG_OUT_THRONE));
    castle_validator_destroy(&problems);

    memset(&castle, 0, sizeof(castle));
    unset_castle_objects(&castle);
    castle.width = 200;
    castle.resources.money = 1;
    castle.resources.powder = 1;
    castle.resources.cannonballs = 1;
    castle.resources.people = 1;
    castle.throne.x = 10;
    castle.throne.y = 10;
    castle.cannons[0].x = 15;
    castle.cannons[0].y = 10;
    castle.cannons[1].x = 20;
    castle.cannons[1].y = 10;
    castle.cannon_count = 2;
    drawings[0].type = CASTLE_DATA_DRAW_POLYGON;
    drawings[0].value.polygon.points = wall_points;
    drawings[0].value.polygon.point_count = 4;
    castle.drawing = drawings;
    castle.drawing_count = 1;
    assert(castle_validator_validate(&castle, &problems));
    assert(contains_problem(&problems, MSG_OVER_CAN_THR));
    assert(contains_problem(&problems, MSG_OVER_CAN_CAN));
    assert(contains_problem(&problems, MSG_OVER_CAN_WAL));
    castle_validator_destroy(&problems);

    castle.cannons[0].x = 150;
    castle.cannons[1].x = 180;
    assert(castle_validator_validate(&castle, &problems));
    assert(!contains_problem(&problems, MSG_OVER_CAN_WAL));
    castle_validator_destroy(&problems);

    castle.cannons[0].x = 100;
    castle.cannons[0].y = 20;
    assert(castle_validator_validate(&castle, &problems));
    assert(!contains_problem(&problems, MSG_OVER_CAN_WAL));
    castle_validator_destroy(&problems);

    castle.cannons[0].x = 99;
    assert(castle_validator_validate(&castle, &problems));
    assert(contains_problem(&problems, MSG_OVER_CAN_WAL));
    castle_validator_destroy(&problems);

    castle.cannons[0].x = 100;
    castle.cannons[0].y = 100;
    assert(castle_validator_validate(&castle, &problems));
    assert(!contains_problem(&problems, MSG_OVER_CAN_WAL));
    castle_validator_destroy(&problems);

    puts("castle_validator_test: passed");
    return 0;
}
