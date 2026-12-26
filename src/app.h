#ifndef PS_APP_H
#define PS_APP_H

#include "ps_types.h"
#include "errors.h"
#include "schema.h"
#include "ui.h"
#include "nav_ids.h"

/* Cross-module runtime limits. */

#define PS_HISTORY_DEPTH 16
#define PS_MAX_LINKS 32
#define PS_MAX_LINK_SPANS (PS_BODY_MAX / 5)

/* Launcher version string resource. The Makefile generates version.rcp
 * with this ID; the Launcher reads tver ID 1000 for the Info dialog
 * (Developing Palm OS 3.0 Apps Pt 2, "Application Launcher"). The About
 * dialog reads the same resource, so both stay in sync. */
#define PS_TVER_TYPE 'tver'
#define PS_TVER_ID 1000

/* About dialog body text (UI Guidelines ch. 3, "About Dialogs"). */
#define PS_ABOUT_LICENSE "CC0 1.0 Universal - no rights reserved."
#define PS_ABOUT_SUPPORT "github.com/dliakh/PalmSid"

#endif
