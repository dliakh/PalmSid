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

#endif
