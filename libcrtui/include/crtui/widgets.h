#pragma once

#include "crtui/ui.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Equal-sized grid tracks use the container's padding and gap. Unassigned
 * children fill cells in insertion order. Set a child's cell to span tracks. */
CRTUI_API crtui_result crtui_grid_create(
    crtui_context* context, crtui_widget parent, uint16_t columns, uint16_t rows, crtui_widget* out_grid);
CRTUI_API crtui_result crtui_grid_set_cell(
    crtui_context* context, crtui_widget child, uint16_t column, uint16_t row,
    uint16_t column_span, uint16_t row_span);

/* Code 128 with a fixed black/white palette. Accepts 1–32 printable ASCII
 * bytes in creation and later crtui_widget_set_text() calls. The barcode
 * is drawn when the assigned width fits the code and its quiet zones. */
CRTUI_API crtui_result crtui_barcode_create(
    crtui_context* context, crtui_widget parent, const char* ascii, crtui_widget* out_widget);

typedef enum crtui_pages_style {
  CRTUI_PAGES_TABS,
  CRTUI_PAGES_MENU,
} crtui_pages_style;

/* A page owns ordinary CRT widgets. Only the active page participates in
 * rendering, focus and hit testing. The first page is selected on insertion.
 * A user selection emits VALUE_CHANGED with the zero-based page index. */
CRTUI_API crtui_result crtui_pages_create(
    crtui_context* context, crtui_widget parent, crtui_pages_style style, crtui_widget* out_pages);
CRTUI_API crtui_result crtui_pages_add(
    crtui_context* context, crtui_widget pages, const char* title, crtui_widget* out_page);
CRTUI_API crtui_result crtui_pages_set_active(crtui_context* context, crtui_widget pages, crtui_widget page);
CRTUI_API crtui_result crtui_pages_get_active(crtui_context* context, crtui_widget pages, crtui_widget* out_page);

typedef enum crtui_collection_style {
  CRTUI_COLLECTION_TABLE,
  CRTUI_COLLECTION_TREE,
  CRTUI_COLLECTION_PICKER,
  CRTUI_COLLECTION_MATRIX,
} crtui_collection_style;

/* A table copies its row-major cells. A picker uses one column. Tree rows
 * are in pre-order and supply one depth each, starting at zero and growing
 * by at most one per row. All branches start expanded. A matrix has one
 * selectable button per nonempty label. Use crtui_calendar_create for dates. */
CRTUI_API crtui_result crtui_collection_create(
    crtui_context* context, crtui_widget parent, crtui_collection_style style, crtui_widget* out_collection);
CRTUI_API crtui_result crtui_collection_set_items(
    crtui_context* context, crtui_widget collection, const char* const* cells,
    size_t rows, size_t columns, const uint8_t* depths);
CRTUI_API crtui_result crtui_collection_set_expanded(
    crtui_context* context, crtui_widget tree, size_t row, int expanded);
/* Selection is an index in the original rows, even in a collapsed tree.
 * Hidden rows cannot be selected. A user selection emits VALUE_CHANGED. */
CRTUI_API crtui_result crtui_collection_select(crtui_context* context, crtui_widget collection, size_t row);
CRTUI_API crtui_result crtui_collection_get_selected(
    crtui_context* context, crtui_widget collection, size_t* out_row);

/* Matrix cells and calendar dates emit VALUE_CHANGED on selection and
 * ACTIVATE on click or Enter/Space. The event value is row * columns + column.
 * In a calendar the weekday heading is row zero and cannot be selected. */
CRTUI_API crtui_result crtui_collection_select_cell(
    crtui_context* context, crtui_widget collection, size_t row, size_t column);
CRTUI_API crtui_result crtui_collection_get_cell(
    crtui_context* context, crtui_widget collection, size_t* out_row, size_t* out_column);

/* A Monday-first Gregorian month. Years 1–9999 and months 1–12 are valid.
 * Changing month selects its first day. An application supplies month
 * navigation and may read the selected day as a civil date. */
CRTUI_API crtui_result crtui_calendar_create(
    crtui_context* context, crtui_widget parent, int32_t year, int32_t month, crtui_widget* out_widget);
CRTUI_API crtui_result crtui_calendar_set_month(
    crtui_context* context, crtui_widget calendar, int32_t year, int32_t month);
CRTUI_API crtui_result crtui_calendar_get_date(
    crtui_context* context, crtui_widget calendar, int32_t* out_year, int32_t* out_month, int32_t* out_day);

/* Indeterminate progress driven by crtui_context_advance(). One rotation
 * takes period_ms, in the range 1 through INT32_MAX. */
CRTUI_API crtui_result crtui_spinner_create(
    crtui_context* context, crtui_widget parent, uint32_t period_ms, crtui_widget* out_spinner);

/* A keyboard with an ASCII letter/number layout, Shift, Space, Backspace
 * and Enter. The target must be a text input in the same window. Activating a
 * key edits at the target's caret and emits the ordinary text input events.
 * A destroyed, hidden or disabled target ignores input. */
CRTUI_API crtui_result crtui_keyboard_create(
    crtui_context* context, crtui_widget parent, crtui_widget text_input, crtui_widget* out_keyboard);
CRTUI_API crtui_result crtui_keyboard_set_target(
    crtui_context* context, crtui_widget keyboard, crtui_widget text_input);

typedef enum crtui_value_style {
  CRTUI_VALUE_METER,
  CRTUI_VALUE_INDICATOR,
  CRTUI_VALUE_STEPPER,
} crtui_value_style;

/* A meter shows a range as a dial. An indicator shows its relative level.
 * A stepper also changes by step on arrow keys or either half of the control. */
CRTUI_API crtui_result crtui_value_create(
    crtui_context* context, crtui_widget parent, crtui_value_style style,
    int32_t minimum, int32_t maximum, int32_t step, crtui_widget* out_widget);
CRTUI_API crtui_result crtui_value_set(crtui_context* context, crtui_widget widget, int32_t value);
CRTUI_API crtui_result crtui_value_get(crtui_context* context, crtui_widget widget, int32_t* out_value);

#ifdef __cplusplus
}
#endif
