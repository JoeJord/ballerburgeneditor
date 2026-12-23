# Atari ST Editor Architecture

## Overview

The Atari ST version is a native GEM application written in C and built with
MiNT-ELF GCC and GEMlib. AES owns menu rendering and interaction; the program
provides the menu's `OBJECT` tree and handles the resulting AES messages.

## Source Responsibilities

| File | Responsibility |
|---|---|
| `src/main.c` | Initializes AES, runs the message loop, routes menu actions, and shuts down the application. |
| `src/io/file_open.c` | Shows the GEM file selector for DAT files and returns the selected path. |
| `src/io/file_open.h` | Declares the DAT file selection entry point. |
| `src/io/castle_data.c` | Parses and validates BALLER.DAT numeric castle records and drawing commands, removes castles from documents, and adds new castles with default values. |
| `src/io/castle_data.h` | Defines the owned castle model, per-castle transient validation state, parser interface, castle removal, and castle addition functions. |
| `src/ui/menu.c` | Gets and installs the `MAIN` menu tree, translates AES selections and keyboard shortcuts into application actions, updates enabled menu-item states, and releases the resource. |
| `src/ui/menu.h` | Declares the menu action contract and menu state update functions used by the application event loop. |
| `src/ui/toolbar.c` | Displays the fixed toolbar below the menu using its RSC free images, and maps clicks to application actions, including Undo and Redo. |
| `src/ui/toolbar.h` | Declares toolbar lifecycle, input, and layout functions. |
| `src/ui/property_palette.c` | Displays the fixed, non-closable, full-height resource palette beside document windows, redraws the active castle's starting resources, and presents a scrollable table of validation findings. |
| `src/ui/property_palette.h` | Declares property-palette lifecycle, layout, redraw, and click functions. |
| `src/ui/castle_validator.c` | Checks the active castle's required elements, the Java editor's 200-coordinate horizontal element span, starting resources, placement, and geometry overlaps, returning resource-backed findings. |
| `src/ui/castle_validator.h` | Declares the validation result model and castle validation lifecycle. |
| `src/ui/util/ui_utils.c` | Provides shared UI utility functions, including nested GEM screen-update locks and mouse-cursor visibility coordination. |
| `src/ui/util/ui_utils.h` | Documents and declares shared UI utility functions. |
| `src/ui/about_dialog.c` | Retrieves and displays the `DLG_ABOUT` dialog tree. |
| `src/ui/about_dialog.h` | Declares the About dialog entry point. |
| `src/ui/document_window.c` | Owns parsed castle documents and per-window deep-copy undo/redo history, creates document windows, redraws their work areas, interactively creates wall and roof polygons, removes castles from the active document, adds new castles, handles object selection, displays polygon edge-hover markers, implements drag-and-drop for moving castle objects and resizing resource areas, and changes starting resource values. |
| `src/ui/document_window.h` | Declares document-window creation, message handling, shutdown, history availability and restoration, castle removal, castle addition, castle and resource queries, object selection, mouse-move feedback, polygon creation, and drag handling. |
| `src/ui/app_resources.c` | Owns the resource filename and load lifecycle, and provides access to resource trees and strings. |
| `src/ui/app_resources.h` | Declares resource loading, release, and resource-access functions. |
| `src/ui/app_alerts.c` | Resolves alert fallbacks to RSC free strings when available and displays them through AES. |
| `src/ui/app_alerts.h` | Declares built-in alert fallbacks and the alert display function. |
| `src/util/app_logger.c` | Appends application events and alerts to `BALLERED.LOG`. |
| `src/util/app_logger.h` | Declares application log lifecycle and write functions. |
| `src/BALLERED.RSC` | GEM resource containing the menu and About dialog trees, object layouts, flags, and labels. |
| `src/BALLERED.h` | Generated resource IDs included by C code (`MAIN`, `DLG_ABOUT`, dialog object IDs, and property palette free strings). |
| `src/BALLERED.HRD` | Resource-editor hierarchy metadata; not loaded by the application at runtime. |

`main.c` does not know menu object indices or dialog text. The menu module does
not implement application behavior: it reports an action to `main.c`, which
then invokes the corresponding feature module.

## Startup and Event Flow

1. `main()` opens `BALLERED.LOG` in the current directory, then initializes AES
   with `appl_init()`. The logger appends one event per line and flushes each
   event to disk. File logging can be disabled at compile time by setting
   `APP_LOGGING_ENABLED` to `0` in `src/util/app_logger.c`.
2. `main()` checks `Getrez()` and requires the Atari ST high-resolution
   monochrome mode (resolution code 2, 640x400). Unsupported modes receive an
   AES alert and the application exits cleanly.
3. `menu_show()` loads the resource through `app_resources_load()`, gets its
   `MAIN` tree through `app_resources_get_main_menu()`, ensures the Info and
   File actions and Quit objects are selectable, and installs the tree with
   `menu_bar()`.
   `toolbar_show()` then opens a fixed toolbar directly below the menu bar.
   `property_palette_show()` opens the fixed, borderless, full-height property
   palette below the toolbar at the right edge. Its window has no close or move
   controls, and document windows are constrained to the remaining left-side
   work area.
   The property palette reads its title, four property labels, and +/- button
   labels from free strings 4-10 in `BALLERED.RSC` (`MSG_PROP_TITLE`,
   `MSG_PROP_MONEY`, `MSG_PROP_POWDER`, `MSG_PROP_BALLS`, `MSG_PROP_PEOPLE`,
   `MSG_PROP_DEC`, and `MSG_PROP_INC`); the analysis button uses free string 53
   (`MSG_ANALYZE`). Its lower section displays a
   scrollable table headed by `MSG_PROB_TITLE`, `MSG_PROB_TYPE`, and
   `MSG_PROB_DESC`, with a `MSG_ANALYZE` button to start validation manually.
   The table scrolls vertically through findings and horizontally through long
   descriptions. Each castle owns a transient analysis-current flag and its
   cached findings; document edits invalidate only the edited castle while
   retaining its previous findings. Undo/redo retains the restored castle's
   findings from before the history operation and marks the selected castle's
   analysis stale. Navigating to another castle displays its saved findings
   without analyzing it. The analyze button and its label use the
   light disabled style whenever analysis is not available. The busy-bee cursor
   is shown while the active castle is analyzed.
   `castle_validator.c` validates only the active castle when requested. Its
   width check measures the span of polygon
   vertices and positioned elements against the Java editor's 200-coordinate
   limit; it does not use the castle's nominal file width. It identifies walls
   using the Java editor's pattern-fill and masonry-index pair. Findings are
   cached per castle with undo snapshots, so ordinary redraw
   messages do not repeat geometry validation. It matches the Java validator's
   overlap checks for positioned objects and polygons against objects, as well as its
   object-inside-wall checks. Polygon-to-polygon overlap checks are omitted,
   matching Java behavior. Polygon-object intersection follows Java
   `Path2D.intersects` interior-overlap semantics, so boundary-only contact is
   not reported. It first rejects polygon
   bounds that cannot intersect the object and skips polygon edges whose
   bounds miss it, reducing exact geometry checks. The descriptions
   use the `MSG_MISS_*`, `MSG_CASTLE_WIDE`, `MSG_OVER_*`, `MSG_OUT_*`,
   `MSG_ZERO_*`, and `MSG_NO_CANNONS` free strings. Missing cannons and zero
   starting resources are warnings; the remaining findings are errors. Startup
   fails explicitly if a required palette or problems string is missing.
   `main()` restores the standard arrow cursor with `graf_mouse()`, since the
   application cursor is startup state rather than menu behavior.
4. `evnt_multi()` waits for AES messages, toolbar and property-palette mouse clicks, keyboard
   events, and a 50 ms mouse-hover refresh timer. The timer lets the document
   window update a selected polygon's edge marker while the pointer moves; the
   marker appears at the nearest point on an edge when the pointer is within
   eight pixels and at least ten pixels from either vertex. Hover changes
   repaint only the previous and current marker rectangles, padded by two
   pixels on each side, through the normal clipped renderer. This avoids
   full-window redraw flicker and clears small rasterization artifacts.
   The property palette displays the active castle's money, powder,
   cannonball, and people values. Its +/- buttons update the active castle,
   refresh the palette before redrawing the castle, and mark the document
   modified. Money, powder, and cannonball values respect their storage area's
   capacity and redraw only that store's clipped screen region, restoring any
   overlapping castle geometry and objects; changing people does not redraw
   the castle. Clicking a value field keeps the current value visible; typing
   a digit replaces it, Backspace edits it, Enter applies a non-negative
   integer, and Escape cancels. Storage-backed values above their capacity are
   rejected. Changing a resource also refreshes the document title's modified
   marker.
   Clicking while the marker is active inserts a polygon vertex at the
   marker's projected edge position before normal object hit-testing, so
   polygon fill hit-tests cannot select, deselect, or start dragging instead.
   `menu_handle_key()`
   maps Ctrl+N, Ctrl+O, Ctrl+W, Ctrl+S, Ctrl+Shift+S, Ctrl+Q, Ctrl+Z, and
   Ctrl+Y to their corresponding menu actions using Atari ST keyboard scan
   codes. Ctrl+N/O/W and Ctrl+Z/Y respect the enabled state of their items,
   and Alt-modified combinations are ignored.
   `menu_handle_message()` ignores non-selection messages; for `MN_SELECTED`,
   it normalizes the selected title and returns an application-level
   `MenuAction`. The toolbar handles redraw messages and maps button clicks to
   the same actions, logging each toolbar button click separately. Edit-menu
   Undo and Redo menu items and toolbar buttons use the generated IDs and
   free-image icons from `BALLERED.h`. The document-window module processes
   redraw, close, and top messages in the same event loop. When an object is selected
   by clicking, `handle_object_click()` enters a polling loop using `evnt_mouse()`
   to track mouse movement while the button is held down, updating the selected
   object's position in real-time and marking the document as modified when the
   drag completes. Selection changes repaint only the previous and new object's
   clipped screen rectangles; polygons use their point bounding box and the
   deselected object's highlight is cleared through the normal castle renderer.
   Completed object moves and resource resizes repaint the complete castle once
   to correct drag rendering artifacts; a click that only selects or deselects
   an object does not use this full-work-area redraw.
5. `main()` dispatches New to `document_window_create()`, Open through the GEM
   file selector and `document_window_open_file()`, Close to
   `document_window_close_top()`, Undo and Redo to
   `document_window_undo()` and `document_window_redo()`, About to
   `about_dialog_show()`, castle
   navigation to `document_window_navigate_castles()`, castle deletion to
   `document_window_remove_castle()`, and castle addition to
   `document_window_add_castle()`. Adding a wall or roof starts polygon
   creation in the active castle. Left clicks collect castle-coordinate
   vertices, Enter commits polygons with at least three vertices, and Escape
   cancels. The canvas preview fills completed shapes using the same masonry
   or roof pattern and VDI write mode as the final castle renderer, and draws
   the in-progress outline and point markers separately. A committed polygon
   is stored with that fill style and the previous drawing mode is restored.
   Quit exits the event loop. After each
   event it reports whether document windows are open to
   `menu_set_close_enabled()`, whether a window slot is available to
   `menu_set_document_creation_enabled()`, whether the active document has a
   castle to `menu_set_delete_castle_enabled()`, whether a document window is
   open to `menu_set_add_castle_enabled()`, and whether navigation is
   possible to `menu_set_castle_navigation_enabled()`, and whether document
   changes can be undone or redone to `menu_set_undo_redo_enabled()`. `menu.c` updates the
   relevant enabled states only when they change. Previous Castle and Next
   Castle are enabled independently according to whether the active document
   has an adjacent castle in that direction; blank documents and boundary
   castles leave the corresponding item disabled. Delete Castle is enabled
   only when the active document contains at least one castle. Add Castle is
   enabled when at least one document window is open. Each document window maintains
   independent undo and redo stacks of deep-copied castle data and the selected
   castle index. Successful edits record the preceding state and discard that
   window's redo stack; restoring a state refreshes the canvas, property
   palette, and modified title marker. After Undo or Redo, the palette and menu
   states update before the full castle work-area redraw is flushed. Undo and
   Redo are enabled according to the active document's available history.
6. On shutdown, `document_window_shutdown()` closes all remaining document
   windows and its VDI virtual workstation. Then `property_palette_hide()`
   closes the palette and its VDI workstation, `toolbar_hide()` closes the
   toolbar and its VDI workstation, `menu_hide()` removes the menu bar and
   releases the resource through `app_resources_release()`, and `main()` calls
   `appl_exit()`.

Selecting File > New creates a blank, white document window titled using the
`MSG_DOC_UNTITLED` string from the loaded resource.
Up to five document windows can be opened alongside the toolbar and property
palette, within AES's seven application-window-handle limit. File > New and
File > Open are disabled at capacity and enabled again when a window closes.
Each window can be moved, resized, maximized/restored with the Fuller box, and
closed independently.
Open DAT documents retain their parsed castle models for
the lifetime of their windows; their work areas show the number of loaded
castles. The toolbar is a fixed, borderless GEM window immediately
below the menu bar, with buttons for Quit, New, Open, and Info. File > Close is
available only from the menu. The toolbar gets its icons from the `IC_QUIT`,
`IC_FILE_NEW`, `IC_FILE_OPEN`, and `IC_ABOUT` free-image resources. Document
windows are confined to the left desktop region below the toolbar, including
their maximize bounds. Toolbar icons have no individual frames; each 16x16 image is centered
within a 20x20 button area. The toolbar provides Quit, New, Open, Previous
Castle, Next Castle, any resource-defined editing actions, and Info actions, in
that order. Castle navigation applies to the most recently activated document
window and stops at the first and last castle; blank documents and documents
without additional castles are unchanged.
The toolbar window is 22 pixels high, leaving a one-pixel margin above and
below each button area.

Application-owned screen drawing uses `screen_update_begin()` and
`screen_update_end()`: the outer scope acquires/releases `wind_update()` and
hides/restores the cursor through `graf_mouse()`. Nested scopes do not toggle
the cursor prematurely. The cursor hide scope can also span a drag gesture
while each individual redraw holds the AES update lock only for its drawing
work. This prevents GEM from restoring a cursor background captured before a
window or document redraw changed the pixels underneath it. AES-managed form
interaction and its own redraw processing remain under AES control.

Selecting File > Open invokes `fsel_exinput()` with a `*.DAT` filter, starting
in the current drive and directory. Its title comes from resource string
`MSG_FILE_OPEN`. `castle_data_read()` parses the file's signed decimal values,
asterisk-delimited comments, fixed castle fields, and ordered drawing commands.
It requires the `-999` file terminator, `-1` castle terminators, and `-9`
polygon terminators; `-2` fill-style changes and `-4` filled/outline toggles
are retained in the model. A malformed file is rejected before a document
window is opened. The selected castle's polygon geometry is drawn in the
document work area, horizontally centered with its baseline near the bottom
when fully visible. Oversized castles provide GEM horizontal and vertical
scrollbars; arrow, page, and slider messages update the castle content offsets
and redraw the work area. The Zoom menu applies per-window zoom levels from
25% through 900%; Zoom In and Zoom Out move through those supported levels.
Castle geometry, object sprites, hit-testing, scroll ranges, and drag
coordinates all use the current window zoom.
The bounds and slider proportions are recalculated as objects or polygon points
move, so enlarged geometry remains reachable. Resizing a document window updates
the slider ranges and redraws the castle using the current, clamped scroll
offsets. Maximizing and restoring a window also recomputes the scroll ranges
and redraws the complete work area. The renderer also draws the castle's
king, cannon positions, and starting money, powder, and cannonball inventories
using the original game's sprite command streams and resource-grid spacing.
While dragging an object or polygon point, the viewport scrolls in timed
increments to keep the complete dragged object inside the work area, including
when the pointer remains stationary. Drag coordinates compensate for viewport
scrolling and changing castle bounds so the grabbed point stays aligned with the
pointer. If an object is larger than the visible work area, auto-scrolling
follows the pointer at the edges.
Castle objects (throne, cannons, resource storage areas, and wind vane) are only
rendered when their positions are valid (coordinates >= 0); positions set to -1
are treated as unset and skipped. The king and all three resource storage areas
are cleared to solid white before their sprites are drawn, matching the original
game's object-background clearing behavior. These clear rectangles preserve the
original inclusive VDI coordinates: the king area begins 25 pixels above its
baseline and is 30x25; each resource area starts one pixel left of its DAT
position and extends through the storage area's far edge. In the editor, these
white backgrounds are offset one pixel right and one pixel up from that original
clear rectangle.
Inventory amounts are converted to sprite counts as in the game and limited by
each store's configured dimensions; empty money sacks use a simple solid outer
contour, empty powder barrels use a sparse pixel raster, and empty cannonballs
are shown as closed circles. Selecting a resource area draws four corner
handles; dragging a handle resizes the area in sprite-sized increments while
keeping the opposite corner fixed and preserving enough slots for its starting
resources. The renderer also draws the castle's wind
vane at its DAT position, including the original white clearing area and mast;
its flag uses a fixed positive wind strength of 15. The toolbar's Previous
Castle and Next Castle buttons select among all castles in the active DAT
document. Geometry and sprite patterns use the original game's VDI writing
modes, and rendering restores the work-area background fill state. DAT window
titles come from the
`MSG_CASTLE_NO` resource string with its `%1$d` current-castle and `%2$d`
total-castle tokens expanded by the editor and prefixed by the DAT filename
and ` - `. Each open window owns a stable title buffer, avoiding transient
title-string lifetimes across AES calls. Other game-state values not represented
by castle geometry or starting inventory are retained in the model but are not
rendered.

The About dialog is deliberately a separate feature module so its presentation
can evolve without changing menu-tree construction or event routing. It gets
the already-loaded resource tree through `app_resources_get_about_dialog()`
(OK button `BTN_ABOUT_OK`) and does not load or release the resource itself.

Application alerts use `ALR_` free-string resources when the resource IDs exist
in generated `BALLERED.h`. The resource file is loaded on demand for early
startup alerts and released again when startup aborts. Built-in text is retained
for resource-load failure and as a fallback if an expected alert string is
missing.

The resource currently marks the Info, New, and Quit entries as non-selectable
(the Quit entry only carries `OF_LASTOB`). `menu.c` adds `OF_SELECTABLE` to
those resource objects after loading the tree. It uses the generated IDs from
`BALLERED.h` instead of duplicating object indices, so menu item reordering
must be reflected by regenerating that header.

## Build

From the workspace root, run `.\ballerburgeneditor\atari-st\build.bat`.
The script compiles all thirteen C implementation files, links against GEMlib,
and copies `BALLERED.RSC` beside the executable. Both it and the Makefile create
`out\artifacts` under the Atari editor project and place both
`ballered.prg` and `BALLERED.RSC` there. TOS must be able to find the resource
file in the application's current directory at startup.
Run `make test` from the Atari editor directory to execute the parser and
castle-validation tests.
