#ifndef BALLERBURGENEDITOR_ATARI_ST_DOCUMENT_WINDOW_H
#define BALLERBURGENEDITOR_ATARI_ST_DOCUMENT_WINDOW_H

#include <stddef.h>
#include <gem.h>

#include "castle_data.h"

/**
 * Direction used to navigate the active document's castle collection.
 */
typedef enum
{
    /** Select the castle before the currently displayed castle. */
    DOCUMENT_CASTLE_PREVIOUS = -1,
    /** Select the castle after the currently displayed castle. */
    DOCUMENT_CASTLE_NEXT = 1
} DocumentCastleNavigation;

/**
 * Resource value displayed in the property palette.
 */
typedef enum
{
    /** Starting money resource value. */
    DOCUMENT_RESOURCE_MONEY,
    /** Starting powder resource value. */
    DOCUMENT_RESOURCE_POWDER,
    /** Starting cannonball resource value. */
    DOCUMENT_RESOURCE_CANNONBALLS,
    /** Starting people resource value. */
    DOCUMENT_RESOURCE_PEOPLE
} DocumentResourceKind;

/**
 * Creates and opens a new blank document window.
 *
 * @return Non-zero if the window was created and opened successfully.
 */
short document_window_create(void);

/**
 * Parses a DAT file and opens its castle collection in a document window.
 *
 * @param path Full path to the selected file.
 * @return Non-zero if the document window was created successfully.
 */
short document_window_open_file(const char *path);

/**
 * Closes the topmost document window.
 *
 * @return Non-zero if a document window was closed.
 */
short document_window_close_top(void);

/**
 * Selects an adjacent castle in the active document and redraws its work area.
 *
 * @param direction Previous or next castle.
 * @return Non-zero if a different castle was selected.
 */
short document_window_navigate_castles(DocumentCastleNavigation direction);

/**
 * Checks whether the active document can navigate in the requested direction.
 *
 * @param direction Previous or next castle.
 * @return Non-zero if an adjacent castle exists in the active document.
 */
short document_window_can_navigate_castles(DocumentCastleNavigation direction);

/**
 * Checks whether the active document has a change available to undo.
 *
 * @return Non-zero if Undo is available.
 */
short document_window_can_undo(void);

/**
 * Checks whether the active document has a change available to redo.
 *
 * @return Non-zero if Redo is available.
 */
short document_window_can_redo(void);

/**
 * Restores the active document's previous content snapshot.
 *
 * @return Non-zero if a snapshot was restored.
 */
short document_window_undo(void);

/**
 * Restores the active document's next content snapshot.
 *
 * @return Non-zero if a snapshot was restored.
 */
short document_window_redo(void);

/**
 * Draws any document work areas deferred until after UI state updates.
 */
void document_window_flush_pending_redraws(void);

/**
 * Checks whether at least one document window is open.
 *
 * @return Non-zero if a document window is open.
 */
short document_window_has_open_windows(void);

/**
 * Checks whether another document window can be opened.
 *
 * @return Non-zero if at least one document-window slot is available.
 */
short document_window_has_capacity(void);

/**
 * Checks whether the active document has at least one castle.
 *
 * @return Non-zero if the active document window has a castle.
 */
short document_window_has_castle(void);

/**
 * Reads the starting resource values of the active castle.
 *
 * Missing active castles produce zero values and a false result.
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
);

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
);

/**
 * Returns the active document's selected castle for read-only inspection.
 *
 * @return Active castle, or null when no castle is selected.
 */
const CastleDataCastle *document_window_get_active_castle(void);

/**
 * Returns the active document's castle-content revision.
 *
 * @return Revision that changes after edits or history restoration.
 */
unsigned long document_window_get_active_castle_revision(void);

/**
 * Analyzes the active castle and caches its findings with that castle.
 *
 * @return Non-zero if analysis completed successfully.
 */
short document_window_analyze_active_castle(void);

/**
 * Checks whether any castle in the active document needs analysis.
 *
 * @return Non-zero if at least one castle has stale analysis.
 */
short document_window_has_stale_analysis(void);

/**
 * Analyzes all castles in the active document that have stale analysis.
 *
 * @return Non-zero if all analyses completed successfully.
 */
short document_window_analyze_all_stale_castles(void);

/**
 * Checks whether any castle in the active document has validation problems.
 *
 * @return Non-zero if at least one castle has problems.
 */
short document_window_has_problems(void);

/**
 * Increments or decrements one active-castle resource value by one.
 *
 * Values remain non-negative and storage-backed resources cannot exceed
 * the capacity of their corresponding storage area.
 *
 * @param resource Resource value to change.
 * @param increase Non-zero to increment; zero to decrement.
 * @return Non-zero if the resource value changed.
 */
short document_window_adjust_resource(
    DocumentResourceKind resource,
    short increase
);

/**
 * Sets one active-castle resource value.
 *
 * Values must be non-negative and storage-backed resources cannot exceed
 * the capacity of their corresponding storage area.
 *
 * @param resource Resource value to change.
 * @param value New resource value.
 * @return Non-zero if the value was valid and applied.
 */
short document_window_set_resource(
    DocumentResourceKind resource,
    int value
);

/**
 * Checks whether the active castle has a throne.
 *
 * @return Non-zero if the active castle has a throne set.
 */
short document_window_has_throne(void);

/**
 * Checks whether the active castle has a wind vane.
 *
 * @return Non-zero if the active castle has a wind vane set.
 */
short document_window_has_wind_vane(void);

/**
 * Returns the cannon count of the active castle.
 *
 * @return The cannon count, or zero if no castle is active.
 */
size_t document_window_get_cannon_count(void);

/**
 * Adds a throne to the active castle at position (0, 0).
 *
 * @return Non-zero if the throne was added successfully.
 */
short document_window_add_throne(void);

/**
 * Adds a wind vane to the active castle at position (0, 0).
 *
 * @return Non-zero if the wind vane was added successfully.
 */
short document_window_add_wind_vane(void);

/**
 * Adds a cannon to the active castle at position (0, 0).
 *
 * @return Non-zero if the cannon was added successfully.
 */
short document_window_add_cannon(void);

/**
 * Starts creating a wall polygon in the active castle.
 *
 * Left clicks add vertices; Enter completes a polygon with at least three
 * vertices, and Escape cancels creation.
 *
 * @return Non-zero if polygon creation was started.
 */
short document_window_start_wall_creation(void);

/**
 * Starts creating a roof polygon in the active castle.
 *
 * Left clicks add vertices; Enter completes a polygon with at least three
 * vertices, and Escape cancels creation.
 *
 * @return Non-zero if polygon creation was started.
 */
short document_window_start_roof_creation(void);

/**
 * Handles keyboard input for an active polygon-creation operation.
 *
 * @param key GEM keyboard code returned by evnt_multi().
 * @return Non-zero if the key was used to complete or cancel creation.
 */
short document_window_handle_key(short key);

/**
 * Cancels any active polygon creation in all document windows.
 */
void document_window_cancel_polygon_creation(void);

/**
 * Checks whether the active castle has money storage.
 *
 * @return Non-zero if the active castle has money storage set.
 */
short document_window_has_money(void);

/**
 * Adds money storage to the active castle at position (0, 0) with resource unit size.
 *
 * @return Non-zero if the money storage was added successfully.
 */
short document_window_add_money_storage(void);

/**
 * Checks whether the active castle has powder storage.
 *
 * @return Non-zero if the active castle has powder storage set.
 */
short document_window_has_powder(void);

/**
 * Adds powder storage to the active castle at position (0, 0) with resource unit size.
 *
 * @return Non-zero if the powder storage was added successfully.
 */
short document_window_add_powder_storage(void);

/**
 * Checks whether the active castle has cannonball storage.
 *
 * @return Non-zero if the active castle has cannonball storage set.
 */
short document_window_has_cannonballs(void);

/**
 * Adds cannonball storage to the active castle at position (0, 0) with resource unit size.
 *
 * @return Non-zero if the cannonball storage was added successfully.
 */
short document_window_add_cannonball_storage(void);

/**
 * Checks whether the active document has unsaved changes.
 *
 * @return Non-zero if the active document has been modified.
 */
short document_window_is_modified(void);

/**
 * Checks whether any document has unsaved changes.
 *
 * @return Non-zero if any document has been modified.
 */
short document_window_has_unsaved_changes(void);

/**
 * Closes all document windows, prompting to save each unsaved document.
 *
 * @return Non-zero if all documents were closed successfully.
 */
short document_window_close_all(void);

/**
 * Saves the active document.
 *
 * If the document has no associated file, the save-as dialog is shown.
 * On success, the modification flag is cleared and the window title is updated.
 *
 * @param force_dialog Non-zero to always show the save-as dialog.
 * @return Non-zero if the document was saved successfully.
 */
short document_window_save(short force_dialog);

/**
 * Removes the currently selected castle from the active document.
 *
 * @return Non-zero if a castle was removed successfully.
 */
short document_window_remove_castle(void);

/**
 * Adds a new castle to the active document and selects it.
 *
 * @return Non-zero if a castle was added successfully.
 */
short document_window_add_castle(void);

/**
 * Sets the active document's zoom to one of the supported percentage levels.
 *
 * @param zoom_percent Requested zoom percentage.
 * @return Non-zero if the active castle view was updated.
 */
short document_window_set_zoom(short zoom_percent);

/**
 * Moves the active document to the next supported zoom level.
 *
 * @param direction Negative for zoom out, positive for zoom in.
 * @return Non-zero if the active castle view was updated.
 */
short document_window_step_zoom(short direction);

/**
 * Checks if zooming in is possible for the active document.
 *
 * @return Non-zero if zoom in is possible, zero otherwise.
 */
short document_window_can_zoom_in(void);

/**
 * Checks if zooming out is possible for the active document.
 *
 * @return Non-zero if zoom out is possible, zero otherwise.
 */
short document_window_can_zoom_out(void);

/**
 * Handles window-related messages from the AES event loop.
 *
 * @param message Eight-word AES message buffer.
 */
void document_window_handle_message(const short message[8]);

/**
 * Handles a mouse click in a document window's work area.
 *
 * @param x Mouse X coordinate in screen space.
 * @param y Mouse Y coordinate in screen space.
 * @return Non-zero if the click was handled by a document window.
 */
short document_window_handle_click(short x, short y);

/**
 * Handles mouse movement to update edge hover state for selected polygons.
 *
 * @param x Mouse X coordinate in screen space.
 * @param y Mouse Y coordinate in screen space.
 * @return Non-zero if the mouse movement was handled by a document window.
 */
short document_window_handle_mouse_move(short x, short y);

/**
 * Checks whether the active document has a selected object.
 *
 * @return Non-zero if an object is selected in the active document.
 */
short document_window_has_selected_object(void);

/**
 * Removes the currently selected object from the active document.
 *
 * @return Non-zero if an object was removed successfully.
 */
short document_window_remove_selected_object(void);

/**
 * Closes all document windows and releases the virtual workstation.
 */
void document_window_shutdown(void);

#endif
