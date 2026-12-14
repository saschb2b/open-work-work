/*
 * edp.h - umbrella header for the game-neutral editor platform (editor/).
 * Exposes themes, polymorphic undo/redo history, command registry & Command Palette, dockable workspace & panel
 * registry, multi-tab document manager, Inspector widgets, toasts and responsive modals. Zero game dependencies.
 */
#ifndef edp_h
#define edp_h

#include "editor/edp_nk.h"
#include "editor/edp_theme.h"
#include "editor/edp_history.h"
#include "editor/edp_cmd.h"
#include "editor/edp_dock.h"
#include "editor/edp_doc.h"
#include "editor/edp_inspect.h"
#include "editor/edp_field.h"
#include "editor/edp_ui.h"
#include "editor/edp_chrome.h"
#include "editor/edp_elide.h"

#endif
