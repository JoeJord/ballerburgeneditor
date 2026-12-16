#ifndef BALLERBURGENEDITOR_ATARI_ST_CASTLE_VALIDATOR_H
#define BALLERBURGENEDITOR_ATARI_ST_CASTLE_VALIDATOR_H

#include <stddef.h>

#include "castle_data.h"

/**
 * One localized finding produced while validating a castle.
 */
typedef CastleDataProblem CastleProblem;

/**
 * Dynamically sized list of validation findings.
 */
typedef struct
{
    /** Owned validation findings. */
    CastleProblem *items;
    /** Number of findings in items. */
    size_t count;
    /** Allocated capacity of items. */
    size_t capacity;
} CastleProblemList;

/**
 * Validates castle geometry and starting values.
 *
 * A null castle produces an empty list. The output must be initialized to
 * { NULL, 0, 0 }; its previous contents are released only after validation
 * succeeds.
 *
 * @param castle Castle to validate, or null when no castle is active.
 * @param problems Receives the complete list of findings.
 * @return Non-zero on success; zero if an allocation failed.
 */
short castle_validator_validate(
    const CastleDataCastle *castle,
    CastleProblemList *problems
);

/**
 * Releases the storage owned by a validation result.
 *
 * @param problems Validation result to release.
 */
void castle_validator_destroy(CastleProblemList *problems);

#endif
