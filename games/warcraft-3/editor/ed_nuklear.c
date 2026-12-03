/*
 * ed_nuklear.c - Nuklear's implementation: upstream's src/ files in the order src/paq.sh joins them into the single
 * header (vendor/nuklear/README.md). stb_truetype and stb_rect_pack are static to this file, so they never meet the
 * renderer's own stb_truetype.
 */
#include "ed_nuklear.h"

#define STBTT_STATIC
#define STBRP_STATIC
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function" /* static stb functions Nuklear's font baker does not call */
#endif
#include "vendor/nuklear/src/nuklear_internal.h"
#include "vendor/nuklear/src/nuklear_math.c"
#include "vendor/nuklear/src/nuklear_util.c"
#include "vendor/nuklear/src/nuklear_color.c"
#include "vendor/nuklear/src/nuklear_utf8.c"
#include "vendor/nuklear/src/nuklear_buffer.c"
#include "vendor/nuklear/src/nuklear_string.c"
#include "vendor/nuklear/src/nuklear_draw.c"
#include "vendor/nuklear/src/nuklear_vertex.c"
#include "vendor/nuklear/src/nuklear_font.c"
#include "vendor/nuklear/src/nuklear_input.c"
#include "vendor/nuklear/src/nuklear_style.c"
#include "vendor/nuklear/src/nuklear_context.c"
#include "vendor/nuklear/src/nuklear_pool.c"
#include "vendor/nuklear/src/nuklear_page_element.c"
#include "vendor/nuklear/src/nuklear_table.c"
#include "vendor/nuklear/src/nuklear_panel.c"
#include "vendor/nuklear/src/nuklear_window.c"
#include "vendor/nuklear/src/nuklear_popup.c"
#include "vendor/nuklear/src/nuklear_contextual.c"
#include "vendor/nuklear/src/nuklear_menu.c"
#include "vendor/nuklear/src/nuklear_layout.c"
#include "vendor/nuklear/src/nuklear_tree.c"
#include "vendor/nuklear/src/nuklear_group.c"
#include "vendor/nuklear/src/nuklear_list_view.c"
#include "vendor/nuklear/src/nuklear_widget.c"
#include "vendor/nuklear/src/nuklear_text.c"
#include "vendor/nuklear/src/nuklear_image.c"
#include "vendor/nuklear/src/nuklear_9slice.c"
#include "vendor/nuklear/src/nuklear_button.c"
#include "vendor/nuklear/src/nuklear_toggle.c"
#include "vendor/nuklear/src/nuklear_selectable.c"
#include "vendor/nuklear/src/nuklear_slider.c"
#include "vendor/nuklear/src/nuklear_knob.c"
#include "vendor/nuklear/src/nuklear_progress.c"
#include "vendor/nuklear/src/nuklear_scrollbar.c"
#include "vendor/nuklear/src/nuklear_text_editor.c"
#include "vendor/nuklear/src/nuklear_edit.c"
#include "vendor/nuklear/src/nuklear_property.c"
#include "vendor/nuklear/src/nuklear_chart.c"
#include "vendor/nuklear/src/nuklear_color_picker.c"
#include "vendor/nuklear/src/nuklear_combo.c"
#include "vendor/nuklear/src/nuklear_tooltip.c"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
